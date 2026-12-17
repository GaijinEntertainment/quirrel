from "test.native" import table_keys, table_key_is_borrowed

let t = { a = null, [5] = true }
for (local i = 0; i < 40; i++)
  t[$"k{i}"] <- i
t.$rawdelete("k7")
let keys = table_keys(t, t.len() + 1)
assert(keys.len() == t.len())
foreach (key, _ in t)
  assert(keys.findindex(@(copy) type(copy) == type(key) && copy == key) != null)
assert(table_keys(t, t.len() - 1) == null)
assert(table_keys({}, 0).len() == 0)
assert(table_keys([], 0) == null)

let tableKey = {}
let keyed = { [tableKey] = 1 }
assert(table_key_is_borrowed(keyed, tableKey))
assert(table_keys(freeze(keyed), 1)[0].is_frozen())
assert(!table_keys(keyed, 1)[0].is_frozen())
assert(table_keys(keyed, 1)[0] == tableKey)
let frozenKey = freeze({})
assert(table_keys({ [frozenKey] = 1 }, 1)[0].is_frozen())
println("ok")
