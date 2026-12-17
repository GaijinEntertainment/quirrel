// Argument and result conversions of Func bindings

from "test.sqrat" import add_ints, half, negate, join, inner_chars, next_color, call_with

function attempt(name, f) {
  try {
    println($"{name}: {f()}")
  } catch (e) {
    println($"{name}: THROW {e}")
  }
}

attempt("int", @() add_ints(2, 3))
attempt("float to int", @() add_ints(2.7, 1))
attempt("float", @() half(3))
attempt("bool", @() negate(true))
attempt("bool from int", @() negate(0))
attempt("strings", @() join("ab", "cd"))
attempt("strings made at run time", @() join($"{add_ints(1, 2)}x", $"y{add_ints(2, 2)}"))
attempt("not a string", @() join(1, "b"))
attempt("a result that points into an argument", @() inner_chars($"x{add_ints(1, 2)}yz"))
attempt("enum", @() next_color(2))
attempt("wrong type", @() add_ints("a", 1))
attempt("wrong count", @() add_ints(1))
attempt("callback", @() call_with(@(v) v * 3, 4))
