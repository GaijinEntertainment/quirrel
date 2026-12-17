// DerivedClass: the base part of Derived is not at offset 0

from "test.sqrat" import Base, Derived, read_base_id

let d = Derived()
println($"base field: {d.id}, own field: {d.extra}")
println($"base method: {d.baseId()}")
println($"as a base argument: {read_base_id(d)}")
println($"base instance: {read_base_id(Base())}")
println($"typeof: {typeof d}")
