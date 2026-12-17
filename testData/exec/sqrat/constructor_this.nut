// A constructor builds only in an instance of its class that is not built yet

from "test.sqrat" import Vec, Vec3, Counter, Handle, CustomCtor
from "test.native" import NativeVec

function attempt(name, f) {
  try {
    println($"{name}: {f()}")
  } catch (e) {
    println($"{name}: THROW {e}")
  }
}

attempt("a built instance", @() Vec.constructor.call(Vec(1, 2), 3, 4))
attempt("an instance of another class", @() Vec.constructor.call(Counter(1), 3, 4))
attempt("a custom constructor on a built instance", @() NativeVec.constructor.call(NativeVec()))

class MyVec (Vec) {
  constructor() {
    Vec.constructor.call(this, 5, 6)
  }
}
attempt("base constructor of a script subclass", @() MyVec().sum())
attempt("the default constructor on a built instance", @() Handle.constructor.call(Handle()))
attempt("a constructor of the binding on a built instance", @() CustomCtor.constructor.call(CustomCtor()))
attempt("a constructor of the binding", @() CustomCtor().value)

class Unbuilt (Counter) {
  constructor() {}
}
attempt("a void method of an unconstructed instance", @() Unbuilt().add(1))

class GrandBaseCtor (Vec3) {
  constructor() {
    Vec.constructor.call(this, 1, 2)
  }
}
attempt("a base constructor on an instance of a native derived class", @() GrandBaseCtor().sum3())
