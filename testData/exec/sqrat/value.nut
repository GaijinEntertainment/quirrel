// Value instances: the C++ object lives in the inline userdata of the instance

from "test.sqrat" import Vec, make_vec, vec_sum, scale_vec

let v = Vec(1.0, 2.0)
println($"fields: {v.x} {v.y}, sum: {v.sum()}")
v.x = 5
println($"after write: {v.x}, sum: {v.sum()}")

let c = clone v
c.x = 0
println($"clone copies, then is independent: {v.x} {c.x} {c.y}")

let r = make_vec(3, 4)
println($"returned by value: {r.x} {r.y}")
r.x = 10
println($"native reads the instance: {vec_sum(r)}")
scale_vec(r, 2)
println($"native writes the instance: {r.x} {r.y}")
println($"typeof: {typeof v}")
