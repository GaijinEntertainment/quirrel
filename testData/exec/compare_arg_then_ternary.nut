// A compare in one call argument, then a ternary on a local in the next one:
// the jump of the ternary must test the local, and the compare must stay a value
function show(p, q) { return $"{p} {q}" }

let obj = { m = @(p, q) $"{p} {q}" }

function f(a, b, x) {
  return [
    show(a < b, x ? 1 : 2),
    show(a >= b, x ? "y" : "n"),
    show(a <=> b, x ? 1 : 2),
    obj.m(a <= b, x ? 1 : 2),
    show(a > b, !x ? 1 : 2)
  ]
}

foreach (x in [true, false, null, 0, 1])
  foreach (ab in [[1, 2], [2, 1], [2, 2]])
    println($"{x} {ab[0]} {ab[1]}: {" | ".join(f(ab[0], ab[1], x))}")

// The declarations of one statement have no break between them, so the CMP that
// writes the local r comes right before the jump of the ternary on r
function grouped(a, b) {
  let r = a < b, s = r ? 1 : 2
  return $"{r} {s}"
}
foreach (ab in [[1, 2], [2, 1]])
  println($"grouped {ab[0]} {ab[1]}: {grouped(ab[0], ab[1])}")
