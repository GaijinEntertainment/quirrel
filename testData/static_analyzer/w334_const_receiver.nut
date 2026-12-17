// the template comes from a constant or a binding
const FMT = "{0} and {1}"
let tmpl = "{0}:{1}:{2}"
let a = FMT.subst(1)
let b = tmpl.subst(1, 2)
// these must NOT warn:
let ok1 = FMT.subst(1, 2)
let ok2 = tmpl.subst(1, 2, 3)
return [a, b, ok1, ok2]
