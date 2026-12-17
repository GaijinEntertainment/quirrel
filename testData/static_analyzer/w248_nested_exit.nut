function nestedIfElse(t, c) {
  let v = t?.x
  if (v == null) {
    if (c)
      return 1
    else
      return 2
  }
  return v.y
}

function nestedBlock(t) {
  let v = t?.x
  if (v == null) {
    {
      return 1
    }
  }
  return v.y
}

function nestedIfNoElse(t, c) {
  let v = t?.x
  if (v == null) {
    if (c)
      return 1
  }
  return v.y
}

function nestedIfElseOneExit(t, c) {
  let v = t?.x
  if (v == null) {
    if (c)
      return 1
    else
      print("no value")
  }
  return v.y
}

function nestedLoop(t, c) {
  let v = t?.x
  if (v == null) {
    while (c > 0) {
      if (c == 1)
        break
      c--
    }
  }
  return v.y
}

function exitAfterCall(t) {
  let v = t?.x
  if (v == null) {
    print("x")
    return 1
  }
  return v.y
}

function exitInElse(t, c) {
  let v = t?.x
  if (v != null)
    print(1)
  else {
    if (c)
      return 1
    else
      return 2
  }
  return v.y
}

function thenFallsElseExits(t, c) {
  let v = t?.x
  if (v == null) {
    if (c)
      print("x")
    else
      return 2
  }
  return v.y
}

function exitInInnerBlock(t) {
  let v = t?.x
  if (v == null) {
    {
      return 1
    }
    print("x")
  }
  return v.y
}

return [nestedIfElse, nestedBlock, nestedIfNoElse, nestedIfElseOneExit, nestedLoop,
  exitAfterCall, exitInElse, thenFallsElseExits, exitInInnerBlock]
