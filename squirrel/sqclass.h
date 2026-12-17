/*  see copyright notice in squirrel.h */
#ifndef _SQCLASS_H_
#define _SQCLASS_H_

#define SLOT_STATUS_OK         0
#define SLOT_STATUS_NO_MATCH   1
#define SLOT_STATUS_ERROR      2

struct SQInstance;

struct SQClassMember {
    SQObjectPtr val;
    void Null() {
        val.Null();
    }
};

typedef sqvector<SQClassMember> SQClassMemberVec;

#define MEMBER_MAX_COUNT_BIT_SHIFT 22
#define MEMBER_TYPE_FIELD (0x01<<MEMBER_MAX_COUNT_BIT_SHIFT)
#define MEMBER_TYPE_METHOD (0x02<<MEMBER_MAX_COUNT_BIT_SHIFT)
#define MEMBER_TYPE_NATIVE_FIELD (0x03<<MEMBER_MAX_COUNT_BIT_SHIFT)
#define MEMBER_KIND_MASK (0x03<<MEMBER_MAX_COUNT_BIT_SHIFT)
#define MEMBER_MAX_COUNT ((1<<MEMBER_MAX_COUNT_BIT_SHIFT)-1)

// NOTE: _isfieldi uses exact comparison, not bitwise AND.
// (0x03 & 0x01) != 0, so bitwise AND would match NATIVE_FIELD as FIELD.
#define _isfieldi(o) (((o)&MEMBER_KIND_MASK) == MEMBER_TYPE_FIELD)
#define _isnativefieldi(o) (((o)&MEMBER_KIND_MASK) == MEMBER_TYPE_NATIVE_FIELD)
#define _member_idxi(o) ((o)&MEMBER_MAX_COUNT)
#define _isfield(o) (_isfieldi(_integer(o)))
#define _isnativefield(o) (_isnativefieldi(_integer(o)))
#define _make_method_idx(i) ((SQInteger)(MEMBER_TYPE_METHOD|(i)))
#define _make_field_idx(i) ((SQInteger)(MEMBER_TYPE_FIELD|(i)))
#define _make_native_field_idx(i) ((SQInteger)(MEMBER_TYPE_NATIVE_FIELD|(i)))
#define _member_idx(o) (_member_idxi(_integer(o)))

// Native field type constants are defined in squirrel.h as SQNFT_FLOAT32..SQNFT_BOOL

struct SQNativeFieldDesc {
    uint16_t offset;    // byte offset in the object that the user pointer points to
    uint8_t type;       // SQNFT_* constant
};

struct SQClass : public CHAINABLE_OBJ
{
    SQClass(SQSharedState *ss, SQClass *base);
public:
    static SQClass* Create(SQVM *v,SQClass *base);
    ~SQClass();
    bool NewSlot(SQSharedState *ss, const SQObjectPtr &key,const SQObjectPtr &val,bool bstatic);
    bool RegisterNativeField(SQSharedState *ss, const SQObjectPtr &key, uint16_t offset, uint8_t type);
    bool Get(const SQObjectPtr &key,SQObjectPtr &val) const {
        if(_members->Get(key,val)) {
            if(_isfield(val)) {
                SQObjectPtr &o = _defaultvalues[_member_idx(val)].val;
                val = _realval(o);
            }
            else if(_isnativefield(val)) {
                val.Null(); // no instance context
            }
            else {
                val = _methods[_member_idx(val)].val;
            }
            return true;
        }
        return false;
    }
    // for compiler use
    bool GetStr(const char *key, int keylen, SQObjectPtr &val) const {
        if(_members->GetStr(key, keylen, val)) {
            if(_isfield(val)) {
                SQObjectPtr &o = _defaultvalues[_member_idx(val)].val;
                val = _realval(o);
            }
            else if(_isnativefield(val)) {
                val.Null(); // no instance context
            }
            else {
                val = _methods[_member_idx(val)].val;
            }
            return true;
        }
        return false;
    }
    bool GetConstructor(SQObjectPtr &ctor)
    {
        if(_constructoridx != -1) {
            ctor = _methods[_constructoridx].val;
            return true;
        }
        return false;
    }
    bool Lock(SQVM *v);
    void Release() {
        if (_hook) { _hook(_thread(_sharedstate->_root_vm),_typetag,0);}
        SQAllocContext ctx = _methods._alloc_ctx;
        sq_delete(ctx, this, SQClass);
    }
    uint64_t lockedTypeId() const {return _lockedTypeId;}

    enum {CLASS_BITS = 40};
    bool isLocked() const {return _lockedTypeId != 0;}
    static uint64_t classTypeFromHint(uint64_t hint)
    {
      return hint&((1ull<<uint64_t(CLASS_BITS)) - 1);
    }
    // not the address: a reused address keeps old hints
    uint64_t newLockedTypeId() {return classTypeFromHint(++_sharedstate->_classTypeIdCounter);}
    void Finalize();
#ifndef NO_GARBAGE_COLLECTOR
    void Mark(SQCollectable ** );
    SQObjectType GetType() {return OT_CLASS;}
#endif
    SQInteger Next(const SQObjectPtr &refpos, SQObjectPtr &outkey, SQObjectPtr &outval);
    SQInstance *CreateInstance(SQVM *v);
    SQTable *_members;
    SQClass *_base;
    SQClassMemberVec _defaultvalues;
    SQClassMemberVec _methods;
    sqvector<SQNativeFieldDesc> _nativefields;
    SQObjectPtr _metamethods[MT_NUM_METHODS];
    SQUserPointer _typetag;
    SQRELEASEHOOK _hook;
    SQMARKHOOK _markhook;   // per-class, inherited from _base (unlike _hook)
    SQInteger _constructoridx;
    SQInteger _udsize;
    uint64_t _lockedTypeId;
    SQUnsignedInteger32 _docstring_id : 24;
    SQUnsignedInteger32 _is_builtin_type : 1;
    SQUnsignedInteger32 _is_final : 1;
    SQObjectType _builtin_type_id;  // only valid if _is_builtin_type is true
};

#define calcinstancesize(_theclass_) \
    (_theclass_->_udsize + sq_aligning(sizeof(SQInstance) +  (sizeof(SQObjectPtr)*(_theclass_->_defaultvalues.size()>0?_theclass_->_defaultvalues.size()-1:0))))

struct SQInstance : public CHAINABLE_OBJ
{
    void Init(SQSharedState *ss);
    SQInstance(SQSharedState *ss, SQClass *c, SQInteger memsize);
    SQInstance(SQSharedState *ss, SQInstance *c, SQInteger memsize);
public:
    static SQInstance* Create(SQSharedState *ss,SQClass *theclass) {

        SQInteger size = calcinstancesize(theclass);
        SQInstance *newinst = (SQInstance *)SQ_MALLOC(ss->_alloc_ctx, size);
        new (newinst) SQInstance(ss, theclass,size);
        return newinst;
    }
    SQInstance *Clone(SQSharedState *ss)
    {
        SQInteger size = calcinstancesize(_class);
        SQInstance *newinst = (SQInstance *)SQ_MALLOC(ss->_alloc_ctx, size);
        new (newinst) SQInstance(ss, this,size);
        return newinst;
    }
    ~SQInstance();

    SQUserPointer InlineUserData() {
        assert(_class->_udsize > 0);
        return (unsigned char *)this + (_memsize - _class->_udsize);
    }

    // A native field lives in the object that the user pointer points to: the inline userdata,
    // or a C++ object of a borrowed instance. With no object, a read gives null and false, and
    // a write fails.
    inline bool GetNativeField(uint32_t fieldIdx, SQObjectPtr &val) const {
        const SQNativeFieldDesc &desc = _class->_nativefields[fieldIdx];
        if (SQ_UNLIKELY(!_userpointer)) {
            val.Null();
            return false;
        }
        const char *p = (const char *)_userpointer + desc.offset;
        switch (desc.type) {
        case SQNFT_FLOAT32: val = SQObjectPtr((SQFloat)*(const float *)p); break;
        case SQNFT_FLOAT64: val = SQObjectPtr((SQFloat)*(const double *)p); break;
        case SQNFT_INT32:   val = SQObjectPtr((SQInteger)*(const int32_t *)p); break;
        case SQNFT_INT64:   val = SQObjectPtr((SQInteger)*(const int64_t *)p); break;
        case SQNFT_BOOL:    val = SQObjectPtr(*(const bool *)p); break;
        }
        return true;
    }

    inline bool SetNativeField(uint32_t fieldIdx, const SQObjectPtr &val) {
        const SQNativeFieldDesc &desc = _class->_nativefields[fieldIdx];
        if (SQ_UNLIKELY(!_userpointer))
            return false;
        char *p = (char *)_userpointer + desc.offset;
        SQObjectType vt = sq_type(val);
        switch (desc.type) {
        case SQNFT_FLOAT32:
            if (vt == OT_FLOAT) *(float *)p = (float)_float(val);
            else if (vt == OT_INTEGER) *(float *)p = (float)_integer(val);
            else return false;
            break;
        case SQNFT_FLOAT64:
            if (vt == OT_FLOAT) *(double *)p = (double)_float(val);
            else if (vt == OT_INTEGER) *(double *)p = (double)_integer(val);
            else return false;
            break;
        case SQNFT_INT32:
            if (vt == OT_INTEGER) *(int32_t *)p = (int32_t)_integer(val);
            else if (vt == OT_FLOAT) *(int32_t *)p = (int32_t)_float(val);
            else return false;
            break;
        case SQNFT_INT64:
            if (vt == OT_INTEGER) *(int64_t *)p = (int64_t)_integer(val);
            else if (vt == OT_FLOAT) *(int64_t *)p = (int64_t)_float(val);
            else return false;
            break;
        case SQNFT_BOOL:
            if (vt == OT_BOOL || vt == OT_INTEGER) *(bool *)p = _integer(val) != 0;
            else return false;
            break;
        }
        return true;
    }

    const char *NativeFieldSetError() const {
        return _userpointer ? "type mismatch in native field assignment"
                            : "native field assignment on an instance with no native object";
    }

    static const char *NativeFieldGetError() {
        return "native field read on an instance with no native object";
    }

    // False only for a native field with no native object
    inline bool GetMember(uint32_t idx, SQObjectPtr &val) const {
        uint32_t kind = idx & MEMBER_KIND_MASK;
        if (kind == MEMBER_TYPE_FIELD)
            val = _realval(_values[_member_idxi(idx)]);
        else if (kind == MEMBER_TYPE_NATIVE_FIELD)
            return GetNativeField(_member_idxi(idx), val);
        else
            val = _class->_methods[_member_idxi(idx)].val;
        return true;
    }
    // True when the member exists; a native field with no native object reads null here
    bool Get(const SQObjectPtr &key,SQObjectPtr &val) const {
        if(_class->_members->Get(key,val)) {
            GetMember(_integer(val), val);
            return true;
        }
        return false;
    }
    void SetMemberField(uint32_t idx, const SQObjectPtr &val) {
        _values[_member_idxi(idx)] = val;
    }
    SQInteger Set(const SQObjectPtr &key,const SQObjectPtr &val) {
        SQObjectPtr idx;
        if(_class->_members->Get(key,idx)) {
            if (_isfield(idx)) {
                SetMemberField(_integer(idx), val);
                return SLOT_STATUS_OK;
            }
            if (_isnativefield(idx)) {
                return SetNativeField(_member_idx(idx), val)
                    ?  SLOT_STATUS_OK : SLOT_STATUS_ERROR;
            }
        }
        return SLOT_STATUS_NO_MATCH;
    }
    void Release() {
        _uiRef++;
        if (_hook) { _hook(_thread(_sharedstate->_root_vm),_userpointer,0);}
        _uiRef--;
        if(_uiRef > 0) return;
        SQInteger size = _memsize;
        SQAllocContext ctx = _sharedstate->_alloc_ctx;
        this->~SQInstance();
        SQ_FREE(ctx, this, size);
    }
    void Finalize();
#ifndef NO_GARBAGE_COLLECTOR
    void Mark(SQCollectable ** );
    SQObjectType GetType() {return OT_INSTANCE;}
#endif
    bool InstanceOf(const SQClass *trg) const;
    bool GetMetaMethod(SQMetaMethod mm,SQObjectPtr &res);

    SQClass *_class;
    SQUserPointer _userpointer;
    SQRELEASEHOOK _hook;
    SQInteger _memsize;
    SQObjectPtr _values[1];
};

#endif //_SQCLASS_H_
