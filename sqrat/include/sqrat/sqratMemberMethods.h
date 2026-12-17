// Sqrat: altered version by Gaijin Games KFT
// SqratMemberMethods: Member Methods
//

//
// Copyright (c) 2009 Brandon Jones
// Copyright 2011 Li-Cheng (Andy) Tai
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
#if !defined(_SQRAT_MEMBER_METHODS_H_)
#define _SQRAT_MEMBER_METHODS_H_

#include <squirrel.h>
#include "sqratTypes.h"

namespace Sqrat {


template<class C, class MemberFunc, class MemberFuncSig = member_function_signature_t<MemberFunc>>
struct SqMemberThunkGen;

template<class C, class MemberFunc, class R, class... A>
struct SqMemberThunkGen<C, MemberFunc, R(A...)>
{
  static SQInteger Func(HSQUIRRELVM vm)
  {
    SQRAT_ASSERT(sq_gettop(vm) == 2 + sizeof...(A)); // CallNative validates; extra guard

    if (!vargs::check_var_types<A...>(vm, 2))
      return SQ_ERROR;

    MemberFunc *methodPtr;
    sq_getuserdata(vm, -1, (SQUserPointer *)&methodPtr, NULL);

    HSQOBJECT selfObj;
    sq_getstackobj(vm, 1, &selfObj);
    C *ptr = ClassType<C>::GetInstanceFromObj(selfObj);
    if (!ptr)
      return sq_throwerror(vm, ClassType<C>::InstanceError(vm, 1).c_str());
    vargs::ArgPack<A...> args(vm, 2);
    R ret = args.call(*methodPtr, ptr);
    PushVar(vm, ret);
    return 1;
  }
};

template<class C, class MemberFunc, class... A>
struct SqMemberThunkGen<C, MemberFunc, void(A...)>
{
  static SQInteger Func(HSQUIRRELVM vm)
  {
    SQRAT_ASSERT(sq_gettop(vm) == 2 + sizeof...(A)); // CallNative validates; extra guard

    if (!vargs::check_var_types<A...>(vm, 2))
      return SQ_ERROR;

    MemberFunc *methodPtr;
    sq_getuserdata(vm, -1, (SQUserPointer *)&methodPtr, NULL);

    HSQOBJECT selfObj;
    sq_getstackobj(vm, 1, &selfObj);
    C *ptr = ClassType<C>::GetInstanceFromObj(selfObj);
    if (!ptr)
      return sq_throwerror(vm, ClassType<C>::InstanceError(vm, 1).c_str());
    vargs::ArgPack<A...> args(vm, 2);
    args.call(*methodPtr, ptr);
    return 0;
  }
};

//
// Member Function Resolvers
//

template<class C, class MemberFunc>
SQFUNCTION SqMemberFunc()
{
  return &SqMemberThunkGen<C, MemberFunc>::Func;
}


//
// Variable Get
//

template <class C, class V>
inline SQInteger sqDefaultGet(HSQUIRRELVM vm) {
    HSQOBJECT selfObj;
    sq_getstackobj(vm, 1, &selfObj);
    C* ptr = ClassType<C>::GetInstanceFromObj(selfObj);
    if (!ptr)
      return sq_throwerror(vm, ClassType<C>::InstanceError(vm, 1).c_str());

    typedef V C::*M;
    M* memberPtr = NULL;
    sq_getuserdata(vm, -1, (SQUserPointer*)&memberPtr, NULL); // Get Member...
    M member = *memberPtr;

    // A value member of a bound class goes out as a copy: an alias would not keep its object alive
    if constexpr (!SQRAT_STD::is_void_v<typename vargs::var_class_type<Var<V>>::type>) {
        static_assert(SQRAT_STD::is_copy_constructible_v<V>,
            "a member that cannot be copied binds with a .Prop that returns a pointer, not with .Var");
        PushVar(vm, ptr->*member);
    } else {
        PushVarR(vm, ptr->*member);
    }

    return 1;
}

inline SQInteger sqVarGet(HSQUIRRELVM vm) {
    // Find the get method in the get table
    sq_push(vm, 2);
    if (SQ_FAILED(sq_rawget(vm, -2))) {
        sq_pushnull(vm);
        return sq_throwobject(vm);
    }

    // push 'this'
    sq_push(vm, 1);

    // Call the getter
    SQRESULT result = sq_call(vm, 1, true, SQTrue);
    return SQ_SUCCEEDED(result) ? 1 : SQ_ERROR;
}


//
// Variable Set
//

template <class C, class V>
inline SQInteger sqDefaultSet(HSQUIRRELVM vm) {
    HSQOBJECT selfObj;
    sq_getstackobj(vm, 1, &selfObj);
    C* ptr = ClassType<C>::GetInstanceFromObj(selfObj);
    if (!ptr)
      return sq_throwerror(vm, ClassType<C>::InstanceError(vm, 1).c_str());

    typedef V C::*M;
    M* memberPtr = NULL;
    sq_getuserdata(vm, -1, (SQUserPointer*)&memberPtr, NULL); // Get Member...
    M member = *memberPtr;

    using ValueClass = typename vargs::var_class_type<Var<V>>::type;
    if constexpr (!SQRAT_STD::is_void_v<ValueClass>) {
        const bool nullPointer = SQRAT_STD::is_pointer_v<V> && sq_gettype(vm, 2) == OT_NULL;
        if (!nullPointer && !ValueClass::IsClassInstance(vm, 2))
            return sq_throwerror(vm, ValueClass::InstanceError(vm, 2).c_str());
    }

    if constexpr (SQRAT_STD::is_pointer_v<V> || SQRAT_STD::is_reference_v<V>) {
        ptr->*member = Var<V>(vm, 2).value;
    } else {
        ptr->*member = Var<const V&>(vm, 2).value;
    }

    return 0;
}

inline SQInteger sqVarSet(HSQUIRRELVM vm) {
    // Find the set method in the set table
    sq_push(vm, 2);
    if (SQ_FAILED(sq_rawget(vm, -2))) {
        sq_pushnull(vm);
        return sq_throwobject(vm);
    }

    // push 'this'
    sq_push(vm, 1);
    sq_push(vm, 3);

    // Call the setter
    SQRESULT result = sq_call(vm, 2, false, SQTrue);
    return SQ_SUCCEEDED(result) ? 0 : SQ_ERROR;
}


}

#endif
