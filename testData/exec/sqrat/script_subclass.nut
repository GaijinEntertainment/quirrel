// A script class that extends a native class passes where the native class is expected

from "test.sqrat" import Vec, VecHolder, vec_sum, Derived, read_base_id, get_item

function attempt(name, f) {
  try {
    println($"{name}: {f()}")
  } catch (e) {
    println($"{name}: THROW {e}")
  }
}

class MyVec (Vec) {
  function twice() { return this.sum() * 2 }
}

let v = MyVec(1, 2)
attempt("base method", @() v.sum())
attempt("own method", @() v.twice())
attempt("argument of the base type", @() vec_sum(v))

class MyDerived (Derived) {}

attempt("argument of a base at an offset", @() read_base_id(MyDerived()))
attempt("argument of another type", @() vec_sum(get_item(0)))

class NoBaseCtor (Vec) {
  constructor() {}
}

attempt("native field when the base constructor did not run", @() NoBaseCtor().x)
let nullableX = @() NoBaseCtor()?.x
attempt("nullable native field when the base constructor did not run", nullableX)
attempt("nullable native field again, from the hint", nullableX)
attempt("sortby native field when the base constructor did not run", @() [NoBaseCtor(), v].sortby("x"))
attempt("native method when the base constructor did not run", @() NoBaseCtor().sum())
attempt("argument when the base constructor did not run", @() vec_sum(NoBaseCtor()))
attempt("clone when the base constructor did not run", @() clone NoBaseCtor())
attempt("field value when the base constructor did not run", function() { VecHolder().vec = NoBaseCtor() })
attempt("field value of another type", function() { VecHolder().vec = get_item(0) })
