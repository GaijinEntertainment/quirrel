// Sqrat: altered version by Gaijin Games KFT
// SqratTypes: Type Translators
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
#if !defined(_SQRAT_TYPES_H_)
#define _SQRAT_TYPES_H_

#include <squirrel.h>

#include "sqratClassType.h"
#include "sqratUtil.h"

namespace Sqrat {


template <typename T>
struct getAsInt
{
    static bool getFromStack(HSQUIRRELVM vm, SQInteger idx, T &value)
    {
        static_assert(SQRAT_STD::is_convertible<T, SQInteger>::value, "type is not convertible to int");

        SQObjectType value_type = sq_gettype(vm, idx);
        switch(value_type) {
          case OT_BOOL: {
              SQBool sqValueb = SQFalse;
              SQRESULT res = sq_getbool(vm, idx, &sqValueb);
              value = static_cast<T>(sqValueb);
              return SQ_SUCCEEDED(res);
          }
          case OT_INTEGER: {
              SQInteger sqValue = 0;
              SQRESULT res = sq_getinteger(vm, idx, &sqValue);
              value = static_cast<T>(sqValue);
              return SQ_SUCCEEDED(res);
          }
          case OT_FLOAT: {
              SQFloat sqValuef = 0;
              SQRESULT res = sq_getfloat(vm, idx, &sqValuef);
              value = static_cast<T>(sqValuef);
              return SQ_SUCCEEDED(res);
          }
          default:
              SQRAT_ASSERTF(0, FormatTypeError(vm, idx, "integer").c_str());
              value = static_cast<T>(0);
              break;
        }
        return false;
    }
};


template <typename T>
struct getAsFloat
{
    static bool getFromStack(HSQUIRRELVM vm, SQInteger idx, T& value)
    {
        static_assert(SQRAT_STD::is_convertible<T, float>::value, "type is not convertible to float");

        SQObjectType value_type = sq_gettype(vm, idx);
        switch(value_type) {
          case OT_BOOL: {
              SQBool sqValueb = SQFalse;
              SQRESULT res = sq_getbool(vm, idx, &sqValueb);
              value = static_cast<T>(sqValueb);
              return SQ_SUCCEEDED(res);
          }
          case OT_INTEGER: {
              SQInteger sqValue = 0;
              SQRESULT res = sq_getinteger(vm, idx, &sqValue);
              value = static_cast<T>(sqValue);
              return SQ_SUCCEEDED(res);
          }
          case OT_FLOAT: {
              SQFloat sqValuef = 0;
              SQRESULT res = sq_getfloat(vm, idx, &sqValuef);
              value = static_cast<T>(sqValuef);
              return SQ_SUCCEEDED(res);
          }
          default:
              SQRAT_ASSERTF(0, FormatTypeError(vm, idx, "float").c_str());
              value = 0;
              break;
        }
        return false;
    }
};


/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/// Used to get and push class instances to and from the stack as copies
///
/// \remarks
/// This specialization requires T to have a default constructor.
///
/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
template<class T, class>
struct Var {

    using ClassT = ClassType<SQRAT_STD::remove_const_t<T>>;
    T value{}; ///< The actual value of get operations; stays value-initialized when idx is not a T instance

    /// Attempts to get the value off the stack at idx as the given type
    Var(HSQUIRRELVM vm, SQInteger idx) { //-V1077
        T* ptr = ClassT::GetInstance(vm, idx);
        if (ptr != NULL) {
            value = *ptr;
        }
    }

    /// Called by Sqrat::PushVar to put a class object on the stack
    static void push(HSQUIRRELVM vm, const T& value) {
        ClassT::PushInstanceCopy(vm, value);
    }

    static const char * getVarTypeName() { return ClassT::ClassName().c_str(); }

    static bool check_type(HSQUIRRELVM vm, SQInteger idx) {
        return ClassT::IsClassInstance(vm, idx);
    }
};

// Forward-declare Var<> specializations for host project types (if any).
// These turn missing-include bugs into compile errors instead of runtime asserts.
#ifdef SQRAT_FORWARD_VAR_SPECIALIZATIONS
  SQRAT_FORWARD_VAR_SPECIALIZATIONS
#endif

// True when the value of Var<T> points into a VM object: it is valid only while the source of
// the Var (a stack slot or a handle) holds that object
template <class T>
inline constexpr bool var_is_view_v = false;

template<class Callable> SQFUNCTION SqGlobalThunk();

template<typename Func>
struct Var<Func, SQRAT_STD::enable_if_t<is_callable_v<Func>>>
{
  static void push(HSQUIRRELVM vm, const Func& value)
  {
    SQFUNCTION funcThunk = SqGlobalThunk<Func>();
    SQUserPointer funcPtr = sq_newuserdata(vm, sizeof(Func));
    Sqrat::construct_at(static_cast<Func*>(funcPtr), value);
    sq_setreleasehook(vm, -1, ImplaceFreeReleaseHook<Func>);
    sq_newclosure(vm, funcThunk, 1);
  }
};


/// Used to get and push class instances to and from the stack as references
template<class T>
struct Var<T&, SQRAT_STD::enable_if_t<!SQRAT_STD::is_arithmetic_v<SQRAT_STD::remove_const_t<T>>
                                      && !SQRAT_STD::is_enum_v<SQRAT_STD::remove_const_t<T>>>> {

    using ClassT = ClassType<SQRAT_STD::remove_const_t<T>>;
    T& value; ///< The actual value of get operations

    /// Attempts to get the value off the stack at idx as the given type
    Var(HSQUIRRELVM vm, SQInteger idx) : value(*getCheckedInstance(vm, idx)) {
    }

private:
    static T* getCheckedInstance(HSQUIRRELVM vm, SQInteger idx) {
        T* ptr = ClassT::GetInstance(vm, idx);
        if (!ptr) {
            // Return pointer to aligned dummy storage to avoid null dereference.
            // GetInstance already raised an assert; the caller should check for errors.
            // Uses raw storage instead of T{} to compile for non-default-constructible types.
            alignas(SQRAT_STD::remove_const_t<T>) static char dummy[sizeof(SQRAT_STD::remove_const_t<T>)] = {};
            return reinterpret_cast<T*>(dummy);
        }
        return ptr;
    }

public:

    /// Called by Sqrat::PushVarR to put a class object on the stack
    static void push(HSQUIRRELVM vm, T& value) {
        if constexpr (SQRAT_STD::is_const_v<T>)
            ClassT::PushInstanceCopy(vm, value);
        else
            ClassT::PushNativeInstance(vm, &value);
    }

    static const char * getVarTypeName() { return ClassT::ClassName().c_str(); }

    static bool check_type(HSQUIRRELVM vm, SQInteger idx) {
        return ClassT::IsClassInstance(vm, idx);
    }
};

/// Used to get and push class instances to and from the stack as pointers
template<class T>
struct Var<T*, SQRAT_STD::enable_if_t<!is_callable_v<T*>>> {

    using ClassT = ClassType<SQRAT_STD::remove_const_t<T>>;
    T* value; ///< The actual value of get operations

    /// Attempts to get the value off the stack at idx as the given type
    Var(HSQUIRRELVM vm, SQInteger idx) : value(ClassT::GetInstance(vm, idx, true)) {
    }

    /// Direct extraction from HSQOBJECT -- stackless
    explicit Var(const HSQOBJECT &o) : value(ClassT::GetInstanceFromObj(o)) {}

    /// Called by Sqrat::PushVar to put a class object on the stack
    static void push(HSQUIRRELVM vm, T* value) {
        ClassT::PushNativeInstance(vm, const_cast<SQRAT_STD::remove_const_t<T>*>(value));
    }

    static const char * getVarTypeName() { return ClassT::ClassName().c_str(); }

    static bool check_type(HSQUIRRELVM vm, SQInteger idx) {
        return ClassT::IsClassInstance(vm, idx);
    }
};


// Arithmetic types (integers and floats, excluding bool which has special handling)
template<typename T>
struct Var<T, SQRAT_STD::enable_if_t<SQRAT_STD::is_arithmetic_v<T> && !SQRAT_STD::is_same_v<T, bool>>> {
    T value;
    Var(HSQUIRRELVM vm, SQInteger idx) {
        if constexpr (SQRAT_STD::is_integral_v<T>)
            getAsInt<T>::getFromStack(vm, idx, value);
        else
            getAsFloat<T>::getFromStack(vm, idx, value);
    }
    explicit Var(const HSQOBJECT &o) {
        SQRAT_ASSERT(check_type(o));
        if constexpr (SQRAT_STD::is_integral_v<T>)
            value = static_cast<T>(sq_objtointeger(&o));
        else
            value = static_cast<T>(sq_objtofloat(&o));
    }
    static void push(HSQUIRRELVM vm, T value) {
        if constexpr (SQRAT_STD::is_integral_v<T>)
            sq_pushinteger(vm, static_cast<SQInteger>(value));
        else
            sq_pushfloat(vm, static_cast<SQFloat>(value));
    }
    static const char * getVarTypeName() { return SQRAT_STD::is_integral_v<T> ? "integer" : "float"; }
    static bool check_type(HSQUIRRELVM vm, SQInteger idx) { return sq_gettype(vm, idx) & SQOBJECT_NUMERIC; }
    static bool check_type(const HSQOBJECT &o) { return sq_type(o) & SQOBJECT_NUMERIC; }
};

// Reference/const-reference forwarder for arithmetic types (including bool)
template<class T>
struct Var<T&, SQRAT_STD::enable_if_t<SQRAT_STD::is_arithmetic_v<SQRAT_STD::remove_const_t<T>>>>
    : Var<SQRAT_STD::remove_const_t<T>> {
    using Var<SQRAT_STD::remove_const_t<T>>::Var;
};


///////////////////////////////////////
/// Enums
///////////////////////////////////////

template<typename T>
struct Var<T, SQRAT_STD::enable_if_t<SQRAT_STD::is_enum_v<T>>> {
    T value;
    Var(HSQUIRRELVM vm, SQInteger idx) {
        SQInteger intVal = 0;
        if (SQ_SUCCEEDED(sq_getinteger(vm, idx, &intVal)))
            value = static_cast<T>(intVal);
     }
    explicit Var(const HSQOBJECT &o) {
        SQRAT_ASSERT(check_type(o));
        value = static_cast<T>(sq_objtointeger(&o));
    }

     static void push(HSQUIRRELVM vm, T value) {
         sq_pushinteger(vm, static_cast<SQInteger>(value));
     }
    static const char * getVarTypeName() { return "enum"; }
    static bool check_type(HSQUIRRELVM vm, SQInteger idx) {
        return sq_gettype(vm, idx) == OT_INTEGER;
    }
    static bool check_type(const HSQOBJECT &o) { return sq_type(o) == OT_INTEGER; }
};

// Reference/const-reference forwarder for enum types
template<class T>
struct Var<T&, SQRAT_STD::enable_if_t<SQRAT_STD::is_enum_v<SQRAT_STD::remove_const_t<T>>>>
    : Var<SQRAT_STD::remove_const_t<T>> {
    using Var<SQRAT_STD::remove_const_t<T>>::Var;
};


/// Used to get and push bools to and from the stack
template<>
struct Var<bool> {
    bool value; ///< The actual value of get operations

    /// Attempts to get the value off the stack at idx as a bool
    Var(HSQUIRRELVM vm, SQInteger idx) {
        SQBool sqValue;
        sq_tobool(vm, idx, &sqValue);
        value = (sqValue != 0);
    }
    explicit Var(const HSQOBJECT &o) {
        SQRAT_ASSERT(check_type(o));
        value = sq_obj_is_true(&o) != 0;
    }

    /// Called by Sqrat::PushVar to put a bool on the stack
    static void push(HSQUIRRELVM vm, const bool& value) {
        sq_pushbool(vm, static_cast<SQBool>(value));
    }

    static const char * getVarTypeName() { return "bool"; }
    static bool check_type(HSQUIRRELVM /*vm*/, SQInteger /*idx*/) { return true; }
    static bool check_type(const HSQOBJECT &) { return true; }
};

// Trait: true for types with HSQOBJECT-based Var constructors (arithmetic + enum).
// Used by GetSlotValueImpl to dispatch the stackless extraction path at compile time.
template<class T>
inline constexpr bool has_direct_var_v = SQRAT_STD::is_arithmetic_v<T> || SQRAT_STD::is_enum_v<T>;

/// Var<char*> construction is deleted: it exposed non-const write access to VM-internal strings.
/// Use Var<const char*> or Var<string_view> instead. push() is kept for PushVar<char>(vm, ptr).
template<>
struct Var<char*> {
    Var() = delete;
    Var(HSQUIRRELVM, SQInteger) = delete;

    static void push(HSQUIRRELVM vm, const char* value, SQInteger len = -1) {
        sq_pushstring(vm, value, len);
    }

    static const char * getVarTypeName() { return "string"; }
    static bool check_type(HSQUIRRELVM vm, SQInteger idx) { return sq_gettype(vm, idx) == OT_STRING; }
};

/// Gets a string as a pointer into the VM string, and pushes a C string. See var_is_view_v.
template<>
struct Var<const char*> {
    const char* value = ""; ///< The actual value of get operations
    SQInteger valueLen = 0;

    Var(HSQUIRRELVM vm, SQInteger idx) {
        if (SQ_FAILED(sq_getstringandsize(vm, idx, &value, &valueLen)))
            SQRAT_ASSERTF(0, FormatTypeError(vm, idx, "string").c_str());
    }

    // So that a view cannot outlive its source by a copy
    Var(const Var &) = delete;
    Var &operator=(const Var &) = delete;

    /// Called by Sqrat::PushVar to put a character array on the stack
    static void push(HSQUIRRELVM vm, const char* value, SQInteger len = -1) {
        sq_pushstring(vm, value, len);
    }

    static const char * getVarTypeName() { return "string"; }
    static bool check_type(HSQUIRRELVM vm, SQInteger idx) { return sq_gettype(vm, idx) == OT_STRING; }
};

template <>
inline constexpr bool var_is_view_v<const char *> = true;

/// Used to get and push strings to and from the stack
template<>
struct Var<string> {
    string value; ///< The actual value of get operations

    /// Attempts to get the value off the stack at idx as a string
    Var(HSQUIRRELVM vm, SQInteger idx) {
        if (SQ_FAILED(sq_tostring(vm, idx)))
            return;
        const char* ret = nullptr;
        sq_getstring(vm, -1, &ret);
        value = string(ret, sq_getsize(vm, -1));
        sq_pop(vm,1);
    }

    /// Called by Sqrat::PushVar to put a string on the stack
    static void push(HSQUIRRELVM vm, const string& value) {
        sq_pushstring(vm, value.c_str(), value.size());
    }

    static const char * getVarTypeName() { return "string"; }
    static bool check_type(HSQUIRRELVM vm, SQInteger idx) { return sq_gettype(vm, idx) == OT_STRING; }
};

/// Const string references are handled as copies (strings are always copied)
template<>
struct Var<const string&> : Var<string> {
    using Var<string>::Var;
};


/// Gets a string as a view of the VM string, and pushes a string_view. See var_is_view_v.
template <>
struct Var<string_view>
{
  string_view value;

  Var(HSQUIRRELVM vm, SQInteger idx)
  {
    const char *str = nullptr;
    SQInteger len = 0;
    if (SQ_SUCCEEDED(sq_getstringandsize(vm, idx, &str, &len)))
      value = string_view(str, len);
    else
      SQRAT_ASSERTF(0, FormatTypeError(vm, idx, "string").c_str());
  }

  // So that a view cannot outlive its source by a copy
  Var(const Var &) = delete;
  Var &operator=(const Var &) = delete;

  static void push(HSQUIRRELVM vm, string_view sv)
  {
    sq_pushstring(vm, sv.data(), sv.size());
  }

  static const char *getVarTypeName()
  {
    return "string";
  }
  static bool check_type(HSQUIRRELVM vm, SQInteger idx)
  {
    return sq_gettype(vm, idx) == OT_STRING;
  }
};

template <>
inline constexpr bool var_is_view_v<string_view> = true;


// Non-referencable type definitions
template <class T, class = void> struct is_referencable : public SQRAT_STD::true_type {};
template <class T>
struct is_referencable<T, SQRAT_STD::enable_if_t<SQRAT_STD::is_scalar<T>::value>> : public SQRAT_STD::false_type {};

#define SQRAT_MAKE_NONREFERENCABLE( type ) \
 template<> struct is_referencable<type> : public SQRAT_STD::false_type {};

SQRAT_MAKE_NONREFERENCABLE(string)

/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/// Pushes a value on to a given VM's stack
///
/// \remarks
/// What this function does is defined by Sqrat::Var template specializations,
/// and thus you can create custom functionality for it by making new template specializations.
/// When making a custom type that is not referencable, you must use SQRAT_MAKE_NONREFERENCABLE( type )
///
/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
template<class T>
inline void PushVar(HSQUIRRELVM vm, T* value) {
    Var<T*>::push(vm, value);
}


/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/// Pushes a value on to a given VM's stack
///
/// \remarks
/// What this function does is defined by Sqrat::Var template specializations,
/// and thus you can create custom functionality for it by making new template specializations.
/// When making a custom type that is not referencable, you must use SQRAT_MAKE_NONREFERENCABLE( type )
///
/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
template<class T>
inline void PushVar(HSQUIRRELVM vm, const T& value) {
    Var<T>::push(vm, value);
}


/// Pushes a reference on to a given VM's stack (some types cannot be referenced and will be copied instead)
template<class T>
inline void PushVarR(HSQUIRRELVM vm, T& value) {
    if constexpr (!SQRAT_STD::is_pointer_v<T> && is_referencable<SQRAT_STD::remove_cv_t<T>>::value) {
        Var<T&>::push(vm, value);
    } else if constexpr (SQRAT_STD::is_scalar_v<T>) {
        PushVar<T>(vm, value);
    } else {
        PushVar<const T&>(vm, value);
    }
}

namespace vargs
{
  // The arguments of a call, read from the stack from idx in place: a view Var cannot be
  // moved. The caller keeps the pack for the call, so a result can point into an argument.
  template <class... A>
  struct ArgPack
  {
    ArgPack(HSQUIRRELVM, SQInteger) {}

    // Calls f with the leading arguments (the object of a member function), then the values
    template <class F, class... V>
    decltype(auto) call(F &&f, V &&...v)
    {
      return SQRAT_STD::invoke(SQRAT_STD::forward<F>(f), SQRAT_STD::forward<V>(v)...);
    }
  };

  template <class H, class... T>
  struct ArgPack<H, T...>
  {
    Var<H> head;
    ArgPack<T...> tail;

    ArgPack(HSQUIRRELVM vm, SQInteger idx) : head(vm, idx), tail(vm, idx + 1) {}

    template <class F, class... V>
    decltype(auto) call(F &&f, V &&...v)
    {
      return tail.call(SQRAT_STD::forward<F>(f), SQRAT_STD::forward<V>(v)..., head.value);
    }
  };

  inline bool check_var_type_failed(HSQUIRRELVM vm, int idx, const char *expected)
  {
    const char *argTypeName = "unknown";
    SQInteger prevTop = sq_gettop(vm);
    if (SQ_SUCCEEDED(sq_typeof(vm, idx)) && SQ_SUCCEEDED(sq_tostring(vm, -1))) {
      sq_getstring(vm, -1, &argTypeName);
    }

    char errMsg[128];
    snprintf(errMsg, sizeof(errMsg), "Wrong argument type, expected '%s', got '%s'",
             expected, argTypeName);
    sq_settop(vm, prevTop);
    (void)sq_throwerror(vm, errMsg);

    return false;
  }

  // The ClassType of a Var for a bound class, else void
  template <class V, class = void>
  struct var_class_type
  {
    using type = void;
  };
  template <class V>
  struct var_class_type<V, SQRAT_STD::void_t<typename V::ClassT>>
  {
    using type = typename V::ClassT;
  };

  template <typename T>
  bool check_var_types(HSQUIRRELVM vm, int idx)
  {
    if (Var<T>::check_type(vm, idx))
      return true;
    using ClassT = typename var_class_type<Var<T>>::type;
    if constexpr (!SQRAT_STD::is_void_v<ClassT>)
    {
      string err = ClassT::NoObjectError(vm, idx);
      if (!err.empty())
      {
        (void)sq_throwerror(vm, err.c_str());
        return false;
      }
    }
    return check_var_type_failed(vm, idx, Var<T>::getVarTypeName());
  }

  template <typename Head, typename... Tail>
  bool check_var_types(HSQUIRRELVM vm, int idx, SQRAT_STD::enable_if_t<(sizeof...(Tail) > 0), bool> = false)
  {
    if (!check_var_types<Head>(vm, idx))
      return false;
    return check_var_types<Tail...>(vm, idx+1);
  }

  template <typename... T>
  bool check_var_types(HSQUIRRELVM /*vm*/,
                       int /*idx*/,
                       SQRAT_STD::enable_if_t<(sizeof...(T) == 0), bool> = false)
  {
    return true;
  }
}


// utility for checking types of SquirrelFunc arguments
template <typename... Args>
bool check_signature(HSQUIRRELVM vm, SQInteger start_stack_pos=1) {
    return vargs::check_var_types<Args...>(vm, start_stack_pos);
}


}  // namespace Sqrat

#endif
