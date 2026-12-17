// An alias of a class with native fields reads and writes the object it points to

from "test.sqrat" import VecHolder, holder_vec_x, holder_vec_alias

let h = VecHolder()
let v = holder_vec_alias(h)
println($"alias reads the member: {v.x} {v.y}, sum: {v.sum()}")

v.x = 10
println($"write reaches the member: {holder_vec_x(h)}, the alias sees it: {v.x}")
