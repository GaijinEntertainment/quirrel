// C++ frees borrowed objects that a script still holds; each later use of them raises an error

from "test.sqrat" import get_item, free_items, item_ref_value, item_checked_value

function attempt(name, f) {
  try {
    println($"{name}: {f()}")
  } catch (e) {
    println($"{name}: THROW {e}")
  }
}

let item = get_item(0)
item.value = 5
attempt("read before the free", @() item.value)

free_items()
attempt("read", @() item.value)
attempt("write", function() { item.value = 6 })
attempt("argument of a bound function", @() item_ref_value(item))
attempt("argument of a custom native", @() item_checked_value(item))
attempt("a new push of the same object", @() get_item(0).value)
