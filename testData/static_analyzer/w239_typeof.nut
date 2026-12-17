// 'typeof' gives a string
function isKind(o) {
  return typeof o
}

function getAny(o) {
  if (o)
    return typeof o
  return 1
}

// these must NOT warn:
function getKind(o) {
  return typeof o
}

function isTable(o) {
  return typeof o == "table"
}

return [isKind, getAny, getKind, isTable]
