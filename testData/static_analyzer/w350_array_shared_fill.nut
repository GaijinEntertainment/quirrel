//-file:declared-never-used

let iostream = require("iostream")
let { blob } = iostream

class Foo {
  x = 0
}

let mkFoo = @() Foo()

// Every element gets the same mutable object
let t1 = array(5, {}) //warning:array-shared-fill
let t2 = array(5, []) //warning:array-shared-fill
let t3 = array(5, { a = 1 }) //warning:array-shared-fill
let t4 = array(5, Foo()) //warning:array-shared-fill
let t5 = array(5, clone t1) //warning:array-shared-fill
let t6 = array(5, { ...t3[0] }) //warning:array-shared-fill
let t7 = array(5, blob()) //warning:array-shared-fill
let t8 = array(5, iostream.blob()) //warning:array-shared-fill
function branches(cond, src) {
  let a = array(5, (cond ? {} : null)) //warning:array-shared-fill
  let b = array(5, src ?? []) //warning:array-shared-fill
  return [a, b]
}

let shared = {}
let t9 = array(5, shared) //warning:array-shared-fill
let alias = shared
let t10 = array(5, alias) //warning:array-shared-fill

let r1 = [].resize(5, {}) //warning:empty-array-resize //warning:array-shared-fill
let r2 = [1].resize(5, []) //warning:array-shared-fill
let grown = [1]
grown.resize(5, {}) //warning:array-shared-fill

local reassigned = {}
reassigned = 5
let r3 = [1].resize(5, reassigned) // ok, value is not known

// Explicit type annotations
function typedTable(obj: table) {
  return array(5, obj) //warning:array-shared-fill
}

function typedInstanceOrNull(obj: instance|null) {
  return array(5, obj) //warning:array-shared-fill
}

function typedLocal() {
  let obj: array = mkFoo().x == 0 ? [] : [1]
  return array(5, obj) //warning:array-shared-fill
}

function typedBinding(src) {
  let obj: array = src
  return array(5, obj) //warning:array-shared-fill
}

// ok: no shared mutable object
let k1 = array(5)
let k2 = array(5, 0)
let k3 = array(5, "s")
let k4 = array(5, null)
let k5 = array(5, @() 1)
let k6 = array(5, freeze({}))
let k7 = array(5, const {})
const C = { a = 1 }
let k8 = array(5, C)
let k9 = array(5, mkFoo()) // ok, return type is not known
let k10 = array(5, Foo) // ok, class objects are shared on purpose
let k11 = array(5).map(@(_) {})

function scalarBranches(cond, n) {
  return [array(5, cond ? 1 : 2), array(5, n ?? 0)]
}

let fill2 = @(n, v) [n, v]
let k12 = fill2(5, {})

// ok: type is not known or is a value type
let ctor5 = @(obj) array(5, obj)
let ctorAny = @(obj: any) array(5, obj)
let ctorInt = @(obj: int|string) array(5, obj)
let ctorMixed = @(obj: int|table) array(5, obj)

