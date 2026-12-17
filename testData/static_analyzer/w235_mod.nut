let div = 5 / 2
let mod = 5 % 2
let modEq = function(x) {
  let zero = 0
  x = 7
  x %= 2
  x %= zero
  return x
}
let divEq = function(x) {
  x = 7
  x /= 2
  return x
}

return [div, mod, modEq, divEq]
