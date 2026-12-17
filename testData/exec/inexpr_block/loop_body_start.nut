#allow-compiler-internals
// The first statement of a loop body is a jump target, so the code before the
// loop must not absorb it: here the LOADNULLS of `v` and that of the block value
// would merge, and the later iterations would skip the null write of `v`

local n = 0
let a = $${
  while (true) {
    local v
    if (v != null) { println($"while: stale v = {v}"); break }
    v = 5
    if (++n > 2) break
  }
}
println($"while: {n}")

n = 0
let b = $${
  do {
    local v
    if (v != null) { println($"do-while: stale v = {v}"); break }
    v = 5
  } while (++n < 3)
}
println($"do-while: {n}")
