---
see_also: [types.Integer.tointeger, types.Integer.tochar, types.Float.tofloat, types.Bool.tofloat]
---

Converts the integer to a float.

## Return value

The nearest `float` to the integer's value.

## Notes

Passing an argument raises an error. Single-precision floats represent every
integer through 2^24 exactly. `16777217` (2^24 + 1) rounds to `16777216.0`.
Converting it back with [`tointeger`](sym:types.Float.tointeger) gives `16777216`.

Takes no arguments. See [`types.Float.tofloat`](sym:types.Float.tofloat),
which is the identity conversion and does not round.

## Example

{{example:types.Integer.tofloat}}
