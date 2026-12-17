if (__name__ == "__analysis__")
  return

//-file:undefined-global
//-file:declared-never-used


local uu = ::sys.gh("fff") ?? ""
if ((uu ?? "") != "")
  print($"x: {uu}")


local regions = ::unlock?.meta.regions ?? [::unlock?.meta.region] ?? []

local regions2 = ::x ? [] : {}
let _g = regions2 ?? 123


local regions3 = ::x ? 2 : 4
let _h = regions3 != null

// This caused a false positive, but the bug was fixed
function _foo(a=null){
  let b = a
  a = a ?? 3
  return [b ?? 2, a]
}

function _countSubStr(row, subStr) {
  local res = 0
  local i = -subStr.len()
  while (i != null) {
    i = row.indexof(subStr, i + subStr.len())
    if (i != null)
      res++
  }
  return res
}

function _countSubStrWithFor(row, subStr) {
  local res = 0
  for (local i = -subStr.len(); i != null; i = row.indexof(subStr, i + subStr.len()))
    res++
  return res
}

function _checkNullableLoopCondition(row) {
  local pos = row.indexof("x")
  while (pos != null && pos < 10)
    pos = pos + 1
}

function _checkLoopCondition() {
  local x = 5
  while (x != null)
    x++
}

function _builtinMethods(t, arr, s, cfg) {
  let a = t.keys() ?? [] //warning:expr-cannot-be-null
  let b = arr.map(@(v) v + 1) ?? [] //warning:expr-cannot-be-null
  let c = s.tostring() ?? "" //warning:expr-cannot-be-null
  let vals = t.values()
  let d = vals ?? [] //warning:expr-cannot-be-null
  let e = cfg?.list.filter(@(v) v) ?? [] // ok, '?.' can stop the chain
  let f = cfg.getList?().len() ?? 0 // ok, '?()' can stop the chain
  let g = cfg.find(1) ?? 0 // ok, not a built-in that always gives a value
  let h = t.keys() == null //warning:expr-cannot-be-null
  let i = cfg?.getList().filter(@(v) v) ?? [] // ok, a '?.' two links below the call can stop the chain
  let j = ({ map = @(_) null }).map(@(v) v) ?? [] // ok, the table slot hides the built-in
  let k = ({ map = @(_) null }).$map(@(v) v) ?? [] //warning:expr-cannot-be-null
  let shadow = { len = @() null }
  let l = shadow.len() ?? 0 // ok, the slot of the bound table hides the built-in
  let m = (cfg?.list).len() ?? 0 //warning:expr-cannot-be-null
  return [a, b, c, d, e, f, g, h, i, j, k, l, m]
}

function _grownTable(f) {
  let grown = { a = 1 }
  grown.map <- @(_) null
  return grown.map(f) ?? [] // ok, the bound table can gain a slot that hides the built-in
}

function _everyBuiltin(t, arr, s) {
  let a = t.topairs() ?? [] //warning:expr-cannot-be-null
  let b = arr.totable() ?? {} //warning:expr-cannot-be-null
  let c = arr.filter(@(v) v) ?? [] //warning:expr-cannot-be-null
  let d = arr.len() ?? 0 //warning:expr-cannot-be-null
  let e = s.tointeger() ?? 0 //warning:expr-cannot-be-null
  let f = s.tofloat() ?? 0.0 //warning:expr-cannot-be-null
  let g = arr.slice(1) ?? [] //warning:expr-cannot-be-null
  let h = s.split(",") ?? [] //warning:expr-cannot-be-null
  let i = s.strip() ?? "" //warning:expr-cannot-be-null
  let j = s.toupper() ?? "" //warning:expr-cannot-be-null
  let k = s.tolower() ?? "" //warning:expr-cannot-be-null
  let l = s.replace("a", "b") ?? "" //warning:expr-cannot-be-null
  let m = ",".join(arr) ?? "" //warning:expr-cannot-be-null
  let n = s.concat(s, s) ?? "" //warning:expr-cannot-be-null
  let o = "{0}".subst(s) ?? "" //warning:expr-cannot-be-null
  let p = ({ a = 1 }).keys() ?? [] //warning:expr-cannot-be-null
  return [a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p]
}
