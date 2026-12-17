/*
    see copyright notice in squirrel.h
*/
#include "sqpcheader.h"
#include <math.h>
#include <stdlib.h>
#include "opcodes.h"
#include "sqvm.h"
#include "sqfuncproto.h"
#include "sqclosure.h"
#include "sqstring.h"
#include "sqtable.h"
#include "squserdata.h"
#include "sqarray.h"
#include "sqclass.h"
#include "vartrace.h"
#include "compiler/sqtypeparser.h" // for sq_stringify_type_mask
#include "sq_safe_shift.h"

#define TARGET _stkbase[arg0]
#define STK(a) _stkbase[(a)]
#define RELOAD_STK() _stkbase = _stack._vals + _stackbase

#define WATCHDOG_RAREFICATION 8000

static inline void propagate_immutable(const SQObject &obj, SQObject &slot_val)
{
    if (sq_objflags(obj) & SQOBJ_FLAG_IMMUTABLE)
        slot_val._flags |= SQOBJ_FLAG_IMMUTABLE;
}

static inline void assign_get_result(SQObjectPtr &target, const SQObject &value, SQObjectFlags inherited)
{
    target = value;
    if (inherited)
        target._flags |= inherited;
}

static inline bool check_typemask(SQObjectType tp, SQInteger typemask)
{
  return (tp != OT_NULL) ? (typemask & tp) : (typemask & _RT_NULL);
}


// AND, not OR, of the operand types: OT_NULL is 0, so the OR of (null, int) is OT_INTEGER
static_assert((OT_INTEGER & OT_FLOAT) == SQOBJECT_NUMERIC, "the mixed int/float case");
static_assert((OT_NULL & SQOBJECT_NUMERIC) == 0, "a null operand must go to the slow path"); //-V616

bool SQVM::BW_OP(SQUnsignedInteger op,SQObjectPtr &trg,const SQObjectPtr &o1,const SQObjectPtr &o2)
{
    SQInteger res;
    if((sq_type(o1)&sq_type(o2)) == OT_INTEGER)
    {
        SQInteger i1 = _integer(o1), i2 = _integer(o2);
        switch(op) {
            case BW_AND:    res = i1 & i2; break;
            case BW_OR:     res = i1 | i2; break;
            case BW_XOR:    res = i1 ^ i2; break;
            case BW_SHIFTL: res = sq_safe_shift_left(i1, i2); break;
            case BW_SHIFTR: res = sq_safe_shift_right(i1, i2); break;
            case BW_USHIFTR:res = sq_safe_unsigned_shift_right(i1, i2); break;
            default: { Raise_Error("internal vm error bitwise op failed"); return false; }
        }
    }
    else { Raise_Error("bitwise op between '%s' and '%s'",GetTypeName(o1),GetTypeName(o2)); return false;}
    trg = res;
    return true;
}

#define _ARITH_(op,trg,o1,o2) \
{ \
    SQInteger tmask = sq_type(o1)&sq_type(o2); \
    switch(tmask) { \
        case OT_INTEGER: trg = _integer(o1) op _integer(o2);break; \
        case OT_FLOAT: trg = _float(o1) op _float(o2); break; \
        case (OT_FLOAT&OT_INTEGER): trg = tofloat(o1) op tofloat(o2); break; \
        default: _GUARD(ARITH_OP((#op)[0],trg,o1,o2)); break;\
    } \
}

#define _ARITH_NOZERO(op,trg,o1,o2) \
{ \
    SQInteger tmask = sq_type(o1)&sq_type(o2); \
    switch(tmask) { \
        case OT_INTEGER: { SQInteger i2 = _integer(o2); \
            if (i2 == 0) { Raise_Error("integer division by zero"); SQ_THROW(); } \
            else if (i2 == -1 && _integer(o1) == MIN_SQ_INTEGER) { Raise_Error("integer overflow"); SQ_THROW(); } \
            trg = _integer(o1) op i2; } break; \
        case OT_FLOAT: if (_float(o2) != (SQFloat)0.f) { trg = _float(o1) op _float(o2); break; } [[fallthrough]]; \
        case (OT_FLOAT&OT_INTEGER): { SQFloat f2 = tofloat(o2); if(f2 == (SQFloat)0.f) { Raise_Error("float division by zero"); SQ_THROW(); } trg = tofloat(o1) op f2; } break;\
        default: _GUARD(ARITH_OP((#op)[0],trg,o1,o2)); break;\
    } \
}


bool SQVM::ARITH_OP(SQUnsignedInteger op,SQObjectPtr &trg,const SQObjectPtr &o1,const SQObjectPtr &o2)
{
    SQInteger tmask = sq_type(o1)&sq_type(o2);
    switch(tmask) {
        case OT_INTEGER:{
            SQInteger res, i1 = _integer(o1), i2 = _integer(o2);
            switch(op) {
            case '+': res = i1 + i2; break;
            case '-': res = i1 - i2; break;
            case '/': if (i2 == 0) { Raise_Error("integer division by zero"); return false; }
                    else if (i2 == -1 && i1 == MIN_SQ_INTEGER) { Raise_Error("integer overflow"); return false; }
                    res = i1 / i2;
                    break;
            case '*': res = i1 * i2; break;
            case '%': if (i2 == 0) { Raise_Error("integer modulo by zero"); return false; }
                    else if (i2 == -1) { res = 0; break; }
                    res = i1 % i2;
                    break;
            default: res = 0xDEADBEEF;
            }
            trg = res; }
            break;
        case (OT_FLOAT&OT_INTEGER):
        case (OT_FLOAT):{
            SQFloat res, f1 = tofloat(o1), f2 = tofloat(o2);
            switch(op) {
            case '+': res = f1 + f2; break;
            case '-': res = f1 - f2; break;
            case '/':
              if (f2 == 0.f) { Raise_Error("float division by zero"); return false; }
              res = f1 / f2;
              break;
            case '*': res = f1 * f2; break;
            case '%':
              if (f2 == 0.f) { Raise_Error("float modulo by zero"); return false; }
              res = SQFloat(fmod((double)f1,(double)f2));
              break;
            default: res = 0x0f;
            }
            trg = res; }
            break;
        default:
            if(op == '+' && ((sq_type(o1)|sq_type(o2)) & _RT_STRING)){
                if(!StringCat(o1, o2, trg)) return false;
            }
            else if(!ArithMetaMethod(op,o1,o2,trg)) {
                return false;
            }
    }
    return true;
}

SQVM::SQVM(SQSharedState *ss) :
    _callstackdata(nullptr),
    _stack(ss->_alloc_ctx),
    _etraps(ss->_alloc_ctx)
{
    _suspended = SQFalse;
    _suspended_target = -1;
    _suspended_root = SQFalse;
    _suspended_traps = -1;
    _foreignptr = NULL;
    _nnativecalls = 0;
    _nmetamethodscall = 0;
    _lasterror.Null();
    _errorhandler.Null();
    _debughook = false;
    _debughook_native = NULL;
    _debughook_closure.Null();
    _compile_line_hook = NULL;
    _current_thread = -1;
    _get_current_thread_id_func = NULL;
    _watchdog_hook = NULL;
    _openouters = NULL;
    ci = NULL;
    _releasehook = NULL;
    INIT_CHAIN();ADD_TO_CHAIN(&_ss(this)->_gc_chain,this);
}

void SQVM::Finalize()
{
    if (_debughook)
        CallDebugHook('x');

    if(_releasehook) { _releasehook(this,_foreignptr,0); _releasehook = NULL; }
    if(_openouters) CloseOuters(&_stack._vals[0]);
    _roottable.Null();
    _lasterror.Null();
    _errorhandler.Null();
    _debughook = false;
    _debughook_native = NULL;
    _compile_line_hook = NULL;
    _debughook_closure.Null();
    _get_current_thread_id_func = NULL;
    _watchdog_hook = NULL;
    temp_reg.Null();
    _callstackdata.resize(0);
    SQInteger size=_stack.size();
    for(SQInteger i=0;i<size;i++)
        _stack[i].Null();
}

SQVM::~SQVM()
{
    Finalize();
    REMOVE_FROM_CHAIN(&_ss(this)->_gc_chain,this);
}

bool SQVM::ArithMetaMethod(SQInteger op,const SQObjectPtr &o1,const SQObjectPtr &o2,SQObjectPtr &dest)
{
    SQMetaMethod mm;
    switch(op){
        case '+': mm=MT_ADD; break;
        case '-': mm=MT_SUB; break;
        case '/': mm=MT_DIV; break;
        case '*': mm=MT_MUL; break;
        case '%': mm=MT_MODULO; break;
        default: mm = MT_ADD; assert(0); break; //shutup compiler
    }
    if(sq_isinstance(o1)) {

        SQObjectPtr closure;
        if(_instance(o1)->GetMetaMethod(mm, closure)) {
            Push(o1);Push(o2);
            return CallMetaMethod(closure,mm,2,dest);
        }
    }
    Raise_Error("arith op %c between '%s' and '%s'",(char)op,GetTypeName(o1),GetTypeName(o2));
    return false;
}

bool SQVM::NEG_OP(SQObjectPtr &trg,const SQObjectPtr &o)
{
    switch(sq_type(o)) {
    case OT_INTEGER:
        trg = -_integer(o);
        return true;
    case OT_FLOAT:
        trg = -_float(o);
        return true;
    case OT_INSTANCE: {
        SQObjectPtr closure;
        if(_instance(o)->GetMetaMethod(MT_UNM, closure)) {
            Push(o);
            if(!CallMetaMethod(closure, MT_UNM, 1, temp_reg)) return false;
            _Swap(trg,temp_reg);
            return true;
        }
        }
    default:break; //shutup compiler
    }
    Raise_Error("attempt to negate a %s", GetTypeName(o));
    return false;
}

#define _RET_SUCCEED(exp) { result = (exp); return true; }
bool SQVM::ObjCmp(const SQObjectPtr &o1,const SQObjectPtr &o2,SQInteger &result)
{
    SQObjectType t1 = sq_type(o1), t2 = sq_type(o2);
    if(t1 == t2) {
        if(_rawval(o1) == _rawval(o2))_RET_SUCCEED(0);
        SQObjectPtr res;
        switch(t1){
        case OT_STRING:
            _RET_SUCCEED(strcmp(_stringval(o1),_stringval(o2)));
        case OT_INTEGER:
        case OT_BOOL:
            _RET_SUCCEED((_integer(o1)<_integer(o2))?-1:1);
        case OT_FLOAT:
            _RET_SUCCEED((_float(o1)<_float(o2))?-1:(_float(o1)==_float(o2))?0:1);
        case OT_INSTANCE: {
            SQObjectPtr closure;
            if(_instance(o1)->GetMetaMethod(MT_CMP, closure)) {
                Push(o1);Push(o2);
                if(CallMetaMethod(closure,MT_CMP,2,res)) {
                    if(sq_type(res) != OT_INTEGER) {
                        Raise_Error("_cmp must return an integer");
                        return false;
                    }
                    _RET_SUCCEED(_integer(res))
                }
                return false;
            }
            }
            //continues through (no break needed)
        default:
            Raise_CompareError(o1, o2);
            return false;
        }
    }
    else{
        if(sq_isnumeric(o1) && sq_isnumeric(o2)){
            if((t1==OT_INTEGER) && (t2==OT_FLOAT)) {
                if( _integer(o1)==_float(o2) ) { _RET_SUCCEED(0); }
                else if( _integer(o1)<_float(o2) ) { _RET_SUCCEED(-1); }
                _RET_SUCCEED(1);
            }
            else{
                if( _float(o1)==_integer(o2) ) { _RET_SUCCEED(0); }
                else if( _float(o1)<_integer(o2) ) { _RET_SUCCEED(-1); }
                _RET_SUCCEED(1);
            }
        }
        else if(t1==OT_NULL) {_RET_SUCCEED(-1);}
        else if(t2==OT_NULL) {_RET_SUCCEED(1);}
        else { Raise_CompareError(o1,o2); return false; }
    }
}

bool SQVM::CMP_OP(CmpOP op, const SQObjectPtr &o1,const SQObjectPtr &o2,SQObjectPtr &res)
{
    SQInteger r;
    if(ObjCmp(o1,o2,r)) {
        switch(op) {
            case CMP_G: res = (r > 0); return true;
            case CMP_GE: res = (r >= 0); return true;
            case CMP_L: res = (r < 0); return true;
            case CMP_LE: res = (r <= 0); return true;
            case CMP_3W: res = r; return true;
        }
        assert(0);
    }
    return false;
}

// arg3 of JCMP*: the CmpOP in bits 0-2, bit 3 set when the jump is on a true result
static inline unsigned jcmp_jump_rels(unsigned arg3)
{
    return (arg3 & 8) ? (arg3 & 7) : (~arg3 & 7);
}

template <typename T>
static inline CmpRel cmp_rel(T a, T b)
{
    return a < b ? CMP_REL_LESS : (a == b ? CMP_REL_EQUAL : CMP_REL_GREATER);
}

static inline bool try_num_rel(const SQObjectPtr &a, const SQObjectPtr &b, CmpRel &rel)
{
    const SQObjectType ta = sq_type(a), tb = sq_type(b);
    if (ta == OT_INTEGER && tb == OT_INTEGER)
        rel = cmp_rel(_integer(a), _integer(b));
    else if (!(ta & tb & SQOBJECT_NUMERIC))
        return false;
    else if (ta == tb)
        rel = _rawval(a) == _rawval(b) ? CMP_REL_EQUAL : cmp_rel(_float(a), _float(b));
    else if (ta == OT_INTEGER)
        rel = cmp_rel(SQFloat(_integer(a)), _float(b));
    else
        rel = cmp_rel(_float(a), SQFloat(_integer(b)));
    return true;
}

bool SQVM::ToString(const SQObjectPtr &o,SQObjectPtr &res)
{
    char buf[48];

    switch(sq_type(o)) {
    case OT_STRING:
        res = o;
        return true;
    case OT_FLOAT: {
#if SQ_USE_STD_FROM_CHARS
            const auto converted = std::to_chars(buf, buf + sizeof(buf), double(_float(o)), std::chars_format::general, 6);
            res = SQString::Create(_ss(this), buf, converted.ptr - buf);
            return true;
#else
            int i = scsprintf(buf, sizeof(buf), "%g", _float(o));
            for (; i >= 0; i--)
                if (buf[i] == ',')
                    buf[i] = '.';
#endif
        }
        break;
    case OT_INTEGER: {
            const SQIntegerString digits(_integer(o));
            res = SQString::Create(_ss(this), digits.data(), digits.size());
            return true;
        }
    case OT_BOOL:
        res = _integer(o) ? _ss(this)->_trueString : _ss(this)->_falseString;
        return true;
    case OT_NULL:
        res = _ss(this)->TypeName(OT_NULL);
        return true;
    case OT_INSTANCE: {
        SQObjectPtr closure;
        if(_instance(o)->GetMetaMethod(MT_TOSTRING, closure)) {
            Push(o);
            if(CallMetaMethod(closure,MT_TOSTRING,1,res)) {
                if(sq_type(res) == OT_STRING)
                    return true;
            }
            else {
                return false;
            }
        }
        }
    default:
        scsprintf(buf, sizeof(buf), "(%s : 0x%p)", GetTypeName(o), (void*)_rawval(o));
    }
    res = SQString::Create(_ss(this), buf);
    return true;
}


bool SQVM::StringCat(const SQObjectPtr &str,const SQObjectPtr &obj,SQObjectPtr &dest)
{
    SQObjectPtr a, b;
    if(!ToString(str, a)) return false;
    if(!ToString(obj, b)) return false;
    SQInteger l = _string(a)->_len , ol = _string(b)->_len;
    char *s = _sp(l + ol + 1);
    memcpy(s, _stringval(a), l);
    memcpy(s + l, _stringval(b), ol);
    dest = SQString::Create(_ss(this), _spval, l + ol);
    return true;
}

bool SQVM::TypeOf(const SQObjectPtr &obj1,SQObjectPtr &dest)
{
    if(sq_isinstance(obj1)) {
        SQObjectPtr closure;
        if(_instance(obj1)->GetMetaMethod(MT_TYPEOF, closure)) {
            Push(obj1);
            return CallMetaMethod(closure,MT_TYPEOF,1,dest);
        }
    }
    dest = _ss(this)->TypeName(sq_type(obj1));
    return true;
}

void SQVM::Init(SQVM *friendvm, SQInteger stacksize)
{
    _stack.resize(stacksize + STACK_GROW_THRESHOLD);
    _alloccallsstacksize = 4;
    _callstackdata.resize(_alloccallsstacksize);
    _callsstacksize = 0;
    _callsstack = &_callstackdata[0];
    _stackbase = 0;
    _top = 0;
    if(!friendvm) {
        _roottable = SQTable::Create(_ss(this), 0);
        sq_base_register(this);
    }
    else {
        _roottable = friendvm->_roottable;
        _errorhandler = friendvm->_errorhandler;
        _debughook = friendvm->_debughook;
        _debughook_native = friendvm->_debughook_native;
        _debughook_closure = friendvm->_debughook_closure;
        _compile_line_hook = friendvm->_compile_line_hook;
        _current_thread = friendvm->_current_thread;
        _get_current_thread_id_func = friendvm->_get_current_thread_id_func;
        _watchdog_hook = friendvm->_watchdog_hook;
    }
}


// The CALL handler enters the frame without StartCall when this is true, thus it must be false
// for each call that a rule of StartCall applies to
static inline bool needs_no_call_rules(const SQClosure *closure, SQInteger nargs)
{
    const SQFunctionProto *func = closure->_function;
    return !func->_varparams && !func->_bgenerator && func->_nparameters == nargs && !closure->_env
        && (!SQ_RUNTIME_TYPE_CHECK || !func->_param_type_masks);
}

inline void SQVM::InitScriptFrame(SQClosure *closure, SQInteger target)
{
    SQFunctionProto *func = closure->_function;
    ci->_closure  = closure;
    ci->_literals = func->_literals;
    ci->_ip       = func->_instructions;
    ci->_target   = (SQInt32)target;
}

template <bool debughookPresent>
bool SQVM::StartCall(SQClosure *closure,SQInteger target,SQInteger args,SQInteger stackbase,bool tailcall)
{
    SQFunctionProto *func = closure->_function;

    SQInteger paramssize = func->_nparameters;
    const SQInteger newtop = stackbase + func->_stacksize;
    SQInteger nargs = args;
    if(func->_varparams)
    {
        paramssize--;
        if (nargs < paramssize) {
            Raise_Error("wrong number of parameters passed to '%s' %s:%d (%d passed, at least %d required)",
              _stringval(func->GetName()),
              sq_type(func->_sourcename) == OT_STRING ? _stringval(func->_sourcename) : "unknown",
              int(func->_nlineinfos > 0 ? func->_lineinfos->_first_line : 0),
              (int)nargs, (int)paramssize);
            return false;
        }

        SQInteger nvargs = nargs - paramssize;
        SQObjectPtr arrPtr(SQArray::Create(_ss(this),nvargs));
        SQArray *arr = _array(arrPtr);
        SQInteger pbase = stackbase+paramssize;
#if SQ_RUNTIME_TYPE_CHECK
        SQUnsignedInteger32 mask = func->_param_type_masks ? func->_param_type_masks[paramssize] : ~0u;
#endif

        for(SQInteger n = 0; n < nvargs; n++) {
#if SQ_RUNTIME_TYPE_CHECK
            if (!check_typemask(sq_type(_stack._vals[pbase]), mask)) {
                Raise_ParamTypeError(n + paramssize, mask, sq_type(_stack._vals[pbase]),
                    _stringval(func->GetName()));
                return false;
            }
#endif

            arr->_values[n] = _stack._vals[pbase];
            _stack._vals[pbase].Null();
            pbase++;

        }
        _stack._vals[stackbase+paramssize] = arrPtr;
    }
    else if (paramssize != nargs) {
        SQInteger ndef = func->_ndefaultparams;
        SQInteger diff;
        if(ndef && nargs < paramssize && (diff = paramssize - nargs) <= ndef) {
            for(SQInteger n = ndef - diff; n < ndef; n++) {
                _stack._vals[stackbase + (nargs++)] = closure->_defaultparams[n];
            }
        }
        else {
            Raise_Error("wrong number of parameters passed to '%s' %s:%d (%d passed, %d required)",
              _stringval(func->GetName()),
              sq_type(func->_sourcename) == OT_STRING ? _stringval(func->_sourcename) : "unknown",
              int(func->_nlineinfos > 0 ? func->_lineinfos->_first_line : 0),
              (int)nargs, (int)paramssize);
            return false;
        }
    }

#if SQ_RUNTIME_TYPE_CHECK
    if (SQUnsignedInteger32 *paramTypeMasks = func->_param_type_masks) {
        SQInteger len = func->_varparams ? paramssize : nargs;
        for (SQInteger i = 1; i < len; i++) {
            SQUnsignedInteger32 mask = paramTypeMasks[i];
            if (!check_typemask(sq_type(_stack._vals[stackbase + i]), mask)) {
                Raise_ParamTypeError(i, mask, sq_type(_stack._vals[stackbase + i]),
                    _stringval(func->GetName()));
                return false;
            }
        }
    }
#endif


    if(closure->_env) {
        _stack._vals[stackbase] = closure->_env->_obj;
    }

    bool entered = tailcall ? ReuseFrame(stackbase, newtop) : EnterFrame(stackbase, newtop);
    if (!entered)
        return false;

    InitScriptFrame(closure, target);
    if constexpr (debughookPresent)
    {
        if (_debughook) {
            CallDebugHook('c');
        }
    }

    if (closure->_function->_bgenerator) {
        SQObjectPtr genPtr(SQGenerator::Create(_ss(this), closure));
        if(!_generator(genPtr)->Yield(this,closure->_function->_stacksize))
            return false;
        SQObjectPtr temp;
        Return<debughookPresent>(1, target, temp);
        _stack._vals[_stackbase + target] = genPtr;
    }


    return true;
}

template <bool debughookPresent>
bool SQVM::Return(SQInteger _arg0, SQInteger _arg1, SQObjectPtr &retval)
{
    SQBool    _isroot      = ci->_root;
    SQInteger callerbase   = _stackbase - ci->_prevstkbase;
    if constexpr (debughookPresent)
    {
        if (_debughook) {
            for(SQInteger i=0; i<ci->_ncalls; i++) {
                CallDebugHook('r');
            }
        }
    }

    SQObjectPtr *dest;
    if (_isroot) {
        dest = &(retval);
    } else if (ci->_target == -1) {
        dest = NULL;
    } else {
        dest = &_stack._vals[callerbase + ci->_target];
    }
    if (dest) {
        if(_arg0 != 0xFF) {
            *dest = _stack._vals[_stackbase+_arg1];
        }
        else {
            dest->Null();
        }
    }
    LeaveFrame();

    return _isroot ? true : false;
}

#define _RET_ON_FAIL(exp) { if(!exp) return false; }

bool SQVM::DerefInc(SQInteger op,SQObjectPtr &target, SQObjectPtr &self, SQObjectPtr &key, SQObjectPtr &incr, bool postfix)
{
    if (self._flags & SQOBJ_FLAG_IMMUTABLE) {
        Raise_Error("trying to modify immutable '%s'",GetTypeName(self));
        return false;
    }
    SQObjectPtr tmp, tself = self, tkey = key;
    SQObjectPtr *__restrict instanceValue = nullptr;
    if (sq_type(tself) == OT_INSTANCE)
    {
        SQInstance*__restrict instance = _instance(tself);
        const SQClass *__restrict classType = instance->_class;
        const SQTable::_HashNode *n = classType->_members->_Get(tkey);
        if (n && _isfield(n->val))
            instanceValue = instance->_values + _member_idx(n->val);
        else if (n && _isnativefield(n->val)) {
            // read -> arith -> write back for native fields
            if (!instance->GetNativeField(_member_idx(n->val), tmp)) {
                Raise_Error("%s", SQInstance::NativeFieldGetError());
                return false;
            }
            _RET_ON_FAIL(ARITH_OP(op, target, tmp, incr))
            if (!instance->SetNativeField(_member_idx(n->val), target)) {
                Raise_Error("%s", instance->NativeFieldSetError());
                return false;
            }
            if (postfix)
                target = tmp;
            return true;
        }
    } else if (sq_type(tself) == OT_TABLE) {
        SQTable::_HashNode *node = _table(tself)->_Get(tkey);
        if (node)
            instanceValue = &node->val;
    } else if (sq_type(tself) == OT_ARRAY){
        if (sq_isnumeric(key)) {
           SQArray * __restrict array = _array(tself);
           SQUnsignedInteger nidx  = tointeger(tkey);
           if (nidx < array->_values.size())
              instanceValue = &array->_values[nidx];
        }
    }
    if (instanceValue)
        tmp = _realval(*instanceValue);
    else
    {
        //Basically FallbackGet/FallbackSet
        if (!Get(tself, tkey, tmp, 0)) { return false; }
    }
    // An op on a value that is not a number can run script code, which can move a table or array slot
    if (instanceValue && sq_type(tself) != OT_INSTANCE && !(sq_isnumeric(tmp) && sq_isnumeric(incr)))
        instanceValue = nullptr;
    _RET_ON_FAIL(ARITH_OP( op , target, tmp, incr))
    if (instanceValue)
        *instanceValue = target;
    else
        if (!Set(tself, tkey, target)) { return false; }
    if (postfix) target = tmp;
    return true;
}

#define arg0 (_i_._arg0)
#define arg1 (_i_._arg1)
#define sarg1 (((SQInt32)_i_._arg1))
#define farg1 (_i_._farg1)
#define arg2 (_i_._arg2)
#define arg3 (_i_._arg3)
#define sarg3 ((SQInteger)((signed char)_i_._arg3))

SQRESULT SQVM::Suspend()
{
    if (_suspended)
        return sq_throwerror(this, "cannot suspend an already suspended vm");
    if (this == _thread(_sharedstate->_root_vm))
        return sq_throwerror(this, "cannot suspend the root vm");
    if (_nnativecalls!=2)
        return sq_throwerror(this, "cannot suspend through native calls/metamethods");
    return SQ_SUSPEND_FLAG;
}


#define _FINISH(howmuchtojump) {jump = howmuchtojump; return true; }
#define _CHECK_FREEZE() { if (o1._flags & SQOBJ_FLAG_IMMUTABLE) { o2._flags |= SQOBJ_FLAG_IMMUTABLE; o3._flags |= SQOBJ_FLAG_IMMUTABLE; } }
bool SQVM::FOREACH_OP(SQObjectPtr &o1,SQObjectPtr &o2,SQObjectPtr
&o3,SQObjectPtr &o4,int exitpos,int &jump)
{
    SQInteger nrefidx;
    switch(sq_type(o1)) {
    case OT_TABLE:
        if((nrefidx = _table(o1)->Next(false,o4, o2, o3)) == -1) _FINISH(exitpos);
        _CHECK_FREEZE();
        o4 = (SQInteger)nrefidx; _FINISH(1);
    case OT_ARRAY:
        if((nrefidx = _array(o1)->Next(o4, o2, o3)) == -1) _FINISH(exitpos);
        _CHECK_FREEZE();
        o4 = (SQInteger) nrefidx; _FINISH(1);
    case OT_STRING:
        if((nrefidx = _string(o1)->Next(o4, o2, o3)) == -1)_FINISH(exitpos);
        o4 = (SQInteger)nrefidx; _FINISH(1);
    case OT_CLASS:
        if((nrefidx = _class(o1)->Next(o4, o2, o3)) == -1)_FINISH(exitpos);
        _CHECK_FREEZE();
        o4 = (SQInteger)nrefidx; _FINISH(1);
    case OT_INSTANCE: {
        SQObjectPtr itr;
        SQObjectPtr closure;
        if(_instance(o1)->GetMetaMethod(MT_NEXTI, closure)) {
            Push(o1);
            Push(o4);
            if(CallMetaMethod(closure, MT_NEXTI, 2, itr)) {
                o4 = o2 = itr;
                if(sq_type(itr) == OT_NULL) _FINISH(exitpos);
                if(!Get(o1, itr, o3, 0)) {
                    Raise_Error("_nexti returned an invalid idx");
                    return false;
                }
                _CHECK_FREEZE();
                _FINISH(1);
            }
            else {
                return false;
            }
        }
        if ((nrefidx = _instance(o1)->_class->_members->Next(false, o4, o2, o3)) == -1)
          _FINISH(exitpos);

        // Next gives the member index as the value: no second lookup by key
        _instance(o1)->GetMember(_integer(o3), o3);

        _CHECK_FREEZE();
        o4 = (SQInteger)nrefidx;
        _FINISH(1);
        }
    case OT_GENERATOR:
        if(_generator(o1)->_state == SQGenerator::eDead) _FINISH(exitpos);
        if(_generator(o1)->_state == SQGenerator::eSuspended) {
            SQInteger idx = 0;
            if(sq_type(o4) == OT_INTEGER) {
                idx = _integer(o4) + 1;
            }
            o2 = idx;
            o4 = idx;
            _generator(o1)->Resume(this, o3);
            _FINISH(0);
        }
    default:
        Raise_Error("cannot iterate %s", GetTypeName(o1));
    }
    return false;
}
#undef _CHECK_FREEZE

bool SQVM::SPREAD_OP(SQObjectPtr &dest,SQObjectPtr &src,SQInteger elementsAfterSpread)
{
    if (sq_type(src) == OT_NULL)
        return true;

    if (sq_type(dest) == OT_ARRAY) {
        if (sq_type(src) != OT_ARRAY) {
            Raise_Error("only an array can be spread into an array, got %s", GetTypeName(src));
            return false;
        }
        SQArray *destArray = _array(dest);
        SQArray *sourceArray = _array(src);
        const bool propagateImmutable = (src._flags & SQOBJ_FLAG_IMMUTABLE) != 0;
        destArray->ReserveAtLeast(destArray->Size() + sourceArray->Size() + elementsAfterSpread);
        for (SQInteger i = 0, n = sourceArray->Size(); i < n; ++i) {
            const SQObjectPtr &raw = sourceArray->_values[i];
            if (!propagateImmutable && sq_type(raw) != OT_WEAKREF) {
                destArray->Append(raw);
                continue;
            }
            SQObjectPtr element;
            element = _realval(raw);
            if (propagateImmutable)
                element._flags |= SQOBJ_FLAG_IMMUTABLE;
            destArray->Append(element);
        }
        return true;
    }

    assert(sq_type(dest) == OT_TABLE);

    if (!(sq_type(src) & (_RT_TABLE | _RT_CLASS | _RT_INSTANCE))) {
        Raise_Error("only a table, a class or an instance can be spread into a table, got %s", GetTypeName(src));
        return false;
    }

    if (sq_type(src) == OT_TABLE && _table(dest)->CountUsed() == 0) {
        dest = _table(src)->CopyForSpread(src._flags & SQOBJ_FLAG_IMMUTABLE);
        return true;
    }

    SQObjectPtr key, val, iterator;
    for (;;) {
        int step = 0;
        if (!FOREACH_OP(src, key, val, iterator, FOREACH_NO_MORE_ELEMENTS, step))
            return false;
        if (step == FOREACH_NO_MORE_ELEMENTS)
            return true;
        if (!NewSlot(dest, key, val, false))
            return false;
    }
}

#define COND_LITERAL (arg3!=0?ci->_literals[arg1]:STK(arg1))

#define SYNC_IP() do { if (ci) ci->_ip = _ip; } while(0)
#define RELOAD_IP() do { _ip = ci->_ip; RELOAD_STK(); } while(0)

#define SQ_THROW() { SYNC_IP(); goto exception_trap; }

#define _GUARD(exp) { if(!exp) { SQ_THROW();} }

// LLVM copies this jump into each handler
#if defined(__GNUC__) || defined(__clang__)
#define SQ_OPCODE(id) &&SQ_VM_LBL##id,
#define SQ_VM_DISPATCH(op) \
    static const void *const dispatchTable[] = { SQ_OPCODES_LIST }; \
    goto *dispatchTable[op];
#else
#define SQ_OPCODE(id) case id: goto SQ_VM_LBL##id;
#define SQ_VM_DISPATCH(op) switch (op) { SQ_OPCODES_LIST }
#endif

bool SQVM::CLOSURE_OP(SQObjectPtr &target, SQFunctionProto *func)
{
    SQInteger nouters;
    SQClosure *closure = SQClosure::Create(_ss(this), func);
    if((nouters = func->_noutervalues)) {
        for(SQInteger i = 0; i<nouters; i++) {
            const SQFuncOuterVar &v = func->_outervalues[i];
            switch(v._type){
            case otLOCAL:
                FindOuter(closure->_outervalues[i], &_stack._vals[_stackbase + v._src]);
                break;
            case otOUTER:
                closure->_outervalues[i] = _closure(ci->_closure)->_outervalues[v._src];
                break;
            case otCOPY:
                closure->_outervalues[i] = _stack._vals[_stackbase + v._src];
                break;
            }
        }
    }
    SQInteger ndefparams;
    if((ndefparams = func->_ndefaultparams)) {
        for(SQInteger i = 0; i < ndefparams; i++) {
            SQInteger spos = func->_defaultparams[i];
            closure->_defaultparams[i] = _stack._vals[_stackbase + spos];

            #if SQ_RUNTIME_TYPE_CHECK
            int nparams = func->_nparameters;
            int begin = nparams - ndefparams;
            if (SQUnsignedInteger32 *paramTypeMasks = func->_param_type_masks)
                if (!check_typemask(sq_type(closure->_defaultparams[i]), paramTypeMasks[begin + i])) {
                    char buf[160];
                    sq_stringify_type_mask(buf, sizeof(buf), paramTypeMasks[begin + i]);
                    Raise_Error("default param (%d) type '%s' differs from the declared type '%s'",
                        int(i + begin), GetTypeName(closure->_defaultparams[i]), buf);
                    return false;
                }
            #endif
        }
    }
    target = closure;
    return true;

}


SQ_NOINLINE bool SQVM::CLASS_OP(SQInteger target,SQInteger baseclass)
{
    SQClass *base = NULL;
    if (baseclass != -1) {
        if (sq_type(_stack._vals[_stackbase+baseclass]) != OT_CLASS) {
            Raise_Error("trying to inherit from a %s",GetTypeName(_stack._vals[_stackbase+baseclass]));
            return false;
        }
        base = _class(_stack._vals[_stackbase + baseclass]);
    }
    SQClass *cls = SQClass::Create(this, base);
    if (!cls)
        return false;
    _stack._vals[_stackbase + target] = cls;
    return true;
}

bool SQVM::IsEqual(const SQObject &o1,const SQObject &o2)
{
    SQObjectType t1 = sq_type(o1), t2 = sq_type(o2);
    if(t1 == t2) {
        if (t1 == OT_FLOAT)
            return (_float(o1) == _float(o2));
        else
            return (_rawval(o1) == _rawval(o2));
    }
    else {
        if(sq_isnumeric(o1) && sq_isnumeric(o2))
            return (tofloat(o1) == tofloat(o2));
        else
            return false;
    }
}

bool SQVM::IsFalse(const SQObject &o)
{
    return _rawval(o) == 0 ||
        (sq_type(o) == OT_FLOAT && _float(o) == SQFloat(0.0)) ||
        (sq_type(o) == OT_INTEGER && _integer(o) == 0);
}

bool SQVM::IsInstanceOf(const SQObject &obj, const SQClass *cls)
{
    if (sq_type(obj) == OT_INSTANCE) {
        return _instance(obj)->InstanceOf(cls);
    }
    else if (cls->_is_builtin_type) {
        SQObjectType obj_type = sq_type(obj);

        // Special handling for closures and native closures - both map to Function class
        if (cls->_builtin_type_id == OT_CLOSURE && (obj_type == OT_CLOSURE || obj_type == OT_NATIVECLOSURE))
            return true;

        return (obj_type == cls->_builtin_type_id);
    }
    else
        return false;
}

#if defined(SQ_USED_MEM_COUNTER_DECL)
  SQ_USED_MEM_COUNTER_DECL
#endif


#if SQ_WATCHDOG_ENABLED
#define SQ_WATCHDOG_CHECK() \
    do { \
        if (_watchdog_hook && ++watchdogCounter > WATCHDOG_RAREFICATION) { \
            watchdogCounter = 0; \
            if (!_watchdog_hook(this, false)) { \
                Raise_Error("Watchdog: too long execution of quirrel script"); \
                SQ_THROW(); \
            } \
        } \
    } while (0)
#else
#define SQ_WATCHDOG_CHECK() ((void)0)
#endif

// Defined before Execute/CallNative so both inline it within this TU.
inline bool SQVM::CheckNativeParamTypes(SQNativeClosure *nclosure, SQInteger base, SQInteger nargs)
{
    SQIntVec &tc = nclosure->_typecheck;
    SQInteger tcs = tc.size();
    for (SQInteger i = 0; i < nargs && i < tcs; i++) {
        if ((tc._vals[i] != -1) && !check_typemask(sq_type(_stack._vals[base+i]), tc._vals[i])) {
            Raise_ParamTypeError(i, tc._vals[i], sq_type(_stack._vals[base+i]),
                sq_type(nclosure->_name) == OT_STRING ? _stringval(nclosure->_name) : nullptr);
            return false;
        }
    }
    return true;
}

inline bool SQVM::CheckNativeResult(SQNativeClosure *nclosure, SQObjectType retType, bool discarded)
{
#if SQ_RUNTIME_TYPE_CHECK
    if (!discarded && !check_typemask(retType, nclosure->_result_type_mask)) {
        char buf[160];
        sq_stringify_type_mask(buf, sizeof(buf), nclosure->_result_type_mask);
        Raise_Error("Function '%s' returned invalid type '%s', expected '%s'",
            sq_isstring(nclosure->_name) ? _stringval(nclosure->_name) : "<unknown>",
            IdType2Name(retType), buf);
        return false;
    }
#else
    (void)nclosure; (void)retType; (void)discarded;
#endif
    return true;
}

SQ_NOINLINE void SQVM::RaiseFastcallError(SQNativeClosure *nclosure, SQInteger base, SQInteger top, SQInteger r)
{
    for (SQInteger i = base; i < top; i++)
        _stack._vals[i].Null();
    // A fastcall native must not suspend or tailcall (contract); those flag
    // returns carry no _lasterror, so diagnose them instead of raising a
    // stale/empty error.
    if (r == SQ_SUSPEND_FLAG || r == SQ_TAILCALL_FLAG)
        Raise_Error("fastcall function '%s' must not suspend or tailcall",
            sq_isstring(nclosure->_name) ? _stringval(nclosure->_name) : "<unknown>");
    else
        Raise_Error(_lasterror);
}

// The call opcodes for a callee that is not a closure: a class or an instance with _call.
// The caller syncs the ip before and reloads it after: a script constructor enters its frame here.
template <bool debughookPresent>
SQ_NOINLINE bool SQVM::CallNonClosure(SQInteger callee, SQInteger stkbase, SQInteger nargs, SQInteger tgt0)
{
    SQObjectPtr clo = _stack._vals[_stackbase + callee];
    switch (sq_type(clo)) {
    case OT_CLASS: {
        SQClass *theclass = _class(clo);

        if (theclass->_is_builtin_type) {
            // For built-in types, call the constructor directly (no instance creation)
            SQObjectPtr ctor;
            if (!theclass->GetConstructor(ctor)) {
                Raise_Error("built-in type '%s' has no constructor", IdType2Name(theclass->_builtin_type_id));
                return false;
            }

            assert(sq_type(ctor) == OT_NATIVECLOSURE);
            _stack._vals[stkbase].Null();  // 'this'
            bool dummy;
            if (!CallNative(_nativeclosure(ctor), nargs, stkbase, ctor, tgt0, dummy, dummy))
                return false;
            if (tgt0 != -1)
                _stack._vals[_stackbase + tgt0] = ctor;
            return true;
        }
        // Regular script class - create instance then call constructor
        SQObjectPtr inst, ctor;
        if (!CreateClassInstance(theclass, inst, ctor))
            return false;
        if (tgt0 != -1)
            _stack._vals[_stackbase + tgt0] = inst;
        switch (sq_type(ctor)) {
            case OT_CLOSURE:
                _stack._vals[stkbase] = inst;
                return StartCall<debughookPresent>(_closure(ctor), -1, nargs, stkbase, false);
            case OT_NATIVECLOSURE: {
                bool dummy;
                _stack._vals[stkbase] = inst;
                return CallNative(_nativeclosure(ctor), nargs, stkbase, ctor, -1, dummy, dummy);
            }
            case OT_NULL:
                if (nargs > 1) {
                    Raise_Error("cannot call default constructor with arguments");
                    return false;
                }
                return true;
            default:
                // cannot happen, but still...
                assert(!"invalid constructor type");
                Raise_Error("invalid constructor type %s", IdType2Name(sq_type(ctor)));
                return false;
        }
    }
    case OT_INSTANCE: {
        SQObjectPtr mmclosure;
        if (_instance(clo)->GetMetaMethod(MT_CALL, mmclosure)) {
            Push(clo);
            for (SQInteger i = 0; i < nargs; i++) Push(_stack._vals[stkbase + i]);
            if (!CallMetaMethod(mmclosure, MT_CALL, nargs + 1, clo))
                return false;
            if (tgt0 != -1)
                _stack._vals[_stackbase + tgt0] = clo;
            return true;
        }
        break;
    }
    default:
        break;
    }
    Raise_Error("attempt to call '%s'", GetTypeName(clo));
    return false;
}

template <bool debughookPresent>
bool SQVM::Execute(const SQObjectPtr &closure, SQInteger nargs, SQInteger stackbase,SQObjectPtr &outres, SQBool invoke_err_handler,ExecutionType et)
{
    ValidateThreadAccess();

    #if SQ_CHECK_THREAD >= SQ_CHECK_THREAD_LEVEL_FAST
    if (_get_current_thread_id_func)
    {
      if (!_nnativecalls)
        _current_thread = _get_current_thread_id_func();
      else
        assert(_current_thread == _get_current_thread_id_func());
    }
    #endif

    SQUnsignedInteger32 watchdogCounter = 0;
    (void)watchdogCounter;

    if ((_nnativecalls + 1) > MAX_NATIVE_CALLS) { Raise_Error("Native stack overflow"); return false; }
    _nnativecalls++;
    AutoDec ad(&_nnativecalls);
    SQInteger traps = 0;
    SQInteger prevci_idx = _callsstacksize;

    switch(et) {
        case ET_CALL: {
            temp_reg = closure;
            if(!StartCall<debughookPresent>(_closure(temp_reg), _top - nargs, nargs, stackbase, false)) {
                //call the handler if there are no calls in the stack, if not relies on the previous node
                if(ci == NULL) CallErrorHandler(_lasterror);
                return false;
            }
            if(_callsstacksize == prevci_idx) {
                outres = _stack._vals[_stackbase + (_top-nargs)];
                return true;
            }
            ci->_root = SQTrue;
                      }
            break;
        case ET_TAILCALL:
            ci->_root = SQTrue;
            break;
        case ET_RESUME_GENERATOR:
            if(!_generator(closure)->Resume(this, outres)) {
                return false;
            }
            ci->_root = SQTrue;
            traps += ci->_etraps;
            break;
        case ET_RESUME_VM:
        case ET_RESUME_THROW_VM:
            traps = _suspended_traps;
            ci->_root = _suspended_root;
            _suspended = SQFalse;
            if(et  == ET_RESUME_THROW_VM) { goto exception_trap; }
            break;
    }

exception_restore:
    //
    {
        int prevLineNum = -1;
        SQInteger prevLineDepth = -1;
        SQInt32 prevLineNcalls = -1;
        int lineHint = 0;
        SQInstruction *_ip = ci->_ip;
        SQObjectPtr *_stkbase = _stack._vals + _stackbase;

        for(;;)
        {
            if constexpr (debughookPresent) {
                if (_debughook) {
                    SQFunctionProto *funcProto = _closure(ci->_closure)->_function;
                    bool isStepPoint;
                    int curLineNum = funcProto->GetLine(_ip, &lineHint, &isStepPoint);
                    if (curLineNum != prevLineNum || _callsstacksize != prevLineDepth || ci->_ncalls != prevLineNcalls) {
                        prevLineNum = curLineNum;
                        prevLineDepth = _callsstacksize;
                        prevLineNcalls = ci->_ncalls;
                        if (isStepPoint) {
                            SYNC_IP();
                            CallDebugHook('l', curLineNum);
                            RELOAD_IP();
                        }
                    }
                }
            }

            const SQInstruction &_i_ = *_ip++;
            SQ_VM_DISPATCH(_i_.op)
            {
            SQ_VM_LBL_OP_DATA_NOP: continue;
            SQ_VM_LBL_OP_LOAD: TARGET = ci->_literals[arg1]; continue;
            SQ_VM_LBL_OP_LOAD_MOVE:
                TARGET = ci->_literals[arg1];
                STK(arg2) = STK(arg3);
                continue;
            SQ_VM_LBL_OP_LOADINT:
                TARGET = (SQInteger)((SQInt32)arg1); continue;
            SQ_VM_LBL_OP_LOADFLOAT: TARGET = farg1; continue;
            SQ_VM_LBL_OP_DLOAD: TARGET = ci->_literals[arg1]; STK(arg2) = ci->_literals[arg3];continue;
            SQ_VM_LBL_OP_TAILCALL:{
                SQObjectPtr &t = STK(arg1);
                if (sq_type(t) == OT_CLOSURE
                    && (!_closure(t)->_function->_bgenerator)){
                    SQObjectPtr clo = t;
                    SQInteger last_top = _top;
                    if(_openouters) CloseOuters(_stkbase);
                    for (SQInteger i = 0; i < arg3; i++) STK(i) = STK(arg2 + i);
                    SYNC_IP();
                    _GUARD(StartCall<debughookPresent>(_closure(clo), ci->_target, arg3, _stackbase, true));
                    if (last_top >= _top) {
                      _top = last_top;
                    }
                    RELOAD_IP();
                    continue;
                }
                // Skip _OP_FASTCALL: it relies on checks that only its codegen does
                goto SQ_VM_LBL_OP_CALL;
                              }
            SQ_VM_LBL_OP_FASTCALL:
            {
                    const SQObjectPtr &fclo = STK(arg1);
                    if (SQ_LIKELY(sq_type(fclo) == OT_NATIVECLOSURE && _nativeclosure(fclo)->_isfastcall)) {
                        SQNativeClosure *nc = _nativeclosure(fclo);
                        SQInteger newbase = _stackbase + arg2;

                        // Arity is already checked at codegen for the emitted callee.
                        if (!CheckNativeParamTypes(nc, newbase, arg3))
                            SQ_THROW();

                        // The caller frame's EnterFrame reserves STACK_GROW_THRESHOLD
                        // headroom and eligible natives push O(1) values, so _stack
                        // never reallocates here: _stkbase stays valid (no RELOAD_STK)
                        // and TARGET below still points into the caller frame.
                        // A fastcall native is a leaf (no VM re-entry per its
                        // contract), so it does not participate in _nnativecalls
                        // depth accounting - nothing to bump or bound here.
                        SQInteger savedBase = _stackbase, savedTop = _top;
                        _stackbase = newbase;
                        _top = newbase + arg3;
                        SQObjectPtr *dbgStackVals = _stack._vals;
                        (void)dbgStackVals;
#ifndef NDEBUG
                        _infastcall = true;
#endif
                        SQInteger r = (nc->_function)(this);
#ifndef NDEBUG
                        _infastcall = false;
#endif
                        SQInteger pushedTop = _top;
                        _stackbase = savedBase;
                        _top = savedTop;
                        assert(_stack._vals == dbgStackVals && "fastcall native reallocated the VM stack");

                        if (SQ_UNLIKELY(r < 0)) {
                            RaiseFastcallError(nc, newbase + arg3, pushedTop, r);
                            SQ_THROW();
                        }

                        SQObjectType rt = r ? sq_type(_stack._vals[pushedTop - 1]) : OT_NULL;
                        if (!CheckNativeResult(nc, rt, arg0 == 255)) {
                            for (SQInteger i = newbase + arg3; i < pushedTop; i++)
                                _stack._vals[i].Null();
                            SQ_THROW();
                        }

                        if (arg0 != 255) {
                            if (r)
                                _Swap(TARGET, _stack._vals[pushedTop - 1]);
                            else
                                TARGET.Null();
                        }
                        for (SQInteger i = newbase + arg3; i < pushedTop; i++)
                            _stack._vals[i].Null();
                        continue;
                    }
            } // fall through to the generic call path on guard failure
            SQ_VM_LBL_OP_CALL:
            SQ_VM_LBL_OP_NULLCALL:
            {
                    int tgt0 = arg0 == 255 ? -1 : arg0;
                    // No counted copy of a closure or a native: its slot is below the new frame,
                    // thus it keeps the callee alive until ci->_closure takes it
                    if (sq_type(STK(arg1)) == OT_CLOSURE) {
                        if constexpr (!debughookPresent) {
                            SQClosure *closure = _closure(STK(arg1));
                            if (SQ_LIKELY(needs_no_call_rules(closure, arg3))) {
                                const SQInteger newbase = _stackbase + arg2;
                                SYNC_IP();
                                _GUARD(EnterFrame(newbase, newbase + closure->_function->_stacksize));
                                InitScriptFrame(closure, tgt0);
                                RELOAD_IP();
                                continue;
                            }
                        }
                        SYNC_IP();
                        _GUARD(StartCall<debughookPresent>(_closure(STK(arg1)), tgt0, arg3, _stackbase+arg2, false));
                        RELOAD_IP();
                        continue;
                    }
                    if (sq_type(STK(arg1)) == OT_NATIVECLOSURE) {
                        SQObjectPtr res;
                        bool suspend;
                        bool tailcall;
                        SYNC_IP();
                        _GUARD(CallNative(_nativeclosure(STK(arg1)), arg3, _stackbase+arg2, res, tgt0, suspend, tailcall));
                        RELOAD_STK();
                        if(suspend){
                            _suspended = SQTrue;
                            _suspended_target = tgt0;
                            _suspended_root = ci->_root;
                            _suspended_traps = traps;
                            outres = std::move(res);
                            SYNC_IP();
                            return true;
                        }
                        if(tgt0 != -1 && !tailcall)
                            STK(tgt0) = std::move(res);
                        RELOAD_IP();
                        continue;
                    }
                    if (_i_.op == _OP_NULLCALL && sq_type(STK(arg1)) == OT_NULL) {
                        if (tgt0 != -1)
                            STK(tgt0).Null();
                        continue;
                    }
                    SYNC_IP();
                    _GUARD(CallNonClosure<debughookPresent>(arg1, _stackbase + arg2, arg3, tgt0));
                    RELOAD_IP();
                }
                  continue;
            SQ_VM_LBL_OP_PREPCALL:
            SQ_VM_LBL_OP_PREPCALLK: {
                    SQObjectPtr &key = _i_.op == _OP_PREPCALLK?(ci->_literals)[arg1]:STK(arg1);
                    SQObjectPtr &o = STK(arg2);
                    SQUnsignedInteger getFlagsByOp = (arg3 & OP_GET_FLAG_ALLOW_TYPE_METHODS) ? 0 : GET_FLAG_NO_TYPE_METHODS;
                    if (arg3 & OP_GET_FLAG_TYPE_METHODS_ONLY)
                        getFlagsByOp |= GET_FLAG_TYPE_METHODS_ONLY;
                    if (arg3 & OP_GET_FLAG_NO_ERROR) {
                        // a missing function is null, and _OP_NULLCALL then skips the call
                        SQInteger fb = GetImpl(o, key, temp_reg, GET_FLAG_DO_NOT_RAISE_ERROR | getFlagsByOp);
                        if (fb == SLOT_STATUS_ERROR)
                            SQ_THROW();
                        if (fb != SLOT_STATUS_OK)
                            temp_reg.Null();
                    } else if (!Get(o, key, temp_reg, getFlagsByOp)) {
                        SQ_THROW();
                    }
                    STK(arg0 + 1) = o;
                    _Swap(TARGET,temp_reg);//TARGET = temp_reg;
                }
                continue;
            SQ_VM_LBL_OP_GETK: {
                // _OP_GET_LITERAL jumps here with the same operands, so do not read _i_.op
                SQUnsignedInteger getFlagsByOp = (arg3 & OP_GET_FLAG_ALLOW_TYPE_METHODS) ? 0 : GET_FLAG_NO_TYPE_METHODS;
                if (arg3 & OP_GET_FLAG_TYPE_METHODS_ONLY)
                    getFlagsByOp |= GET_FLAG_TYPE_METHODS_ONLY;
                if (arg3 & OP_GET_FLAG_NO_ERROR) {
                    SQInteger fb = GetImpl(STK(arg2), ci->_literals[arg1], temp_reg, GET_FLAG_DO_NOT_RAISE_ERROR | getFlagsByOp);
                    if (fb == SLOT_STATUS_OK) {
                        _Swap(TARGET,temp_reg);//TARGET = temp_reg;
                    } else if (fb == SLOT_STATUS_ERROR) {
                        SQ_THROW();
                    } else if (!(arg3 & OP_GET_FLAG_KEEP_VAL)) {
                        TARGET.Null();
                    }
                } else {
                    if (!Get(STK(arg2), ci->_literals[arg1], temp_reg, getFlagsByOp)) {
                        SQ_THROW();
                    }
                    _Swap(TARGET,temp_reg);//TARGET = temp_reg;
                }
                continue;
            }
            SQ_VM_LBL_OP_MOVE: TARGET = STK(arg1); continue;
            SQ_VM_LBL_OP_NEWSLOT:
                _GUARD(NewSlot(STK(arg2), STK(arg1), STK(arg3), false));
                if(arg0 != 0xFF) TARGET = STK(arg3);
                continue;
            SQ_VM_LBL_OP_NEWSLOTK:
                _GUARD(NewSlot(STK(arg2), ci->_literals[arg1], STK(arg3), false));
                if(arg0 != 0xFF) TARGET = STK(arg3);
                continue;
            SQ_VM_LBL_OP_DELETE: _GUARD(DeleteSlot(STK(arg1), STK(arg2), TARGET)); continue;
            SQ_VM_LBL_OP_SET_LITERAL: {
                uint64_t *__restrict hintP = ((uint64_t*__restrict )(_ip++)); //-V1032
                uint64_t hint = *hintP;
                const SQObjectPtr &from = STK(arg2), &__restrict key = ci->_literals[arg1], &val = STK(arg3);
                auto sqType = sq_type(from);
                if (sqType == OT_INSTANCE && !(from._flags & SQOBJ_FLAG_IMMUTABLE))//for wrong access go to normal Set
                {
                    SQInstance *__restrict instance = _instance(from);
                    const SQClass *__restrict classType = instance->_class;
                    uint32_t memberIdx;
                    //todo:key is string literal, so we better store it's index in literal, or it's hash, rather than use SQObjectPtr from generated previous LOAD command
                    const SQTable *__restrict members = classType->_members;
                    //some class ID. Ideally it is 32bit key, which is correct only when locked
                    //we can achieve that. When unlocked - class has _locked == 0. When _locked != 0, it is class Index+1 in VM (can be just some hash_set, or even just 32 bit hash from pointer)
                    //however, right now we rely on 40 bit hint - which is a type id counter. still working good
                    const uint64_t classTypeId = classType->lockedTypeId();
                    if (SQ_LIKELY(classTypeId && SQClass::classTypeFromHint(hint) == classTypeId))
                    {
                        memberIdx = uint32_t(hint>>uintptr_t(SQClass::CLASS_BITS));
                        //todo: validate cache in debug build!
                        //val = hintedMemberIdx ? members->_nodex + hintedMemberIdx-1 : nullptr;
                    } else
                    {
                        if (!members->GetStrToInt(key, memberIdx)) {
                            memberIdx = 0u;
                        } else {
                            uint32_t kind = memberIdx & MEMBER_KIND_MASK;
                            if (kind != MEMBER_TYPE_FIELD && kind != MEMBER_TYPE_NATIVE_FIELD)
                                memberIdx = 0u;
                        }
                        //store hint back
                        *hintP = ((uint64_t(memberIdx)<<uintptr_t(SQClass::CLASS_BITS))|classTypeId);
                    }
                    if (SQ_LIKELY(memberIdx != 0u))
                    {
                        if (_isfieldi(memberIdx))
                            instance->SetMemberField(memberIdx, val);
                        else if (SQ_UNLIKELY(!instance->SetNativeField(_member_idxi(memberIdx), val))) {
                            Raise_Error("%s", instance->NativeFieldSetError());
                            SQ_THROW();
                        }
                    } else {
                        SQInteger fb = FallBackSet(from,key,val);
                        if (SQ_UNLIKELY(fb != SLOT_STATUS_OK)) {
                            if (fb == SLOT_STATUS_NO_MATCH)
                                Raise_IdxError(key);
                            SQ_THROW();
                        }
                    }
                }
                else if (sqType == OT_TABLE &&  !(from._flags & SQOBJ_FLAG_IMMUTABLE))//for wrong access go to normal Set
                {
                    SQTable *__restrict tbl = _table(from);
                    uint64_t cid = tbl->_classTypeId;
                    SQTable::_HashNode *node = nullptr;

                    if (SQ_LIKELY(cid)) {
                        if (SQ_LIKELY((cid & TBL_CLASS_CLASS_MASK) == (hint & TBL_CLASS_CLASS_MASK))) {
                            node = tbl->GetNodeFromTypeHint(hint, key);
                        } else {
                            node = tbl->_GetStr(_rawval(key), _string(key)->_hash & tbl->_numofnodes_minus_one);
                            if (SQ_LIKELY(node)) {
                                size_t nodeIdx = node - tbl->_nodes;
                                assert(nodeIdx <= TBL_CLASS_TYPE_MEMBER_MASK);
                                *hintP = ((cid & TBL_CLASS_CLASS_MASK) | nodeIdx);
                            }
                        }
                    }
                    if (node) {
                        node->val = val;
                    } else {
                        // fallback no unoptimized version
                        if (!Set(from, key, val)) { SQ_THROW(); }
                    }
                }
                else // default implementation
                {
                    if (!Set(from, key, val)) { SQ_THROW(); }
                }
                if (arg0 != 0xFF) TARGET = val;
                continue;
            }
            SQ_VM_LBL_OP_SET:
                if (!Set(STK(arg2), STK(arg1), STK(arg3))) { SQ_THROW(); }
                if (arg0 != 0xFF) TARGET = STK(arg3);
                continue;
            SQ_VM_LBL_OP_SETI: SQ_VM_LBL_OP_SETK:
                if (!Set(STK(arg2), _i_.op == _OP_SETI ? SQObjectPtr(SQInteger(arg1)) : ci->_literals[arg1], STK(arg3))) { SQ_THROW(); }
                if (arg0 != 0xFF) TARGET = STK(arg3);
                continue;
            SQ_VM_LBL_OP_GET_LITERAL:{
                uint64_t *__restrict hintP = ((uint64_t*__restrict )(_ip++)); //-V1032
                uint64_t hint = *hintP;
                const SQObjectPtr &__restrict from = STK(arg2), &__restrict key = ci->_literals[arg1];
                const bool noError = (arg3 & OP_GET_FLAG_NO_ERROR) != 0;
                auto sqType = sq_type(from);

                if (sqType == OT_INSTANCE)
                {
                    const SQInstance *__restrict instance = _instance(from);
                    const SQClass *__restrict classType = instance->_class;
                    uint32_t memberIdx;
                    const SQTable *__restrict members = classType->_members;
                    //some class ID. Ideally it is 32bit key, which is correct only when locked
                    //we can achieve that. When unlocked - class has _locked == 0. When _locked != 0, it is class Index+1 in VM (can be just some hash_set, or even just 32 bit hash from pointer)
                    //however, right now we rely on 40 bit hint - which is a type id counter. still working good
                    const uint64_t classTypeId = classType->lockedTypeId();
                    if (SQ_LIKELY(classTypeId && SQClass::classTypeFromHint(hint) == classTypeId))
                    {
                        memberIdx = uint32_t(hint>>uintptr_t(SQClass::CLASS_BITS));
                        //todo: validate cache in debug build!
                        //val = hintedMemberIdx ? members->_nodex + hintedMemberIdx-1 : nullptr;
                    } else
                    {
                        //this is optimized version, can be just memberIdx = members->Get(key, tmp_reg) ? _integer(tmp_reg) : 0u;
                        if (!members->GetStrToInt(key, memberIdx))
                            memberIdx = 0u;
                        //store hint back
                        *hintP = ((uint64_t(memberIdx)<<uintptr_t(SQClass::CLASS_BITS))|classTypeId);
                    }
                    if (SQ_LIKELY(memberIdx != 0u))
                    {
                        if (SQ_UNLIKELY(!instance->GetMember(memberIdx, temp_reg)) && !noError) {
                            Raise_Error("%s", SQInstance::NativeFieldGetError());
                            SQ_THROW();
                        }
                        propagate_immutable(from, temp_reg);
                    } else {
                        SQInteger fb = FallBackGet(from,key,temp_reg);
                        if (SQ_LIKELY(fb == SLOT_STATUS_OK))
                            propagate_immutable(from, temp_reg);
                        else if (fb == SLOT_STATUS_NO_MATCH && noError)
                            temp_reg.Null();
                        else {
                            if (fb == SLOT_STATUS_NO_MATCH)
                                Raise_IdxError(key);
                            SQ_THROW();
                        }
                    }
                    _Swap(TARGET,temp_reg);//TARGET = temp_reg;
                    continue;
                }
                if (sqType == OT_TABLE)
                {
                    SQTable *__restrict tbl = _table(from);
                    uint64_t cid = tbl->_classTypeId;
                    const bool sameClass = (cid & TBL_CLASS_CLASS_MASK) == (hint & TBL_CLASS_CLASS_MASK);
                    SQTable::_HashNode *node = nullptr;

                    if (SQ_LIKELY(cid)) {
                        if (SQ_LIKELY(sameClass)) {
                            node = tbl->GetNodeFromTypeHint(hint, key);
                        } else {
                            node = tbl->_GetStr(_rawval(key), _string(key)->_hash & tbl->_numofnodes_minus_one);
                            if (SQ_LIKELY(node)) {
                                size_t nodeIdx = node - tbl->_nodes;
                                assert(nodeIdx <= TBL_CLASS_TYPE_MEMBER_MASK);
                                *hintP = ((cid & TBL_CLASS_CLASS_MASK) | nodeIdx);
                            }
                        }
                    }
                    if (node) {
                        // No script code runs on this path, so the result can go straight into TARGET.
                        assign_get_result(TARGET, _realval(node->val), sq_objflags(from) & SQOBJ_FLAG_IMMUTABLE);
                        continue;
                    }
                    if (noError && cid && !sameClass) {
                        TARGET.Null();
                        continue;
                    }
                }
                else if (sqType == OT_NULL && noError)
                {
                    TARGET.Null();
                    continue;
                }
                goto SQ_VM_LBL_OP_GETK;
            }
            SQ_VM_LBL_OP_GET:{
                SQUnsignedInteger getFlagsByOp = (arg3 & OP_GET_FLAG_ALLOW_TYPE_METHODS) ? 0 : GET_FLAG_NO_TYPE_METHODS;
                if (arg3 & OP_GET_FLAG_TYPE_METHODS_ONLY)
                    getFlagsByOp |= GET_FLAG_TYPE_METHODS_ONLY;
                if (arg3 & OP_GET_FLAG_NO_ERROR) {
                    SQInteger fb = GetImpl(STK(arg2), STK(arg1), temp_reg, GET_FLAG_DO_NOT_RAISE_ERROR | getFlagsByOp);
                    if (fb == SLOT_STATUS_OK) {
                        _Swap(TARGET,temp_reg);
                    } else if (fb == SLOT_STATUS_ERROR) {
                        SQ_THROW();
                    } else if (!(arg3 & OP_GET_FLAG_KEEP_VAL)) {
                        TARGET.Null();
                    }
                } else {
                    if (!Get(STK(arg2), STK(arg1), temp_reg, getFlagsByOp)) {
                        SQ_THROW();
                    }
                    _Swap(TARGET,temp_reg);//TARGET = temp_reg;
                }
                continue;
            }
            SQ_VM_LBL_OP_EQ:
                TARGET = IsEqual(STK(arg2),COND_LITERAL);
                continue;
            SQ_VM_LBL_OP_NE:
                TARGET = !IsEqual(STK(arg2),COND_LITERAL);
                continue;
            SQ_VM_LBL_OP_ADD:
              _ARITH_(+,TARGET,STK(arg2),STK(arg1));
              continue;
            SQ_VM_LBL_OP_ADDI:
                switch(sq_type(STK(arg2))) {
                    case OT_INTEGER: TARGET = _integer(STK(arg2)) + SQInteger(arg1); break;
                    case OT_FLOAT: TARGET = _float(STK(arg2)) + SQFloat(arg1); break;
                    default:
                        if (arg3 == ADDI_SUB) {
                            _GUARD(ARITH_OP('-',TARGET,STK(arg2),SQObjectPtr(-SQInteger(arg1))));
                        }
                        else {
                            _GUARD(ARITH_OP('+',TARGET,STK(arg2),SQObjectPtr(SQInteger(arg1))));
                        }
                }
                continue;
            SQ_VM_LBL_OP_SUB: _ARITH_(-,TARGET,STK(arg2),STK(arg1)); continue;
            SQ_VM_LBL_OP_MUL: _ARITH_(*,TARGET,STK(arg2),STK(arg1)); continue;
            SQ_VM_LBL_OP_DIV: _ARITH_NOZERO(/,TARGET,STK(arg2),STK(arg1)); continue;
            SQ_VM_LBL_OP_MOD: _GUARD(ARITH_OP('%',TARGET,STK(arg2),STK(arg1))); continue;
            SQ_VM_LBL_OP_BITW:  _GUARD(BW_OP( arg3,TARGET,STK(arg2),STK(arg1))); continue;
            SQ_VM_LBL_OP_RETURN:
                SQ_WATCHDOG_CHECK();
                if((ci)->_generator) {
                    (ci)->_generator->Kill();
                }
                if(Return<debughookPresent>(arg0, arg1, temp_reg)){
                    assert(traps==0);
                    //outres = temp_reg;
                    _Swap(outres,temp_reg);
                    return true;
                }
                RELOAD_IP();
                continue;
            SQ_VM_LBL_OP_LOADNULLS:{ SQInt32 n=arg1-1; assert(n>=0); do { STK(arg0+n).Null(); } while (--n >= 0); }continue;
            SQ_VM_LBL_OP_LOADROOT:
                TARGET = _roottable;
                continue;
            SQ_VM_LBL_OP_LOADBOOL: TARGET = arg1?true:false; continue;
            SQ_VM_LBL_OP_LOADCALLEE:
            TARGET = ci->_closure;
            if (arg2)
            {
                STK(arg2) = STK(arg3);
            }
            continue;
            SQ_VM_LBL_OP_DMOVE: STK(arg0) = STK(arg1); STK(arg2) = STK(arg3); continue;
            SQ_VM_LBL_OP_JMP:
                // a loop back-edge: while (true) has no test, and the JCMP at the top of a while jumps only on exit
                if (sarg1 < 0)
                    SQ_WATCHDOG_CHECK();
                _ip += sarg1;
                continue;
            SQ_VM_LBL_OP_JCMP: {
                CmpRel rel;
                if (SQ_UNLIKELY(!try_num_rel(STK(arg2), STK(arg0), rel))) {
                    SQInteger r;
                    _GUARD(ObjCmp(STK(arg2), STK(arg0), r));
                    rel = cmp_rel(r, SQInteger(0));
                }
                if (jcmp_jump_rels(arg3) & rel) {
                    SQ_WATCHDOG_CHECK();
                    _ip += sarg1;
                }
                }
                continue;
            SQ_VM_LBL_OP_JCMPK: {
                CmpRel rel;
                if (SQ_UNLIKELY(!try_num_rel(STK(arg2), ci->_literals[arg0], rel))) {
                    SQInteger r;
                    _GUARD(ObjCmp(STK(arg2), ci->_literals[arg0], r));
                    rel = cmp_rel(r, SQInteger(0));
                }
                if (jcmp_jump_rels(arg3) & rel) {
                    SQ_WATCHDOG_CHECK();
                    _ip += sarg1;
                }
                }
                continue;
            SQ_VM_LBL_OP_JZ: {
              SQ_WATCHDOG_CHECK();
              if(uint8_t(IsFalse(STK(arg0))) != arg2) {
                  _ip+=(sarg1);
              }
            } continue;
            SQ_VM_LBL_OP_GETOUTER: {
                SQClosure *cur_cls = _closure(ci->_closure);
                TARGET = cur_cls->OuterValue(arg1);
                if (arg2)
                    STK(arg2) = STK(arg3);
                }
            continue;
            SQ_VM_LBL_OP_SETOUTER: {
                SQClosure *cur_cls = _closure(ci->_closure);
                SQOuter   *otr = _outer(cur_cls->_outervalues[arg1]);
                *(otr->_valptr) = STK(arg2);
                if(arg0 != 0xFF) {
                    TARGET = STK(arg2);
                }
                }
            continue;
            SQ_VM_LBL_OP_NEWOBJ:
                switch(arg3) {
                    case NEWOBJ_TABLE: TARGET = SQTable::Create(_ss(this), arg1); continue;
                    case NEWOBJ_ARRAY: TARGET = SQArray::Create(_ss(this), 0); _array(TARGET)->Reserve(arg1); continue;
                    case NEWOBJ_CLASS: SYNC_IP(); _GUARD(CLASS_OP(arg0,arg1)); RELOAD_STK(); continue;
                    default: assert(0); continue;
                }
            SQ_VM_LBL_OP_APPENDARRAY:
                {
                    // No need to check for immutability here since it is only used for array initialization
                    SQObject val;
                    val._unVal.raw = 0;
                    val._flags = 0;
                switch(arg2) {
                case AAT_STACK:
                    val = STK(arg1); break;
                case AAT_LITERAL:
                    val = ci->_literals[arg1]; break;
                case AAT_INT:
                    val._type = OT_INTEGER;
                    val._unVal.nInteger = (SQInteger)((SQInt32)arg1);
                    break;
                case AAT_FLOAT:
                    val._type = OT_FLOAT;
                    val._unVal.fFloat = *((const SQFloat *)&arg1);
                    break;
                case AAT_BOOL:
                    val._type = OT_BOOL;
                    val._unVal.nInteger = arg1;
                    break;
                default: val._type = OT_INTEGER; assert(0); break;

                }
                _array(STK(arg0))->Append(val); continue;
                }
            SQ_VM_LBL_OP_SPREAD:
                _GUARD(SPREAD_OP(STK(arg0), STK(arg1), arg2));
                continue;
            SQ_VM_LBL_OP_COMPARITH: {
                SQInteger selfidx = (((SQUnsignedInteger)arg1&0xFFFF0000)>>16);
                _GUARD(DerefInc(arg3, TARGET, STK(selfidx), STK(arg2), STK(arg1&0x0000FFFF), false));
                }
                continue;
            SQ_VM_LBL_OP_INC:
            SQ_VM_LBL_OP_PINC: {
                SQObjectPtr o(sarg3 < 0 ? -sarg3 : sarg3);
                _GUARD(DerefInc(sarg3 < 0 ? '-' : '+',TARGET, STK(arg1), STK(arg2), o, _i_.op == _OP_PINC));
                } continue;
            SQ_VM_LBL_OP_CMP: {
                CmpRel rel;
                if (SQ_LIKELY(try_num_rel(STK(arg2), STK(arg1), rel))) {
                    if (arg3 == CMP_3W)
                        TARGET = SQInteger(rel == CMP_REL_GREATER) - SQInteger(rel == CMP_REL_LESS);
                    else
                        TARGET = (arg3 & rel) != 0;
                    continue;
                }
                _GUARD(CMP_OP((CmpOP)arg3,STK(arg2),STK(arg1),TARGET))
                }
                continue;
            SQ_VM_LBL_OP_EXISTS: TARGET = Get(STK(arg1), STK(arg2), temp_reg, GET_FLAG_DO_NOT_RAISE_ERROR | GET_FLAG_NO_TYPE_METHODS); continue;
            SQ_VM_LBL_OP_INSTANCEOF:
                if (sq_type(STK(arg1)) != OT_CLASS) {
                    Raise_Error("cannot apply instanceof between a %s and a %s",GetTypeName(STK(arg1)),GetTypeName(STK(arg2)));
                    SQ_THROW();
                }
                TARGET = IsInstanceOf(STK(arg2), _class(STK(arg1)));
                continue;
            SQ_VM_LBL_OP_AND:{
                if(IsFalse(STK(arg2))) {
                    TARGET = STK(arg2);
                    _ip += (sarg1);
                }

                }
                continue;
            SQ_VM_LBL_OP_OR:{
                if(!IsFalse(STK(arg2))) {
                    TARGET = STK(arg2);
                    _ip += (sarg1);
                }
                }
                continue;
            SQ_VM_LBL_OP_NULLCOALESCE:
                if (!sq_isnull(STK(arg2))) {
                    TARGET = STK(arg2);
                    _ip += (sarg1);
                }
                continue;
            SQ_VM_LBL_OP_NEG: _GUARD(NEG_OP(TARGET,STK(arg1))); continue;
            SQ_VM_LBL_OP_NOT:{
                TARGET = IsFalse(STK(arg1));
            } continue;
            SQ_VM_LBL_OP_BWNOT:
                if(sq_type(STK(arg1)) == OT_INTEGER) {
                    SQInteger t = _integer(STK(arg1));
                    TARGET = SQInteger(~t);
                    continue;
                }
                Raise_Error("attempt to perform a bitwise op on a %s", GetTypeName(STK(arg1)));
                SQ_THROW();
            SQ_VM_LBL_OP_CLOSURE: {
                SQClosure *c = ci->_closure._unVal.pClosure;
                SQFunctionProto *fp = c->_function;
                if(!CLOSURE_OP(TARGET,fp->_functions[arg1]._unVal.pFunctionProto)) { SQ_THROW(); }
                continue;
            }
            SQ_VM_LBL_OP_YIELD:{
                if(ci->_generator) {
                    if(sarg1 != MAX_FUNC_STACKSIZE) temp_reg = STK(arg1);
                    SYNC_IP();
                    _GUARD(ci->_generator->Yield(this,arg2));
                    traps -= ci->_etraps;
                    if(sarg1 != MAX_FUNC_STACKSIZE) _Swap(STK(arg1),temp_reg);//STK(arg1) = temp_reg;
                }
                else { Raise_Error("trying to yield a '%s', only generator can be yielded", GetTypeName(ci->_closure)); SQ_THROW();}
                if(Return<debughookPresent>(arg0, arg1, temp_reg)){
                    assert(traps == 0);
                    outres = temp_reg;
                    return true;
                }
                RELOAD_IP();
                }
                continue;
            SQ_VM_LBL_OP_RESUME:
                if(sq_type(STK(arg1)) != OT_GENERATOR){ Raise_Error("trying to resume a '%s', only generator can be resumed", GetTypeName(STK(arg1))); SQ_THROW();}
                SYNC_IP();
                _GUARD(_generator(STK(arg1))->Resume(this, TARGET));
                traps += ci->_etraps;
                RELOAD_IP();
                continue;
            SQ_VM_LBL_OP_PREFOREACH:{
                STK(arg2).Null();STK(arg2+1).Null();STK(arg2+2).Null();
                auto &arg0Stack = STK(arg0);
                int tojump;
                SYNC_IP();
                _GUARD(FOREACH_OP(arg0Stack,STK(arg2),STK(arg2+1),STK(arg2+2),2,tojump));
                RELOAD_IP();
                if (tojump == 0)
                    traps += ci->_etraps;
                else if (tojump == 1)
                    _ip ++;
                else if (tojump == 2) // empty
                    _ip += sarg1;
                }
                continue;
            SQ_VM_LBL_OP_POSTFOREACH:
                assert(sq_type(STK(arg0)) == OT_GENERATOR);
                if(_generator(STK(arg0))->_state == SQGenerator::eDead)
                    _ip += sarg1;
                continue;
            SQ_VM_LBL_OP_FOREACH:{
                const int jumpToBodyOffset = sarg1;
                auto &arg0Stack = STK(arg0);
                const SQObjectType containerType = sq_type(arg0Stack);
                // Arrays and tables step here, not in FOREACH_OP: the call costs more than the step
                if (containerType == OT_ARRAY || containerType == OT_TABLE) {
                    SQObjectPtr &key = STK(arg2), &val = STK(arg2+1), &cursor = STK(arg2+2);
                    SQInteger next = containerType == OT_ARRAY ? _array(arg0Stack)->Next(cursor, key, val)
                                                               : _table(arg0Stack)->Next(false, cursor, key, val);
                    if (next != -1) {
                        propagate_immutable(arg0Stack, key);
                        propagate_immutable(arg0Stack, val);
                        cursor = next;
                        _ip += jumpToBodyOffset;
                    }
                    continue;
                }
                const bool isGenerator = containerType == OT_GENERATOR;
                if (isGenerator)
                    _ip += jumpToBodyOffset - 1;  // so generator will resume at postforeach
                SYNC_IP();
                int tojump;
                _GUARD(FOREACH_OP(arg0Stack,STK(arg2),STK(arg2+1),STK(arg2+2),2,tojump));
                RELOAD_IP();
                if (tojump == 0)
                    traps += ci->_etraps;
                assert((tojump == 0 && isGenerator) || (tojump != 0 && !isGenerator));
                if (tojump == 1)
                    _ip += jumpToBodyOffset;
                }continue;
            SQ_VM_LBL_OP_CLONE: _GUARD(Clone(STK(arg1), TARGET)); continue;
            SQ_VM_LBL_OP_TYPEOF: _GUARD(TypeOf(STK(arg1), TARGET)) continue;
            SQ_VM_LBL_OP_PUSHTRAP:{
                _etraps.push_back(SQExceptionTrap(_top,_stackbase, _ip+arg1, arg0)); traps++;
                ci->_etraps++;
                              }
                continue;
            SQ_VM_LBL_OP_POPTRAP: {
                for(SQInteger i = 0; i < arg0; i++) {
                    _etraps.pop_back(); traps--;
                    ci->_etraps--;
                }
                              }
                continue;
            SQ_VM_LBL_OP_THROW: Raise_Error(TARGET); SQ_THROW(); continue;
            SQ_VM_LBL_OP_NEWSLOTA:
                _GUARD(NewSlot(STK(arg1),STK(arg2),STK(arg3),(arg0&NEW_SLOT_STATIC_FLAG)?true:false));
                continue;
            SQ_VM_LBL_OP_CLOSE:
                if(_openouters) CloseOuters(&(STK(arg1)));
                continue;
            SQ_VM_LBL_OP_SET_CLASS_DOCSTRING: {
                SQObjectPtr &o = TARGET;
                if (sq_type(o) != OT_CLASS) {
                    Raise_Error("class docstring target is not a class");
                    SQ_THROW();
                }
                _class(o)->_docstring_id = SQDocStringId(arg1);
                continue;
                }
            SQ_VM_LBL_OP_CHECK_TYPE:
                if (!check_typemask(sq_type(STK(arg0)), arg1)) {
                    char buf[160];
                    sq_stringify_type_mask(buf, sizeof(buf), arg1);
                    Raise_Error("type '%s' differs from the declared type '%s'", GetTypeName(STK(arg0)), buf);
                    SQ_THROW();
                }
                //TARGET = STK(arg2);
                continue;
            }

        }
    }
exception_trap:
    {
        SQObjectPtr currerror = _lasterror;
        SQInteger last_top = _top;

        // A callback can cross a native frame before an outer trap catches it, so test the
        // traps of all frames, not only `traps` of this call: the handler sees only unhandled values.
        if ((_ss(this)->_notifyallexceptions || (_etraps.empty() && invoke_err_handler)) && !sq_isnull(currerror)) {
            CallErrorHandler(currerror);
        }

        while( ci ) {
            if(ci->_etraps > 0) {
                SQExceptionTrap &et = _etraps.top();
                ci->_ip = et._ip;
                _top = et._stacksize;
                _stackbase = et._stackbase;
                if (_openouters) CloseOuters(&_stack._vals[_stackbase + et._extarget]);
                _stack._vals[_stackbase + et._extarget] = currerror;
                _etraps.pop_back(); traps--; ci->_etraps--;
                while(last_top >= _top) _stack._vals[last_top--].Null();
                goto exception_restore;
            }
            else if (_debughook) {
                    //notify debugger of a "return"
                    //even if it really an exception unwinding the stack
                    for(SQInteger i = 0; i < ci->_ncalls; i++) {
                        CallDebugHook('r');
                    }
            }
            if(ci->_generator) ci->_generator->Kill();
            bool mustbreak = ci && ci->_root;
            LeaveFrame();
            if(mustbreak) break;
        }

        _lasterror = currerror;
        return false;
    }
    assert(0);
    return false;
}

bool SQVM::CreateClassInstance(SQClass *theclass, SQObjectPtr &__restrict out_inst_res, SQObjectPtr &__restrict constructor)
{
    SQInstance *inst = theclass->CreateInstance(this);
    if (!inst)
        return false;

    out_inst_res = inst;
    if (!theclass->GetConstructor(constructor)) {
        constructor.Null();
    }
    return true;
}

void SQVM::CallErrorHandler(const SQObjectPtr &error)
{
  if (ci)
    ci->_ip--;

  if (_debughook_native && ci)
  {
    SQObjectPtr errStrHolder;
    const char *errStr;
    if (sq_type(error) == OT_STRING) {
      errStr = _stringval(error);
    } else {
      errStrHolder = PrintObjVal(error);
      errStr = _stringval(errStrHolder);
    }

    if (ci->_closure._type == OT_NATIVECLOSURE)
    {
      _debughook_native(this, 'e', "", 0, errStr);
    }
    else
    {
      SQFunctionProto *func = _closure(ci->_closure)->_function;
      if (func)
      {
        const char *src = sq_type(func->_sourcename) == OT_STRING ? _stringval(func->_sourcename) : NULL;
        SQInteger line = func->GetLine(ci->_ip);
        _debughook_native(this, 'e', src, line, errStr);
      }
    }
  }

    if (sq_type(_errorhandler) != OT_NULL) {
        bool acceptsTrace = false;
        if (sq_type(_errorhandler) == OT_CLOSURE) {
            SQFunctionProto *f = _closure(_errorhandler)->_function;
            acceptsTrace = f->_varparams || f->_nparameters >= 3;
        }
        else if (sq_type(_errorhandler) == OT_NATIVECLOSURE) {
            SQInteger npc = _nativeclosure(_errorhandler)->_nparamscheck;
            acceptsTrace = npc >= 3 || npc <= -2;
        }
        SQInteger nargs = acceptsTrace ? 3 : 2;
        assert(_top+nargs <= _stack.size());
        PushNull();
        Push(error);
        if (acceptsTrace)
            PushNull();
        SQObjectPtr out;
        Call(_errorhandler, nargs, _top-nargs, out, SQFalse);
        Pop(nargs);
    }

  if (ci)
    ci->_ip++;
}


void SQVM::CallDebugHook(SQInteger type,SQInteger forcedline)
{
    _debughook = false;
    if (!ci) {
        if (_debughook_native)
            _debughook_native(this, type, "", -1, "");
        else {
            SQObjectPtr tmp;
            SQInteger nparams = 5;
            PushNull();
            Push(SQObjectPtr(type));
            Push(SQObjectPtr(SQString::Create(_ss(this), "")));
            Push(SQObjectPtr(SQInteger(-1)));
            Push(SQObjectPtr(SQString::Create(_ss(this), "")));
            Call(_debughook_closure, nparams, _top - nparams, tmp, SQFalse);
            Pop(nparams);
        }
        _debughook = true;
        return;
    }

    SQFunctionProto *func=_closure(ci->_closure)->_function;
    if(_debughook_native) {
        const char *src = sq_type(func->_sourcename) == OT_STRING?_stringval(func->_sourcename):NULL;
        const char *fname = _stringval(func->GetName());
        SQInteger line = forcedline?forcedline:func->GetLine(ci->_ip);
        _debughook_native(this,type,src,line,fname);
    }
    else {
        SQObjectPtr tmp;
        SQInteger nparams=5;
        PushNull();
        Push(SQObjectPtr(type));
        Push(func->_sourcename);
        Push(SQObjectPtr(forcedline ? forcedline : func->GetLine(ci->_ip)));
        Push(func->GetName());
        Call(_debughook_closure,nparams,_top-nparams,tmp,SQFalse);
        Pop(nparams);
    }
    _debughook = true;
}

bool SQVM::CallNative(SQNativeClosure *nclosure, SQInteger nargs, SQInteger newbase, SQObjectPtr &retval, SQInt32 target,bool &suspend, bool &tailcall)
{
    SQInteger nparamscheck = nclosure->_nparamscheck;
    SQInteger newtop = newbase + nargs + nclosure->_noutervalues;

    if (_nnativecalls + 1 > MAX_NATIVE_CALLS) {
        Raise_Error("Native stack overflow");
        return false;
    }

    if(nparamscheck && (((nparamscheck > 0) && (nparamscheck != nargs)) ||
        ((nparamscheck < 0) && (nargs < (-nparamscheck)))))
    {
        if (nparamscheck > 0) {
            Raise_Error("wrong number of parameters passed to native closure '%s' (%d passed, %d required)",
                sq_type(nclosure->_name) == OT_STRING ? _stringval(nclosure->_name) : "unknown",
                (int)nargs, (int)nparamscheck);
        } else {
            Raise_Error("wrong number of parameters passed to native closure '%s' (%d passed, at least %d required)",
                sq_type(nclosure->_name) == OT_STRING ? _stringval(nclosure->_name) : "unknown",
                (int)nargs, (int)-nparamscheck);
        }

        return false;
    }

    if(!CheckNativeParamTypes(nclosure, newbase, nargs))
        return false;

    if (!EnterFrame(newbase, newtop))
        return false;
    ci->_closure  = nclosure;
    ci->_target = target;

    SQInteger outers = nclosure->_noutervalues;
    for (SQInteger i = 0; i < outers; i++) {
        _stack._vals[newbase+nargs+i] = nclosure->_outervalues[i];
    }
    if(nclosure->_env) {
        _stack._vals[newbase] = nclosure->_env->_obj;
    }

    _nnativecalls++;
    SQInteger ret = (nclosure->_function)(this);
    _nnativecalls--;

    suspend = false;
    tailcall = false;
    if (ret == SQ_TAILCALL_FLAG) {
        tailcall = true;
        return true;
    }
    else if (ret == SQ_SUSPEND_FLAG) {
        suspend = true;
    }
    else if (ret < 0) {
        LeaveFrame();
        Raise_Error(_lasterror);
        return false;
    }
    if(ret) {
        retval = _stack._vals[_top-1];
    }
    else {
        retval.Null();
    }
    // before LeaveFrame: the frame can hold the last reference to nclosure
    bool resultOk = CheckNativeResult(nclosure, sq_type(retval), target == -1);
    LeaveFrame();
    return resultOk;
}

bool SQVM::TailCall(SQClosure *closure, SQInteger parambase,SQInteger nparams)
{
    SQInteger last_top = _top;
    SQObjectPtr clo(closure);
    if (ci->_root)
    {
        Raise_Error("root calls cannot invoke tailcalls");
        return false;
    }
    for (SQInteger i = 0; i < nparams; i++) _stack._vals[_stackbase + i] = _stack._vals[_stackbase + parambase + i];
    bool ret = StartCall<true>(closure, ci->_target, nparams, _stackbase, true);
    if (last_top >= _top) {
        _top = last_top;
    }
    return ret;
}


bool SQVM::GetVarTrace(const SQObjectPtr &self, const SQObjectPtr &key, char * buf, int buf_size)
{
#if SQ_VAR_TRACE_ENABLED == 1

  SQObjectPtr tmp;
  VarTrace * vt = NULL;
  const char * reason = "";

  if (_ss(this)->_varTraceEnabled == false)
  {
    reason = "vartrace is disabled for this VM";
  }
  else
  {
    switch (sq_type(self))
    {
    case OT_TABLE:
      if (_table(self)->Get(key, tmp))
        vt = _table(self)->GetVarTracePtr(key);
      else
        reason = "key not found";
      break;
    case OT_ARRAY:
      if (sq_isnumeric(key))
      {
        if (_array(self)->Get(tointeger(key), tmp))
          vt = _array(self)->GetVarTracePtr(tointeger(key));
        else
          reason = "index not found";
      }
      break;

    default:
      reason = "not a table or array";
      break;
    }
  }

  if (vt)
  {
    vt->printStack(buf, buf_size);
    return true;
  }
  else
  {
    *buf = 0;
    strncat(buf, reason, buf_size);
    buf[buf_size - 1] = 0;
    return false;
  }

#else

  (void)self;
  (void)key;

  strncpy(buf, "vartrace is disabled - use build with SQ_VAR_TRACE_ENABLED=1 option set", buf_size);
  buf[buf_size-1] = 0;

  return false;

#endif
}

bool SQVM::Get(const SQObjectPtr &self, const SQObjectPtr &key, SQObjectPtr &dest, SQUnsignedInteger getflags)
{
    SQInteger fb = GetImpl(self, key, dest, getflags);
    return fb == SLOT_STATUS_OK;
}

SQInteger SQVM::GetImpl(const SQObjectPtr &self, const SQObjectPtr &key, SQObjectPtr &dest, SQUnsignedInteger getflags)
{
    if (getflags & GET_FLAG_TYPE_METHODS_ONLY) {
        if (InvokeTypeMethod(self, key, dest)) {
          propagate_immutable(self, dest);
          return SLOT_STATUS_OK;
        }
        if ((getflags & GET_FLAG_DO_NOT_RAISE_ERROR) == 0) Raise_IdxError(key);
        return SLOT_STATUS_NO_MATCH;
    }
    switch(sq_type(self)){
    case OT_TABLE:
        if(_table(self)->Get(key,dest)) {
            propagate_immutable(self, dest);
            return SLOT_STATUS_OK;
        }
        break;
    case OT_ARRAY:
        if (sq_isnumeric(key)) {
            if (_array(self)->Get(tointeger(key), dest)) {
                propagate_immutable(self, dest);
                return SLOT_STATUS_OK;
            }
            if ((getflags & GET_FLAG_DO_NOT_RAISE_ERROR) == 0)
                Raise_IdxError(key);
            return SLOT_STATUS_NO_MATCH;
        }
        break;
    case OT_INSTANCE:
        if(_instance(self)->_class->_members->Get(key,dest)) {
            if (SQ_UNLIKELY(!_instance(self)->GetMember(_integer(dest), dest))
                && (getflags & GET_FLAG_DO_NOT_RAISE_ERROR) == 0) {
                Raise_Error("%s", SQInstance::NativeFieldGetError());
                return SLOT_STATUS_ERROR;
            }
            propagate_immutable(self, dest);
            return SLOT_STATUS_OK;
        }
        break;
    case OT_CLASS:
        if(_class(self)->Get(key,dest)) {
            propagate_immutable(self, dest);
            return SLOT_STATUS_OK;
        }
        break;
    case OT_STRING:
        if(sq_isnumeric(key)){
            SQInteger n = tointeger(key);
            SQInteger len = _string(self)->_len;
            if (n < 0) { n += len; }
            if (n >= 0 && n < len) {
                dest = SQInteger(_stringval(self)[n]);
                return SLOT_STATUS_OK;
            }
            if ((getflags & GET_FLAG_DO_NOT_RAISE_ERROR) == 0) Raise_IdxError(key);
            return SLOT_STATUS_NO_MATCH;
        }
        break;
    default:break; //shut up compiler
    }
    if ((getflags & GET_FLAG_RAW) == 0 && sq_type(self) == OT_INSTANCE) {
        switch(FallBackGet(self,key,dest)) {
            case SLOT_STATUS_OK:
                propagate_immutable(self, dest);
                return SLOT_STATUS_OK; //okie
            case SLOT_STATUS_NO_MATCH: break; //keep falling back
            case SLOT_STATUS_ERROR: return SLOT_STATUS_ERROR; // the metamethod failed
        }
    }
    if (!(getflags & (GET_FLAG_RAW | GET_FLAG_NO_TYPE_METHODS)))
    {
        if(InvokeTypeMethod(self,key,dest)) {
            propagate_immutable(self, dest);
            return SLOT_STATUS_OK;
        }
    }
    if ((getflags & GET_FLAG_DO_NOT_RAISE_ERROR) == 0) Raise_IdxError(key);
    return SLOT_STATUS_NO_MATCH;
}

SQClass* SQVM::GetBuiltInClassForType(SQObjectType type)
{
    switch(type) {
        case OT_INTEGER: return _class(_sharedstate->_integer_class);
        case OT_FLOAT: return _class(_sharedstate->_float_class);
        case OT_BOOL: return _class(_sharedstate->_bool_class);
        case OT_STRING: return _class(_sharedstate->_string_class);
        case OT_ARRAY: return _class(_sharedstate->_array_class);
        case OT_TABLE: return _class(_sharedstate->_table_class);
        case OT_CLOSURE:
        case OT_NATIVECLOSURE: return _class(_sharedstate->_function_class);
        case OT_GENERATOR: return _class(_sharedstate->_generator_class);
        case OT_THREAD: return _class(_sharedstate->_thread_class);
        case OT_CLASS: return _class(_sharedstate->_class_class);
        case OT_INSTANCE: return _class(_sharedstate->_instance_class);
        case OT_WEAKREF: return _class(_sharedstate->_weakref_class);
        case OT_USERDATA: return _class(_sharedstate->_userdata_class);
        case OT_NULL: return _class(_sharedstate->_null_class);
        default: return NULL;
    }
}

bool SQVM::InvokeTypeMethod(const SQObjectPtr &self,const SQObjectPtr &key,SQObjectPtr &dest)
{
    SQClass *builtin_class = GetBuiltInClassForType(sq_type(self));
    if (!builtin_class)
        return false;
    return builtin_class->Get(key, dest);
}

SQInteger SQVM::FallBackGet(const SQObjectPtr &self,const SQObjectPtr &key,SQObjectPtr &dest)
{
    SQObjectPtr closure;
    if(_instance(self)->GetMetaMethod(MT_GET, closure)) {
        Push(self);Push(key);
        _nmetamethodscall++;
        AutoDec ad(&_nmetamethodscall);
        if(Call(closure, 2, _top - 2, dest, SQFalse)) {
            Pop(2);
            return SLOT_STATUS_OK;
        }
        else {
            Pop(2);
            if(sq_type(_lasterror) != OT_NULL) { //NULL means "clean failure" (not found)
                if (_nmetamethodscall <= 1)
                    Raise_MetamethodError("_get");
                return SLOT_STATUS_ERROR;
            }
        }
    }
    return SLOT_STATUS_NO_MATCH;
}

bool SQVM::Set(const SQObjectPtr &self,const SQObjectPtr &key,const SQObjectPtr &val)
{
    if (self._flags & SQOBJ_FLAG_IMMUTABLE) {
        Raise_Error("trying to modify immutable '%s'",GetTypeName(self));
        return false;
    }

    switch(sq_type(self)){
    case OT_TABLE:
        if(_table(self)->Set(key,val)) return true;
        break;
    case OT_INSTANCE: {
        SQInteger res = _instance(self)->Set(key,val);
        if (res == SLOT_STATUS_OK)
            return true;
        if (res == SLOT_STATUS_ERROR) {
            // This error happens only if SetNativeField() failed.
            Raise_Error("%s", _instance(self)->NativeFieldSetError());
            return false;
        }
        // SLOT_STATUS_NO_MATCH, fallthrough
        res = FallBackSet(self,key,val);
        if (res == SLOT_STATUS_OK)
            return true;
        if (res == SLOT_STATUS_ERROR) // the metamethod failed
            return false;
        break;
    }
    case OT_ARRAY:
        if(!sq_isnumeric(key)) { Raise_Error("indexing %s with %s",GetTypeName(self),GetTypeName(key)); return false; }
        if(!_array(self)->Set(tointeger(key),val)) {
            Raise_IdxError(key);
            return false;
        }
        return true;
    default:
        Raise_Error("trying to set '%s'",GetTypeName(self));
        return false;
    }

    Raise_IdxError(key);
    return false;
}

SQInteger SQVM::FallBackSet(const SQObjectPtr &self,const SQObjectPtr &key,const SQObjectPtr &val)
{
    SQObjectPtr closure;
    SQObjectPtr t;
    if(_instance(self)->GetMetaMethod(MT_SET, closure)) {
        Push(self);Push(key);Push(val);
        _nmetamethodscall++;
        AutoDec ad(&_nmetamethodscall);
        if(Call(closure, 3, _top - 3, t, SQFalse)) {
            Pop(3);
            return SLOT_STATUS_OK;
        }
        else {
            Pop(3);
            if(sq_type(_lasterror) != OT_NULL) { //NULL means "clean failure" (not found)
                if (_nmetamethodscall <= 1)
                    Raise_MetamethodError("_set");
                return SLOT_STATUS_ERROR;
            }
        }
    }
    return SLOT_STATUS_NO_MATCH;
}

bool SQVM::Clone(const SQObjectPtr &self,SQObjectPtr &target)
{
    switch(sq_type(self)){
    case OT_TABLE:
        target = _table(self)->Clone();
        return true;
    case OT_INSTANCE: {
        SQObjectPtr tmp;
        SQObjectPtr newobj(_instance(self)->Clone(_ss(this)));
        SQObjectPtr closure;
        if(_instance(newobj)->GetMetaMethod(MT_CLONED,closure)) {
            Push(newobj);
            Push(self);
            if(!CallMetaMethod(closure,MT_CLONED,2,tmp))
                return false;
        }
        target = newobj;
        return true;
        }
    case OT_ARRAY:
        target = _array(self)->Clone();
        return true;
    case OT_USERDATA:
    case OT_CLASS:
        Raise_Error("cloning a %s", GetTypeName(self));
        return false;
    default:
        target = self;
        return true;
    }
}


bool SQVM::NewSlot(const SQObjectPtr &self,const SQObjectPtr &key,const SQObjectPtr &val,bool bstatic)
{
    if (self._flags & SQOBJ_FLAG_IMMUTABLE) {
        Raise_Error("trying to modify immutable '%s'",GetTypeName(self));
        return false;
    }

    switch(sq_type(self)) {
    case OT_TABLE:
        _table(self)->NewSlot(key,val); //cannot fail
        break;
    case OT_INSTANCE: {
        SQObjectPtr res;
        SQObjectPtr closure;
        if(_instance(self)->GetMetaMethod(MT_NEWSLOT,closure)) {
            Push(self);Push(key);Push(val);
            if(!CallMetaMethod(closure,MT_NEWSLOT,3,res)) {
                return false;
            }
            break;
        }
        Raise_Error("class instances do not support the new slot operator");
        return false;
        break;}
    case OT_CLASS:
        if(!_class(self)->NewSlot(_ss(this),key,val,bstatic)) {
            if(_class(self)->isLocked()) {
                Raise_Error("trying to modify a class that has already been instantiated, inherited or is locked manually");
                return false;
            }
            else {
                SQObjectPtr oval(PrintObjVal(key));
                Raise_Error("the property %s already exists",_stringval(oval));
                return false;
            }
        }
        break;
    default:
        Raise_Error("indexing %s with %s",GetTypeName(self),GetTypeName(key));
        return false;
        break;
    }
    return true;
}



bool SQVM::DeleteSlot(const SQObjectPtr &self,const SQObjectPtr &key,SQObjectPtr &res)
{
    if (self._flags & SQOBJ_FLAG_IMMUTABLE) {
        Raise_Error("trying to modify immutable '%s'",GetTypeName(self));
        return false;
    }

    switch(sq_type(self)) {
    case OT_TABLE: {
        SQObjectPtr t;
        if(!_table(self)->Get(key,t)) {
            Raise_IdxError(key);
            return false;
        }
        _table(self)->Remove(key);
        res = t;
        }
        break;
    case OT_INSTANCE: {
        SQObjectPtr closure;
        if(_instance(self)->GetMetaMethod(MT_DELSLOT,closure)) {
            Push(self);Push(key);
            return CallMetaMethod(closure,MT_DELSLOT,2,res);
        }
        Raise_Error("cannot delete a slot from %s",GetTypeName(self));
        return false;
        }
    default:
        Raise_Error("attempt to delete a slot from a %s",GetTypeName(self));
        return false;
    }
    return true;
}

bool SQVM::Call(const SQObjectPtr &closure,SQInteger nparams,SQInteger stackbase,SQObjectPtr &outres,SQBool invoke_err_handler)
{
    switch(sq_type(closure)) {
    case OT_CLOSURE:
        return _debughook ?
            Execute<true>(closure, nparams, stackbase, outres, invoke_err_handler) :
            Execute<false>(closure, nparams, stackbase, outres, invoke_err_handler);
    case OT_NATIVECLOSURE:{
        bool dummy, tailcall;
        if (!CallNative(_nativeclosure(closure), nparams, stackbase, outres, -1, dummy, tailcall))
            return false;
        if (!tailcall)
            return true;
        return _debughook ?
            Execute<true>(ci->_closure, nparams, stackbase, outres, invoke_err_handler, ET_TAILCALL) :
            Execute<false>(ci->_closure, nparams, stackbase, outres, invoke_err_handler, ET_TAILCALL);
    }
    case OT_CLASS: {
        SQClass *theclass = _class(closure);

        if (theclass->_is_builtin_type) {
            // For built-in types, call the constructor directly (no instance creation)
            SQObjectPtr constr;
            if (!theclass->GetConstructor(constr)) {
                Raise_Error("built-in type '%s' has no constructor", IdType2Name(theclass->_builtin_type_id));
                return false;
            }

            assert(sq_type(constr) == OT_NATIVECLOSURE);
            _stack[stackbase].Null();  // 'this'
            bool dummy;
            return CallNative(_nativeclosure(constr), nparams, stackbase, outres, -1, dummy, dummy);
        } else {
            // Regular script class - create instance then call constructor
            SQObjectPtr constr;
            SQObjectPtr temp;
            if (!CreateClassInstance(theclass,outres,constr))
                return false;
            SQObjectType ctype = sq_type(constr);
            if (ctype == OT_NATIVECLOSURE || ctype == OT_CLOSURE) {
                _stack[stackbase] = outres;
                return Call(constr,nparams,stackbase,temp,invoke_err_handler);
            }
            return true;
        }
    }
    default:
        Raise_Error("attempt to call '%s'", GetTypeName(closure));
        return false;
    }
}

SQPreparedCall::SQPreparedCall(SQVM *v, const SQObjectPtr &closure, SQInteger nargs, SQBool invoke_err_handler)
    : _v(v), _callee(closure), _nargs(nargs), _invoke_err_handler(invoke_err_handler), _plainClosure(nullptr)
{
    if (sq_type(closure) == OT_CLOSURE) {
        SQFunctionProto *func = _closure(closure)->_function;
        if (!func->_varparams && !func->_bgenerator && func->_nparameters == nargs)
            _plainClosure = _closure(closure);
    }
}

bool SQPreparedCall::CallThroughVM(SQObjectPtr &outres)
{
    _v->_top += _nargs;
    bool res = _v->Call(_callee, _nargs, _v->_top - _nargs, outres, _invoke_err_handler);
    _v->Pop(_nargs);
    return res;
}

// StartCall for a closure that takes the arguments as they are, then Execute
bool SQPreparedCall::EnterAndExecute(SQObjectPtr &outres)
{
    SQVM *v = _v;
    SQFunctionProto *func = _plainClosure->_function;
    SQInteger base = v->_top;
    // Execute checks this too, but a refusal there would leave the frame entered
    if (v->_nnativecalls + 1 > MAX_NATIVE_CALLS) {
        v->Raise_Error("Native stack overflow");
        return Refuse();
    }
#if SQ_RUNTIME_TYPE_CHECK
    if (SQUnsignedInteger32 *masks = func->_param_type_masks) {
        for (SQInteger i = 1; i < _nargs; i++) {
            SQObjectType type = sq_type(v->_stack._vals[base + i]);
            if (!check_typemask(type, masks[i])) {
                v->Raise_ParamTypeError(i, masks[i], type, _stringval(func->GetName()));
                return Refuse();
            }
        }
    }
#endif
    if (_plainClosure->_env)
        v->_stack._vals[base] = _plainClosure->_env->_obj;
    if (!v->EnterFrame(base, base + func->_stacksize))
        return Refuse();
    v->InitScriptFrame(_plainClosure, -1);
    return v->Execute<false>(_callee, 0, 0, outres, _invoke_err_handler, SQVM::ET_TAILCALL);
}

bool SQPreparedCall::Refuse()
{
    for (SQInteger i = 0; i < _nargs; i++)
        _v->_stack._vals[_v->_top + i].Null();
    return false;
}

bool SQVM::CallMetaMethod(SQObjectPtr &closure,SQMetaMethod SQ_UNUSED_ARG(mm),SQInteger nparams,SQObjectPtr &outres)
{
    _nmetamethodscall++;
    if(Call(closure, nparams, _top - nparams, outres, SQFalse)) {
        _nmetamethodscall--;
        Pop(nparams);
        return true;
    }
    _nmetamethodscall--;
    Pop(nparams);
    return false;
}

void SQVM::FindOuter(SQObjectPtr &target, SQObjectPtr *stackindex)
{
    SQOuter **pp = &_openouters;
    SQOuter *p;
    SQOuter *otr;

    while ((p = *pp) != NULL && p->_valptr >= stackindex) {
        if (p->_valptr == stackindex) {
            target = SQObjectPtr(p);
            return;
        }
        pp = &p->_next;
    }
    otr = SQOuter::Create(_ss(this), stackindex);
    otr->_next = *pp;
    otr->_idx  = (stackindex - _stack._vals);
    __ObjAddRef(otr);
    *pp = otr;
    target = SQObjectPtr(otr);
}

bool SQVM::GrowStack(SQInteger newtop)
{
    if(!_nmetamethodscall) {
        SQInteger newsize = newtop + (STACK_GROW_THRESHOLD << 1);
        if (newsize > MAX_SQ_STACK_SIZE) {
            Raise_Error("stack overflow, cannot resize stack");
            return false;
        }
        _stack.resize(newsize);
        RelocateOuters();
    }
    // TODO: this exception should never occur and will be removed soon
    else if(newtop + MIN_STACK_OVERHEAD > (SQInteger)_stack.size()) {
        Raise_Error("stack overflow, cannot resize stack while in a metamethod, stack.size = %d, required = %d",
            int(_stack.size()), int(newtop + MIN_STACK_OVERHEAD));
        return false;
    }
    return true;
}

void SQVM::GrowCallStack()
{
    SQInteger newsize = _alloccallsstacksize*2;
    _callstackdata.resize(newsize);
    _callsstack = &_callstackdata[0];
    _alloccallsstacksize = newsize;
}


void SQVM::Release()
{
  sq_delete(_sharedstate->_alloc_ctx, this, SQVM);
}


void SQVM::LeaveFrame() {
    SQInteger last_top = _top;
    SQInteger last_stackbase = _stackbase;
    SQInteger css = --_callsstacksize;

    /* First clean out the call stack frame */
    ci->_closure.Null();
    _stackbase -= ci->_prevstkbase;
    _top = _stackbase + ci->_prevtop;
    ci = (css) ? &_callsstack[css-1] : NULL;

    if(_openouters) CloseOuters(&(_stack._vals[last_stackbase]));
    while (last_top >= _top) {
        _stack._vals[last_top--].Null();
    }
}

void SQVM::RelocateOuters()
{
    SQOuter *p = _openouters;
    while (p) {
        p->_valptr = _stack._vals + p->_idx;
        p = p->_next;
    }
}

SQ_NOINLINE void SQVM::CloseOuters(SQObjectPtr *stackindex) {
  SQOuter *p;
  while ((p = _openouters) != NULL && p->_valptr >= stackindex) {
    p->_value = *(p->_valptr);
    p->_valptr = &p->_value;
    _openouters = p->_next;
    __ObjRelease(p);
  }
}

void SQVM::Remove(SQInteger n) {
    n = (n >= 0)?n + _stackbase - 1:_top + n;
    for(SQInteger i = n; i < _top; i++){
        _stack[i] = _stack[i+1];
    }
    _stack[_top].Null();
    _top--;
}
