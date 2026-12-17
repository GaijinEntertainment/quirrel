// Sqrat: altered version by Gaijin Games KFT
// SqratAllocator: Custom Class Allocation/Deallocation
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
//  1. The origin of this software must not be misrepresented; you must not
//  claim that you wrote the original software. If you use this software
//  in a product, an acknowledgment in the product documentation would be
//  appreciated but is not required.
//
//  2. Altered source versions must be plainly marked as such, and must not be
//  misrepresented as being the original software.
//
//  3. This notice may not be removed or altered from any source
//  distribution.
//

#pragma once
#if !defined(_SQRAT_ALLOCATOR_H_)
#define _SQRAT_ALLOCATOR_H_

#include <squirrel.h>
#include <sqstdaux.h>
#include <string.h>

#include "sqratObject.h"
#include "sqratTypes.h"

namespace Sqrat {

template<class C>
SQInteger ThrowNoDefaultCtor(HSQUIRRELVM vm) {
    return sqstd_throwerrorf(vm, "%s has no default constructor", ClassType<C>::ClassName().c_str());
}

template<class C>
class DefaultAllocator {

public:

    static SQInteger New(HSQUIRRELVM vm) {
        if constexpr (!SQRAT_STD::is_default_constructible<C>::value)
            return ThrowNoDefaultCtor<C>(vm);
        else
            return iNew<>(vm);
    }

    static SQInteger iNew(HSQUIRRELVM vm) {
        return New(vm);
    }

    template <typename...A>
    static SQInteger iNew(HSQUIRRELVM vm) {
        if (!vargs::check_var_types<A...>(vm, 2))
            return SQ_ERROR;
        vargs::ArgPack<A...> args(vm, 2);
        if constexpr (sizeof(C) <= 256 && alignof(C) <= SQ_ALIGNMENT) {
            C* ptr = static_cast<C*>(sq_getinlineuserdata(vm, 1));
            if (ptr) {
                args.call([ptr](auto &...v) { Sqrat::construct_at(ptr, v...); });
                sq_setinstanceup(vm, 1, ptr);
                sq_setreleasehook(vm, 1, &ClassType<C>::DestructInline);
                return 0;
            }
        }
        C *inst = args.call([](auto &...v) { return new C(v...); });
        ClassType<C>::SetManagedInstance(vm, 1, inst);
        return 0;
    }

public:

    // Copy using inline userdata (placement new into SQInstance's inline space)
    // or heap allocation as fallback for large types.
    static SQInteger Copy(HSQUIRRELVM vm, SQInteger idx, const void* value) {
        if constexpr (sizeof(C) <= 256 && alignof(C) <= SQ_ALIGNMENT) {
            C* ptr = static_cast<C*>(sq_getinlineuserdata(vm, idx));
            if (ptr) {
                Sqrat::construct_at(ptr, *static_cast<const C*>(value));
                sq_setinstanceup(vm, idx, ptr);
                sq_setreleasehook(vm, idx, &ClassType<C>::DestructInline);
                return 0;
            }
        }
        // Fallback: heap allocation
        ClassType<C>::SetManagedInstance(vm, idx, new C(*static_cast<const C*>(value)));
        return 0;
    }
};

template<class C>
class NoConstructor {
public:

    static SQInteger New(HSQUIRRELVM vm) {
        return sqstd_throwerrorf(vm, "Construction of %s is not allowed", ClassType<C>::ClassName().c_str());
    }

    static SQInteger Copy(HSQUIRRELVM vm, SQInteger, const void*) {
        return sqstd_throwerrorf(vm, "Cloning of %s is not allowed", ClassType<C>::ClassName().c_str());
    }
};

template<class C>
class CopyOnly {
public:

    static SQInteger New(HSQUIRRELVM vm) {
        return sqstd_throwerrorf(vm, "Construction of %s is not allowed", ClassType<C>::ClassName().c_str());
    }

    static SQInteger Copy(HSQUIRRELVM vm, SQInteger idx, const void* value) {
        return DefaultAllocator<C>::Copy(vm, idx, value);
    }
};


template<class C>
class NoCopy {
public:

    static SQInteger New(HSQUIRRELVM vm) {
        if constexpr (!SQRAT_STD::is_default_constructible<C>::value)
            return ThrowNoDefaultCtor<C>(vm);
        else
            return iNew<>(vm);
    }

    static SQInteger iNew(HSQUIRRELVM vm) {
        return New(vm);
    }

    template <typename...A>
    static SQInteger iNew(HSQUIRRELVM vm) {
        if (!vargs::check_var_types<A...>(vm, 2))
            return SQ_ERROR;
        vargs::ArgPack<A...> args(vm, 2);
        C *inst = args.call([](auto &...v) { return new C(v...); });
        ClassType<C>::SetManagedInstance(vm, 1, inst);
        return 0;
    }

    static SQInteger Copy(HSQUIRRELVM vm, SQInteger, const void*) {
        return sqstd_throwerrorf(vm, "Cloning of %s is not allowed", ClassType<C>::ClassName().c_str());
    }
};

}

#endif
