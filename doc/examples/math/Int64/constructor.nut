from "math" import Int64

let start = Int64("9007199254740993")
let finish = start + 1
println(finish.tostring())
println((finish - start).isEqual(Int64(1)))
println((Int64("9223372036854775807") + 1).tostring())
