// _lock must see the caller frame at the line of the class expression

let { getstackinfos } = require("debug")

local lockLine = 0

function newBase() {
  return class {
    function _lock() {
      lockLine = getstackinfos(2).line
    }
  }
}

function isLockLine(_obj, line) {
  return lockLine == line
}

function derivedClass(n) {
  let B = newBase()
  local a = n
  a = a * 3
  return isLockLine(class(B) {}, getstackinfos(1).line)
}

function instance(n) {
  let C = newBase()
  local a = n
  a = a * 3
  return isLockLine(C(), getstackinfos(1).line)
}

println($"Derived class: {derivedClass(1)}")
println($"Instance: {instance(1)}")
