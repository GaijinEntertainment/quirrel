// _lock can grow the VM stack while the caller frame waits for the new class or instance

local depth = 1000

function deep(n) {
  return n > 0 ? deep(n - 1) + 1 : 0
}

// Each call goes deeper than the one before, so it always grows the stack
function growStack() {
  depth += 1000
  return deep(depth)
}

function derivedClass() {
  let B = class {
    x = 1
    function _lock() {
      growStack()
    }
  }
  let tag = "ok"
  let D = class(B) {
    y = 2
  }
  let d = D()
  return $"{tag} {d.x} {d.y}"
}

function instance() {
  let C = class {
    x = 3
    function _lock() {
      growStack()
    }
  }
  let tag = "ok"
  let c = C()
  return $"{tag} {c.x}"
}

function instanceWithConstructor() {
  let C = class {
    x = 0
    constructor(v) {
      this.x = v
    }
    function _lock() {
      growStack()
    }
  }
  let tag = "ok"
  let c = C(4)
  return $"{tag} {c.x}"
}

println($"Derived class: {derivedClass()}")
println($"Instance: {instance()}")
println($"Instance with constructor: {instanceWithConstructor()}")
