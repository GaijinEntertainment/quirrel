// Allocator policies: NoCopy, NoConstructor, a type with no default constructor

from "test.sqrat" import Handle, Item, NoDefault, NoDefaultNoCopy, get_item

function attempt(name, f) {
  try {
    println($"{name}: {f()}")
  } catch (e) {
    println($"{name}: THROW {e}")
  }
}

let h = Handle()
attempt("NoCopy construct", @() h.id)
attempt("NoCopy clone", @() clone h)
attempt("NoConstructor construct", @() Item())
attempt("NoConstructor clone", @() clone get_item(0))
attempt("no default constructor", @() NoDefault())
attempt("no default constructor, NoCopy", @() NoDefaultNoCopy())
