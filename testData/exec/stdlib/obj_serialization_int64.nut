from "math" import Int64
from "iostream" import blob

function encode(value) {
  let b = blob()
  b.writeobject(value)
  b.seek(0)
  return b
}

function decode(bytes) {
  let b = blob(bytes.len())
  foreach (i, v in bytes)
    b[i] = v
  return b.readobject()
}

function rejects(bytes) {
  try { decode(bytes) }
  catch (_) { return true }
  return false
}

let wide = Int64("9007199254740993")
let frame = [0xEA, 0x80, 0x01, 0, 0, 0, 0, 0, 0x20, 0, 0xFA]
let wire = encode(wide)
assert(wire.len() == frame.len())
foreach (i, b in frame)
  assert(wire[i] == b, $"wire byte {i}")
let decoded = decode(frame)
assert(decoded instanceof Int64 && decoded.isEqual(wide))
for (local cut = 0; cut < frame.len(); cut++)
  assert(rejects(frame.slice(0, cut)), $"accepted {cut}-byte frame")
let badTag = clone frame
badTag[1] = 0x8F
assert(rejects(badTag))

let next = encode(wide + 1).readobject()
assert(next instanceof Int64 && (next - wide).isEqual(1))
let values = ["0", "-1", "-9007199254740993", "-9223372036854775808", "9223372036854775807"]
let nested = encode({ items = [42, values.map(@(s) Int64(s))] }).readobject()
assert(typeof nested.items[0] == "integer" && nested.items[0] == 42)
foreach (i, decimal in values) {
  let item = nested.items[1][i]
  assert(item instanceof Int64)
  assert(item.isEqual(Int64(decimal)))
}
let keyed = encode({ [wide] = 17 }).readobject()
assert(keyed.len() == 1 && !(wide in keyed))
foreach (key, _ in keyed)
  assert(key instanceof Int64 && key.isEqual(wide) && keyed[key] == 17)
println("Int64 stream OK")
