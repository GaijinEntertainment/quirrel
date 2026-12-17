#allow-switch-statement
if (__name__ == "__analysis__")
  return

function byParam(x, kind) {
  x = 0
  switch (kind) {
    case 1: x = 2; break
    default: x = 2
  }
  return 10 / x
}

function byLocal(kind) {
  local x = 0
  switch (kind) {
    case 1: x = 2; break
    default: x = 2
  }
  return 10 / x
}

function byCompound(x) {
  x = 0
  x += 1
  return 10 / x
}

// must warn: every path leaves zero
function zeroOnAllPaths(x, kind) {
  x = 0
  switch (kind) {
    case 1: x = 0; break
    default: x = 0
  }
  return 10 / x
}

return [byParam, byLocal, byCompound, zeroOnAllPaths]
