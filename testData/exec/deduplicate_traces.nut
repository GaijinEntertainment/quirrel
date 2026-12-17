from "test.native" import set_var_trace

let tracing = set_var_trace(true)
let first = [1, 2]
let changed = clone first
changed[1] = 2
let group = [first, clone first, changed]
deduplicate_object(group)
set_var_trace(false)

assert(group[0] == group[1])
assert((group[0] != group[2]) == tracing)
println("ok")
