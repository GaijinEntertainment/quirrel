function differentDefaults(t, c) {
  if (c) {
    let { a = 1, _b = 1 } = t
    return a
  }
  else {
    let { a = 1, _b = 2 } = t
    return a
  }
}

function differentNames(t, c) {
  if (c) {
    let { _a } = t
    return t
  }
  else {
    let { _a, _b } = t
    return t
  }
}

function differentSecondName(t, c) {
  if (c) {
    let { _a, _b } = t
    return t
  }
  else {
    let { _a, _c } = t
    return t
  }
}

function differentFirstDecl(t, c) {
  if (c) {
    let { a = 1 } = t
    return a
  }
  else {
    let { b = 2 } = t
    return b
  }
}

function differentArrayDefaults(t, c) {
  if (c) {
    let [ a = 1 ] = t
    return a
  }
  else {
    let [ a = 2 ] = t
    return a
  }
}

function sameDecl(t, c) {
  if (c) {
    let { a = 1, _b = 1 } = t
    return a
  }
  else {
    let { a = 1, _b = 1 } = t
    return a
  }
}

return [differentDefaults, differentNames, differentSecondName, differentFirstDecl,
  differentArrayDefaults, sameDecl]
