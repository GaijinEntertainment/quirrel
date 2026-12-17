// .map: a callback that throws null skips that element.
let evens = [1, 2, 3, 4, 5, 6].map(function(x) {
    if (x % 2 == 0)
        return x
    throw null
})
println(" ".join(evens))

// _get throwing null means "not found" and falls through (here, to an index
// error), rather than propagating null as a thrown value.
class Proxy {
    function _get(key) {
        if (key == "x")
            return 99
        throw null
    }
}

let t = Proxy()
println(t.x)
try {
    let _unused = t.missing
    println("no error")
} catch (e) {
    println("missing raised")
}
