/*  see copyright notice in squirrel.h */
#ifndef _SQVM_H_
#define _SQVM_H_

#include "opcodes.h"
#include "sqobject.h"
#define MAX_NATIVE_CALLS 100
#define MIN_STACK_OVERHEAD 15

// keep 256 stack slots reserved for locals and function arguments,
// and another 256 slots for stack operations from native code
#define STACK_GROW_THRESHOLD (256 * 2)

#define MAX_SQ_STACK_SIZE 100000

#define SQ_SUSPEND_FLAG -666
#define SQ_TAILCALL_FLAG -777

#define GET_FLAG_RAW                0x00000001
#define GET_FLAG_DO_NOT_RAISE_ERROR 0x00000002
#define GET_FLAG_NO_TYPE_METHODS    0x00000004
#define GET_FLAG_TYPE_METHODS_ONLY  0x00000008

//base lib
void sq_base_register(HSQUIRRELVM v);

struct SQExceptionTrap{
    SQExceptionTrap() {}
    SQExceptionTrap(SQInteger ss, SQInteger stackbase,SQInstruction *ip, SQInteger ex_target){ _stacksize = ss; _stackbase = stackbase; _ip = ip; _extarget = ex_target;}
    SQExceptionTrap(const SQExceptionTrap &et) { (*this) = et;  }
    SQExceptionTrap &operator=(const SQExceptionTrap &et) = default;
    SQInteger _stackbase;
    SQInteger _stacksize;
    SQInstruction *_ip;
    SQInteger _extarget;
};

typedef sqvector<SQExceptionTrap> ExceptionsTraps;

struct SQVM : public CHAINABLE_OBJ
{
    struct CallInfo{
        SQInstruction *_ip;
        SQObjectPtr *_literals;
        SQObjectPtr _closure;
        SQGenerator *_generator;
        SQInt32 _etraps;
        SQInt32 _prevstkbase;
        SQInt32 _prevtop;
        SQInt32 _target;
        SQInt32 _ncalls;
        bool _root;
    };

typedef sqvector<CallInfo> CallInfoVec;
public:
    void DebugHookProxy(SQInteger type, const char * sourcename, SQInteger line, const char * funcname);
    static void _DebugHookProxy(HSQUIRRELVM v, SQInteger type, const char * sourcename, SQInteger line, const char * funcname);
    // _THROW variants: caller pre-loads `v->_lasterror`; resume jumps to exception_trap.
    // ET_TAILCALL: run the frame that sq_tailcall or SQPreparedCall set up.
    enum ExecutionType { ET_CALL, ET_RESUME_GENERATOR, ET_RESUME_VM,ET_RESUME_THROW_VM, ET_TAILCALL };
    SQVM(SQSharedState *ss);
    ~SQVM();
    void Init(SQVM *friendvm, SQInteger stacksize);

    template <bool debughookPresent>
    bool Execute(const SQObjectPtr &func, SQInteger nargs, SQInteger stackbase, SQObjectPtr &outres, SQBool invoke_err_handler, ExecutionType et = ET_CALL);

    //starts a native call return when the NATIVE closure returns
    bool CallNative(SQNativeClosure *nclosure, SQInteger nargs, SQInteger newbase, SQObjectPtr &retval, SQInt32 target, bool &suspend,bool &tailcall);
    bool CheckNativeParamTypes(SQNativeClosure *nclosure, SQInteger base, SQInteger nargs);
    bool CheckNativeResult(SQNativeClosure *nclosure, SQObjectType retType, bool discarded);
    void RaiseFastcallError(SQNativeClosure *nclosure, SQInteger base, SQInteger top, SQInteger r);
    bool TailCall(SQClosure *closure, SQInteger firstparam, SQInteger nparams);
    //starts a SQUIRREL call in the same "Execution loop"
    template <bool debughookPresent>
    bool StartCall(SQClosure *closure, SQInteger target, SQInteger nargs, SQInteger stackbase, bool tailcall);
    template <bool debughookPresent>
    bool CallNonClosure(SQInteger callee, SQInteger stkbase, SQInteger nargs, SQInteger tgt0);
    bool CreateClassInstance(SQClass *theclass, SQObjectPtr &inst, SQObjectPtr &constructor);
    //call a generic closure pure SQUIRREL or NATIVE
    bool Call(const SQObjectPtr &closure, SQInteger nparams, SQInteger stackbase, SQObjectPtr &outres,SQBool invoke_err_handler);
    SQRESULT Suspend();

    bool GetVarTrace(const SQObjectPtr &self, const SQObjectPtr &key, char * buf, int buf_size);

    void CallDebugHook(SQInteger type,SQInteger forcedline=0);
    void CallErrorHandler(const SQObjectPtr &error);
    SQInteger GetImpl(const SQObjectPtr &self, const SQObjectPtr &key, SQObjectPtr &dest, SQUnsignedInteger getflags);
    bool Get(const SQObjectPtr &self, const SQObjectPtr &key, SQObjectPtr &dest, SQUnsignedInteger getflags);
    SQInteger FallBackGet(const SQObjectPtr &self,const SQObjectPtr &key,SQObjectPtr &dest);
    bool InvokeTypeMethod(const SQObjectPtr &self,const SQObjectPtr &key,SQObjectPtr &dest);
    SQClass* GetBuiltInClassForType(SQObjectType type);
    bool Set(const SQObjectPtr &self, const SQObjectPtr &key, const SQObjectPtr &val);
    SQInteger FallBackSet(const SQObjectPtr &self,const SQObjectPtr &key,const SQObjectPtr &val);
    bool NewSlot(const SQObjectPtr &self, const SQObjectPtr &key, const SQObjectPtr &val,bool bstatic);
    bool DeleteSlot(const SQObjectPtr &self, const SQObjectPtr &key, SQObjectPtr &res);
    bool Clone(const SQObjectPtr &self, SQObjectPtr &target);
    bool ObjCmp(const SQObjectPtr &o1, const SQObjectPtr &o2,SQInteger &res);
    bool StringCat(const SQObjectPtr &str, const SQObjectPtr &obj, SQObjectPtr &dest);
    static bool IsEqual(const SQObject &o1,const SQObject &o2);
    static bool IsInstanceOf(const SQObject &obj, const SQClass *cls);
    bool ToString(const SQObjectPtr &o,SQObjectPtr &res);
    SQString *PrintObjVal(const SQObject &o);


    void Raise_Error(const char *s, ...);
    void Raise_Error(const SQObjectPtr &desc);
    void Raise_IdxError(const SQObjectPtr &o);
    void Raise_MetamethodError(const char *mmname);
    void Raise_CompareError(const SQObject &o1, const SQObject &o2);
    void Raise_ParamTypeError(SQInteger nparam,SQInteger typemask,SQInteger type,const char *funcname = nullptr);

    void FindOuter(SQObjectPtr &target, SQObjectPtr *stackindex);
    void RelocateOuters();
    void CloseOuters(SQObjectPtr *stackindex);

    bool TypeOf(const SQObjectPtr &obj1, SQObjectPtr &dest);
    bool CallMetaMethod(SQObjectPtr &closure, SQMetaMethod mm, SQInteger nparams, SQObjectPtr &outres);
    bool ArithMetaMethod(SQInteger op, const SQObjectPtr &o1, const SQObjectPtr &o2, SQObjectPtr &dest);
    template <bool debughookPresent>
    bool Return(SQInteger _arg0, SQInteger _arg1, SQObjectPtr &retval);

    bool ARITH_OP(SQUnsignedInteger op,SQObjectPtr &trg,const SQObjectPtr &o1,const SQObjectPtr &o2);
    bool BW_OP(SQUnsignedInteger op,SQObjectPtr &trg,const SQObjectPtr &o1,const SQObjectPtr &o2);
    bool NEG_OP(SQObjectPtr &trg,const SQObjectPtr &o1);
    bool CMP_OP(CmpOP op, const SQObjectPtr &o1,const SQObjectPtr &o2,SQObjectPtr &res);
    bool CLOSURE_OP(SQObjectPtr &target, SQFunctionProto *func);
    bool CLASS_OP(SQInteger target,SQInteger base);
    //return true if the loop is finished
    static const int FOREACH_NO_MORE_ELEMENTS = 666;
    bool FOREACH_OP(SQObjectPtr &o1,SQObjectPtr &o2,SQObjectPtr &o3,SQObjectPtr &o4,int exitpos,int &jump);
    bool SPREAD_OP(SQObjectPtr &dest,SQObjectPtr &src,SQInteger elementsAfterSpread);
    bool DerefInc(SQInteger op,SQObjectPtr &target, SQObjectPtr &self, SQObjectPtr &key, SQObjectPtr &incr, bool postfix);

#ifndef NO_GARBAGE_COLLECTOR
    void Mark(SQCollectable **chain);
    SQObjectType GetType() {return OT_THREAD;}
#endif
    void Finalize();

    // Every call but a fastcall native enters a frame, thus the frame functions are inline;
    // only a stack growth is out of line
    bool EnterFrame(SQInteger newbase, SQInteger newtop)
    {
        assert(!_infastcall && "fastcall native re-entered the VM");
        if (!ReserveStack(newtop))
            return false;
        if (SQ_UNLIKELY(_callsstacksize == _alloccallsstacksize))
            GrowCallStack();
        CallInfo *nci = &_callsstack[_callsstacksize++];
        nci->_prevstkbase = (SQInt32)(newbase - _stackbase);
        nci->_prevtop = (SQInt32)(_top - _stackbase);
        nci->_etraps = 0;
        nci->_ncalls = 1;
        nci->_generator = NULL;
        nci->_root = SQFalse;
        ci = nci;
        _stackbase = newbase;
        _top = newtop;
        return true;
    }
    // a tail call runs in the frame of its caller; _ncalls counts the return hooks the frame owes
    bool ReuseFrame(SQInteger newbase, SQInteger newtop)
    {
        assert(!_infastcall && "fastcall native re-entered the VM");
        if (!ReserveStack(newtop))
            return false;
        ci->_ncalls++;
        _stackbase = newbase;
        _top = newtop;
        return true;
    }
    // sets the script closure and the result target of the frame that EnterFrame or ReuseFrame made
    void InitScriptFrame(SQClosure *closure, SQInteger target);
    void LeaveFrame();
    bool ReserveStack(SQInteger newtop)
    {
        return SQ_LIKELY(newtop + STACK_GROW_THRESHOLD <= (SQInteger)_stack.size()) || GrowStack(newtop);
    }
    bool GrowStack(SQInteger newtop);
    void GrowCallStack();
    void Release();

    //stack functions for the api
    void Remove(SQInteger n);

    static bool IsFalse(const SQObject &o);

    void Pop() { ValidateThreadAccess(); _stack[--_top].Null(); }
    void Pop(SQInteger n) { ValidateThreadAccess(); for (SQInteger i = 0; i < n; i++) _stack[--_top].Null(); }
    void Push(const SQObjectPtr &o) { ValidateThreadAccess(); _stack[_top++] = o; }
    void Push(SQObjectPtr &&o) { ValidateThreadAccess(); _stack[_top++] = std::move(o); }
    void PushNull() { ValidateThreadAccess(); _stack[_top++].Null(); }
    SQObjectPtr &Top() { return _stack[_top-1]; }
    SQObjectPtr &PopGet() { ValidateThreadAccess(); return _stack[--_top]; }
    SQObjectPtr &GetUp(SQInteger n) { ValidateThreadAccess(); return _stack[_top+n]; }
    SQObjectPtr &GetAt(SQInteger n) { ValidateThreadAccess(); return _stack[n]; }

    #if SQ_CHECK_THREAD >= SQ_CHECK_THREAD_LEVEL_DEEP
    inline void ValidateThreadAccess() {
        assert(!_get_current_thread_id_func || check_thread_access==0 || check_thread_access==_get_current_thread_id_func());
    }
    #else
    inline void ValidateThreadAccess() {}
    #endif

    inline bool CanAccessFromThisThread() {
        #if SQ_CHECK_THREAD >= SQ_CHECK_THREAD_LEVEL_FAST
        if (_nnativecalls && _get_current_thread_id_func)
            return _get_current_thread_id_func() == _current_thread;
        #endif
        return true;
    }

    SQObjectPtrVec _stack;

    SQInteger _top;
    SQInteger _stackbase;
    SQOuter *_openouters;
    SQObjectPtr _roottable;
    SQObjectPtr _lasterror;
    SQObjectPtr _errorhandler;

    bool _debughook;
    bool _infastcall = false;
    SQDEBUGHOOK _debughook_native;
    SQObjectPtr _debughook_closure;
    SQInteger _current_thread;
    SQGETTHREAD _get_current_thread_id_func;
    SQCOMPILELINEHOOK _compile_line_hook;
    SQWATCHDOGHOOK _watchdog_hook;

    SQObjectPtr temp_reg;


    CallInfo* _callsstack;
    SQInteger _callsstacksize;
    SQInteger _alloccallsstacksize;
    sqvector<CallInfo>  _callstackdata;

    ExceptionsTraps _etraps;
    CallInfo *ci;
    SQUserPointer _foreignptr;
    SQInteger _nnativecalls;
    SQInteger _nmetamethodscall;
    SQRELEASEHOOK _releasehook;
    //suspend infos
    SQBool _suspended;
    SQBool _suspended_root;
    SQInteger _suspended_target;
    SQInteger _suspended_traps;

    int64_t check_thread_access = 0;
};

struct AutoDec{
    AutoDec(SQInteger *n) { _n = n; }
    ~AutoDec() { (*_n)--; }
    SQInteger *_n;
};

// A call of one closure with a set number of arguments, prepared once and made many times.
// The checks that depend only on the closure and that number run once, in the constructor.
struct SQPreparedCall
{
    SQPreparedCall(SQVM *v, const SQObjectPtr &closure, SQInteger nargs, SQBool invoke_err_handler);

    // the nargs argument slots of the next call, 'this' first; they lie above the stack top,
    // with no push: the frame of EnterAndExecute starts there and LeaveFrame clears them
    SQObjectPtr *Args() { return _v->_stack._vals + _v->_top; }

    // calls with the arguments written to Args(), and clears them;
    // outres must not be a stack slot, as the call can move the stack
    bool Call(SQObjectPtr &outres)
    {
        // EnterAndExecute runs Execute<false>, which skips the call and line hooks
        if (_plainClosure && !_v->_debughook)
            return EnterAndExecute(outres);
        return CallThroughVM(outres);
    }

private:
    bool EnterAndExecute(SQObjectPtr &outres);
    bool CallThroughVM(SQObjectPtr &outres);
    // clears the arguments, so a refused call leaves no reference above the stack top
    bool Refuse();

    SQVM *_v;
    SQObjectPtr _callee;
    SQInteger _nargs;
    SQBool _invoke_err_handler;
    // takes the arguments as they are: no varargs, no defaults, no generator
    SQClosure *_plainClosure;
};

// Pass ci._ip - 1 for the line of the call instruction.
void sq_get_frame_info(const SQVM::CallInfo &ci, const SQInstruction *ip, SQStackInfos &out);

// Describe a non-string fault value for a diagnostic line: scalars render with
// their value ("integer 42", "float 1.5", "bool true", "null"), everything else
// as "<type>". The string case is the caller's (bare vs quoted differs per surface).
void sq_describe_fault_value(const SQObject &value, char *buf, size_t buf_size);

inline SQObjectPtr &stack_get(HSQUIRRELVM v,SQInteger idx){return ((idx>=0)?(v->GetAt(idx+v->_stackbase-1)):(v->GetUp(idx)));}

#define _ss(_vm_) (_vm_)->_sharedstate

#ifndef NO_GARBAGE_COLLECTOR
#define _opt_ss(_vm_) (_vm_)->_sharedstate
#else
// This change is needed to make use of alloc_ctx
// Without alloc_ctx NULL can be returned
#define _opt_ss(_vm_) (_vm_)->_sharedstate
#endif

#endif //_SQVM_H_
