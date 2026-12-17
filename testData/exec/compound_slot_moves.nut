// `t[k]++` and `t[k] += v` with a computed key, when the op runs script code that grows,
// shrinks or changes the container: the result must go to the slot as it is after the op

function attempt(name, f) {
  try
    println($"{name}: {f()}")
  catch (e)
    println($"{name}: error: {e}")
}

function key(k) { return k }

let t = { n = 1, f = 0.5 }
t[key("n")]++
t[key("n")] += 2
t[key("f")] -= 1
println($"numbers in a table: {t.n} {t.f}")
let arr = [1, 2.5]
arr[key(0)]--
arr[key(1)] *= 2
println($"numbers in an array: {arr[0]} {arr[1]}")

let g = { num = null }
class GrowTable {
  v = 0
  constructor(v) { this.v = v }
  function _add(d) {
    for (local i = 0; i < 64; i++)
      g.$rawset($"k{i}", i)
    return { v = this.v + d }
  }
}
g.num = GrowTable(1)
let old = g[key("num")]++
println($"table grows in _add, postfix: {old.v} {g.num.v}")
g.num = GrowTable(1)
g[key("num")] += 5
println($"table grows in _add, +=: {g.num.v}")
g.num = null

let a = [null]
class GrowArray {
  v = 0
  constructor(v) { this.v = v }
  function _add(d) {
    for (local i = 0; i < 1000; i++)
      a.append(i)
    return { v = this.v + d }
  }
}
a[0] = GrowArray(1)
++a[key(0)]
println($"array grows in _add: {a[0].v} {a.len()}")
a.clear()

let s = { str = "a" }
class Name {
  function _tostring() {
    for (local i = 0; i < 64; i++)
      s.$rawset($"k{i}", i)
    return "b"
  }
}
s[key("str")] += Name()
println($"table grows in _tostring: {s.str}")

class Remove {
  function _add(_d) {
    this.owner.$rawdelete("x")
    return "result"
  }
  owner = null
}
attempt("_add deletes the key", function() {
  let r = { x = Remove() }
  r.x.owner = r
  r[key("x")]++
  return r?.x
})

class Shrink {
  function _add(_d) {
    this.owner.resize(1)
    return "result"
  }
  owner = null
}
attempt("_add shrinks the array", function() {
  let r = [0, 0, Shrink()]
  r[2].owner = r
  r[key(2)] += 1
  return r.len()
})
