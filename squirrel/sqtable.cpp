/*
see copyright notice in squirrel.h
*/
#include "sqpcheader.h"
#include "sqvm.h"
#include "sqtable.h"
#include "sqfuncproto.h"
#include "sqclosure.h"
#include <assert.h>

#define MINPOWER2 1

#define CLASS_TYPE_HASH_INIT    14695981039346656037ul
#define CLASS_TYPE_HASH_PRIME   1099511628211ul


static inline uint64_t class_type_hash_update_1(uint64_t hashval, uint8_t x) {
    return (hashval ^ x) * CLASS_TYPE_HASH_PRIME;
}

static inline uint64_t class_type_hash_update_4(uint64_t hashval, uint32_t x) {
    // Unrolled FNV1
    const uint8_t *bytes = (const uint8_t *)&x;
    hashval = (hashval ^ bytes[0]) * CLASS_TYPE_HASH_PRIME;
    hashval = (hashval ^ bytes[1]) * CLASS_TYPE_HASH_PRIME;
    hashval = (hashval ^ bytes[2]) * CLASS_TYPE_HASH_PRIME;
    hashval = (hashval ^ bytes[3]) * CLASS_TYPE_HASH_PRIME;
    return hashval;
}


SQTable::SQTable(SQSharedState *ss,SQInteger nInitialSize)
    : _classTypeId(0)
{
    INIT_CHAIN();
    if (nInitialSize > MaxNodes())
        nInitialSize = 0;
    SQInteger pow2size=MINPOWER2;
    while(nInitialSize>pow2size)pow2size=pow2size<<1;
    AllocNodes(pow2size);
    _usednodes = 0;
    ADD_TO_CHAIN(&_sharedstate->_gc_chain,this);
}

void SQTable::Remove(const SQObjectPtr &key)
{
    _HashNode *n = _Get(key);
    if (n) {
        n->val.Null();
        n->key.SetFree();
        VT_CLEAR_SINGLE(n);
        _usednodes--;
        Rehash(false);
        _classTypeId = 0;
    }
}

void SQTable::AllocNodes(SQInteger nSize)
{
    assert((nSize & (nSize-1)) == 0); // pow2
    if (nSize > MaxNodes())
        abort();
    _HashNode *nodes=(_HashNode *)SQ_MALLOC(_sharedstate->_alloc_ctx, sizeof(_HashNode)*nSize);
    _numofnodes_minus_one=(uint32_t)(nSize-1);
    _nodes=nodes;
    _freeSearchTop = _nodes + AllocatedNodes();
    for (_HashNode *i = nodes, *e = i + nSize; i != e; i++)
        new (i) _HashNode;
}

void SQTable::Rehash(bool force)
{
    const SQInteger oldsize = AllocatedNodes();
    _HashNode *nold=_nodes;
    if (force)
        AllocNodes(CountUsed() >= oldsize - oldsize/4 ? oldsize*2 : oldsize);
    else if (CountUsed() < oldsize/4)
        AllocNodes(oldsize/2);
    else
        return;
    _usednodes = 0;
    for (SQInteger i=0; i<oldsize; i++) {
        _HashNode *old = nold+i;
        if (!old->key.IsFree())
            Insert(HashObj(old->key.Obj()), old->key, old->val VT_REF(old));
    }
    for(SQInteger k=0;k<oldsize;k++)
        nold[k].~_HashNode();
    SQ_FREE(_sharedstate->_alloc_ctx, nold, oldsize*sizeof(_HashNode));
}

SQTable *SQTable::Clone()
{
    return CopyNodes();
}

SQTable *SQTable::CopyForSpread(SQObjectFlags addedFlags)
{
    SQTable *nt = CopyNodes();
    _HashNode *dst = nt->_nodes;
    for (_HashNode *dstE = dst + nt->_numofnodes_minus_one + 1; dst != dstE; dst++) {
        if (dst->key.IsFree())
            continue;
        if (sq_type(dst->val) == OT_WEAKREF)
            dst->val = _realval(dst->val);
        if (addedFlags) {
            dst->key.AddFlags(addedFlags);
            dst->val._flags |= addedFlags;
        }
    }
    return nt;
}

SQTable *SQTable::CopyNodes()
{
    const uint32_t cnt = _numofnodes_minus_one+1;
    SQTable *__restrict nt=Create(_opt_ss(this), cnt);
    _HashNode *__restrict src = _nodes;
    _HashNode *__restrict dst = nt->_nodes;
    for(_HashNode *__restrict srcE=src + cnt; src != srcE; src++, dst++) {
        dst->key.Set(src->key);
        dst->key._link = src->key._link;
        dst->val = src->val;
        VT_COPY_SINGLE(src, dst);
        VT_TRACE_SINGLE(dst, _ss(this)->_root_vm);
    }
    assert(_freeSearchTop >= _nodes);
    assert(_freeSearchTop != NULL);
    nt->_freeSearchTop = nt->_nodes + (_freeSearchTop - _nodes);
    nt->_usednodes = _usednodes;
    nt->_classTypeId = _classTypeId;
    return nt;
}

SQTable::_HashNode *SQTable::_Get(const SQObjectPtr &key) const
{
    if (sq_type(key) == OT_STRING)
        return _GetStr(_rawval(key), _string(key)->_hash & _numofnodes_minus_one);
    else
        return _Get(key, HashObj(key) & _numofnodes_minus_one);
}

bool SQTable::Get(const SQObjectPtr &key,SQObjectPtr &val) const
{
    const _HashNode *n = _Get(key);
    if (n) {
        val = _realval(n->val);
        return true;
    }
    return false;
}

bool SQTable::GetStrToInt(const SQObjectPtr &key,uint32_t &val) const//for class members
{
    assert(sq_type(key) == OT_STRING);
    const _HashNode *n = _GetStr(_rawval(key), _string(key)->_hash & _numofnodes_minus_one);
    if (!n)
      return false;
    assert(sq_type(n->val) == OT_INTEGER);
    val = _integer(n->val);
    return true;
}

#if SQ_VAR_TRACE_ENABLED == 1
VarTrace * SQTable::GetVarTracePtr(const SQObjectPtr &key)
{
  _HashNode *n = _Get(key, HashObj(key) & _numofnodes_minus_one);
  if (n)
    return &(n->varTrace);
  else
    return NULL;
}
#endif


SQTable::_HashNode *SQTable::FindFreeNode()
{
    while (_freeSearchTop > _nodes) {
        --_freeSearchTop;
        if (_freeSearchTop->key.IsFree() && _freeSearchTop->key._link == UINT32_MAX)
            return _freeSearchTop;
    }
    return NULL;
}

void SQTable::UpdateClassTypeId(const _HashNode *node)
{
    if (node->key.IsString() && (_numofnodes_minus_one < (1<<TBL_CLASS_TYPE_MEMBER_BITS))) {
        if (_classTypeId != 0 || _usednodes==0) {
            uint8_t insertPos = node - _nodes;
            _classTypeId = class_type_hash_update_1(_classTypeId ? _classTypeId : CLASS_TYPE_HASH_INIT, insertPos);

            uint32_t strIdBits = uint32_t( (uintptr_t(_string(node->key)) >> 3) & 0xFFFFFFFF );
            _classTypeId = class_type_hash_update_4(_classTypeId, strIdBits);
        }
    } else {
        _classTypeId = 0;
    }
}

bool SQTable::NewSlot(const SQObject &__restrict key,const SQObjectPtr &__restrict val  VT_DECL_ARG)
{
    const SQHash hash = HashObj(key);
    if (_HashNode *n = _Get(key, hash & _numofnodes_minus_one)) {
        n->val = val;
        VT_CODE(if (var_trace_arg) n->varTrace = *var_trace_arg);
        VT_TRACE_SINGLE(n, _ss(this)->_root_vm);
        return false;
    }
    return Insert(hash, key, val VT_CODE(VT_COMMA var_trace_arg));
}

template <typename Key>
bool SQTable::Insert(SQHash hash, const Key &key, const SQObjectPtr &__restrict val VT_DECL_ARG)
{
    _HashNode *mp = &_nodes[hash & _numofnodes_minus_one];

    if (!mp->key.IsFree()) {
        _HashNode *n = FindFreeNode();
        if (!n) {
            Rehash(true);
            return Insert(hash, key, val VT_CODE(VT_COMMA var_trace_arg));
        }
        _HashNode *home = &_nodes[HashObj(mp->key.Obj()) & _numofnodes_minus_one];
        const uint32_t freeIndex = uint32_t(n - _nodes);
        n->key._link = mp->key._link;
        if (mp > n && home != mp) {
            _HashNode *prev = home;
            while (_NextInChain(prev) != mp) {
                prev = _NextInChain(prev);
                assert(prev);
            }
            prev->key._link = freeIndex;
            n->key.Set(mp->key);
            n->val = mp->val;
            VT_COPY_SINGLE(mp, n);
            mp->val.Null();
            VT_CLEAR_SINGLE(mp);
            mp->key._link = UINT32_MAX;
        }
        else{
            mp->key._link = freeIndex;
            mp = n;
        }
    }
    mp->key.Set(key);
    mp->val = val;
    VT_CODE(if (var_trace_arg) mp->varTrace = *var_trace_arg);

    VT_TRACE_SINGLE(mp, _ss(this)->_root_vm);
    UpdateClassTypeId(mp);
    ++_usednodes;
    return true;
}

SQInteger SQTable::Next(bool getweakrefs,const SQObjectPtr &__restrict refpos, SQObjectPtr &__restrict outkey, SQObjectPtr &__restrict outval)
{
    uint32_t idx = (uint32_t)TranslateIndex(refpos);
    while (idx <= _numofnodes_minus_one) {
#if SQ_RANDOMIZE_FOREACH
        uint32_t randomizedIdx = (idx ^ _ss(this)->table_iter_seed) & _numofnodes_minus_one;
#else
        uint32_t randomizedIdx = idx;
#endif
        if(!_nodes[randomizedIdx].key.IsFree()) {
            //first found
            _HashNode &n = _nodes[randomizedIdx];
            outkey = n.key.Obj();
            outval = getweakrefs?(SQObject)n.val:_realval(n.val);
            //return idx for the next iteration
            return ++idx;
        }
        ++idx;
    }
    //nothing to iterate anymore
    return -1;
}


bool SQTable::Set(const SQObjectPtr &key, const SQObjectPtr &val)
{
    _HashNode *n = _Get(key);
    if (n) {
        n->val = val;
        VT_TRACE_SINGLE(n, _ss(this)->_root_vm);
        return true;
    }
    return false;
}

void SQTable::_ClearNodes()
{
    for (_HashNode *__restrict i = _nodes, *e = i + _numofnodes_minus_one; i <= e; i++) {
      i->key.SetFree();
      i->val.Null();
      i->key._link = UINT32_MAX;
      VT_CLEAR_SINGLE(i);
    }
}

void SQTable::Finalize()
{
    _ClearNodes();
}

void SQTable::Clear(SQBool rehash)
{
    _ClearNodes();
    _usednodes = 0;
    _classTypeId = 0;
    _freeSearchTop = _nodes + AllocatedNodes();
    if (rehash)
        Rehash(false);
}

bool SQTable::IsBinaryEqual(SQTable *o)
{
    if (o->_usednodes != _usednodes || o->_classTypeId != _classTypeId || o->_numofnodes_minus_one != _numofnodes_minus_one)
        return false;
    if (o == this)
        return true;
    if (o->_usednodes == 0)
        return true;

    for (uint32_t i = 0; i <= _numofnodes_minus_one; ++i) {
        const _HashNode &a = _nodes[i], &b = o->_nodes[i];
        if (a.key._typeAndFlags != b.key._typeAndFlags || a.key._link != b.key._link || _rawval(a.key) != _rawval(b.key) ||
            !a.val.IsBinaryEqual(b.val))
            return false;
        VT_CODE(if (!a.key.IsFree() && !a.varTrace.IsBinaryEqual(b.varTrace)) return false;)
    }
    return true;
}
