// `clone` is a reserved word, so a dotted call does not even parse; use the
// operator form instead.
let s = "hello"
println((clone s) == s)
