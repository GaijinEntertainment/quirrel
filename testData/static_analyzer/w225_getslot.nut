function slot(a, i) {
  if (i > 0)
    return a[i]
}

function nullableSlot(a, i) {
  if (i > 0)
    return a?[i]
}

function field(a, i) {
  if (i > 0)
    return a.x
}

function allPathsSlot(a, i) {
  if (i > 0)
    return a[i]
  return a[0]
}

function mixedReturn(a, i, b) {
  if (b)
    return a[i]
  return {}
}

return [slot, nullableSlot, field, allPathsSlot, mixedReturn]
