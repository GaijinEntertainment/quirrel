// a compound assignment of a value to itself gives a constant
function update(z) {
  z.v -= z.v
  z.v /= z.v
  z.v %= z.v
  // these must NOT warn:
  z.v += z.v
  z.v *= z.v
}
return update
