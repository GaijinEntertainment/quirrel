#include "sqpcheader.h"
#include <sqconfig.h>

#if SQ_VAR_TRACE_ENABLED == 1

#include "squtils.h"
#include "sqvm.h"
#include "vartrace.h"

void VarTrace::saveStack(const SQObject &vm_ref)
{
  // NULL vm may happen for objects created during SQSharedState initialization
  assert(sq_isthread(vm_ref) || sq_isnull(vm_ref));

  if (!sq_isthread(vm_ref))
    return;

  HSQUIRRELVM vm = static_cast<HSQUIRRELVM>(vm_ref._unVal.pRefCounted);
  saveStack(vm);
}


void VarTrace::saveStack(HSQUIRRELVM vm)
{
  if (!_ss(vm)->_varTraceEnabled)
    return;

  setCnt++;

  SQStackInfos si;
  SQInteger level = 0;

  int count = 0;
  while (SQ_SUCCEEDED(sq_stackinfos(vm, level, &si)))
  {
    const char *src = "unknown";
    if (si.source)
      src = si.source;
    history[pos].stack[count].fileName = src;
    history[pos].stack[count].line = int(si.line);
    if (int(si.line) != -1)
      count++;

    if (count >= VAR_TRACE_CALLSTACK_DEPTH)
      break;

    level++;
  }

  if (count < VAR_TRACE_CALLSTACK_DEPTH)
    history[pos].stack[count].line = STACK_NOT_INITIALIZED;

  pos++;
  if (pos >= VAR_TRACE_HISTORY_SIZE)
    pos = 0;
}

#define VT_MAX(a, b) ((a) > (b) ? (a) : (b))
#define VT_APRINTF(...) { written += scsprintf(buf + written, VT_MAX(size - written, 0), __VA_ARGS__); }

void VarTrace::printStack(char * buf, int size)
{
  size--;
  int written = 0;
  *buf = 0;

  for (int h = 0; h < VAR_TRACE_HISTORY_SIZE; h++)
  {
    int historyPos = (-h + pos + VAR_TRACE_HISTORY_SIZE * 2 - 1) % VAR_TRACE_HISTORY_SIZE;
    HistoryRecord & hist = history[historyPos];

    if (size > written)
      VT_APRINTF("%d:", h);

    VT_APRINTF("\n");

    for (int i = 0; i < VAR_TRACE_CALLSTACK_DEPTH; i++)
    {
      if (hist.stack[i].line == STACK_NOT_INITIALIZED)
        break;

      if (size > written)
        VT_APRINTF("  %s:%d\n", hist.stack[i].fileName, hist.stack[i].line);
    }

    VT_APRINTF("\n");
  }

  VT_APRINTF("set counter = %d\n", setCnt);
}

#endif
