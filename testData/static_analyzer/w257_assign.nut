//-file:undefined-global

function assignToFields(t) {
  t.x = ::a + ::b + ::c + ::d - (::a + ::b + ::c + ::d) * ::x + 123
  t.y = ::a + ::b + ::c + ::d - (::a + ::b + ::c + ::d) * ::x + 123
}

function newSlots(t) {
  t.x <- ::a + ::b + ::c + ::d - (::a + ::b + ::c + ::d) * ::x + 123
  t.y <- ::a + ::b + ::c + ::d - (::a + ::b + ::c + ::d) * ::x + 124
}

function assignToLocals() {
  local x = 0
  local y = 0
  x = ::a + ::b + ::c + ::d - (::a + ::b + ::c + ::d) * ::x + 123
  y = ::a + ::b + ::c + ::d - (::a + ::b + ::c + ::d) * ::x + 123
  return x + y
}

function compoundIsNotChecked(t) {
  t.x += ::a + ::b + ::c + ::d - (::a + ::b + ::c + ::d) * ::x + 123
  t.y += ::a + ::b + ::c + ::d - (::a + ::b + ::c + ::d) * ::x + 123
}

function differentValues(t) {
  t.x = ::a + ::b + ::c + ::d - (::a + ::b + ::c + ::d) * ::x + 123
  t.y = ::e * ::f
}

return [assignToFields, newSlots, assignToLocals, compoundIsNotChecked, differentValues]
