function thrice(t) {
  t.a = 1
  t.a = 2
  t.a = 3
  return t
}

function readInSecond(foo) {
  local a = 0
  a = foo()
  a = a + 1
  a = 3
  return a
}

return [thrice, readInSecond]
