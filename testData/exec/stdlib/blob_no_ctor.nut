// A blob made by blob.instance() has no native object: its use must raise an error
// (sqstd_getblob, _blob__cloned).

let { blob } = require("iostream")

let raw = blob.instance()

function expectErr(label, fn) {
  try { fn(); println($"FAIL: {label}") } catch (e) { println($"err: {label}: {e}") }
}

expectErr("writeblob", @() blob(0).writeblob(raw))
expectErr("clone", @() clone raw)
expectErr("len", @() raw.len())

println("blob no ctor: OK")
