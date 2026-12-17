// Test native module for native field testing.
// Registers "test.native" module with NativeVec class.

#include <sqmodules.h>
#include <sqrat.h>
#include <string.h>
#include <stdio.h>
#include <sqvm.h>
#include <sqstate.h>
#include <sqtable.h>

namespace
{

struct TestNativeVec
{
  float x, y, z;
  int32_t w;
  bool flag;
};

static SQInteger nativevec_ctor(HSQUIRRELVM vm)
{
  TestNativeVec *self = Sqrat::ClassType<TestNativeVec>::AllocInstanceData(vm, 1);
  memset(self, 0, sizeof(TestNativeVec));
  SQInteger top = sq_gettop(vm);
  if (top >= 2) { SQFloat f; sq_getfloat(vm, 2, &f); self->x = (float)f; }
  if (top >= 3) { SQFloat f; sq_getfloat(vm, 3, &f); self->y = (float)f; }
  if (top >= 4) { SQFloat f; sq_getfloat(vm, 4, &f); self->z = (float)f; }
  if (top >= 5) { SQInteger i; sq_getinteger(vm, 5, &i); self->w = (int32_t)i; }
  return 0;
}

// Bound to two slots at once, so that the decl string of each slot can be checked
// against the other one
static SQInteger test_aliased(HSQUIRRELVM vm)
{
  sq_pushinteger(vm, 42);
  return 1;
}

// This count lets tests check that native closure clones share registry slots.
static SQInteger test_doc_registry_slot_count(HSQUIRRELVM vm)
{
  sq_pushinteger(vm, _ss(vm)->GetDocStringRegistrySlotCount());
  return 1;
}

static SQInteger test_set_object_docstring(HSQUIRRELVM vm)
{
  HSQOBJECT subject;
  const char *text = nullptr;
  if (SQ_FAILED(sq_getstackobj(vm, 2, &subject)) || SQ_FAILED(sq_getstring(vm, 3, &text)))
    return SQ_ERROR;
  if (SQ_FAILED(sq_setobjectdocstring(vm, &subject, text)))
    return SQ_ERROR;
  sq_pushbool(vm, SQTrue);
  return 1;
}

static SQInteger test_raw_cmp(HSQUIRRELVM vm)
{
  sq_push(vm, 2);
  sq_push(vm, 3);
  SQInteger r = sq_cmp(vm);
  sq_pop(vm, 2);
  sq_reseterror(vm); // ObjCmp raises a compare error we intentionally ignore here
  sq_pushinteger(vm, r);
  return 1;
}

static SQInteger test_reserve_stack(HSQUIRRELVM vm)
{
  SQInteger n = 4096;
  if (sq_gettop(vm) >= 2)
    sq_getinteger(vm, 2, &n);
  SQRESULT r = sq_reservestack(vm, n);
  if (SQ_FAILED(r))
    return r;
  return 0;
}

static SQInteger test_new_userdata(HSQUIRRELVM vm)
{
  sq_newuserdata(vm, 4);
  return 1;
}

static SQInteger test_arg_count(HSQUIRRELVM vm)
{
  sq_pushinteger(vm, sq_gettop(vm)); // this plus the arguments the container pushed
  return 1;
}

static SQInteger test_identity_i64(SQInteger x)
{
  return x;
}

static SQInteger test_set_var_trace(HSQUIRRELVM vm)
{
  SQBool enable;
  if (SQ_FAILED(sq_getbool(vm, 2, &enable)))
    return SQ_ERROR;
  sq_enablevartrace(vm, enable);
  sq_pushbool(vm, sq_isvartracesupported());
  return 1;
}

static SQInteger test_table_newslot(HSQUIRRELVM vm)
{
  const SQObjectPtr &self = stack_get(vm, 2);
  if (self._flags & SQOBJ_FLAG_IMMUTABLE)
    return sq_throwerror(vm, "trying to modify immutable 'table'");
  const bool created = _table(self)->NewSlot(stack_get(vm, 3), stack_get(vm, 4));
  sq_pushbool(vm, created);
  return 1;
}

static bool table_key_is_borrowed(const Sqrat::Object &table, const Sqrat::Object &key)
{
  HSQOBJECT copy;
  const auto refs = sq_getvmrefcount(key.GetVM(), &key.GetObject());
  return sq_obj_getkeys(&table.GetObject(), &copy, 1) == 1 && sq_getvmrefcount(key.GetVM(), &key.GetObject()) == refs;
}

static Sqrat::Object table_keys(const Sqrat::Object &obj, SQInteger capacity)
{
  constexpr SQInteger maxKeys = 64;
  HSQOBJECT keys[maxKeys];
  SQInteger count = sq_obj_getkeys(&obj.GetObject(), keys, capacity < maxKeys ? capacity : maxKeys);
  if (count < 0)
    return Sqrat::Object(obj.GetVM());
  Sqrat::Array result(obj.GetVM(), count);
  for (SQInteger i = 0; i < count; i++)
    result.SetValue(i, Sqrat::Object(keys[i], obj.GetVM()));
  return result;
}

} // namespace


template<>
struct Sqrat::InstanceToString<TestNativeVec>
{
  static SQInteger Format(HSQUIRRELVM vm)
  {
    TestNativeVec *self = Sqrat::ClassType<TestNativeVec>::GetInstance(vm, 1);
    if (!self)
      return SQ_ERROR;
    char buf[128];
    snprintf(buf, sizeof(buf), "NativeVec(%g, %g, %g, %d)", self->x, self->y, self->z, self->w);
    sq_pushstring(vm, buf, -1);
    return 1;
  }
};


void register_test_natives(SqModules *module_mgr)
{
  HSQUIRRELVM vm = module_mgr->getVM();

  Sqrat::Class<TestNativeVec> cls(vm, "NativeVec");
  cls
    .UseInlineUserdata()
    .SquirrelCtor(nativevec_ctor, 0, ".nnnn")
    .NativeVar("x", &TestNativeVec::x)
    .NativeVar("y", &TestNativeVec::y)
    .NativeVar("z", &TestNativeVec::z)
    .NativeVar("w", &TestNativeVec::w)
    .NativeVar("flag", &TestNativeVec::flag);

  Sqrat::Table exports(vm);
  exports.Bind("NativeVec", cls);
  exports.SquirrelFunc("raw_cmp", test_raw_cmp, 3, "...");
  exports.SquirrelFunc("new_userdata", test_new_userdata, 1, ".");
  exports.SquirrelFuncDeclString(test_aliased, "aliased_first(): int", SQ_DOC("doc of the first slot"));
  exports.SquirrelFuncDeclString(test_aliased, "aliased_second(x: int): int", SQ_DOC("doc of the second slot"));
  exports.SquirrelFunc("doc_registry_slot_count", test_doc_registry_slot_count, 1, ".", SQ_DOC("doc set without a decl string"));
  exports.SquirrelFuncDeclString(test_set_object_docstring, "set_object_docstring(subject, text: string): bool");
  exports.SquirrelFunc("reserve_stack", test_reserve_stack, -1, ".n");
  exports.Func("identity_i64", test_identity_i64);
  exports.SquirrelFunc("takes_four_args", test_arg_count, 5, ".....");
  exports.SquirrelFunc("takes_five_args", test_arg_count, 6, "......");
  exports.SquirrelFuncDeclString(test_set_var_trace, "set_var_trace(enable: bool): bool");
  exports.SquirrelFuncDeclString(test_table_newslot, "table_newslot(t: table, key: int, value: int): bool");
  exports.Func("table_keys", table_keys);
  exports.Func("table_key_is_borrowed", table_key_is_borrowed);
  module_mgr->addNativeModule("test.native", exports);
}
