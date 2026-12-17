//-file:declared-never-used

let arr = [10, 20, 30]

function f1(v) {
  if (arr.indexof(v)) //warning:indexof-as-bool
    return 1
  return 0
}

function f2(s, p) {
  if (p != "" && (s.indexof(p))) //warning:indexof-as-bool
    return 1
  return 0
}

let f3 = @(v) !arr.indexof(v) //warning:indexof-as-bool
let f4 = @(v) arr.indexof(v) ? "yes" : "no" //warning:indexof-as-bool
let f5 = @(s) s.indexof("x") || s.indexof("y") //warning:indexof-as-bool
let f7 = @(v, ok) arr.indexof(v) && ok ? 1 : 0 //warning:indexof-as-bool

function f8(v, a, b) {
  if (a && (b || arr.indexof(v))) //warning:indexof-as-bool
    return 1
  return 0
}

function f6(v) {
  while (arr.indexof(v)) //warning:indexof-as-bool
    arr.remove(0)
  do {
    arr.remove(0)
  } while (arr.len() > 0 && arr.indexof(v)) //warning:indexof-as-bool
  for (local i = 0; arr.indexof(v + i); ++i) //warning:indexof-as-bool
    arr.remove(0)
}

function g1(v) {
  if (arr.indexof(v) != null)
    return 1
  return 0
}

let g2 = @(s) s.indexof("a") == 0
let g3 = @(v) arr.indexof(v) ?? -1
let g4 = @(v, ok) ok && arr.indexof(v)
let g5 = @(v) arr.findindex(@(e) e == v) ? 1 : 0
let g6 = @(v) [1, 2].map(@(_) arr.indexof(v))
