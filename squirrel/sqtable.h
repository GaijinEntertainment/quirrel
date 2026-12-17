/*  see copyright notice in squirrel.h */
#ifndef _SQTABLE_H_
#define _SQTABLE_H_
/*
* The following code is based on Lua 4.0 (Copyright 1994-2002 Tecgraf, PUC-Rio.)
* http://www.lua.org/copyright.html#4
* http://www.lua.org/source/4.0.1/src_ltable.c.html
*/

#include "sqstring.h"
#include "vartrace.h"

#define hashptr(p)  (SQHash((SQInteger(p) >> 4)))

#define TBL_CLASS_TYPE_MEMBER_BITS 5
#define TBL_CLASS_TYPE_MEMBER_MASK ((1u<<TBL_CLASS_TYPE_MEMBER_BITS)-1)
#define TBL_CLASS_CLASS_MASK ( (~(uint64_t(0))) ^ TBL_CLASS_TYPE_MEMBER_MASK )

inline SQUnsignedInteger32 sq_float_hash32(float v)
{
    SQUnsignedInteger32 i;
    memcpy(&i, &v, 4);
    return i ^ (i >> 23);
}

inline SQUnsignedInteger32 sq_integer_hash32(SQInteger v)
{
    SQUnsignedInteger32 i = (SQUnsignedInteger32)(v ^ (v >> 31));
    i ^= i >> 16;
    i *= 0x45d9f3bu;
    i ^= i >> 16;
    return i;
}

inline SQHash HashObj(const SQObject &key)
{
    switch(sq_type(key)) {
        case OT_STRING:     return _string(key)->_hash;
        case OT_FLOAT:      return (SQHash)(sq_float_hash32(_float(key)));
        case OT_BOOL:       return (SQHash)((SQInteger)_integer(key));
        case OT_INTEGER:    return (SQHash)(sq_integer_hash32(_integer(key)));
        default:            return hashptr(key._unVal.pRefCounted);
    }
}

struct SQTable : public CHAINABLE_OBJ
{
private:
    friend struct SQVM;
    friend struct SQDeduplicateShrinker;
    friend struct SQStreamSerializer;
    struct _HashKey
    {
        static constexpr unsigned FLAGS_SHIFT = 18;
        static constexpr uint32_t FLAGS_MASK = 0xffu << FLAGS_SHIFT;
        static_assert(_RT_OUTER < (1u << FLAGS_SHIFT) && ((OT_FREE_TABLE_SLOT | SQOBJECT_NUMERIC | SQOBJECT_REF_COUNTED) & FLAGS_MASK) == 0);

        uint32_t _typeAndFlags = OT_FREE_TABLE_SLOT;
        uint32_t _link = UINT32_MAX;
        SQObjectValue _unVal;

        _HashKey() { _unVal.raw = 0; }
        _HashKey(const _HashKey &) = delete;
        _HashKey &operator=(const _HashKey &) = delete;
        ~_HashKey() { __Release(_typeAndFlags, _unVal); }

        SQObjectType Type() const { return SQObjectType(_typeAndFlags & ~FLAGS_MASK); }
        bool IsString() const { return (_typeAndFlags & _RT_STRING) != 0; }
        bool IsFree() const { return (_typeAndFlags & OT_FREE_TABLE_SLOT) != 0; }
        SQObject Obj() const { return SQObject{Type(), SQObjectFlags(_typeAndFlags >> FLAGS_SHIFT), _unVal}; }
        void Set(const SQObject &o)
        {
            assert((uint32_t(o._type) & FLAGS_MASK) == 0);
            Set(uint32_t(o._type) | (uint32_t(o._flags) << FLAGS_SHIFT), o._unVal);
        }
        void Set(const _HashKey &key) { Set(key._typeAndFlags, key._unVal); }
        void Set(uint32_t typeAndFlags, SQObjectValue value)
        {
            uint32_t oldType = _typeAndFlags;
            SQObjectValue oldVal = _unVal;
            _typeAndFlags = typeAndFlags;
            _unVal = value;
            __AddRef(_typeAndFlags, _unVal);
            __Release(oldType, oldVal);
        }
        void SetFree()
        {
            SQObjectValue empty;
            empty.raw = 0;
            Set(OT_FREE_TABLE_SLOT, empty);
        }
        void AddFlags(SQObjectFlags flags) { _typeAndFlags |= uint32_t(flags) << FLAGS_SHIFT; }
    };
    struct _HashNode
    {
        SQObjectPtr val;
        _HashKey key;
        VT_DECL_SINGLE;
    };
#if SQ_VAR_TRACE_ENABLED != 1
    static_assert(sizeof(_HashNode) == 2 * sizeof(SQObjectPtr), "a table slot is two objects, the chain link is in the key");
#endif
    _HashNode *_freeSearchTop;
    _HashNode *_nodes;
    uint32_t _numofnodes_minus_one;
    uint32_t _usednodes;
    uint64_t _classTypeId;
    ///////////////////////
    SQTable *CopyNodes();
    void AllocNodes(SQInteger nSize);
    void Rehash(bool force);
    template <typename Key>
    bool Insert(SQHash hash, const Key &key, const SQObjectPtr &val VT_DECL_ARG);
    _HashNode *FindFreeNode();
    void UpdateClassTypeId(const _HashNode *node);
    SQTable(SQSharedState *ss, SQInteger nInitialSize);
    void _ClearNodes();
    inline _HashNode *_NextInChain(const _HashNode *n) const
    {
        return n->key._link == UINT32_MAX ? NULL : &_nodes[n->key._link];
    }
public:
    static SQTable* Create(SQSharedState *ss,SQInteger nInitialSize)
    {
        SQTable *newtable = (SQTable*)SQ_MALLOC(ss->_alloc_ctx, sizeof(SQTable));
        new (newtable) SQTable(ss, nInitialSize);
        return newtable;
    }
    void Finalize();
    SQTable *Clone();
    SQTable *CopyForSpread(SQObjectFlags addedFlags);
    ~SQTable()
    {
        uint32_t cnt = _numofnodes_minus_one + 1;
        _HashNode *__restrict lNodes = _nodes;
        REMOVE_FROM_CHAIN(&_sharedstate->_gc_chain, this);
        for (_HashNode *i = lNodes, *e = i + cnt; i != e; i++)
          i->~_HashNode();
        SQ_FREE(_sharedstate->_alloc_ctx, lNodes, NodesMemSize());
    }
#ifndef NO_GARBAGE_COLLECTOR
    void Mark(SQCollectable **chain);
    SQObjectType GetType() {return OT_TABLE;}
#endif
    inline _HashNode *_GetStr(const SQRawObjectVal key, SQHash hash) const
    {
        _HashNode *n = &_nodes[hash];
        do{
            if(_rawval(n->key) == key && n->key.IsString()){
                return n;
            }
        }while((n = _NextInChain(n)));
        return NULL;
    }
    inline _HashNode *_Get(const SQObject &key, SQHash hash) const
    {
        _HashNode *n = &_nodes[hash];
        do{
            if(_rawval(n->key) == _rawval(key) && n->key.Type() == sq_type(key)){
                return n;
            }
        }while((n = _NextInChain(n)));
        return NULL;
    }
    //for compiler use
    inline bool GetStr(const char* key,SQInteger keylen,SQObjectPtr &val) const
    {
        SQHash hash = _hashstr(key,keylen);
        _HashNode *n = &_nodes[hash & _numofnodes_minus_one];
        _HashNode *res = NULL;
        do{
            if (n->key.IsString() &&
               (keylen == _string(n->key)->_len && strncmp(_stringval(n->key), key, keylen) == 0))
            {
                res = n;
                break;
            }
        }while((n = _NextInChain(n)));
        if (res) {
            val = _realval(res->val);
            return true;
        }
        return false;
    }
    _HashNode *_Get(const SQObjectPtr &key) const;
    bool Get(const SQObjectPtr &key,SQObjectPtr &val) const;
    bool GetStrToInt(const SQObjectPtr &key,uint32_t &val) const;//for class members

    inline _HashNode *GetNodeFromTypeHint(uint64_t hint, const SQObjectPtr &key) const {
        size_t nodeIdx = size_t(hint & TBL_CLASS_TYPE_MEMBER_MASK);
        if (nodeIdx > _numofnodes_minus_one)
            assert(!"Node index is out of range");
        else if (!_nodes[nodeIdx].key.IsString())
            assert(!"Node key is not a string");
        else if (_string(_nodes[nodeIdx].key) != _string(key))
            assert(!"Literal key mismatch");
        else
            return _nodes + nodeIdx;
        return nullptr;
    }

    VT_CODE(VarTrace * GetVarTracePtr(const SQObjectPtr &key));

    void Remove(const SQObjectPtr &key);
    bool Set(const SQObjectPtr &key, const SQObjectPtr &val);
    //returns true if a new slot has been created false if it was already present
    bool NewSlot(const SQObject &key,const SQObjectPtr &val  VT_DECL_ARG_DEF);
    SQInteger Next(bool getweakrefs,const SQObjectPtr &refpos, SQObjectPtr &outkey, SQObjectPtr &outval);
    template <typename F>
    void ForEachSlot(F f) const
    {
        for (uint32_t i = 0; i <= _numofnodes_minus_one; i++)
        {
            const _HashNode &n = _nodes[i];
            if (!n.key.IsFree())
                f(n.key.Obj(), _realval(n.val));
        }
    }

    SQInteger CountUsed(){ return _usednodes;}
    static SQInteger MaxNodes() {
        const unsigned limit = sizeof(size_t) == 4 ? UINT32_MAX / sizeof(_HashNode) : UINT32_MAX;
        return SQInteger(1) << sq_log2(limit);
    }
    SQInteger AllocatedNodes() const { return SQInteger(_numofnodes_minus_one) + 1; }
    size_t NodesMemSize() const { return AllocatedNodes() * sizeof(_HashNode); }
    bool IsBinaryEqual(SQTable *o);
    void Clear(SQBool rehash = SQTrue);
    void Release()
    {
        SQAllocContext ctx = _sharedstate->_alloc_ctx;
        sq_delete(ctx, this, SQTable);
    }

};

#endif //_SQTABLE_H_
