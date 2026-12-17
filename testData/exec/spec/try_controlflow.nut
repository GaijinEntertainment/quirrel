// return out of a try body (POPTRAP must pop the trap)
function early() {
  try { return "early" }
  catch (_e) { return "BUG" }
}
println(early())

// break out of a loop from inside a try
foreach (i in [0, 1, 2]) {
  try {
    if (i == 1) break
    println($"iter {i}")
  }
  catch (_e) { println("BUG break") }
}

// continue from inside a try
foreach (i in [0, 1, 2]) {
  try {
    if (i == 1) continue
    println($"body {i}")
  }
  catch (_e) { println("BUG continue") }
}

// generator: yield inside a try, then a throw caught in the generator
function gen() {
  try {
    yield 1
    throw "fail"
  }
  catch (e) { yield $"caught {e}" }
}
local g = gen()
println(resume g)
println(resume g)
