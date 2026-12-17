function retryReturn(g) {
  while (true) {
    try {
      return g()
    } catch (e) {
      print(e)
    }
  }
}

function retryBreak(g) {
  while (true) {
    try {
      g()
      break
    } catch (e) {
      print(e)
    }
  }
}

function retryContinue(g, n) {
  while (n-- > 0) {
    try {
      g()
      continue
    } catch (e) {
      print(e)
    }
  }
}

function retryUntilFail(g) {
  while (true) {
    try {
      g()
    } catch (e) {
      return e
    }
  }
}

function catchAfterThrow(g) {
  while (true) {
    try {
      g()
      throw "fail"
    } catch (e) {
      return e
    }
  }
}

function condThrow(c) {
  while (true) {
    try {
      if (c)
        throw "fail"
    } catch (e) {
      return e
    }
  }
}

function nestedRetry(g) {
  while (true) {
    try {
      try {
        g()
      } catch (e) {
        throw e
      }
    } catch (e2) {
      return e2
    }
  }
}

function nestedRethrow(g) {
  while (true) {
    try {
      try {
        g()
        throw "fail"
      } catch (e) {
        throw e
      }
    } catch (e2) {
      return e2
    }
  }
}

return [retryReturn, retryBreak, retryContinue, retryUntilFail, catchAfterThrow, condThrow,
  nestedRetry, nestedRethrow]
