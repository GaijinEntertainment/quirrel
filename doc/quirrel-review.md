# Quirrel review sheet

What a reviewer of Quirrel (.nut) code must check by eye: runtime behavior that
the compiler and the static analyzer do not report. It has no syntax rules, no
style rules and no rule that a diagnostic covers in full (the list: DIAGNOSTICS
macro in `squirrel/compiler/compilationcontext.h`). To write code, read
`quirrel-cheatsheet.md` next to this file. Language details:
`content/pages/language/`.

`Analyzer:` notes describe checks that cover part of an item. Consult the
interpreter or compiler source when behavior or diagnostic coverage is unclear.

A pattern alone is not a defect: `if (count)` is correct when zero means
"none". A finding names the value that reaches the expression and the wrong
result or the exception.

## Truth, equality and order

- `0`, `0.0`, `null` and `false` are false. `""`, `[]` and `{}` are true.
  `if (count)` drops a valid zero, `if (arr)` accepts an empty array.
- `&&` and `||` give one of the operands, not a bool: with `isValid == false`,
  `isValid && ids?[owner]` is `false`, not `null`.
- `x || d` replaces `0` and `false` too; `x ?? d` replaces only `null`.
  Analyzer: w233 can flag a constant operand of `||` or `&&`.
- `a && b ? c : d` is `(a && b) ? c : d`: the guards do not apply to `d`.
  Analyzer: w215 for arithmetic and `??` before `?:`, not for `&&` and `||`.
- Mixed `int`/`float` equality converts the integer to float, so
  `1700000001 == 1700000000.0` is true. `0 == false` and `"1" == 1` are false.
  Containers compare by identity.
  Analyzer: w250 for a container literal only.
- `null` is less than each other value and does not throw: `t?.x < 5` is true
  for a missing `x`, and `sort()` puts `null` first. A string against a number
  throws. Strings compare by bytes: `"10" < "9"`.
  Analyzer: w200 when it can see that the operand is nullable.
- A default value applies to a missing value only, not to `null`:
  `function f(x = 5)` called as `f(null)`, and `let { a = 5 } = { a = null }`,
  both give `null`.

## Numbers

- `float` has 32 bits: an integer above 2^24 loses its low digits.
  `(1700000000).tofloat() == (1700000001).tofloat()`. Timestamps, ids, hashes and
  money stay `int`.
- `int` addition, subtraction and multiplication wrap on overflow. Dividing
  the minimum `int` by `-1` throws. Analyzer: w304 when it resolves those operands.
- `int / int` cuts toward zero and `%` keeps the sign of the left operand:
  `-7 / 2 == -3`, `-7 % 2 == -1`, `100 * 1 / 200 == 0`.
  Analyzer: w235 for literal operands only.
- Division and modulo by zero throw, including for `float`. Analyzer: w234
  when it resolves the divisor to zero.
- A float prints as `%g`: `$"{100000000.0}"` is `1e+08`, `$"{1.0 / 3}"` is
  `0.333333`, `(1.0).tostring()` is `1`. Text for a player needs a format call.
- `"12abc".tointeger()` is `12`; `"abc".tointeger()` throws.
- Table keys `1`, `1.0` and `"1"` are three different keys: `{ [1] = v }?[1.0]`
  is `null`. Check the key type of ids that come from JSON, blk or text.

## Strings

- `+` concatenates when one operand is a string, on each side:
  `2 + 3 + "1"` is `"51"`, `null + "s"` is `"nulls"`, a table adds its address.
  Analyzer: w264 when it resolves either operand to a string.
- `$"{v}"` prints `null` as `null` and a container as its address: check
  each nullable value that goes into text for a player.
- `len()`, an index and `slice()` count bytes, not characters: a word of 6
  Cyrillic letters has `len()` 12. Characters: `require("utf8")(s).charCount()`.
  `s[i]` is an integer char code, not a string.
- `subst` keeps an unknown `{name}` as text with no error.
  Analyzer: w334 for positional `{0}` only.

## Containers

- `v in arr` tests an index, not a value: `20 in [10, 20, 30]` is false. Use
  `arr.contains(v)`. `"b" in "abc"` is false too.
- `.` and `?.` fall back to the type methods: `params?.filter` is
  `Table.filter`, not `null`, and `{ len = 5 }.len()` calls the slot. For data
  with keys from outside use `key in t`, `t[key]`, `t?[key]` and `t.$len()`.
- `indexof` and `findindex` return an array index or `null`. Compare with
  `null` to keep index `0`. On tables, `findindex` returns a key or `null`.
  Analyzer: w353 for `indexof` only.
- `t.x = v` throws when the slot does not exist; `t.x <- v` makes it.
- `sort`, `reverse`, `append`, `extend` and `__update` change the receiver and
  return it: `return arr.sort()` sorts the array of the caller. `map`,
  `filter`, `slice`, `__merge`, `clone` and a spread make a new container, a
  shallow one: nested containers stay shared.
- A `sort` comparator must return a number. The default comparator can throw
  on incompatible types, such as a string and a number.
- `foreach` over a table has no defined order. Dev builds change the order on
  each start, rel and prof builds keep the hash order, which is not the
  insertion order. A text, a list, a hash or a "first found" result that comes
  from such a loop, or from `reduce` of a table, is not stable.
- Removing an array item in its own `foreach` can skip the next item.
  Analyzer: w292 checks `delete` and calls with recognized mutator names.
  Check slot writes and mutations inside called functions by eye.
- `array(n, [])` puts one object in all items. A class field with a container
  default (`arr = []`) is one object for all instances: make it in the
  constructor.
- `arr[-1]` throws; `arr?[i]` gives `null` out of range.
- A method that the type does not have is a runtime error on the line that
  calls it, not a compile error: `push` and `find` are removed (`append`,
  `indexof`). A rare branch hides it.
- `throw null` in a `map` callback drops the item. It is an idiom, not a bug.

## Null-safe chains

- `?.` guards the rest of its chain: `a?.b.c()` is `null` when `a` is `null` or
  `b` is missing. It does not guard what is before it: `cfg.block?.field`
  throws when `cfg` has no `block`.
- `t.x ?? d` throws on a missing `x`; `t?.x ?? d` does not.
- `?.` can make a receiver of the wrong type look like a missing value.
  For example, `value?.field` is `null` when `value` is a number with no such member.

## Closures and `this`

- A closure does not keep `this`: the call sets it. `obj.cb()` gives `obj`, a
  plain `f()` gives the `this` of the caller, and a native that calls back
  (`map`, `filter`, `each`) gives `null`. So `this.x` in a lambda that a
  method passes on, or in a method that is stored and called later, reads a
  different object or throws. Capture `let self = this` or use `bindenv`.
- Closures share a reassignable `local` and copy a binding that has its final
  value. In `for (local i = 0; ...)`, capture a `let` initialized from `i`
  in the loop body to keep each iteration's value. `foreach` bindings copy.
- A default parameter value is made one time. A table or an array default is
  one object for all calls. Analyzer: w335 only when the function body changes
  it; a function that returns or stores it lets the caller change it.

## Immutable data

- `let` fixes the binding, not the object.
- `freeze` marks the reference and makes no copy. A holder of the reference
  from before `freeze` can change the object, and the frozen side sees the
  change. All that is read through a frozen reference is frozen too.
- A write to a frozen or `const` container throws at run time; there is no
  diagnostic. Look for `sort`, `append`, `__update`, `<-` on a value that
  comes from a `freeze`, a `const` or an import.

## Modules

- An imported name is a compile-time constant in the file that imports it, and
  the compiler can keep what it read: `cfg.list.len()` stayed `0` in the
  importer after the owner module appended to the list. A slot write through
  an import throws. So an export, and all inside it, must not change after
  the module loads. State that changes goes through exported functions or an
  observable.
- The export table holds values, not bindings: `return { counter }` exports
  the value at that time, and a later `counter++` in the module is not seen.
  Export a getter.
- All users of `require` get the same object: a write to it is a write for
  all, and importers do not see it reliably.
- The compiler does not verify `[pure]`. A call to an imported or `const` pure
  function with constant arguments can run at compile time. Reading mutable
  state in that call can give a stale result. A pure function must not read mutable
  module state, and must not take or return a container that code changes.
  An error in such a call fails the compile, also in code that never runs.
- `persist` state survives a hot reload: new code gets the value that the old
  code made. A changed shape of that value needs code for the old shape.

## Type annotations

- `rel` and `prof` skip runtime annotation checks and compile-time checks
  based on type inference, including wrong-type literals. A bare `return`
  in a regular function whose result type excludes `null` fails in every build.
- `int` rejects a float, use `number`. `table` rejects an instance and a
  class, `function` rejects a class. An annotation accepts `null` if it
  includes `null` or `any`.
- A function with a return type that ends with no `return` gives `null` with
  no error. Analyzer: w225.
- A new or narrower annotation on a shared function is a behavior change in
  dev builds. Before it, `+`, `.tostring()`, `==` and truth tests accepted
  other types. Name the caller that passes such a value, or the statement
  that the narrowing is intended.
