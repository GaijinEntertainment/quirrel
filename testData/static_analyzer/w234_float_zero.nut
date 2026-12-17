//expect:w234

function fn(x) { //-declared-never-used
  print(x / 0.0)
  print(x / -0.0)
  print(x % -0.0)
  let negZero = -0.0
  print(x / negZero)
  print(x / 0.5)
  print(x / null)
  print(x / false)
}
