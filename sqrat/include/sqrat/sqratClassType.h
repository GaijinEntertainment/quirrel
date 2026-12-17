// Sqrat: altered version by Gaijin Games KFT
// SqratClassType: Type Translators
//

//
// Copyright (c) 2009 Brandon Jones
//
// This software is provided 'as-is', without any express or implied
// warranty. In no event will the authors be held liable for any damages
// arising from the use of this software.
//
// Permission is granted to anyone to use this software for any purpose,
// including commercial applications, and to alter it and redistribute it
// freely, subject to the following restrictions:
//
//    1. The origin of this software must not be misrepresented; you must not
//    claim that you wrote the original software. If you use this software
//    in a product, an acknowledgment in the product documentation would be
//    appreciated but is not required.
//
//    2. Altered source versions must be plainly marked as such, and must not be
//    misrepresented as being the original software.
//
//    3. This notice may not be removed or altered from any source
//    distribution.
//

#pragma once
#if !defined(_SQRAT_CLASSTYPE_H_)
#define _SQRAT_CLASSTYPE_H_

#include <squirrel.h>
#include "sqratUtil.h"

namespace Sqrat
{

// The copy function for a class
typedef SQInteger (*COPYFUNC)(HSQUIRRELVM, SQInteger, const void*);


// VM-independent type identity. Static storage, one per C++ type, lives forever.
// Used as SQClass::_typetag. Carries the inheritance chain and cast function.
struct TypeTagBase {
    TypeTagBase* base = nullptr;
    SQUserPointer (*castToBase)(SQUserPointer) = nullptr;
    const char* className = nullptr; // set once during first registration
    bool hasDerived = false;

    // Tells a Sqrat TypeTag from a tag of another library, for code that reads the tag of a class
    // it does not know. Entries are added at registration and never removed.
    static hash_set<TypeTagBase*>& allTypeTags() {
        static hash_set<TypeTagBase*> s; //-V1096
        return s;
    }
    static bool isSqratTypeTag(const void* tag) {
        return tag && allTypeTags().count(
            const_cast<TypeTagBase*>(static_cast<const TypeTagBase*>(tag)));
    }
};

template<class C>
struct TypeTag : TypeTagBase {
    static TypeTag instance;
    static TypeTag* get() { return &instance; }
};
template<class C> TypeTag<C> TypeTag<C>::instance;


// Per-VM, per-type class data. Stored as userpointer in the VM registry.
// Only accessed on cold paths (Push, class registration, instance tracking).
// owned: Sqrat deletes the object on release. Not told by the release hook: the linker may give the
// owned and the borrowed hook one address when deleting the object does nothing.
struct InstanceEntry {
    HSQOBJECT obj;
    bool owned;
};
using InstancesMap = class_hash_map<void*, InstanceEntry>;

template<class C>
struct ClassData {
    HSQOBJECT classObj;
    HSQOBJECT getTable;
    HSQOBJECT setTable;
    COPYFUNC copyFunc = nullptr;
    string className;
    InstancesMap* instances = nullptr;

    // Static class name, set once during first registration. Same for all VMs.
    static string staticClassName;

    ClassData() {
        sq_resetobject(&classObj);
        sq_resetobject(&getTable);
        sq_resetobject(&setTable);
    }

    ~ClassData() {
        delete instances;
    }
};

template<class C> string ClassData<C>::staticClassName;


// Cleanup sentinel -- one per VM, deletes all ClassData entries on VM close.
// Stored as a userdata in the registry so its release hook fires during sq_close.
struct SqratCleanup {
    struct Entry {
        void* ptr;
        void (*deleter)(void*);
    };
    SQRAT_STD::vector<Entry> entries;

    static SQUserPointer key() {
        static int k = 0; //-V1096
        return &k;
    }

    template<class C>
    void add(ClassData<C>* cd) {
        entries.push_back({cd, [](void* p) { delete static_cast<ClassData<C>*>(p); }});
    }

    static SQInteger release(HSQUIRRELVM, SQUserPointer ptr, SQInteger) {
        SqratCleanup** pSelf = reinterpret_cast<SqratCleanup**>(ptr);
        SqratCleanup* self = *pSelf;
        for (auto& e : self->entries)
            e.deleter(e.ptr);
        delete self;
        return 0;
    }

    static SqratCleanup* getOrCreate(HSQUIRRELVM vm) {
        // Look up existing sentinel in registry
        HSQOBJECT registry;
        sq_getregistrytableobj(vm, &registry);

        HSQOBJECT sentinelKey;
        sq_obj_setuserpointer(sentinelKey, key());

        HSQOBJECT result;
        if (SQ_SUCCEEDED(sq_obj_get(vm, &registry, &sentinelKey, &result, true))) {
            SqratCleanup** pp;
            sq_obj_getuserdata(&result, (SQUserPointer*)&pp, nullptr);
            SqratCleanup *ret = *pp;
            sq_poptop(vm);
            return ret;
        }

        // Create new sentinel
        sq_pushregistrytable(vm);
        sq_pushuserpointer(vm, key());
        SqratCleanup** pp = reinterpret_cast<SqratCleanup**>(sq_newuserdata(vm, sizeof(SqratCleanup*)));
        *pp = new SqratCleanup();
        sq_setreleasehook(vm, -1, &SqratCleanup::release);
        sq_rawset(vm, -3);
        sq_pop(vm, 1);
        return *pp;
    }
};


// Iterative cast walk using TypeTagBase inheritance chain
inline SQUserPointer CastToTarget(SQUserPointer ptr, TypeTagBase* actual, TypeTagBase* target) {
    while (actual != target) {
        if (!actual || !actual->castToBase)
            return nullptr;
        ptr = actual->castToBase(ptr);
        actual = actual->base;
    }
    return ptr;
}


// The release hook of a detached instance: C++ freed its native object, so nothing is left to release
inline SQInteger DetachedHook(HSQUIRRELVM, SQUserPointer, SQInteger) {
    // NoObjectError compares this address: the read of an own static keeps ICF from folding it
    static volatile char unique;
    (void)unique;
    return 0;
}


// Internal helper class for managing classes
template<class C>
class ClassType {

public:
    // Registry lookup for per-VM ClassData. Uses TypeTag address as key.
    // Only needed on cold paths (Push, class registration, tracking).
    static inline ClassData<C>* getClassData(HSQUIRRELVM vm) {
        HSQOBJECT registry;
        sq_getregistrytableobj(vm, &registry);

        HSQOBJECT key;
        sq_obj_setuserpointer(key, TypeTag<C>::get());

        HSQOBJECT result;
        if (SQ_FAILED(sq_obj_get(vm, &registry, &key, &result, true)))
            return nullptr;

        ClassData<C> *ret = static_cast<ClassData<C>*>(sq_obj_userpointer(result));
        sq_poptop(vm);
        return ret;
    }

    static inline bool hasClassData(HSQUIRRELVM vm) {
        return getClassData(vm) != nullptr;
    }

    static inline const string& ClassName() {
        return ClassData<C>::staticClassName;
    }

    static inline const string& ClassName(HSQUIRRELVM vm) {
        ClassData<C>* cd = getClassData(vm);
        SQRAT_ASSERT(cd);
        return cd->className; //-V522
    }

    static inline COPYFUNC CopyFunc(HSQUIRRELVM vm) {
        ClassData<C>* cd = getClassData(vm);
        SQRAT_ASSERT(cd);
        return cd->copyFunc; //-V522
    }

    static bool IsObjectOfClass(const HSQOBJECT *obj) {
        return IsClassInstance(*obj);
    }

    // Release hooks.
    // During sq_close's GC chain walk, vm can be nullptr (_root_vm is already
    // nulled) and ClassData is already deleted, so map erase is skipped.

    // Owned: Sqrat created this object, delete it on release.
    static SQInteger ReleaseOwned(HSQUIRRELVM vm, SQUserPointer ptr, SQInteger) {
        if (vm) {
            ClassData<C>* cd = getClassData(vm);
            if (cd && cd->instances)
                cd->instances->erase(static_cast<C*>(ptr));
        }
        delete static_cast<C*>(ptr);
        return 0;
    }

    // Borrowed: C++ owns this object, just remove from map on release.
    static SQInteger ReleaseBorrowed(HSQUIRRELVM vm, SQUserPointer ptr, SQInteger) {
        if (vm) {
            ClassData<C>* cd = getClassData(vm);
            if (cd && cd->instances)
                cd->instances->erase(static_cast<C*>(ptr));
        }
        return 0;
    }

    // Inline: object lives inside SQInstance memory, just destruct.
    static SQInteger DestructInline(HSQUIRRELVM, SQUserPointer ptr, SQInteger) {
        SQRAT_STD::destroy_at(static_cast<C*>(ptr));
        return 0;
    }

    template <typename T>
    static bool PushNativeInstance(HSQUIRRELVM vm, T *arg) {
        if (!arg) {
            sq_pushnull(vm);
            return true;
        }

        ClassData<C>* cd = getClassData(vm);
        SQRAT_ASSERT(cd); // class must be registered for this VM
        if (!cd)
            return false;

        C *ptr = static_cast<C *>(arg);

        // Dedup: if this pointer is already known (owned or borrowed),
        // return the existing Quirrel instance. Prevents creating a
        // borrowed duplicate of an owned instance (which would dangle
        // after the release of the owned original deletes it).
        if (!cd->instances)
            cd->instances = new InstancesMap();
        auto it = cd->instances->find(ptr);
        if (it != cd->instances->end()) {
            sq_pushobject(vm, it->second.obj);
            return true;
        }

        sq_pushobject(vm, cd->classObj);
        if (SQ_FAILED(sq_createinstance(vm, -1))) {
            SQRAT_ASSERT(!"Failed to create class instance");
            sq_pop(vm, 1);
            return false;
        }
        sq_remove(vm, -2);
        SQRAT_VERIFY(SQ_SUCCEEDED(sq_setinstanceup(vm, -1, ptr)));
        sq_setreleasehook(vm, -1, &ReleaseBorrowed);
        InstanceEntry &entry = (*cd->instances)[ptr];
        SQRAT_VERIFY(SQ_SUCCEEDED(sq_getstackobj(vm, -1, &entry.obj)));
        entry.owned = false;
        return true;
    }

    static bool PushInstanceCopy(HSQUIRRELVM vm, const C& value) {
        ClassData<C>* cd = getClassData(vm);
        SQRAT_ASSERT(cd); // class must be registered for this VM
        if (!cd)
            return false;

        sq_pushobject(vm, cd->classObj);
        if (SQ_FAILED(sq_createinstance(vm, -1))) {
            SQRAT_ASSERT(!"Failed to create class instance");
            sq_pop(vm, 1);
            return false;
        }
        sq_remove(vm, -2);

        [[maybe_unused]] SQRESULT result = cd->copyFunc(vm, -1, &value);
        SQRAT_ASSERT(SQ_SUCCEEDED(result));
        return true;
    }

    static C* GetInstance(HSQUIRRELVM vm, SQInteger idx, bool nullAllowed = false) {
        HSQOBJECT o;
        sq_getstackobj(vm, idx, &o);
        if (nullAllowed && sq_type(o) == OT_NULL)
            return nullptr;

        C* ptr = GetInstanceFromObj(o);
        if (!ptr) {
            // The VM error is for natives that return SQ_ERROR on null
            string msg = InstanceError(vm, idx);
            SQRAT_ASSERTF(0, msg.c_str());
            sq_throwerror(vm, msg.c_str());
        }
        return ptr;
    }


    // Stackless instance extraction from HSQOBJECT.
    // Returns nullptr on null/failure (no asserts -- callers report errors).
    static C* GetInstanceFromObj(const HSQOBJECT &o) {
        if (sq_type(o) == OT_NULL)
            return nullptr;

        SQUserPointer ptr = nullptr;
        if (SQ_FAILED(sq_obj_getinstanceup(&o, &ptr, TypeTag<C>::get())))
            return nullptr;

        if (!ptr)
            return nullptr;  // no native object

        if (TypeTag<C>::get()->hasDerived) {
            TypeTagBase *actualTag = nullptr;
            sq_getobjtypetag(&o, (SQUserPointer *)&actualTag);
            if (actualTag != TypeTag<C>::get()) {
                ptr = CastToTarget(ptr, actualTag, TypeTag<C>::get());
                SQRAT_ASSERT(ptr);
            }
        }

        return static_cast<C *>(ptr);
    }


    static void SetManagedInstance(HSQUIRRELVM vm, SQInteger idx, C* ptr) {
        sq_setinstanceup(vm, idx, ptr);
        sq_setreleasehook(vm, idx, &ReleaseOwned);
        if (!ptr)
            return;
        HSQOBJECT self;
        SQRAT_VERIFY(SQ_SUCCEEDED(sq_getstackobj(vm, idx, &self)));
        ClassData<C>* cd = getClassData(vm);
        SQRAT_ASSERT(cd);
        if (!cd->instances) //-V522
            cd->instances = new InstancesMap();
        auto it = cd->instances->find(ptr); //-V522
        if (it != cd->instances->end() && sq_obj_refcounted(it->second.obj) != sq_obj_refcounted(self)) {
            SQRAT_ASSERT(!it->second.owned);
            DetachObject(vm, it->second.obj);
        }
        (*cd->instances)[ptr] = {self, true};
    }


    // For SquirrelCtors: allocate instance data, preferring inline if available.
    // Returns a default-constructed C*. Caller overwrites contents as needed.
    // Inline path: DestructInline hook, no map. Heap path: ReleaseOwned hook, map.
    static C* AllocInstanceData(HSQUIRRELVM vm, SQInteger idx) {
        if constexpr (sizeof(C) <= 256 && alignof(C) <= SQ_ALIGNMENT) {
            C* ptr = static_cast<C*>(sq_getinlineuserdata(vm, idx));
            if (ptr) {
                Sqrat::construct_at(ptr);
                sq_setinstanceup(vm, idx, ptr);
                sq_setreleasehook(vm, idx, &DestructInline);
                return ptr;
            }
        }
        C* ptr = new C;
        SetManagedInstance(vm, idx, ptr);
        return ptr;
    }


    // An instance of C or of a class derived from C (also a script class: it inherits the type tag)
    // that has its native object
    static bool IsClassInstance(const HSQOBJECT &ho) {
        SQUserPointer ptr = nullptr;
        return sq_type(ho) == OT_INSTANCE && SQ_SUCCEEDED(sq_obj_getinstanceup(&ho, &ptr, TypeTag<C>::get())) && ptr;
    }

    // An instance of C or of a class derived from C that has no native object: its constructor did
    // not run, or it is detached
    static bool HasNoObject(HSQUIRRELVM vm, SQInteger idx) {
        HSQOBJECT o;
        sq_getstackobj(vm, idx, &o);
        SQUserPointer ptr = nullptr;
        return sq_type(o) == OT_INSTANCE && SQ_SUCCEEDED(sq_obj_getinstanceup(&o, &ptr, TypeTag<C>::get())) && !ptr;
    }

    // An instance with no native object whose native class is C itself (a script subclass has the
    // type tag of C), so a constructor of C can make the object. Not an instance of a native class
    // derived from C: its methods need an object of that class.
    static bool CanConstruct(HSQUIRRELVM vm, SQInteger idx) {
        HSQOBJECT o;
        sq_getstackobj(vm, idx, &o);
        SQUserPointer tag = nullptr;
        return HasNoObject(vm, idx) && SQ_SUCCEEDED(sq_getobjtypetag(&o, &tag)) && tag == TypeTag<C>::get();
    }

    // Empty unless the value at idx is an instance of C with no native object
    static string NoObjectError(HSQUIRRELVM vm, SQInteger idx) {
        if (!HasNoObject(vm, idx))
            return string();
        if (sq_getreleasehook(vm, idx) == &DetachedHook)
            return string("detached ") + ClassName() + " instance: its native object was freed";
        return string("unconstructed ") + ClassName() +
            " instance (call Parent.constructor.call(this) in the constructor of a Quirrel class that extends a native class)";
    }

    static string InstanceError(HSQUIRRELVM vm, SQInteger idx) {
        string err = NoObjectError(vm, idx);
        return err.empty() ? FormatTypeError(vm, idx, ClassName().c_str()) : err;
    }

    // For a constructor whose this is not an instance of C with no native object
    static SQInteger ThrowCannotConstruct(HSQUIRRELVM vm, SQInteger idx) {
        if (IsClassInstance(vm, idx))
            return sqstd_throwerrorf(vm, "%s instance is constructed already", ClassName().c_str());
        return sq_throwerror(vm, FormatTypeError(vm, idx, ClassName().c_str()).c_str());
    }

    // For C++ code that frees an object a script may still hold: the instance stays, and each use
    // that needs the native object raises an error. Call it on the thread that runs vm.
    static void Detach(HSQUIRRELVM vm, C* ptr) {
        ClassData<C>* cd = getClassData(vm);
        if (!cd || !cd->instances)
            return;
        auto it = cd->instances->find(ptr);
        if (it == cd->instances->end())
            return;
        SQRAT_ASSERTF(!it->second.owned, "%s: Detach of an object that a script owns", ClassName().c_str());
        if (!it->second.owned) {
            DetachObject(vm, it->second.obj);
            cd->instances->erase(it);
        }
    }

    // Detach of every borrowed instance of C, for a C++ pool that is freed at once
    static void DetachAll(HSQUIRRELVM vm) {
        ClassData<C>* cd = getClassData(vm);
        if (!cd || !cd->instances)
            return;
        for (auto it = cd->instances->begin(); it != cd->instances->end();) {
            if (it->second.owned) {
                ++it;
                continue;
            }
            DetachObject(vm, it->second.obj);
            it = cd->instances->erase(it);
        }
    }

    static bool IsClassInstance(HSQUIRRELVM vm, SQInteger idx) {
        HSQOBJECT ho;
        sq_getstackobj(vm, idx, &ho);
        return IsClassInstance(ho);
    }

    static SQInteger ToString(HSQUIRRELVM vm) {
        HSQOBJECT ho;
        sq_getstackobj(vm, 1, &ho);
        char buf[256];
        int l = snprintf(buf, sizeof(buf), "%s (%p)", ClassName().c_str(), (void *)sq_obj_refcounted(ho));
        if (l >= (int)sizeof(buf))
            l = (int)sizeof(buf) - 1;
        sq_pushstring(vm, buf, l);
        return 1;
    }


    // Store ClassData in registry as userpointer, keyed by TypeTag address
    static void setClassData(HSQUIRRELVM vm, ClassData<C>* cd) {
        sq_pushregistrytable(vm);
        sq_pushuserpointer(vm, TypeTag<C>::get());
        sq_pushuserpointer(vm, cd);
        sq_rawset(vm, -3);
        sq_pop(vm, 1);
    }

private:
    static void DetachObject(HSQUIRRELVM vm, const HSQOBJECT &obj) {
        sq_pushobject(vm, obj);
        sq_setreleasehook(vm, -1, &DetachedHook);
        sq_setinstanceup(vm, -1, nullptr);
        sq_poptop(vm);
    }
};

}

#endif
