---
see_also: [math.sin, math.cos, math.atan, math.PI]
---

Returns the tangent of `x`, given in radians.

## Parameters

- `x` - angle in radians

## Return value

The tangent of `x`, always as a float.

## Notes

Near an odd multiple of `PI/2` the tangent has a vertical asymptote. Quirrel
returns the result of the C `tan` function for the rounded argument. This
can be a very large finite number. Its value can vary across platforms,
so avoid comparing it for equality.

## Example

{{example:math.tan}}
