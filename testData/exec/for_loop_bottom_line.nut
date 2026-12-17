// The condition and the modifier of a for loop run after the body too:
// there the caller frame must still show the for line

let { getstackinfos } = require("debug")

function cond(i) {
  println($"cond {i}: line {getstackinfos(2).line}")
  return i < 2
}

function step(i) {
  println($"step {i}: line {getstackinfos(2).line}")
  return i + 1
}

for (local i = 0; cond(i); i = step(i)) {
  local a = i
  a = a * 3
}
