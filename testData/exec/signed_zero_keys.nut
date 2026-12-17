from "iostream" import blob

let zeros = {}
zeros[0.0] <- 1
zeros[-0.0] <- 2
let data = blob()
data.writeobject(zeros)
data.seek(0)
let both = data.readobject()
assert(both.len() == 2 && both[0.0] == 1 && both[-0.0] == 2)
println(both.len())
