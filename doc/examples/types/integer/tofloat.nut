println("(42).tofloat() =", (42).tofloat())
println("type((42).tofloat()) =", type((42).tofloat()))

let big = (1 << 24) + 1
println("big.tofloat().tointeger() == big =", big.tofloat().tointeger() == big)
