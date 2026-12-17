// Coverage: sqdedupshrinker.cpp (exposed as base func deduplicate_object()).
// deduplicate_object(obj) freezes obj (and children) in place and, internally,
// dedups binary-equal objects against a cache. Exercises table & array shrink,
// the simple-types cache store + hit, nested recursion, non-simple-type
// rejection, the >CACHE_ITEMS_LIMIT path, the cyclic-reference guard, and null.

function caught(fn) {
  try { fn(); return "ok" }
  catch (e) { return "frozen" }
}

// simple table -> cached + frozen immutable
local t = { a = 1, b = "two", c = 3.0, d = true }
deduplicate_object(t)
println(type(t))                           // table
println(caught(function() { t.a = 99 }))   // frozen (immutable after dedup)

// simple array -> shrunk + cached + frozen
local arr = [1, 2, 3, "x", false]
deduplicate_object(arr)
println(type(arr))                         // array
println(caught(function() { arr.append(6) }))  // frozen

// two binary-equal tables in a row: store then cache-hit branch
deduplicate_object({ k = 1, s = "z" })
deduplicate_object({ k = 1, s = "z" })
// two binary-equal arrays: store then cache-hit branch
deduplicate_object([10, 20, 30])
deduplicate_object([10, 20, 30])
println("dedup-pairs-ok")

// nested tables/arrays -> recursion into children
local nested = { inner = { x = 1, y = 2 }, list = [1, [2, 3], { z = 9 }] }
deduplicate_object(nested)
println(type(nested.inner))                // table
println(type(nested.list))                 // array

// non-simple value types (function value) -> simpleTypes=false (no caching)
local ns = { fn = function() { return 1 }, n = 5 }
deduplicate_object(ns)
println(ns.n)                              // 5

// table larger than the cache item limit (>20 entries)
local big = {}
for (local i = 0; i < 30; i++)
  big[i.tostring()] <- i
deduplicate_object(big)
println(big.len())                         // 30

// array larger than the limit
local biga = []
for (local i = 0; i < 30; i++)
  biga.append(i)
deduplicate_object(biga)
println(biga.len())                        // 30

// cyclic array reference -> visited-guard prevents infinite recursion
local cyc = [1]
cyc.append(cyc)
deduplicate_object(cyc)
println("cycle-ok")

// null is accepted
deduplicate_object(null)
println("null-ok")

let host = freeze([{ x = 1 }])
let copy = clone host[0]
deduplicate_object([copy, host])
assert(host[0] != copy)

foreach (values in [[1, true], [0, 0x8000000000000000]]) {
  let group = [{ [1] = values[0] }, { [1] = values[0] }, { [1] = values[1] }]
  deduplicate_object(group)
  assert(group[0] == group[1] && group[0] != group[2])
}

let mapped = [[1, 2, 3].map(@(v) v * 2), [2, 4, 6]]
deduplicate_object(mapped)
assert(mapped[0] == mapped[1])

let keys = [{ x = 1 }.keys(), { x = 2 }.keys()]
deduplicate_object(keys)
assert(keys[0] == keys[1])

let colliding = [{ [0] = 1, [-1] = 2 }, { [0] = 1, [-1] = 2 }]
deduplicate_object(colliding)
assert(colliding[0] == colliding[1])
