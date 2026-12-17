Constructs an immutable signed 64-bit integer. The class is final. Import `Int64` from `"math"`.

## Parameters

- `value` - an ordinary integer, another `Int64`, or a decimal string with an optional sign.
  Use a string when the input may exceed the ordinary integer range.

## Return value

A new `Int64` with the given value.

## Errors

The constructor rejects other input types, malformed decimal strings and values
outside the inclusive range -9223372036854775808 through 9223372036854775807.

## Notes

With an `Int64` on the left and an `Int64` or integer on the right,
`+`, `-`, `*`, `/` and `%` return an `Int64`. With a string operand,
`+` concatenates and returns a string. Addition, subtraction,
multiplication and unary minus wrap modulo 2^64. Division truncates
toward zero. Dividing the minimum value by -1 returns the minimum value,
with remainder zero. Dividing or taking the remainder by zero raises an error.

An `Int64` is true in a condition, even at zero. Use `a.isEqual(b)` to compare
values. Native instances have identity semantics for `==` and table keys. Compare two `Int64` instances with
`<`, `<=`, `>` or `>=` to order them by value. Use `a.cmp(b)` when
`b` is an ordinary integer. It returns -1, 0 or 1. `clone` preserves the
payload and `tostring()` gives its signed decimal spelling.

The native stream methods `writeobject` and `readobject` preserve the
type and all eight payload bytes, including inside arrays and tables.

## Example

{{example:math.Int64.constructor}}
