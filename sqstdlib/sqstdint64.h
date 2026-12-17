/* see copyright notice in squirrel.h */
#pragma once

#include <squirrel.h>
#include <sqstdmath.h>

inline bool sqstd_getint64(const SQObject &obj, int64_t &value)
{
    return sqstd_obj_getint64(&obj, &value) != SQFalse;
}

SQRESULT sqstd_pushint64class(HSQUIRRELVM v);
