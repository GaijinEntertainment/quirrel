// ++ and -- on locals and on captured variables: prefix and postfix, value used or not,
// each value type and error

function attempt(name, f) {
  try
    println($"{name}: {f()}")
  catch (e)
    println($"{name}: error: {e}")
}

class Num {
  v = 0
  constructor(v) { this.v = v }
  function _add(d) { return this.getclass()(this.v + d * 10) }
  function _sub(d) { return this.getclass()(this.v - d * 100) }
  function _tostring() { return $"Num({this.v})" }
}

local i = 5
i++
++i
i--
--i
println($"int statements: {i}")
let a = i++
let b = ++i
let c = i--
let d = --i
println($"int values: {a} {b} {c} {d} {i}")

local f = 0.5
f++
let g = f--
let h = ++f
println($"float: {f} {g} {h}")

local s = "s"
s++
let t = ++s
println($"string: {s} {t}")

local n = Num(1)
n++
let old = n--
println($"overloads: {n} {old}")

local sum = 0, steps = 0
for (local k = 0; k < 10; k++)
  sum += k
for (local k = 0, m = 10; k < m; k++, m--)
  steps++
local last = -1
for (local k = 0; k < 3; last = k++) {}
println($"for loops: {sum} {steps} {last}")

local q = 0;
(q++)
for (local k = 0; k < 3; (q++))
  k++
println($"parenthesized: {q}")

local captured = 10
let inc = function() { captured++; return captured-- }
let r = inc()
println($"captured: {r} {captured}")
let pre = @() ++captured
println($"captured prefix: {pre()} {captured}")

attempt("null ++", function() { local x = null; x++; return x })
attempt("null --", function() { local x = null; --x; return x })
attempt("table ++", function() { local x = {}; x++; return x })
attempt("captured null --", function() { local x = null; let dec = function() { x--; }; dec(); return x })
