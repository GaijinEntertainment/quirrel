/*  see copyright notice in squirrel.h */
#pragma once
#include <squirrel/sqpcheader.h>

struct SQStream;

// Failure can leave a partial frame.
// Quiet probes preserve errors from hooks.
SQRESULT sqstd_serialize_object_to_stream(HSQUIRRELVM vm, SQStream *dest, SQObjectPtr obj, SQObjectPtr available_classes,
                                       bool report_error = true);
// On a match, pushes the string and returns the frame size. Returns zero with the stack intact on a miss.
SQInteger sqstd_try_deserialize_short_string(HSQUIRRELVM vm, const void *data, SQInteger size);
SQRESULT sqstd_deserialize_object_from_stream(HSQUIRRELVM vm, SQStream *src, SQObjectPtr available_classes);
