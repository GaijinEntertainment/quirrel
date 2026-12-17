function readInValue(arr, foo) {
  local tmp = null
  tmp = foo.x
  arr[0] = tmp
  tmp = foo.z
  tmp = foo.w
  return tmp
}

function readInIndex(arr) {
  local i = 0
  i = 1
  arr[i] = 5
  i = 2
  return i
}

function readInLargerExpr(foo) {
  local tmp = null
  local y = null
  tmp = foo.x
  y = tmp.a + 1
  tmp = foo.z
  return [tmp, y]
}

function notRead(tab, other) {
  tab.x = 6
  other.y = 7
  tab.x = 8
}

function closureNotRead(foo) {
  local tmp = null
  local cb = null
  tmp = foo.x
  cb = @() tmp
  tmp = foo.z
  return cb
}

function readInDefault(foo) {
  local tmp = null
  local cb = null
  tmp = foo.x
  cb = @(v = tmp) v
  tmp = foo.z
  return [tmp, cb]
}

function closureInArray(foo) {
  local tmp = null
  local cb = null
  tmp = foo.x
  cb = [@() tmp]
  tmp = foo.z
  return cb
}

return [readInValue, readInIndex, readInLargerExpr, notRead, closureNotRead, readInDefault,
  closureInArray]
