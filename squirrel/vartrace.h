#pragma once

#include <memory.h> // memset
#include <squirrel.h>
#include "squtils.h"

#define VAR_TRACE_CALLSTACK_DEPTH 4
#define VAR_TRACE_HISTORY_SIZE 4
#define STACK_NOT_INITIALIZED (-2)


struct VarTrace
{
  struct VarStackRecord
  {
    const char * fileName;
    int line;
  };

  struct HistoryRecord
  {
    VarStackRecord stack[VAR_TRACE_CALLSTACK_DEPTH];
  };

  int pos;
  int setCnt;
  HistoryRecord history[VAR_TRACE_HISTORY_SIZE];

  VarTrace()
  {
    memset(this, 0, sizeof(*this));
    clear();
  }

  void clear()
  {
    pos = 0;
    setCnt = 0;
    for (int i = 0; i < VAR_TRACE_HISTORY_SIZE; i++)
      history[i].stack[0].line = STACK_NOT_INITIALIZED;
  }

  bool IsBinaryEqual(const VarTrace &other) const
  {
    if (pos != other.pos || setCnt != other.setCnt)
      return false;
    for (int i = 0; i < VAR_TRACE_HISTORY_SIZE; ++i)
      for (int j = 0; j < VAR_TRACE_CALLSTACK_DEPTH; ++j)
      {
        const auto &a = history[i].stack[j], &b = other.history[i].stack[j];
        if (a.fileName != b.fileName || a.line != b.line)
          return false;
      }
    return true;
  }

  void saveStack(const SQObject &vm);
  void saveStack(HSQUIRRELVM vm);
  void printStack(char * buf, int size);
};

#if SQ_VAR_TRACE_ENABLED == 1

#define VT_CODE(code) code
#define VT_COMMA ,
#define VT_DECL_VEC SQVarTraceVec varTrace
#define VT_DECL_CTR(ss_) , varTrace(ss_)
#define VT_DECL_SINGLE VarTrace varTrace
#define VT_DECL_ARG VT_COMMA VarTrace * var_trace_arg
#define VT_DECL_ARG_DEF VT_DECL_ARG = NULL
#define VT_ARG VT_COMMA var_trace
#define VT_ARG_PARAM var_trace
#define VT_REF(ptr) VT_COMMA &(ptr->varTrace)
#define VT_RESIZE(x) varTrace.resize(x)
#define VT_RESERVE(x) varTrace.reserve(x)
#define VT_TRACE(x, vm) varTrace[x].saveStack(vm)
#define VT_TRACE_SINGLE(ptr, vm) ptr->varTrace.saveStack(vm)
#define VT_CLEAR_SINGLE(ptr) ptr->varTrace.clear()
#define VT_INSERT(x, vm) { VarTrace tmp; varTrace.insert(x, tmp); VT_TRACE(x, vm); }
#define VT_PUSHBACK(vm) { VarTrace tmp; varTrace.push_back(tmp); VT_TRACE(varTrace.size() - 1, vm); }
#define VT_POPBACK() varTrace.pop_back()
#define VT_REMOVE(x) varTrace.remove(x)
#define VT_CLONE_FROM_TO(from, to) to->varTrace.copy(from->varTrace)
#define VT_COPY_SINGLE(from, to) to->varTrace = from->varTrace


typedef sqvector<VarTrace> SQVarTraceVec;

#else

#define VT_CODE(code)
#define VT_COMMA
#define VT_DECL_VEC
#define VT_DECL_CTR(ss_)
#define VT_DECL_SINGLE
#define VT_DECL_ARG
#define VT_DECL_ARG_DEF
#define VT_ARG VT_COMMA
#define VT_ARG_PARAM
#define VT_REF(ptr)
#define VT_RESIZE(x)
#define VT_RESERVE(x)
#define VT_TRACE(x, vm)
#define VT_TRACE_SINGLE(ptr, vm)
#define VT_CLEAR_SINGLE(ptr)
#define VT_INSERT(x, vm)
#define VT_PUSHBACK(vm)
#define VT_POPBACK()
#define VT_REMOVE(x)
#define VT_CLONE_FROM_TO(from, to)
#define VT_COPY_SINGLE(from, to)

#endif
