// `o.f op= v` with a literal field name: each receiver kind, operator and error

from "test.sqrat" import Vec

function attempt(name, f) {
  try
    println($"{name}: {f()}")
  catch (e)
    println($"{name}: error: {e}")
}

class Point {
  x = 10
  y = 0.5
  s = "a"
  function shift(d) {
    this.x += d
    return this.x
  }
}

let p = Point()
p.x += 5
p.x -= 3
p.x *= 4
p.x /= 6
p.x %= 5
println($"instance int: {p.x}")
p.y += 1
p.y *= 3
p.y -= 0.25
p.y /= 2
println($"instance float: {p.y}")
p.x += 0.5
println($"int field += float: {p.x}")
p.s += 1
p.s += "b"
println($"string field: {p.s}")
println($"in a method: {p.shift(7)}")

let t = { n = 1, f = -0.0 }
t.n += 1
t.n -= 1
t.n += 100000000000
t.n -= -2147483648
println($"table int: {t.n}")
t.f -= 0
println($"-0.0 -= 0 keeps the sign: {t.f}")

let r = (t.n += 1)
println($"result of the expression: {r} {t.n}")

// the right side runs before the field is read
let o = { x = 10 }
o.x += (function() { o.x = 100; return 1 })()
println($"right side first: {o.x}")

// a field named like a type method
let m = { len = 1 }
m.len += 2
println($"type method name: {m.len}")

// the value overloads the operator
class Num {
  v = 0
  constructor(v) { this.v = v }
  function _add(d) { return { v = this.v + d } }
}
let h = { num = Num(1) }
h.num += 2
println($"_add on the value: {h.num.v}")

// the overload grows the table that holds the field
let g = { num = null }
class Grow {
  v = 0
  constructor(v) { this.v = v }
  function _add(d) {
    for (local i = 0; i < 64; i++)
      g.$rawset($"k{i}", i)
    return { v = this.v + d }
  }
}
g.num = Grow(1)
g.num += 2
println($"_add that grows the table: {g.num.v}")
g.num = null

// the instance has _get and _set
class Proxy {
  store = null
  constructor() { this.store = { v = 1 } }
  function _get(k) { return this.store[k] }
  function _set(k, v) { this.store[k] = v }
}
let px = Proxy()
px.v += 5
println($"_get and _set: {px.store.v}")

let vec = Vec(5.0, 1.0)
vec.x += 3
println($"native field: {vec.x}")

attempt("missing table key", function() { let x = { a = 1 }; x.b += 1; return x.b })
attempt("missing instance field", function() { let x = Point(); x.q += 1; return x.q })
attempt("frozen table", function() { let x = freeze({ a = 1 }); x.a += 1; return x.a })
attempt("frozen instance", function() { let x = freeze(Point()); x.x += 1; return x.x })
attempt("frozen table, missing key", function() { let x = freeze({ a = 1 }); x.b += 1; return x.b })
attempt("frozen instance, missing field", function() { let x = freeze(Point()); x.q += 1; return x.q })
attempt("frozen instance with _get", function() { let x = freeze(Proxy()); x.v += 1; return x.store.v })
attempt("frozen table, failing op", function() { let x = freeze({ a = null }); x.a += 1; return x.a })
attempt("integer division by zero", function() { let x = Point(); x.x /= 0; return x.x })
attempt("null operand", function() { let x = Point(); x.x += null; return x.x })
attempt("method as a value", function() { let x = Point(); x.shift += 1; return x.shift })
attempt("string -= int", function() { let x = Point(); x.s -= 1; return x.s })
attempt("missing slot named like a type method", function() { let x = {}; x.len += 1; return x.len })
attempt("the same with #forbid-implicit-type-methods",
  compilestring("#forbid-implicit-type-methods\nlet x = {}\nx.len += 1\nreturn x.len", "forbid"))
