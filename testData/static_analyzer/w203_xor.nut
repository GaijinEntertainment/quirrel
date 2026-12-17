let p = 1
let q = 2
let r = true
let a = p ^ q && r
let b = r || p ^ q
// these must NOT warn:
let ok = (p ^ q) != 0 && r
let ok2 = (p ^ q) && r
return [a, b, ok, ok2]
