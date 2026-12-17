function callInCondition(t, s) {
  local res = null
  if (t.tryParse(s, @(v) res = v))
    return res.value
  return 0
}

function callInNegatedCondition(t, s) {
  local res = null
  if (!t.tryParse(s, @(v) res = v))
    return 0
  return res.value
}

function callInElse(t, s) {
  local res = null
  if (t.tryParse(s, @(v) res = v))
    print("ok")
  else
    return res.value
  return 0
}

function noCallInCondition(t, c) {
  let res = t?.x
  if (c)
    return res.value
  return 0
}

function callInAndCondition(a, t, s) {
  local res = null
  if (a && t.tryParse(s, @(v) res = v))
    return res.value
  return 0
}

function callOutsideCondition(t, s) {
  local res = null
  let ok = t.tryParse(s, @(v) res = v)
  if (ok)
    return res.value
  return 0
}

return [callInCondition, callInNegatedCondition, callInElse, noCallInCondition,
  callInAndCondition, callOutsideCondition]
