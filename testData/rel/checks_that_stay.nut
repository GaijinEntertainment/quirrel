let str = "abc" // not a constant, so the call is not folded
try { println(str.slice("1")) } catch (e) { println(e) }
