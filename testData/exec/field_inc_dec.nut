// `o.f++`, `++o.f`, `o.f--` and `--o.f` with a literal field name: each receiver kind,
// the value of the expression, and errors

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
  static count = 0
  function bump() {
    this.x++
    let old = this.x--
    return $"{old} {++this.x}"
  }
}

let p = Point()
p.x++
++p.x
p.x--
println($"instance int: {p.x}")
p.y++
--p.y
p.y--
println($"instance float: {p.y}")
println($"in a method: {p.bump()} {p.x}")
p.s++
println($"string field: {p.s}")
attempt("field of a class", function() { Point.count++; return Point.count })

let t = { n = 1 }
let pre = ++t.n
let post = t.n++
let preDec = --t.n
let postDec = t.n--
println($"table: {pre} {post} {preDec} {postDec} {t.n}")
println($"in an expression: {t.n++ + t.n++} {t.n}")

// the receiver is a temporary and is evaluated once
local calls = 0
function get() {
  calls++
  return t
}
let tmpPost = get().n++
let tmpPre = ++get().n
get().n--
println($"temporary receiver: {tmpPost} {tmpPre} {t.n} calls {calls}")

// a field named like a type method
let m = { len = 1 }
m.len++
println($"type method name: {m.len}")

// the value overloads the operator
class Counter {
  v = 0
  constructor(v) { this.v = v }
  function _add(d) { return { v = $"add {d}" } }
  function _sub(d) { return { v = $"sub {d}" } }
}
let h = { inc = Counter(5), dec = Counter(5) }
let oldC = h.inc++
--h.dec
println($"overloads: {oldC.v} {h.inc.v} {h.dec.v}")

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
g.num++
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
let pxOld = px.v++
++px.v
println($"_get and _set: {pxOld} {px.store.v}")

let vec = Vec(5.0, 1.0)
let vecOld = vec.x++
--vec.y
println($"native field: {vecOld} {vec.x} {vec.y}")

attempt("missing table key", function() { let x = { a = 1 }; x.b++; return x.b })
attempt("missing instance field", function() { let x = Point(); ++x.q; return x.q })
attempt("frozen table", function() { let x = freeze({ a = 1 }); x.a++; return x.a })
attempt("frozen instance", function() { let x = freeze(Point()); return x.x++ })
attempt("frozen table, missing key", function() { let x = freeze({ a = 1 }); x.b--; return x.b })
attempt("frozen table, failing op", function() { let x = freeze({ a = null }); x.a++; return x.a })
attempt("null field", function() { let x = { a = null }; return x.a++ })
attempt("method as a value", function() { let x = Point(); x.bump++; return x.bump })
attempt("string --", function() { let x = Point(); x.s--; return x.s })
attempt("missing slot named like a type method", function() { let x = {}; x.len++; return x.len })
attempt("the same with #forbid-implicit-type-methods",
  compilestring("#forbid-implicit-type-methods\nlet x = {}\nx.len++\nreturn x.len", "forbid"))
