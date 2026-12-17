//-file:declared-never-used

function bad(a, b) {
  if (a)
    println(1)
  else if (b)
      println(2) //warning:invalid-indentation
}

function badShallow(a, b) {
  if (a)
      println(1)
  else if (b)
    println(2) //warning:invalid-indentation
}

function ok(a, b, c) {
  if (a)
    println(1)
  else if (b)
    println(2)
  else if (c) println(3)

  if (a)
    println(1)
  else {
    if (b)
        println(2)
  }

  if (a) {
    println(1)
  }
  else if (b)
      println(2)

  if (a)
    println(1)
  else
    if (b)
      println(2)
}

function okMultiLineCondition(a, b, c) {
  if (a)
    println(1)
  else if (b
    && c)
      println(2)
}
