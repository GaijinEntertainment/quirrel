//-file:declared-never-used

function mk(a, idx, extra) {
  let ok1 = { x = 1, y = 2 }
  let ok2 = { x = 1
              y = 2 }
  let ok3 = {
    x = a ? "x"
      : "y"
    y = 2
    function f() { return 1 }
    ...extra,
    [idx] = 3
  }
  let bad = {
    unitName = a ? "x"
      : "y"
     additionalInfo = a ? "" : "z" //warning:invalid-indentation
    even = idx % 2 == 0 //warning:invalid-indentation
  }
  let okAfterSpread = {
    x = 1
    ...extra,
      y = 2
  }
  let badAfterInline = {
    x = 1, y = 2
      z = 3 //warning:invalid-indentation
  }
  return [ok1, ok2, ok3, bad, okAfterSpread, badAfterInline]
}

class Members {
  x = 1
    y = 2
  function f() { return 1 }
}
