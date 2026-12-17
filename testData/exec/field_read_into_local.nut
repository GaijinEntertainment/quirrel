// `x = o.f` and `x = o?.f` into a local that exists: each receiver kind, a receiver
// that is the same local, and errors

from "test.sqrat" import Vec

class Node {
  value = 0
  next = null
  constructor(v, n) { this.value = v; this.next = n }
}

class Proxy {
  function _get(k) { return $"got {k}" }
}

local x = null
let t = { a = 1, inner = { b = 2 } }
x = t.a
println($"table: {x}")
x = t?.a
println($"table ?.: {x}")
x = t?.missing
println($"missing key ?.: {x}")
let none = null
x = 5
x = none?.a
println($"null receiver ?.: {x}")
x = Node(3, null).value
println($"instance: {x}")
x = Proxy().anything
println($"_get: {x}")
x = Vec(7.0, 1.0).x
println($"native field: {x}")

// the receiver is the target
local cur = { value = 1, next = { value = 2, next = { value = 3, next = null } } }
local sum = 0
while (cur != null) {
  sum += cur.value
  cur = cur.next
}
println($"table list: {sum}")

local node = Node(1, Node(2, Node(3, null)))
sum = 0
while (node != null) {
  sum += node.value
  node = node?.next
}
println($"instance list: {sum}")

local last = t
last = last.inner
println($"nested: {last.b}")

// a value read from a frozen table is frozen too
let frozen = freeze({ inner = { b = 2 } })
x = frozen.inner
try {
  x.b = 3
  println("frozen value: written")
}
catch (e)
  println($"frozen value: {e}")

// an error leaves the local as it was
x = 42
try
  x = t.missing
catch (e)
  println($"missing key: {e}")
println($"after the error: {x}")
try
  x = Node(1, null).missing
catch (e)
  println($"missing field: {e}")
println($"after the error: {x}")

// the same when the receiver is the target
cur = { value = 5 }
try
  cur = cur.missing
catch (e)
  println($"missing key into the receiver: {e}")
println($"receiver after the error: {cur.value}")
node = Node(6, null)
node = node?.missing
println($"?. miss into the receiver: {node}")
