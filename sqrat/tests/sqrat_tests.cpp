// C++ tests of Sqrat: the C++ side of a binding that a script cannot see (object lifetime,
// the instance map, inline sizes). testData/exec/sqrat tests what a script sees.

#include <squirrel.h>
#include <sqrat.h>
#include <stdio.h>
#include <string.h>
#include <new>

namespace
{

int checks = 0, failures = 0;
const char *current_test = "";
char last_error[512];

// Leaves the error and its text on the stack
void store_last_error(HSQUIRRELVM vm)
{
  const char *text = "";
  sq_getlasterror(vm);
  sq_tostring(vm, -1);
  sq_getstring(vm, -1, &text);
  snprintf(last_error, sizeof(last_error), "%s", text);
}

void report(const char *file, int line, const char *what)
{
  ++failures;
  printf("%s:%d: %s: %s\n", file, line, current_test, what);
  if (last_error[0])
    printf("  last script error: %s\n", last_error);
}

void check(bool ok, const char *expr, const char *file, int line)
{
  ++checks;
  if (ok)
    return;
  char buf[512];
  snprintf(buf, sizeof(buf), "CHECK(%s) failed", expr);
  report(file, line, buf);
}

void check_eq(long long a, long long b, const char *ea, const char *eb, const char *file, int line)
{
  ++checks;
  if (a == b)
    return;
  char buf[512];
  snprintf(buf, sizeof(buf), "CHECK_EQ(%s, %s) failed: %lld != %lld", ea, eb, a, b);
  report(file, line, buf);
}

void check_str(const char *a, const char *b, const char *ea, const char *eb, const char *file, int line)
{
  ++checks;
  if (strcmp(a, b) == 0)
    return;
  char buf[1024];
  snprintf(buf, sizeof(buf), "CHECK_STR(%s, %s) failed: \"%s\" != \"%s\"", ea, eb, a, b);
  report(file, line, buf);
}

#define CHECK(expr)     check(bool(expr), #expr, __FILE__, __LINE__)
#define CHECK_EQ(a, b)  check_eq((long long)(a), (long long)(b), #a, #b, __FILE__, __LINE__)
#define CHECK_STR(a, b) check_str(a, b, #a, #b, __FILE__, __LINE__)


void keep_compile_error(HSQUIRRELVM, SQMessageSeverity, const char *desc, const char *, SQInteger, SQInteger, const char *)
{
  snprintf(last_error, sizeof(last_error), "%s", desc);
}

struct TestVm
{
  HSQUIRRELVM vm;
  Sqrat::Table names; // the names that a script of run() sees

  TestVm() : vm(sq_open(1024)), names(vm)
  {
    last_error[0] = 0;
    sq_setcompilererrorhandler(vm, keep_compile_error);
  }

  ~TestVm()
  {
    names.Release();
    sq_close(vm);
  }

  bool run(const char *src, Sqrat::Object *result = nullptr)
  {
    SQInteger top = sq_gettop(vm);
    bool ok = SQ_SUCCEEDED(sq_compile(vm, src, SQInteger(strlen(src)), "test", SQTrue, &names.GetObject()));
    if (ok)
    {
      sq_pushroottable(vm);
      ok = finish_call(1, result);
    }
    sq_settop(vm, top);
    return ok;
  }

  bool call(const Sqrat::Object &fn, const Sqrat::Object &arg, Sqrat::Object *result = nullptr)
  {
    SQInteger top = sq_gettop(vm);
    sq_pushobject(vm, fn.GetObject());
    sq_pushroottable(vm);
    sq_pushobject(vm, arg.GetObject());
    bool ok = finish_call(2, result);
    sq_settop(vm, top);
    return ok;
  }

  bool finish_call(SQInteger nargs, Sqrat::Object *result)
  {
    last_error[0] = 0;
    if (SQ_FAILED(sq_call(vm, nargs, SQTrue, SQFalse)))
    {
      store_last_error(vm);
      return false;
    }
    if (result)
    {
      HSQOBJECT o;
      sq_getstackobj(vm, -1, &o);
      *result = Sqrat::Object(o, vm);
    }
    return true;
  }
};

template <class C>
Sqrat::Object instance_of(HSQUIRRELVM vm, C *p)
{
  Sqrat::PushVar(vm, p);
  HSQOBJECT o;
  sq_getstackobj(vm, -1, &o);
  Sqrat::Object result(o, vm);
  sq_poptop(vm);
  return result;
}

SQUserPointer user_pointer(const Sqrat::Object &inst)
{
  SQUserPointer p = nullptr;
  sq_pushobject(inst.GetVM(), inst.GetObject());
  sq_getinstanceup(inst.GetVM(), -1, &p, nullptr);
  sq_poptop(inst.GetVM());
  return p;
}

SQRELEASEHOOK release_hook(const Sqrat::Object &inst)
{
  sq_pushobject(inst.GetVM(), inst.GetObject());
  SQRELEASEHOOK hook = sq_getreleasehook(inst.GetVM(), -1);
  sq_poptop(inst.GetVM());
  return hook;
}

SQFloat float_of(const Sqrat::Object &o)
{
  SQFloat f = 0;
  sq_pushobject(o.GetVM(), o.GetObject());
  sq_getfloat(o.GetVM(), -1, &f);
  sq_poptop(o.GetVM());
  return f;
}

template <class C>
bool in_instance_map(HSQUIRRELVM vm, C *p)
{
  auto *map = Sqrat::ClassType<C>::getClassData(vm)->instances;
  return map && map->find(p) != map->end();
}


struct Counts
{
  int ctor = 0, copy = 0, dtor = 0, classNew = 0;
};
Counts counts;

// Has its own operator new, which an inline instance must not call
struct TestValue
{
  float x = 1;
  TestValue() { ++counts.ctor; }
  TestValue(const TestValue &other) : x(other.x) { ++counts.copy; }
  ~TestValue() { ++counts.dtor; }
  static void *operator new(size_t size)
  {
    ++counts.classNew;
    return ::operator new(size);
  }
  static void operator delete(void *p) { ::operator delete(p); }
};

struct TestValue3 : TestValue
{
  float z = 3;
};

struct TestOwned
{
  int value = 0;
  TestOwned() { ++counts.ctor; }
  TestOwned(const TestOwned &other) : value(other.value) { ++counts.copy; }
  ~TestOwned() { ++counts.dtor; }
};

// Its operator new always gives one address. Deleting it does nothing, so the linker may fold the
// release hooks of its owned and borrowed instances into one.
struct TestSlot
{
  int value = 0;
  static void *operator new(size_t);
  static void operator delete(void *) {}
};

alignas(TestSlot) unsigned char slot_storage[sizeof(TestSlot)];

void *TestSlot::operator new(size_t) { return slot_storage; }


void test_inline_value()
{
  TestVm t;
  Sqrat::Class<TestValue> cls(t.vm, "Value");
  cls.UseInlineUserdata().NativeVar("x", &TestValue::x);
  t.names.Bind("Value", cls);

  counts = {};
  Sqrat::Object r;
  CHECK(t.run("let a = Value()\n"
              "let b = clone a\n"
              "b.x = 2\n"
              "return a.x + b.x",
    &r));
  CHECK(float_of(r) == 3);
  CHECK_EQ(counts.ctor, 1);
  CHECK_EQ(counts.copy, 1);
  CHECK_EQ(counts.classNew, 0);
  CHECK_EQ(counts.dtor, 2);
}

void test_derived_inline()
{
  TestVm t;
  Sqrat::Class<TestValue> base(t.vm, "Value");
  base.UseInlineUserdata().NativeVar("x", &TestValue::x);
  Sqrat::DerivedClass<TestValue3, TestValue> derived(t.vm, "Value3");
  derived.NativeVar("z", &TestValue3::z);
  t.names.Bind("Value3", derived);

  CHECK_EQ(sq_obj_getsize(&base.GetObject()), sizeof(TestValue));
  CHECK_EQ(sq_obj_getsize(&derived.GetObject()), sizeof(TestValue3));

  counts = {};
  Sqrat::Object r;
  CHECK(t.run("let v = Value3()\n"
              "return v.x + v.z",
    &r));
  CHECK(float_of(r) == 4);
  CHECK_EQ(counts.ctor, 1);
  CHECK_EQ(counts.classNew, 0);
  CHECK_EQ(counts.dtor, 1);
}

void test_owned_lifetime()
{
  TestVm t;
  Sqrat::Class<TestOwned> cls(t.vm, "Owned");
  cls.Var("value", &TestOwned::value);
  t.names.Bind("Owned", cls);

  counts = {};
  Sqrat::Object inst, cloneFn, copy;
  CHECK(t.run("return Owned()", &inst));
  CHECK(t.run("return @(o) clone o", &cloneFn));
  CHECK(t.call(cloneFn, inst, &copy));
  TestOwned *p = static_cast<TestOwned *>(user_pointer(inst));
  TestOwned *q = static_cast<TestOwned *>(user_pointer(copy));
  CHECK(p != nullptr);
  CHECK(q != nullptr && q != p);
  CHECK(in_instance_map(t.vm, p));
  CHECK(in_instance_map(t.vm, q));
  CHECK_EQ(counts.ctor, 1);
  CHECK_EQ(counts.copy, 1);

  inst.Release();
  copy.Release();
  CHECK_EQ(counts.dtor, 2);
  CHECK(!in_instance_map(t.vm, p));
  CHECK(!in_instance_map(t.vm, q));
}

void test_borrowed_lifetime()
{
  TestVm t;
  Sqrat::Class<TestOwned> cls(t.vm, "Owned");
  TestOwned obj;

  counts = {};
  Sqrat::Object inst = instance_of(t.vm, &obj);
  CHECK(user_pointer(inst) == &obj);
  CHECK(in_instance_map(t.vm, &obj));

  inst.Release();
  CHECK(!in_instance_map(t.vm, &obj));
  CHECK_EQ(counts.dtor, 0);
}

void test_reused_address()
{
  TestVm t;
  Sqrat::Class<TestSlot, Sqrat::NoCopy<TestSlot>> cls(t.vm, "Slot");
  cls.Var("value", &TestSlot::value);
  t.names.Bind("Slot", cls);

  TestSlot *freed = ::new (slot_storage) TestSlot;
  Sqrat::Object stale = instance_of(t.vm, freed);
  freed->~TestSlot();

  Sqrat::Object owned;
  CHECK(t.run("return Slot()", &owned));
  CHECK(user_pointer(owned) == slot_storage);
  CHECK(user_pointer(stale) == nullptr);
  CHECK(release_hook(stale) == &Sqrat::DetachedHook);

  Sqrat::Object read;
  CHECK(t.run("return @(s) s.value", &read));
  CHECK(!t.call(read, stale));

  stale.Release();
  CHECK(in_instance_map(t.vm, reinterpret_cast<TestSlot *>(slot_storage)));
  CHECK(instance_of(t.vm, reinterpret_cast<TestSlot *>(slot_storage)).IsEqual(owned));
}

void test_detach()
{
  TestVm t;
  Sqrat::Class<TestOwned> cls(t.vm, "Owned");
  cls.Var("value", &TestOwned::value);
  t.names.Bind("Owned", cls);

  TestOwned a, b;
  Sqrat::Object instA = instance_of(t.vm, &a), instB = instance_of(t.vm, &b), owned, read;
  CHECK(t.run("return Owned()", &owned));
  TestOwned *ownedPtr = static_cast<TestOwned *>(user_pointer(owned));

  Sqrat::ClassType<TestOwned>::Detach(t.vm, &a);
  CHECK(user_pointer(instA) == nullptr);
  CHECK(release_hook(instA) == &Sqrat::DetachedHook);
  CHECK(!in_instance_map(t.vm, &a));
  CHECK(in_instance_map(t.vm, &b));
  CHECK(!Sqrat::ClassType<TestOwned>::IsObjectOfClass(&instA.GetObject()));
  CHECK(Sqrat::ClassType<TestOwned>::IsObjectOfClass(&instB.GetObject()));
  for (auto [inst, isClassInstance] : {SQRAT_STD::pair{&instA, false}, SQRAT_STD::pair{&instB, true}})
  {
    sq_pushobject(t.vm, inst->GetObject());
    CHECK(Sqrat::ClassType<TestOwned>::IsClassInstance(t.vm, -1) == isClassInstance);
    sq_poptop(t.vm);
  }

  CHECK(t.run("return @(o) o.value", &read));
  CHECK(!t.call(read, instA));
  CHECK_STR(last_error, "Error in '_get' metamethod: detached Owned instance: its native object was freed");

  // A new push of the address makes a new instance
  Sqrat::Object again = instance_of(t.vm, &a);
  CHECK(!again.IsEqual(instA));
  CHECK(user_pointer(again) == &a);

  Sqrat::ClassType<TestOwned>::DetachAll(t.vm);
  CHECK(user_pointer(instB) == nullptr);
  CHECK(user_pointer(again) == nullptr);
  CHECK(!in_instance_map(t.vm, &b));
  CHECK(user_pointer(owned) == ownedPtr);
  CHECK(in_instance_map(t.vm, ownedPtr));

  counts = {};
  instA.Release();
  instB.Release();
  again.Release();
  CHECK_EQ(counts.dtor, 0);
  owned.Release();
  CHECK_EQ(counts.dtor, 1);
}

void test_detached_native_fields()
{
  TestVm t;
  Sqrat::Class<TestValue> cls(t.vm, "Value");
  cls.UseInlineUserdata().NativeVar("x", &TestValue::x);
  t.names.Bind("Value", cls);

  Sqrat::Object v, read, readByKey, increment, safeRead, exists, write, writeByKey, r;
  CHECK(t.run("return Value()", &v));
  // what Detach leaves
  sq_pushobject(t.vm, v.GetObject());
  sq_setreleasehook(t.vm, -1, &Sqrat::DetachedHook);
  sq_setinstanceup(t.vm, -1, nullptr);
  sq_poptop(t.vm);

  const char *noObjectRead = "native field read on an instance with no native object";
  CHECK(t.run("return @(v) v.x", &read));
  CHECK(!t.call(read, v));
  CHECK_STR(last_error, noObjectRead);
  CHECK(t.run("return function(v) { local k = \"x\"; return v[k] }", &readByKey));
  CHECK(!t.call(readByKey, v));
  CHECK_STR(last_error, noObjectRead);
  CHECK(t.run("return function(v) { v.x++ }", &increment));
  CHECK(!t.call(increment, v));
  CHECK_STR(last_error, noObjectRead);
  CHECK(t.run("return function(v) { v.x += 5 }", &increment));
  CHECK(!t.call(increment, v));
  CHECK_STR(last_error, noObjectRead);

  HSQMEMBERHANDLE handle;
  sq_pushobject(t.vm, cls.GetObject());
  sq_pushstring(t.vm, "x", -1);
  CHECK(SQ_SUCCEEDED(sq_getmemberhandle(t.vm, -2, &handle)));
  sq_pushobject(t.vm, v.GetObject());
  sq_reseterror(t.vm);
  CHECK(SQ_FAILED(sq_getbyhandle(t.vm, -1, &handle)));
  store_last_error(t.vm);
  CHECK_STR(last_error, noObjectRead);
  sq_pop(t.vm, 4);

  // a member of another kind reads as usual
  Sqrat::Object unbuilt, readScriptField;
  CHECK(t.run("class Sub (Value) {\n  y = 7\n  constructor() {}\n}\nreturn Sub()", &unbuilt));
  CHECK(t.run("return @(v) v.y", &readScriptField));
  CHECK(t.call(readScriptField, unbuilt, &r));
  CHECK(r.Cast<int>() == 7);

  CHECK(t.run("return @(v) v?.x", &safeRead));
  CHECK(t.call(safeRead, v, &r));
  CHECK(r.IsNull());
  CHECK(t.run("return @(v) \"x\" in v", &exists));
  CHECK(t.call(exists, v, &r));
  CHECK(r.Cast<bool>());
  SQRESULT (*const quietGets[])(HSQUIRRELVM, SQInteger) = {sq_get, sq_rawget};
  for (auto get : quietGets)
  {
    sq_pushobject(t.vm, v.GetObject());
    sq_pushstring(t.vm, "x", -1);
    CHECK(SQ_SUCCEEDED(get(t.vm, -2)));
    CHECK(sq_gettype(t.vm, -1) == OT_NULL);
    sq_pop(t.vm, 2);
  }
  HSQOBJECT key, got;
  sq_pushstring(t.vm, "x", -1);
  sq_getstackobj(t.vm, -1, &key);
  CHECK(SQ_SUCCEEDED(sq_obj_get(t.vm, &v.GetObject(), &key, &got, false)));
  CHECK(sq_type(got) == OT_NULL);
  sq_pop(t.vm, 2);
  Sqrat::Object iterate, swap;
  CHECK(t.run("return function(v) { foreach (k, val in v) if (k == \"x\") return val; return 0 }", &iterate));
  CHECK(t.call(iterate, v, &r));
  CHECK(r.IsNull());
  CHECK(t.run("return @(v) v.swap(\"x\", \"x\")", &swap));
  CHECK(t.call(swap, v));

  const char *noObject = "native field assignment on an instance with no native object";
  CHECK(t.run("return function(v) { v.x = 5 }", &write));
  CHECK(!t.call(write, v));
  CHECK_STR(last_error, noObject);
  CHECK(t.run("return function(v) { local k = \"x\"; v[k] = 5 }", &writeByKey));
  CHECK(!t.call(writeByKey, v));
  CHECK_STR(last_error, noObject);
}

void test_inline_userdata()
{
  TestVm t;
  Sqrat::Class<TestValue> inlineCls(t.vm, "Value");
  inlineCls.UseInlineUserdata();
  Sqrat::Class<TestOwned> heapCls(t.vm, "Owned");

  SQUserPointer p = nullptr;
  sq_pushobject(t.vm, inlineCls.GetObject());
  CHECK(SQ_SUCCEEDED(sq_createinstance(t.vm, -1)));
  CHECK(SQ_SUCCEEDED(sq_getinstanceup(t.vm, -1, &p, nullptr)));
  CHECK(p == nullptr);
  SQUserPointer area = sq_getinlineuserdata(t.vm, -1);
  CHECK(area != nullptr);
  sq_getinstanceup(t.vm, -1, &p, nullptr);
  CHECK(p == nullptr);
  sq_setinstanceup(t.vm, -1, area);
  sq_getinstanceup(t.vm, -1, &p, nullptr);
  CHECK(p == area);
  CHECK(sq_getinlineuserdata(t.vm, -1) == area);
  sq_pop(t.vm, 2);

  TestOwned obj;
  sq_pushobject(t.vm, heapCls.GetObject());
  CHECK(SQ_SUCCEEDED(sq_createinstance(t.vm, -1)));
  sq_setinstanceup(t.vm, -1, &obj);
  CHECK(sq_getinlineuserdata(t.vm, -1) == nullptr);
  sq_getinstanceup(t.vm, -1, &p, nullptr);
  CHECK(p == &obj);
  sq_pop(t.vm, 2);

  sq_pushinteger(t.vm, 1);
  CHECK(sq_getinlineuserdata(t.vm, -1) == nullptr);
  sq_poptop(t.vm);

  static SQUserPointer clonedUp;
  clonedUp = &obj;
  sq_newclass(t.vm, SQFalse);
  sq_setclassudsize(t.vm, -1, sizeof(float));
  sq_pushstring(t.vm, "_cloned", -1);
  sq_newclosure(
    t.vm,
    [](HSQUIRRELVM v) -> SQInteger {
      sq_getinstanceup(v, 1, &clonedUp, nullptr);
      return 0;
    },
    0);
  CHECK(SQ_SUCCEEDED(sq_newslot(t.vm, -3, SQFalse)));
  CHECK(SQ_SUCCEEDED(sq_createinstance(t.vm, -1)));
  CHECK(SQ_SUCCEEDED(sq_setinstanceup(t.vm, -1, sq_getinlineuserdata(t.vm, -1))));
  CHECK(SQ_SUCCEEDED(sq_clone(t.vm, -1)));
  CHECK(clonedUp == nullptr);
  sq_pop(t.vm, 3);
}

void test_function_move()
{
  TestVm t;
  Sqrat::Object fn;
  CHECK(t.run("return @() 0", &fn));
  HSQOBJECT noEnv;
  sq_resetobject(&noEnv);

  Sqrat::Function f(t.vm, noEnv, fn.GetObject());
  Sqrat::Function g(SQRAT_STD::move(f));
  Sqrat::Function h;
  h = SQRAT_STD::move(g);
  Sqrat::Function copyOfF(f), copyOfG(g);
  CHECK(f.IsNull());
  CHECK(g.IsNull());
  CHECK(copyOfF.IsNull());
  CHECK(copyOfG.IsNull());
  CHECK(!h.IsNull());
}

// The guards read var_is_view_v; a view Var cannot be copied, moved or assigned, so it cannot outlive its source
static_assert(Sqrat::var_is_view_v<const char *> && Sqrat::var_is_view_v<Sqrat::string_view>);
static_assert(!SQRAT_STD::is_copy_constructible_v<Sqrat::Var<const char *>>);
static_assert(!SQRAT_STD::is_move_constructible_v<Sqrat::Var<Sqrat::string_view>>);
static_assert(!SQRAT_STD::is_copy_assignable_v<Sqrat::Var<const char *>>);
static_assert(!SQRAT_STD::is_move_assignable_v<Sqrat::Var<const char *>>);
static_assert(!SQRAT_STD::is_copy_assignable_v<Sqrat::Var<Sqrat::string_view>>);
static_assert(!SQRAT_STD::is_move_assignable_v<Sqrat::Var<Sqrat::string_view>>);

void test_string_views()
{
  TestVm t;
  Sqrat::Object str;
  CHECK(t.run("let n = 2\nreturn $\"view{n}\"", &str));
  SQUnsignedInteger refs = sq_getrefcount(t.vm, &str.GetObject());
  {
    Sqrat::Var<const char *> chars = str.GetVar<const char *>();
    Sqrat::Var<Sqrat::string_view> view = str.GetVar<Sqrat::string_view>();
    CHECK_STR(chars.value, "view2");
    CHECK(chars.value == sq_objtostring(&str.GetObject()));
    CHECK(view.value.data() == chars.value);
    CHECK_EQ(view.value.size(), 5);
    CHECK_EQ(sq_getrefcount(t.vm, &str.GetObject()), refs);
  }

  // An owning type converts, also from a temporary handle
  Sqrat::Object num;
  CHECK(t.run("return 5", &num));
  CHECK_STR(Sqrat::Object(num).GetVar<Sqrat::string>().value.c_str(), "5");
}

void test_array_refused_changes()
{
  TestVm t;
  SQInteger top = sq_gettop(t.vm);
  Sqrat::Array source(t.vm);
  source.Append(1);
  source.Append(2);
  sq_pushobject(t.vm, source.GetObject());
  CHECK(SQ_SUCCEEDED(sq_freeze(t.vm, -1)));
  HSQOBJECT frozen;
  sq_getstackobj(t.vm, -1, &frozen);
  Sqrat::Array arr(frozen, t.vm);
  sq_settop(t.vm, top);
  Sqrat::Table tbl(t.vm);

  CHECK(!arr.Append(3));
  CHECK_EQ(sq_gettop(t.vm), top);
  store_last_error(t.vm);
  CHECK_STR(last_error, "trying to modify immutable 'array'");
  sq_settop(t.vm, top);
  CHECK(!arr.Resize(5));
  CHECK(!arr.SetValue(0, 5));
  CHECK(!arr.Bind(0, tbl));
  CHECK_EQ(sq_gettop(t.vm), top);
  CHECK_EQ(arr.Length(), 2);
  CHECK_EQ(arr.GetValue<int>(0), 1);

  Sqrat::Array open(t.vm);
  CHECK(open.Append(1));
  CHECK(open.Resize(3));
  CHECK(open.SetValue(2, 7));
  CHECK(open.Bind(1, tbl));
  CHECK(!open.SetValue(5, 1));
  CHECK(!open.Resize(-1));
  CHECK_EQ(sq_gettop(t.vm), top);
  CHECK_EQ(open.Length(), 3);
  CHECK_EQ(open.GetValue<int>(2), 7);
}

} // namespace


#define RUN(test) (current_test = #test, test())

int run_sqrat_tests()
{
  RUN(test_inline_value);
  RUN(test_derived_inline);
  RUN(test_owned_lifetime);
  RUN(test_borrowed_lifetime);
  RUN(test_reused_address);
  RUN(test_detach);
  RUN(test_detached_native_fields);
  RUN(test_inline_userdata);
  RUN(test_function_move);
  RUN(test_string_views);
  RUN(test_array_refused_changes);

  if (failures)
    printf("%d of %d checks failed\n", failures, checks);
  else
    printf("all %d checks passed\n", checks);
  return failures ? 1 : 0;
}

#ifndef SQRAT_TESTS_EXCLUDE_DEFAULT_MAIN
int main() { return run_sqrat_tests(); }
#endif
