// Test native module "test.sqrat": Sqrat bindings of each kind of class instance, as a script sees
// them. sqrat/tests/sqrat_tests.cpp tests the C++ side.

#include <sqmodules.h>
#include <sqrat.h>

namespace
{

struct TestVec
{
  float x = 0, y = 0;
  TestVec() = default;
  TestVec(float x_, float y_) : x(x_), y(y_) {}
  float sum() const { return x + y; }
};

TestVec make_vec(float x, float y) { return TestVec(x, y); }
float vec_sum(const TestVec &v) { return v.sum(); }
void scale_vec(TestVec &v, float k)
{
  v.x *= k;
  v.y *= k;
}

struct TestVec3 : TestVec
{
  float z = 0;
  float sum3() const { return x + y + z; }
};

struct TestVecHolder
{
  TestVec vec = TestVec(1, 2);
};

float holder_vec_x(const TestVecHolder &h) { return h.vec.x; }
TestVec *holder_vec_alias(TestVecHolder *h) { return &h->vec; }


struct TestCounter
{
  int value = 0;
  TestCounter() = default;
  explicit TestCounter(int v) : value(v) {}
  void add(int delta) { value += delta; }
  int twice() const { return value * 2; }
};

TestCounter *same_counter(TestCounter *c) { return c; }


struct TestItem
{
  int value = 0;
};

TestItem items[2];
TestItem *get_item(int idx) { return &items[idx]; }
int item_value(int idx) { return items[idx].value; }
int item_ref_value(const TestItem &item) { return item.value; }

// As the C++ owner of the items does when it frees them
SQInteger free_items(HSQUIRRELVM vm)
{
  Sqrat::ClassType<TestItem>::DetachAll(vm);
  return 0;
}

// A custom native as the DataBlock and daInput bindings write them
SQInteger item_checked_value(HSQUIRRELVM vm)
{
  if (!Sqrat::check_signature<TestItem *>(vm, 2))
    return SQ_ERROR;
  sq_pushinteger(vm, Sqrat::Var<TestItem *>(vm, 2).value->value);
  return 1;
}


struct TestHandle
{
  int id = 3;
};

struct TestNoDefault
{
  int value;
  explicit TestNoDefault(int v) : value(v) {}
};

struct TestNoDefaultNoCopy
{
  int value;
  explicit TestNoDefaultNoCopy(int v) : value(v) {}
};


struct TestBase
{
  int id = 7;
  virtual ~TestBase() = default;
  int baseId() const { return id; }
};

struct TestPad
{
  int pad[3] = {1, 2, 3};
  virtual ~TestPad() = default;
};

struct TestDerived : TestPad, TestBase
{
  int extra = 9;
};

int read_base_id(TestBase *b) { return b ? b->id : -1; }

struct TestCustomCtor
{
  int value = 4;
};

// Installs its own constructor, as daRg's Cursor does
class TestCustomCtorClass : public Sqrat::Class<TestCustomCtor, Sqrat::NoCopy<TestCustomCtor>>
{
public:
  explicit TestCustomCtorClass(HSQUIRRELVM v) : Sqrat::Class<TestCustomCtor, Sqrat::NoCopy<TestCustomCtor>>(v, "CustomCtor")
  {
    BindConstructor(&customNew, 0);
  }

  static SQInteger customNew(HSQUIRRELVM vm)
  {
    Sqrat::ClassType<TestCustomCtor>::SetManagedInstance(vm, 1, new TestCustomCtor);
    return 0;
  }
};


enum class TestColor
{
  Red = 1,
  Green = 2,
  Blue = 3,
};

TestColor next_color(TestColor c) { return TestColor(int(c) % 3 + 1); }

SQInteger add_ints(SQInteger a, SQInteger b) { return a + b; }
float half(float f) { return f * 0.5f; }
bool negate(bool b) { return !b; }
Sqrat::string join(const char *a, Sqrat::string_view b) { return Sqrat::string(a) + Sqrat::string(b.data(), b.size()); }
const char *inner_chars(const Sqrat::string &s) { return s.c_str() + 1; }
SQInteger call_with(Sqrat::Function f, SQInteger x) { return f.Eval<SQInteger>(x).value_or(-1); }

} // namespace


void register_test_sqrat(SqModules *module_mgr)
{
  HSQUIRRELVM vm = module_mgr->getVM();

  Sqrat::Class<TestVec> vec(vm, "Vec");
  vec.UseInlineUserdata()
    .Ctor<float, float>()
    .NativeVar("x", &TestVec::x)
    .NativeVar("y", &TestVec::y)
    .Func("sum", &TestVec::sum);

  Sqrat::DerivedClass<TestVec3, TestVec> vec3(vm, "Vec3");
  vec3.NativeVar("z", &TestVec3::z).Func("sum3", &TestVec3::sum3);

  Sqrat::Class<TestVecHolder> vecHolder(vm, "VecHolder");
  vecHolder.Var("vec", &TestVecHolder::vec);

  Sqrat::Class<TestCounter> counter(vm, "Counter");
  counter.Ctor<int>().Var("value", &TestCounter::value).Func("add", &TestCounter::add).Prop("twice", &TestCounter::twice);

  Sqrat::Class<TestItem, Sqrat::NoConstructor<TestItem>> item(vm, "Item");
  item.Var("value", &TestItem::value);

  Sqrat::Class<TestHandle, Sqrat::NoCopy<TestHandle>> handle(vm, "Handle");
  handle.Var("id", &TestHandle::id);

  TestCustomCtorClass customCtor(vm);
  customCtor.Var("value", &TestCustomCtor::value);

  Sqrat::Class<TestNoDefault> noDefault(vm, "NoDefault");
  noDefault.Var("value", &TestNoDefault::value);

  Sqrat::Class<TestNoDefaultNoCopy, Sqrat::NoCopy<TestNoDefaultNoCopy>> noDefaultNoCopy(vm, "NoDefaultNoCopy");
  noDefaultNoCopy.Var("value", &TestNoDefaultNoCopy::value);

  Sqrat::Class<TestBase> base(vm, "Base");
  base.Var("id", &TestBase::id).Func("baseId", &TestBase::baseId);

  Sqrat::DerivedClass<TestDerived, TestBase> derived(vm, "Derived");
  derived.Var("extra", &TestDerived::extra);

  Sqrat::Table exports(vm);
  exports.Bind("Vec", vec);
  exports.Bind("Vec3", vec3);
  exports.Bind("VecHolder", vecHolder);
  exports.Bind("Counter", counter);
  exports.Bind("Item", item);
  exports.Bind("Handle", handle);
  exports.Bind("CustomCtor", customCtor);
  exports.Bind("NoDefault", noDefault);
  exports.Bind("NoDefaultNoCopy", noDefaultNoCopy);
  exports.Bind("Base", base);
  exports.Bind("Derived", derived);
  exports.Func("make_vec", make_vec)
    .Func("vec_sum", vec_sum)
    .Func("scale_vec", scale_vec)
    .Func("holder_vec_x", holder_vec_x)
    .Func("holder_vec_alias", holder_vec_alias)
    .Func("same_counter", same_counter)
    .Func("get_item", get_item)
    .Func("item_value", item_value)
    .Func("item_ref_value", item_ref_value)
    .SquirrelFuncDeclString(free_items, "free_items(): null")
    .SquirrelFuncDeclString(item_checked_value, "item_checked_value(item: instance): int")
    .Func("read_base_id", read_base_id)
    .Func("next_color", next_color)
    .Func("add_ints", add_ints)
    .Func("half", half)
    .Func("negate", negate)
    .Func("join", join)
    .Func("inner_chars", inner_chars)
    .Func("call_with", call_with);
  module_mgr->addNativeModule("test.sqrat", exports);
}
