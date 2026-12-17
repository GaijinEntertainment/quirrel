// The call forms that look up the function in the receiver: `.`, `.$`, `?()`
let t = {}
let sh = { len = @() "slot", v = 7, f = function() { return this.v } }
let s = "abc"
let n = null
let k = "f"
class C {
  function _get(key) { return @() $"meta {key}" }
}
class Fails {
  function _get(_key) { throw "boom" }
}
class Misses {
  function _get(_key) { throw null } // null means "no such slot"
}

let cases = [
  ["sh.$len()",   @() sh.$len()],
  ["sh.len()",    @() sh.len()],
  ["s.$len()",    @() s.$len()],
  ["t.$foo()",    @() t.$foo()],
  ["t.$len?()",   @() t.$len?()],
  ["t.$foo?()",   @() t.$foo?()],
  ["sh.f?()",     @() sh.f?()],
  ["t.f?()",      @() t.f?()],
  ["sh[k]?()",    @() sh[k]?()],
  ["t[k]?()",     @() t[k]?()],
  ["s.len?()",    @() s.len?()],
  ["n?.f?()",     @() n?.f?()],
  ["n?.$len()",   @() n?.$len()],
  ["C().$len?()", @() C().$len?()],
  ["C().foo?()",  @() C().foo?()],
  ["Fails().foo?()",  @() Fails().foo?()],
  ["Misses().foo?()", @() Misses().foo?()],
]

foreach (c in cases) {
  try
    println($"{c[0]} -> {c[1]()}")
  catch (e)
    println($"{c[0]} -> ERROR: {e}")
}

let forbidSrc = @"#forbid-implicit-type-methods
let t = {}
let sh = { len = @() ""slot"", v = 7, f = function() { return this.v } }
let k = ""f""
class C {
  function _get(key) { return @() $""meta {key}"" }
}
let res = []
foreach (c in [
  @() t.len(), @() t.$len(), @() sh.len(), @() sh.$len(), @() sh.f(), @() sh[k](),
  @() t.f?(), @() sh.f?(), @() [1, 2].$len(), @() C().foo(), @() t.foo()
]) {
  try
    res.$append(c())
  catch (e)
    res.$append($""ERROR: {e}"")
}
return res
"
foreach (i, r in compilestring(forbidSrc, "forbid")())
  println($"forbid {i}: {r}")

// With the receiver and the key both in locals, `this` must still be the receiver
let who = { name = "who", f = function() { return type(this) == "table" ? this.name : type(this) } }
function nullCallLocals(o, key) { return o[key]?() }
let forbidCallLocals = compilestring("#forbid-implicit-type-methods\nreturn @(o, key) o[key]()", "forbid_locals")()
println($"this of local o[key]?(): {nullCallLocals(who, "f")}")
println($"this of local o[key]() under forbid: {forbidCallLocals(who, "f")}")
