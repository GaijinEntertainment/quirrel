/*  see copyright notice in squirrel.h */
#ifndef _SQSTD_AUXLIB_H_
#define _SQSTD_AUXLIB_H_

#ifdef __cplusplus
extern "C" {
#endif

SQUIRREL_API void sqstd_seterrorhandlers(HSQUIRRELVM v);
SQUIRREL_API void sqstd_printcallstack(HSQUIRRELVM v);
SQUIRREL_API SQRESULT sqstd_formatcallstackstring(HSQUIRRELVM v);
SQUIRREL_API void sqstd_aux_error_to_string(HSQUIRRELVM v, SQInteger idx);

// Push a string from a host-supplied array of frame tables with string func and source fields and an integer line.
// Non-table entries are skipped. An array with no frames or a non-array returns SQ_ERROR.
SQUIRREL_API SQRESULT sqstd_formaterrortracestring(HSQUIRRELVM v, HSQOBJECT trace);

// Push the live stack as a string if it has frames, otherwise try the supplied trace. Return SQ_ERROR if neither contains a frame.
// The VM passes null to error handlers that accept a trace argument.
SQUIRREL_API SQRESULT sqstd_formaterrorcontextstring(HSQUIRRELVM v, HSQOBJECT trace);

SQUIRREL_API SQRESULT sqstd_throwerrorf(HSQUIRRELVM v,const char *err,...);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /* _SQSTD_AUXLIB_H_ */
