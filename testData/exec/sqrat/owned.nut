// Owned instances: Sqrat allocates the C++ object

from "test.sqrat" import Counter, same_counter

local c = Counter(5)
c.add(2)
println($"value: {c.value}, twice: {c.twice}")
c.value = 10
println($"after write: {c.value}")

println($"same instance for its pointer: {same_counter(c) == c}")

local copy = clone c
copy.add(1)
println($"clone: {c.value} {copy.value}")
