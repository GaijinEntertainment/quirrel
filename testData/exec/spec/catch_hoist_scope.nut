// The catch variable is block-scoped to the catch body. Closure hoisting (-optCH,
// always on in tests) must not let it leak past the try: there 'cap' binds to the outer
// local, so the leaf closure captures it and must hoist no higher than makeSingle's body.
function makeSingle() {
  let cap = "outer-single"
  return function mid() {
    return function leaf() {
      try { throw "x" }
      catch (cap) { }
      return cap
    }
  }
}

println(makeSingle()()())
