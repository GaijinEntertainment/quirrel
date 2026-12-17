---
params: [key]
see_also: [types.Array.sortby, types.Array.sort_reversed]
---

Sorts the array in place by a key for each element, in descending order.

## Parameters

- `key` - a function `key(value, [index], [array])` or a field name

## Return value

This array.

## Errors

The same as [sortby](sym:types.Array.sortby). The `comparison between X and
Y` error names the pair of keys in the swapped order.

## Notes

The key types and costs are the same as for [sortby](sym:types.Array.sortby).
For two or more elements, the function form calls `key` once per element.
The field form reads one slot per element and can call `_get`. Either form
can call `_cmp` when it compares keys.

The sort is stable: elements with equal keys keep their relative order.
`true` sorts before `false`, and a null key sorts last.

## Example

{{example:types.Array.sortby_reversed}}
