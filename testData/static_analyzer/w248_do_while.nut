#allow-switch-statement

function exitOnNotNull(t) {
  local z = null
  do {
    z = t?.q
  } while (z == null)
  return z.foo
}

function exitOnNotNullNegated(t) {
  local z = null
  do {
    z = t?.q
  } while (!(z != null))
  return z.foo
}

function breakSkipsCondition(t, c) {
  local z = null
  do {
    z = t?.q
    if (c)
      break
  } while (z == null)
  return z.foo
}

function breakOfInnerLoop(t, arr) {
  local z = null
  do {
    z = t?.q
    foreach (v in arr)
      if (v)
        break
  } while (z == null)
  return z.foo
}

function breakInSwitch(t, k) {
  local z = null
  do {
    switch (k) {
      case 1:
        print(k)
        break
    }
    z = t?.q
  } while (z == null)
  return z.foo
}

function exitOnNull(t) {
  local z = null
  do {
    z = t?.q
  } while (z != null)
  return z.foo
}

return [exitOnNotNull, exitOnNotNullNegated, breakSkipsCondition, breakOfInnerLoop,
  breakInSwitch, exitOnNull]
