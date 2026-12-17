// .Var of a member of a bound class gives a copy; an assignment to the member writes it

from "test.sqrat" import Vec, VecHolder, holder_vec_x

let h = VecHolder()
let v = h.vec
v.x = 10
println($"a change of the copy leaves the member: {holder_vec_x(h)}, the copy: {v.x}")

h.vec.x = 20
println($"so does a change through the member path: {holder_vec_x(h)}")

h.vec = Vec(30, 40)
println($"an assignment writes the member: {holder_vec_x(h)}, the old copy keeps its value: {v.x}")

function kept_from_dropped_holder() {
  let tmp = VecHolder()
  return tmp.vec
}
let kept = kept_from_dropped_holder()
println($"a copy outlives its holder: {kept.x} {kept.y}")
println($"each read gives a copy of its own: {h.vec != h.vec}")
