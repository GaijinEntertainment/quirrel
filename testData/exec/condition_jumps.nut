// && || and ! in the conditions of if, while, do-while, for and ?:
// for operands of each truth, with the order in which the operands run

let vals = [null, false, true, 0, 1, 0.0, -0.0, 2.5, "", "s", [], {}]

local trace = ""
function op(name, v) {
  trace = $"{trace}{name}"
  return v
}

function bit(c) { return c ? "1" : "0" }

function shapes2(a, b) {
  local r = ""
  trace = ""
  if (op("a", a) && op("b", b)) r = $"{r}1"; else r = $"{r}0"
  if (op("a", a) || op("b", b)) r = $"{r}1"; else r = $"{r}0"
  if (!(op("a", a) && op("b", b))) r = $"{r}1"; else r = $"{r}0"
  if (!(op("a", a) || op("b", b))) r = $"{r}1"; else r = $"{r}0"
  if (!op("a", a) || op("b", b)) r = $"{r}1"; else r = $"{r}0"
  if (op("a", a) && !op("b", b)) r = $"{r}1"; else r = $"{r}0"
  if (op("a", a) && op("b", b)) r = $"{r}1"
  if (!!op("a", a) || !op("b", b)) r = $"{r}1"
  r = $"{r} {(op("a", a) && op("b", b)) ? "t" : "f"}{(op("a", a) || op("b", b)) ? "t" : "f"}"
  r = $"{r}{!(op("a", a) || op("b", b)) ? "t" : "f"}"

  local n = 0
  while (n < 2 && (op("a", a) || op("b", b))) n++
  r = $"{r} {n}"
  n = 0
  while (!(op("a", a) && op("b", b)) && n < 3) n++
  r = $"{r}{n}"
  n = 0
  do { n++ } while (n < 2 && (op("a", a) && op("b", b)))
  r = $"{r}{n}"
  n = 0
  do { n++ } while ((op("a", a) || op("b", b)) && n < 3)
  r = $"{r}{n}"
  n = 0
  do { n++ } while (!(op("a", a) && !op("b", b)) && n < 3)
  r = $"{r}{n}"
  n = 0
  for (local i = 0; i < 2 && (op("a", a) || !op("b", b)); i++) n++
  r = $"{r}{n}"
  n = 0
  for (local i = 0; (op("a", a) && op("b", b)) && i < 3; i++) n++
  r = $"{r}{n}"
  let va = op("a", a) && op("b", b)
  let vo = op("a", a) || op("b", b)
  return $"{r} {bit(va)}{bit(vo)} {trace}"
}

foreach (i, a in vals) {
  local row = ""
  foreach (b in vals)
    row = $"{row} {shapes2(a, b)} |"
  println($"pairs {i}:{row}")
}

let small = [null, true, 0, "s"]

function shapes3(a, b, c) {
  local r = ""
  trace = ""
  if ((op("a", a) && op("b", b)) || op("c", c)) r = $"{r}1"; else r = $"{r}0"
  if (op("a", a) && (op("b", b) || op("c", c))) r = $"{r}1"; else r = $"{r}0"
  if ((op("a", a) || op("b", b)) && op("c", c)) r = $"{r}1"; else r = $"{r}0"
  if (op("a", a) || (op("b", b) && op("c", c))) r = $"{r}1"; else r = $"{r}0"
  if (!(op("a", a) || !op("b", b)) && op("c", c)) r = $"{r}1"; else r = $"{r}0"
  if (!((op("a", a) && op("b", b)) || op("c", c))) r = $"{r}1"; else r = $"{r}0"
  if ((op("a", a) ? op("b", b) : op("c", c)) && true) r = $"{r}1"; else r = $"{r}0"
  r = $"{r} {((op("a", a) || op("b", b)) && !op("c", c)) ? "t" : "f"}"
  local n = 0
  while (n < 2 && ((op("a", a) && op("b", b)) || op("c", c))) n++
  r = $"{r}{n}"
  return $"{r} {trace}"
}

foreach (a in small)
  foreach (b in small) {
    local row = ""
    foreach (c in small)
      row = $"{row} {shapes3(a, b, c)} |"
    println($"triples {a} {b}:{row}")
  }

// constants decide at compile time; an operand after a decided one must not run
const T = true
const F = false
const Z = 0
function consts(x) {
  local r = ""
  trace = ""
  if (T && op("x", x)) r = $"{r}1"; else r = $"{r}0"
  if (F && op("x", x)) r = $"{r}1"; else r = $"{r}0"
  if (op("x", x) || T) r = $"{r}1"; else r = $"{r}0"
  if (T || op("x", x)) r = $"{r}1"; else r = $"{r}0"
  if (!F && !Z && op("x", x)) r = $"{r}1"; else r = $"{r}0"
  if (T && F) r = $"{r}1"; else r = $"{r}0"
  if (Z == 0 && op("x", x)) r = $"{r}1"; else r = $"{r}0"
  if (null || op("x", x)) r = $"{r}1"; else r = $"{r}0"
  if ("" && 1) r = $"{r}1"; else r = $"{r}0"
  r = $"{r} {(F || op("x", x)) ? "t" : "f"}{(T && !op("x", x)) ? "t" : "f"}"
  local n = 0
  while (true) { if (++n > 2) break }
  r = $"{r} {n}"
  n = 0
  while (F || (n < 2 && T)) n++
  r = $"{r}{n}"
  n = 0
  do { n++ } while (false)
  r = $"{r}{n}"
  n = 0
  do { n++ } while (T && n < 3)
  r = $"{r}{n}"
  n = 0
  for (;;) { if (++n > 3) break }
  r = $"{r}{n}"
  n = 0
  for (; true && n < 4;) n++
  r = $"{r}{n}"
  n = 0
  for (; false;) n++
  r = $"{r}{n}"
  n = 0
  do { if (++n > 2) break } while (true)
  r = $"{r}{n}"
  n = 0
  for (; T;) { if (++n > 3) break }
  r = $"{r}{n}"
  return $"{r} {trace}"
}

foreach (x in [null, 1])
  println($"consts {x}: {consts(x)}")

// leaves that fold into compare jumps, break and continue under a compound condition
class K {}
function leaves(x) {
  local r = ""
  if (x != null && x > 1) r = $"{r}a"
  if (x == null || x < 0.5) r = $"{r}b"
  if (!(x == null) && !(x >= 2)) r = $"{r}c"
  if (x != null && "len" in {len = 1} && !(x instanceof K)) r = $"{r}d"
  local n = 0, i = 0
  while (i < 10 && (x == null || i < x)) {
    i++
    if (i == 2 && x != null) continue
    if (i > 6 || (x != null && i == x + 1)) break
    n++
  }
  r = $"{r} {n} {i}"
  n = 0
  for (local j = 0; j < 8 && !(x != null && j >= x); j++) {
    if (j % 2 == 0 && j > 0) continue
    n += j
  }
  return $"{r} {n}"
}

foreach (x in [null, -1, 0, 1, 1.5, 2, 3, 5])
  println($"leaves {x}: {leaves(x)}")

// an operand that fails at run time still fails only when it runs
foreach (x in [false, true]) {
  try {
    if (x && 1 / 0) println("unreachable")
    println($"div {x}: skipped")
  } catch (e) {
    println($"div {x}: {e}")
  }
}

// a loop or ?: condition does not fold, so its error stays a runtime error
function failWhile() { while (1 / 0) {} }
function failDo() { do {} while (1 / 0) }
function failFor() { for (; 1 / 0;) {} }
function failTernary() { return 1 / 0 ? trace : 2 }
foreach (i, f in [failWhile, failDo, failFor, failTernary]) {
  try {
    f()
    println($"fail {i}: no error")
  } catch (e) {
    println($"fail {i}: {e}")
  }
}

// a compare argument before a ternary on && || or !: the first jump follows the compare
function show(p, q) { return $"{p} {q}" }
function args(a, b, x, y) {
  return $"{show(a < b, (x && y) ? 1 : 2)} {show(a >= b, !x ? 1 : 2)} {show(a <= b, (x || !y) ? 1 : 2)}"
}
foreach (x in [null, 1])
  foreach (y in [false, true])
    println($"args {x} {y}: {args(1, 2, x, y)} {args(2, 1, x, y)}")
