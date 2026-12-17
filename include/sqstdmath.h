/*  see copyright notice in squirrel.h */
#ifndef _SQSTD_MATH_H_
#define _SQSTD_MATH_H_

#ifdef __cplusplus
extern "C" {
#endif

SQUIRREL_API SQRESULT sqstd_register_mathlib(HSQUIRRELVM v);
SQUIRREL_API SQBool sqstd_obj_getint64(const HSQOBJECT *obj, int64_t *value);
SQUIRREL_API SQRESULT sqstd_pushint64(HSQUIRRELVM v, int64_t value);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*_SQSTD_MATH_H_*/
