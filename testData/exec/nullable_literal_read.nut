// Coverage: a?.b on a receiver of each handler arm, twice for the hint path, and the flags of some results.

class A { x = 1 }
class B { x = 2; function _get(k) { if (k == "dyn") return 42; throw null } }
let small = { a = 1, b = null }
let big = {}
for (local i = 0; i < 100; i++)
  big[$"k{i}"] <- i
let deleted = { a = 1, c = 2 }
deleted.$rawdelete("c")
let intKey = { a = 1 }
intKey[1] <- 2
let vals = [null, small, big, freeze({ a = 1 }), A(), B(), freeze(A()), A, 5, "str", [1, 2], freeze(B()), deleted, intKey]
foreach (i, v in vals) {
  for (local r = 0; r < 2; r++) {
    let row = ", ".join([v?.a, v?.b, v?.k5, v?.x, v?.dyn, v?.missing].map(@(e) e == null ? "null" : e.tostring()))
    println($"{i}: {row}")
  }
  println($"{i} flags: a {getobjflags(v?.a)}, x {getobjflags(v?.x)}, dyn {getobjflags(v?.dyn)}, missing {getobjflags(v?.missing)}")
}
println($"type method: {type(small?.keys)}, {type(freeze({ a = 1 })?.keys)}")

class E { function _get(k) { throw "boom" } }
let readB = @(o) o?.b
for (local r = 0; r < 2; r++) {
  try {
    println(readB(E()))
  } catch (e) {
    println($"_get error: {e}")
  }
}
