#allow-switch-statement
#allow-compiler-internals

function whileTrue(q) {
  while (true) {
    let v = q.pop()
    if (v != null)
      return v
  }
}

function forEver(q) {
  for (;;) {
    let v = q.pop()
    if (v != null)
      return v
  }
}

function doWhileTrue(q) {
  do {
    let v = q.pop()
    if (v != null)
      return v
  } while (true)
}

function breakInNested(q, n) {
  while (true) {
    foreach (x in q) {
      if (x == n)
        break
    }
    switch (n) {
      case 1:
        break
    }
    let v = q.pop()
    if (v != null)
      return v
  }
}

function ownBreak(q) {
  while (true) {
    let v = q.pop()
    if (v == 0)
      break
    if (v != null)
      return v
  }
}

function realCondition(q) {
  while (q.len() > 0) {
    let v = q.pop()
    if (v != null)
      return v
  }
}

function whileOne(q) {
  while (1) {
    let v = q.pop()
    if (v != null)
      return v
  }
}

function whileParenTrue(q) {
  while ((true)) {
    let v = q.pop()
    if (v != null)
      return v
  }
}

function breakInCodeBlock(q) {
  while (true) {
    let v = $${
      if (q.len() == 0)
        break
      q.pop()
    }
    if (v != null)
      return v
  }
}

function foreachLoop(q) {
  foreach (v in q)
    if (v != null)
      return v
}

function breakInNestedLoops(q, n) {
  while (true) {
    while (n > 0) {
      if (q.len() == 0)
        break
      n--
    }
    for (local i = 0; i < n; i++)
      if (q[i] == null)
        break
    do {
      if (n == 1)
        break
    } while (n > 2)
    let v = q.pop()
    if (v != null)
      return v
  }
}

function mixedTypes(q) {
  while (true) {
    let v = q.pop()
    if (v == 0)
      return 1
    if (v != null)
      return "x"
  }
}

function whileFalse(q) {
  while (false) {
    let v = q.pop()
    if (v != null)
      return v
  }
}

function whileZero(q) {
  while (0) {
    let v = q.pop()
    if (v != null)
      return v
  }
}

function doWhileCond(q) {
  do {
    let v = q.pop()
    if (v != null)
      return v
  } while (q.len() > 0)
}

function forCond(q) {
  for (; q.len() > 0;) {
    let v = q.pop()
    if (v != null)
      return v
  }
}

function getNothing(q) {
  while (true) {
    q.pop()
  }
}

function breakAfterTry(g) {
  while (true) {
    try {
      g()
      return 1
    } catch (e) {
      print(e)
    }
    break
  }
}

function lastBreak(q) {
  while (true) {
    let v = q.pop()
    if (v != null)
      return v
    break
  }
}

function breakInCodeBlockStmt(q) {
  while (true) {
    $${
      if (q.len() == 0)
        break
    }
    let v = q.pop()
    if (v != null)
      return v
  }
}

function mapEndless(arr) {
  return arr.map(function(x) {
    while (true) {
      x.pop()
    }
  })
}

function whileFloat(q) {
  while (1.0) {
    let v = q.pop()
    if (v != null)
      return v
  }
}

function whileString(q) {
  while ("x") {
    let v = q.pop()
    if (v != null)
      return v
  }
}

function breakInTry(q, c) {
  while (true) {
    try {
      if (c)
        break
    } catch (e) {
      print(e)
    }
    let v = q.pop()
    if (v != null)
      return v
  }
}

return [whileTrue, forEver, doWhileTrue, breakInNested, ownBreak, realCondition,
  whileOne, whileParenTrue, breakInCodeBlock, foreachLoop, breakInNestedLoops,
  mixedTypes, whileFalse, whileZero, doWhileCond, forCond, getNothing,
  breakAfterTry, lastBreak, breakInCodeBlockStmt, mapEndless, whileFloat, whileString,
  breakInTry]
