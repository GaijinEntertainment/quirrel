// DerivedClass of a class with inline userdata gets an inline area that fits the derived type

from "test.sqrat" import Vec3

let v = Vec3()
v.x = 1
v.y = 2
v.z = 3
println($"fields: {v.x} {v.y} {v.z}, sum: {v.sum()}, sum3: {v.sum3()}")

let c = clone v
c.z = 10
println($"clone copies, then is independent: {v.z} {c.z} {c.x} {c.y}")
