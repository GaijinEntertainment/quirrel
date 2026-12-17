from "iostream" import blob
from "debug" import collectgarbage

function checksum(t) {
  local count = 0
  local keySum = 0
  local valSum = 0
  foreach (k, v in t) {
    count++
    keySum += k
    valSum += v
  }
  return $"{count} {keySum} {valSum}"
}

function isThrown(fn) {
  try {
    fn()
    return false
  }
  catch (_e) {
    return true
  }
}

let grown = {}
local growthErrors = 0
for (local i = 0; i < 5000; i++) {
  grown[i * 7919] <- i
  if (grown[i * 7919] != i || grown.len() != i + 1)
    growthErrors++
}
for (local i = 0; i < 5000; i++)
  if (grown?[i * 7919] != i || (i * 7919 + 1) in grown)
    growthErrors++
println($"growth: {checksum(grown)} errors {growthErrors}")

local shrinkErrors = 0
for (local i = 0; i < 5000; i++) {
  if (i % 3 == 0)
    continue
  if (grown.$rawdelete(i * 7919) != i)
    shrinkErrors++
}
for (local i = 0; i < 5000; i++)
  if (((i * 7919) in grown) != (i % 3 == 0))
    shrinkErrors++
println($"shrink: {checksum(grown)} errors {shrinkErrors}")
for (local i = 0; i < 5000; i += 2)
  grown[i * 7919] <- -i
for (local i = 0; i < 5000; i++)
  assert(grown?[i * 7919] == (i % 2 == 0 ? -i : i % 3 == 0 ? i : null))
println($"regrow: {checksum(grown)}")

local chainErrors = 0
for (local size = 1; size <= 70; size++) {
  let t = {}
  for (local i = 0; i < size; i++)
    t[$"key{i}"] <- i
  for (local removed = 0; removed < size; removed++) {
    if (t.$rawdelete($"key{removed}") != removed)
      chainErrors++
    for (local i = 0; i < size; i++)
      if (($"key{i}" in t) != (i != removed) || (i != removed && t[$"key{i}"] != i))
        chainErrors++
    t[$"key{removed}"] <- removed
  }
  if (t.len() != size)
    chainErrors++
}
println($"chain removal errors {chainErrors}")

let dense = {}
for (local i = 0; i < 64; i++)
  dense[i << 20] <- i
for (local i = 0; i < 64; i += 4)
  dense.$rawdelete(i << 20)
for (local i = 0; i < 64; i += 8)
  dense[i << 20] <- 1000 + i
println($"dense: {checksum(dense)}")
dense[3 << 20] += 5
dense[5 << 20]++
println($"dense after inc: {dense[3 << 20]} {dense[5 << 20]}")

let tableKey = {}
let arrayKey = freeze([1, 2])
let Point = class {
  x = 0
}
let instanceKey = Point()
let mixed = {}
mixed[1] <- "int"
mixed[1.5] <- "float"
mixed[true] <- "bool"
mixed["1"] <- "string"
mixed[tableKey] <- "table"
mixed[arrayKey] <- "array"
mixed[instanceKey] <- "instance"
mixed[Point] <- "class"
println($"mixed: {mixed.len()} {mixed[1]} {mixed[1.5]} {mixed[true]} {mixed["1"]} {mixed[tableKey]} {mixed[arrayKey]} {mixed[instanceKey]} {mixed[Point]}")
println($"mixed misses: {1.0 in mixed} {false in mixed} {"1.5" in mixed} {{} in mixed} {[1, 2] in mixed}")
local frozenKeys = 0
foreach (k, _v in mixed)
  if (type(k) == "array" && k.is_frozen())
    frozenKeys++
println($"frozen keys: {frozenKeys}")
mixed.$rawdelete(tableKey)
mixed.$rawdelete(1)
println($"mixed after removal: {mixed.len()} {tableKey in mixed} {1 in mixed} {mixed[arrayKey]} {mixed[1.5]}")

function makeTableKeyHolder() {
  return { [{ x = 42 }] = "table key" }
}
let original = makeTableKeyHolder()
let keyHolder = clone original
original.clear()
collectgarbage()
local heldKey = keyHolder.keys()[0]
println($"table key after GC: {heldKey.x} {keyHolder[heldKey]}")
let weakKey = heldKey.weakref()
heldKey = null
keyHolder.clear()
assert(weakKey.ref() == null)

let source = {}
for (local i = 0; i < 300; i++)
  source[i * 31] <- i
for (local i = 0; i < 300; i += 5)
  source.$rawdelete(i * 31)
let cloned = clone source
let spread = { ...source }
for (local i = 0; i < 300; i += 3)
  cloned[i * 31] <- 10000 + i
for (local i = 1; i < 300; i += 3)
  spread.$rawdelete(i * 31)
println($"source: {checksum(source)}")
println($"cloned: {checksum(cloned)}")
println($"spread: {checksum(spread)}")

cloned.clear()
println($"cleared: {cloned.len()} {31 in cloned}")
for (local i = 0; i < 40; i++)
  cloned[i] <- i * i
for (local i = 0; i < 40; i++)
  assert(cloned?[i] == i * i)
println($"after clear: {checksum(cloned)}")

let frozen = freeze(clone source)
local frozenErrors = 0
foreach (k, v in source)
  if (frozen[k] != v)
    frozenErrors++
println($"frozen: {checksum(frozen)} errors {frozenErrors} set {isThrown(@() frozen[31] <- 0)} delete {isThrown(@() frozen.$rawdelete(31))}")

class Base {
  x = 1
  function getX() { return this.x }
}
class Derived(Base) {
  y = 2
  function getX() { return this.x + this.y }
  function getY() { return this.y }
}
let derived = Derived()
println($"members: {Base().getX()} {derived.getX()} {derived.getY()} {"getY" in Base}")

let stream = blob()
stream.writeobject(source)
stream.seek(0)
let restored = stream.readobject()
local restoreErrors = 0
foreach (k, v in source)
  if (restored?[k] != v)
    restoreErrors++
println($"restored: {checksum(restored)} errors {restoreErrors}")

let twins = { first = {}, second = {} }
foreach (t in [twins.first, twins.second])
  for (local i = 0; i < 20; i++)
    t[$"field{i}"] <- i
deduplicate_object(twins)
local twinErrors = 0
for (local i = 0; i < 20; i++)
  if (twins.first[$"field{i}"] != i || twins.second[$"field{i}"] != i)
    twinErrors++
println($"twins: {twins.first.len()} {twins.second.len()} errors {twinErrors} frozen {twins.first.is_frozen()} {twins.second.is_frozen()} merged {twins.first == twins.second}")
println($"sorted keys: {", ".join(spread.keys().sort().slice(0, 8))}")
