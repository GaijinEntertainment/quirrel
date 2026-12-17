function negZero() {
  if (-0.0)
    return 1
  return 0
}

function posZero() {
  if (0.0)
    return 1
  return 0
}

function nonZeroFloat() {
  if (1.0)
    return 1
  return 0
}

function trueLiteral() {
  if (true)
    return 1
  return 0
}

function nonZeroInt() {
  if (1)
    return 1
  return 0
}

function stringLiteral() {
  if ("s")
    return 1
  return 0
}

function nullLiteral() {
  if (null)
    return 1
  return 0
}

return [negZero, posZero, nonZeroFloat, trueLiteral, nonZeroInt, stringLiteral, nullLiteral]
