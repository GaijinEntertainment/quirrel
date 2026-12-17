/* see copyright notice in squirrel.h */
#include <squirrel/sqpcheader.h>
#include <squirrel/sqvm.h>
#include <squirrel/sqstate.h>
#include <squirrel/sqtable.h>
#include <squirrel/sqclass.h>
#include "sqstdint64.h"
#include <algorithm>

namespace {

char int64TypeTag;

SQInstance *int64Instance(const SQObject &obj)
{
    if (sq_type(obj) != OT_INSTANCE)
        return nullptr;
    SQInstance *instance = _instance(obj);
    return instance->_class->_typetag == &int64TypeTag ? instance : nullptr;
}

void storeInt64(SQInstance *instance, int64_t value)
{
    instance->_userpointer = instance->InlineUserData();
    memcpy(instance->_userpointer, &value, sizeof(value));
}

SQRESULT initializeInt64(HSQUIRRELVM v, const SQObject &obj, int64_t value)
{
    SQInstance *instance = int64Instance(obj);
    if (!instance)
        return sq_throwerror(v, "Int64 instance expected");
    if (instance->_userpointer)
        return sq_throwerror(v, "Int64 is immutable");
    storeInt64(instance, value);
    return SQ_OK;
}

bool int64Operand(const SQObject &obj, int64_t &value)
{
    if (sq_type(obj) == OT_INTEGER) {
        value = _integer(obj);
        return true;
    }
    return sqstd_getint64(obj, value);
}

bool parseInt64(const char *text, SQInteger size, int64_t &value)
{
    const char *end = text + size;
    bool negative = text != end && *text == '-';
    if (text != end && (*text == '+' || negative))
        ++text;
    if (text == end)
        return false;

    int64_t limit = negative ? INT64_MIN : -INT64_MAX;
    int64_t result = 0;
    for (; text != end; ++text) {
        int digit = *text - '0';
        if (digit < 0 || digit > 9 || result < (limit + digit) / 10)
            return false;
        result = result * 10 - digit;
    }
    value = negative ? result : -result;
    return true;
}

SQInteger int64Constructor(HSQUIRRELVM v)
{
    const SQObject &arg = stack_get(v, 2);
    int64_t value;
    if (sq_type(arg) == OT_STRING) {
        if (!parseInt64(sq_objtostring(&arg), sq_obj_getsize(&arg), value))
            return sq_throwerror(v, "invalid signed 64-bit decimal");
    }
    else if (!int64Operand(arg, value))
        return sq_throwerror(v, "Int64 requires an integer, Int64 or decimal string");
    return initializeInt64(v, stack_get(v, 1), value);
}

SQInteger int64Cloned(HSQUIRRELVM v)
{
    int64_t value;
    if (!sqstd_getint64(stack_get(v, 2), value))
        return sq_throwerror(v, "initialized Int64 expected");
    return initializeInt64(v, stack_get(v, 1), value);
}

SQInteger int64ToString(HSQUIRRELVM v)
{
    int64_t value;
    if (!sqstd_getint64(stack_get(v, 1), value))
        return sq_throwerror(v, "initialized Int64 expected");
    char text[32];
    int len = snprintf(text, sizeof(text), "%" PRId64, value);
    sq_pushstring(v, text, len);
    return 1;
}

SQInteger int64ToInteger(HSQUIRRELVM v)
{
    int64_t value;
    if (!sqstd_getint64(stack_get(v, 1), value))
        return sq_throwerror(v, "initialized Int64 expected");
    constexpr int64_t minValue = MIN_SQ_INTEGER;
    constexpr int64_t maxValue = ~minValue;
    sq_pushinteger(v, SQInteger(std::clamp(value, minValue, maxValue)));
    return 1;
}

SQInteger int64ToFloat(HSQUIRRELVM v)
{
    int64_t value;
    if (!sqstd_getint64(stack_get(v, 1), value))
        return sq_throwerror(v, "initialized Int64 expected");
    sq_pushfloat(v, static_cast<SQFloat>(value));
    return 1;
}

SQInteger int64TypeOf(HSQUIRRELVM v)
{
    sq_pushstring(v, "Int64", -1);
    return 1;
}

SQInteger int64IsEqual(HSQUIRRELVM v)
{
    int64_t a, b;
    if (!sqstd_getint64(stack_get(v, 1), a))
        return sq_throwerror(v, "initialized Int64 expected");
    sq_pushbool(v, int64Operand(stack_get(v, 2), b) && a == b);
    return 1;
}

int64_t signedBits(uint64_t bits)
{
    int64_t value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

SQInteger int64Negate(HSQUIRRELVM v)
{
    int64_t value;
    if (!sqstd_getint64(stack_get(v, 1), value))
        return sq_throwerror(v, "initialized Int64 expected");
    return SQ_SUCCEEDED(sqstd_pushint64(v, signedBits(uint64_t(0) - uint64_t(value)))) ? 1 : SQ_ERROR;
}

template <char op>
SQInteger int64Binary(HSQUIRRELVM v)
{
    int64_t a, b;
    if (!sqstd_getint64(stack_get(v, 1), a) || !int64Operand(stack_get(v, 2), b))
        return sq_throwerror(v, "Int64 operation requires integer operands");
    int64_t result;
    switch (op) {
    case '+': result = signedBits(uint64_t(a) + uint64_t(b)); break;
    case '-': result = signedBits(uint64_t(a) - uint64_t(b)); break;
    case '*': result = signedBits(uint64_t(a) * uint64_t(b)); break;
    case '/':
        if (b == 0)
            return sq_throwerror(v, "Int64 division by zero");
        result = a == INT64_MIN && b == -1 ? INT64_MIN : a / b;
        break;
    case '%':
        if (b == 0)
            return sq_throwerror(v, "Int64 division by zero");
        result = b == -1 ? 0 : a % b;
        break;
    default:
        static_assert(op == '+' || op == '-' || op == '*' || op == '/' || op == '%' || op == '=');
        sq_pushinteger(v, (a > b) - (a < b));
        return 1;
    }
    return SQ_SUCCEEDED(sqstd_pushint64(v, result)) ? 1 : SQ_ERROR;
}

const SQRegFunctionFromStr int64Methods[] = {
    {int64Constructor, "instance.constructor(value: int|string|instance)", SQ_DOC("Creates a signed 64-bit integer")},
    {int64Cloned, "instance._cloned(other: instance)", nullptr},
    {int64ToString, "instance._tostring(): string", nullptr},
    {int64TypeOf, "instance._typeof(): string", nullptr},
    {int64Negate, "instance._unm(): instance", nullptr},
    {int64Binary<'+'>, "instance._add(other: int|instance): instance", nullptr},
    {int64Binary<'-'>, "instance._sub(other: int|instance): instance", nullptr},
    {int64Binary<'*'>, "instance._mul(other: int|instance): instance", nullptr},
    {int64Binary<'/'>, "instance._div(other: int|instance): instance", nullptr},
    {int64Binary<'%'>, "instance._modulo(other: int|instance): instance", nullptr},
    {int64Binary<'='>, "instance._cmp(other: int|instance): int", nullptr},
    {int64Binary<'='>, "instance.cmp(other: int|instance): int", SQ_DOC("Returns -1, 0 or 1 for numeric order")},
    {int64ToInteger, "instance.tointeger(): int", SQ_DOC("Clamps to the signed integer range of the running VM")},
    {int64ToFloat, "instance.tofloat(): float", SQ_DOC("Converts to a floating-point number")},
    {int64IsEqual, "instance.isEqual(other): bool", SQ_DOC("Compares integer values")},
};

} // namespace

SQBool sqstd_obj_getint64(const HSQOBJECT *obj, int64_t *value)
{
    SQInstance *instance = int64Instance(*obj);
    if (!instance || !instance->_userpointer)
        return SQFalse;
    memcpy(value, instance->_userpointer, sizeof(*value));
    return SQTrue;
}

SQRESULT sqstd_pushint64class(HSQUIRRELVM v)
{
    SQTable *registry = _table(_ss(v)->_registry);
    SQObjectPtr key(static_cast<SQUserPointer>(&int64TypeTag)), cls;
    if (registry->Get(key, cls)) {
        v->Push(cls);
        return SQ_OK;
    }
    if (SQ_FAILED(sq_newclass(v, SQFalse)))
        return SQ_ERROR;
    _class(v->Top())->_is_final = true;
    sq_settypetag(v, -1, &int64TypeTag);
    sq_setclassudsize(v, -1, sizeof(int64_t));
    for (const auto &method : int64Methods) {
        if (SQ_FAILED(sq_new_closure_slot_from_decl_string(v, method.f, 0, method.declstring, method.docstring))) {
            sq_poptop(v);
            return SQ_ERROR;
        }
    }
    if (!_class(v->Top())->Lock(v)) {
        sq_poptop(v);
        return SQ_ERROR;
    }
    registry->NewSlot(key, v->Top());
    return SQ_OK;
}

SQRESULT sqstd_pushint64(HSQUIRRELVM v, int64_t value)
{
    if (SQ_FAILED(sqstd_pushint64class(v)))
        return SQ_ERROR;
    SQRESULT result = sq_createinstance(v, -1);
    if (SQ_FAILED(result)) {
        sq_poptop(v);
        return result;
    }
    sq_remove(v, -2);
    storeInt64(_instance(v->Top()), value);
    return SQ_OK;
}
