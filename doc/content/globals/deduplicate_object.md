---
see_also: [freeze, getobjflags]
---

Walks `obj` and merges equal tables and arrays it finds inside.

## Parameters

- `obj` - table, array, or null to walk

## Return value

Always `null`, for any `obj`. The call does its work in place and returns
no result.

## Errors

None. `obj` outside `table`, `array` or `null` fails the signature's own type
check before the body runs.

## Notes

The walk freezes nested tables and arrays held as values. It skips table
keys and frozen references. The root variable keeps its flags.

Sharing is best effort. Containers must have at most 20 items and
matching keys and values. Values must be null, bool, int, float or
string. Table keys must be strings or integers. Tables must also have
the same number and layout of slots. Different key insertion orders,
different write histories when tracing is enabled, or cache collisions
can keep equal containers separate.

## Example

{{example:deduplicate_object}}
