class B {}
let t = {}
let arr = [1, 2]

function instanceofBitwise(a) {
  return (a instanceof B) & 1
}

function inBitwise(a) {
  return (a in t) & 1
}

function instanceofLogical(a) {
  return (a instanceof B) && a.len() > 0
}

function instanceofRelative(a) {
  return (a instanceof B) > 1
}

function instanceofIndex(a) {
  return arr[a instanceof B]
}

function instanceofIn(a) {
  return (a instanceof B) in t
}

function isEnabled(v) {
  return v
}

function instanceofSetter(a) {
  isEnabled(a instanceof B)
}

return [instanceofBitwise, inBitwise, instanceofLogical, instanceofRelative, instanceofIndex, instanceofIn, instanceofSetter]
