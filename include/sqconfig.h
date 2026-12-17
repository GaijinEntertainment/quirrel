#define __STDC_FORMAT_MACROS // Linux/Adnroid won't define PRId* macroses without this
#include <stdint.h>
#include <inttypes.h>

typedef int64_t SQInteger;
typedef uint64_t SQUnsignedInteger;
typedef uint64_t SQHash;

typedef int SQInt32;
typedef unsigned int SQUnsignedInteger32;

typedef float SQFloat;
typedef int64_t SQRawObjectVal;

#ifndef SQ_ALIGNMENT // SQ_ALIGNMENT shall be less than or equal to SQ_MALLOC alignments, and its value shall be power of 2.
    #define SQ_ALIGNMENT 8
#endif

typedef void* SQUserPointer;
typedef SQUnsignedInteger SQBool;
typedef SQInteger SQRESULT;

#define scsprintf   snprintf
#ifdef _MSC_VER
#define scstrtol    _strtoi64
#else
#define scstrtol    strtoll
#endif

#define _PRINT_INT_FMT "%" PRId64

#define SQ_USED_MEM_COUNTER_DECL namespace sqmemtrace { extern unsigned mem_used; }
#define SQ_USED_MEM_COUNTER sqmemtrace::mem_used

#define SQ_CHECK_THREAD_LEVEL_NONE 0
#define SQ_CHECK_THREAD_LEVEL_FAST 1
#define SQ_CHECK_THREAD_LEVEL_DEEP 2

#ifndef SQ_CHECK_THREAD
#define SQ_CHECK_THREAD SQ_CHECK_THREAD_LEVEL_NONE
#endif

// Runtime docstrings and native function declaration strings.
#ifndef SQ_STORE_DOC_OBJECTS
#define SQ_STORE_DOC_OBJECTS 1
#endif

#if SQ_STORE_DOC_OBJECTS
#define SQ_DOC(text) text
#else
#define SQ_DOC(text) ((const char *)0)
#endif

// 1 replaces getenv, setenv and system with stubs that throw (console, mobile).
#ifndef SQ_SYSTEM_STUBS
#define SQ_SYSTEM_STUBS 0
#endif

// if SQ_RANDOMIZE_FOREACH == 1, the foreach loop for tables will be randomized
#ifndef SQ_RANDOMIZE_FOREACH
#define SQ_RANDOMIZE_FOREACH 0
#endif

#define MIN_SQ_INTEGER SQInteger(1ULL << (sizeof(SQInteger) * 8 - 1))
#define MAX_SQ_INTEGER (~MIN_SQ_INTEGER)
