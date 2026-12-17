from "math" import Int64
from "deep" import copy_graph, is_relaxed_equal, is_strict_equal

function check(value, decimal) {
  assert(value instanceof Int64)
  assert(typeof value == "Int64")
  assert(value.tostring() == decimal)
  assert(value.isEqual(Int64(decimal)))
}

function rejects(f, message = null) {
  try { f() }
  catch (err) { return message == null || err == message }
  return false
}

let lo = Int64("-9223372036854775808")
let hi = Int64("9223372036854775807")
let wide = Int64("9007199254740993")
foreach (n in [0, -1, 9007199254740993, 9223372036854775807, -9223372036854775807 - 1]) {
  let boxed = Int64(n)
  assert(boxed.tointeger() == n)
  assert(is_relaxed_equal(n, boxed) && is_relaxed_equal(boxed, n))
  assert(is_relaxed_equal([boxed], [n]) && is_relaxed_equal([n], [boxed]))
  assert(!is_strict_equal(boxed, n) && !is_strict_equal(n, boxed))
}
foreach (other in [9007199254740992, null, true, 0.0, "9007199254740993", {}])
  assert(!is_relaxed_equal(wide, other) && !is_relaxed_equal(other, wide))
assert(!is_relaxed_equal(Int64(0), null) && !is_relaxed_equal(null, Int64(0)))
assert(!is_relaxed_equal(Int64(0), 0.0) && !is_relaxed_equal(0.0, Int64(0)))
local intMin = 1
while (intMin > 0)
  intMin = intMin << 1
let intMax = ~intMin
assert(lo.tointeger() == intMin && hi.tointeger() == intMax)
assert(Int64(intMin).tointeger() == intMin && Int64(intMax).tointeger() == intMax)
if (!lo.isEqual(intMin)) {
  assert((Int64(intMin) - 1).tointeger() == intMin)
  assert((Int64(intMax) + 1).tointeger() == intMax)
}
check(lo, "-9223372036854775808")
check(hi, "9223372036854775807")
check(Int64(wide), "9007199254740993")
check(Int64("+00042"), "42")
check(Int64("-0"), "0")
let embeddedNul = "".concat("7", (0).tochar(), "9")
assert(embeddedNul.len() == 3 && embeddedNul[1] == 0)
foreach (s in ["", "+", "-", " 1", "1 ", "1.0", "1e3", "0x10", embeddedNul,
               "9223372036854775808", "-9223372036854775809"])
  assert(rejects(@() Int64(s)), $"accepted decimal '{s}'")
assert(rejects(@() Int64(1.5)))
assert(rejects(@() Int64()))
let raw = Int64.instance()
foreach (f in [@() raw.tostring(), @() clone raw, @() raw.tofloat(), @() raw.tointeger(), @() Int64(raw)])
  assert(rejects(f))
assert(!Int64(1).isEqual(raw))
assert(lo.tofloat() == -9.223372036854776e18 && hi.tofloat() == 9.223372036854776e18)
assert(Int64(-42).tofloat() == -42.0)
assert(rejects(@() class (Int64) {}))
assert(Int64(-42).isEqual(-42))
assert(!wide.isEqual(Int64("9007199254740992")))
assert(!Int64(1).isEqual(1.0))

check(wide + 1, "9007199254740994")
check(hi + lo, "-1")
check(lo - lo, "0")
check(wide - 2, "9007199254740991")
check(-wide, "-9007199254740993")
check((-wide) * 3, "-27021597764222979")
check(Int64("-4294967296") * Int64("2147483648"), "-9223372036854775808")
check(Int64(-7) * Int64(-3), "21")
check(lo * 0, "0")
check((-wide) / 2, "-4503599627370496")
check(wide / Int64(-2), "-4503599627370496")
check((-wide) / Int64(-2), "4503599627370496")
check((-wide) % 2, "-1")
check(wide % Int64(-2), "1")
check(lo % -1, "0")
check(lo / 1, "-9223372036854775808")
assert(lo < hi && wide > Int64("9007199254740992"))
assert((wide <=> clone wide) == 0)
assert(lo.cmp(0) == -1 && Int64(0).cmp(0) == 0 && hi.cmp(0) == 1)

check(hi + 1, lo.tostring())
check(lo + -1, hi.tostring())
check(lo - 1, hi.tostring())
check(hi - -1, lo.tostring())
check(hi * 2, "-2")
check(hi * hi, "1")
check(lo * 2, "0")
check(lo * -1, lo.tostring())
check(Int64(-1) * lo, lo.tostring())
check(lo / -1, lo.tostring())
check(-lo, lo.tostring())
foreach (f in [@() wide / 0, @() wide % Int64(0)])
  assert(rejects(f, "Int64 division by zero"))
foreach (f in [@(a, b) a + b, @(a, b) a - b, @(a, b) a * b, @(a, b) a / b, @(a, b) a % b])
  assert(rejects(@() f(wide, 1.5)))

let cloned = clone wide
check(cloned, "9007199254740993")
assert(rejects(@() Int64.constructor.call(cloned, 0)))
let cloneMethod = Int64.getmetamethod("_cloned")
assert(cloneMethod != null)
assert(rejects(@() cloneMethod.call(cloned, lo)))
assert(rejects(function() { cloned.value = 0 }))
check(cloned, "9007199254740993")
let nested = { items = [wide, { value = lo }] }
let copied = copy_graph(nested)
assert(copied.items != nested.items)
check(copied.items[0], "9007199254740993")
check(copied.items[1].value, "-9223372036854775808")
check(wide, "9007199254740993")
println("Int64 arithmetic OK")
