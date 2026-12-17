from "test.native" import table_newslot

let t = {}
for (local i = 0; i < 10; i++) {
  let created = table_newslot(t, i, i + 1)
  assert(created && t.len() == i + 1 && t[i] == i + 1)
  let createdAgain = table_newslot(t, i, -i - 1)
  assert(!createdAgain && t.len() == i + 1 && t[i] == -i - 1)
}

for (local i = 0; i < 10; i++)
  assert(t[i] == -i - 1)

let frozen = freeze(t)
foreach (key in [0, 10]) {
  local rejected = false
  try {
    table_newslot(frozen, key, 42)
  } catch (err) {
    rejected = err == "trying to modify immutable 'table'"
  }
  assert(rejected && t.len() == 10 && t[0] == -1)
}
println("ok")
