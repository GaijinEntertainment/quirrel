// An index finds slots only, in a call as in a read; `.` and `.$` find type methods
let t = {}
let s = "abc"
let k = "len"
let h = { v = 5, f = function() { return this.v } }
let hk = "f"
class C {
  function _get(key) { return @() $"meta {key}" }
}

let cases = [
  ["t[\"len\"]",     @() t["len"]],
  ["t[\"len\"]()",   @() t["len"]()],
  ["(t[\"len\"])()", @() (t["len"])()],
  ["t[k]()",         @() t[k]()],
  ["s[k]()",         @() s[k]()],
  ["[1, 2][k]()",    @() [1, 2][k]()],
  ["t?[\"len\"]()",  @() t?["len"]()],
  ["t[\"len\"]?()",  @() t["len"]?()],
  ["t.len()",        @() t.len()],
  ["t.$len()",       @() t.$len()],
  ["s.len()",        @() s.len()],
  ["h[hk]()",        @() h[hk]()],
  ["C()[k]()",       @() C()[k]()],
]

foreach (c in cases) {
  try
    println($"{c[0]} -> {c[1]()}")
  catch (e)
    println($"{c[0]} -> ERROR: {e}")
}
