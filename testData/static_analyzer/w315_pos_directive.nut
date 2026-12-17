#pos:2:0
// lines are shifted by one, so the source text checks read other lines
function f(a, b) {
  if (a)
  // c
    println(1)
    // d
  else if (b)
    println(2)
    // e
}

return f

