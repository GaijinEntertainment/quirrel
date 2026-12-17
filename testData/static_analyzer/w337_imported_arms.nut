// an arm of the conditional callee can be an imported function
let { fabs, atan2 } = require("math")
let { format } = require("string")
let { foo } = require("testData/static_analyzer/module_foo.nut")

let cond = fabs(-1.0) > 0

let f1 = cond ? fabs : atan2
let _r1 = f1(1.0)

let f2 = cond ? format : fabs
let _r2 = f2("%d", 1)

let f5 = cond ? fabs : foo
let _r5 = f5(1.0)

// these must NOT warn:
let f3 = cond ? fabs : @(x, _y = 0) x
let _r3 = f3(1.0)

let f4 = cond ? format : @(_fmt, ...) null
let _r4 = f4("%d %d", 1, 2)

let f6 = cond ? atan2 : foo
let _r6 = f6(1.0, 2.0)

return [_r1, _r2, _r3, _r4, _r5, _r6]
