//-file:declared-never-used

let loc = @(key, def = null) def ?? key
let kind = "skin"
let parts = { first = "a", second = "b" }

let a1 = "".concat(loc("userlog/buy_resource/", kind)) //warning:concat-single-argument
let a2 = ", ".concat(kind) //warning:concat-single-argument
let a3 = "".concat(parts.first) //warning:concat-single-argument

let b1 = "".concat(loc("userlog/buy_resource/"), kind)
let b2 = ", ".concat(parts.first, parts.second)
let b3 = kind.concat(kind)
