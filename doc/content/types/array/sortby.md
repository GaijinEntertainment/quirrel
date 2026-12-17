---
params: [key]
see_also: [types.Array.sort, types.Array.sortby_reversed]
---

Sorts the array in place by the value that `key` returns for each element,
or by the slot `key` of each element when `key` is a string.

## Parameters

- `key` - `key(value, [index], [array])`, called once for each element, in
  order, before the sort; not called for an array of one element or none.
  Or a string: the key of each element is `value[key]`

## Return value

This array.

## Errors

Errors from the key function or slot read propagate, including `_get` errors.
A missing slot reports `element <i> has no slot '<key>'`. Keys must be null,
a bool, an integer, a float, a string or an instance with `_cmp`. Other keys
report `key of element <i> has invalid type '<type>'`. In both errors `<i>` is the
zero-based index of the element. A pair of keys of types that `<` cannot
compare, such as an integer and a string, throws `comparison between X and
Y`. The sort moves elements only after all comparisons succeed. A key
function or a metamethod can still write to the array.

## Notes

`key` gets exactly as many of the arguments listed above as it declares
parameters for, and never more.

A string `key` reads each element as `value[key]` does: through `_get` when
the element has no such slot, and without the built-in methods of a type, so
`["pear", "fig"].sortby("len")` throws.

An array of one element or none reads no key, so it does not check the type of
a key and does not throw for a missing slot.

Numbers sort by value and strings sort lexicographically.
`false` sorts before `true`, and null sorts before any other key.
Instances compare through `_cmp`. Equal keys keep their relative order.

`arr.sortby(@(v) v.score)` gives the same order as
`arr.sort(@(a, b) a.score <=> b.score)`, but it calls a script function n
times in place of about n log2(n) times, so it is faster for all but the
smallest arrays. `arr.sortby("score")` gives the same order again and calls
no key function; script code runs only through a `_get` or `_cmp` metamethod.

For more than one element, each call holds 2 n slots for its keys and the
order of the elements. The first merge that moves elements adds a buffer of
n/2 slots, for a total of at most 2.5 n slots. An array of 32 elements or
less, or one already sorted by its keys, holds only 2 n slots. Up to 32
elements, outside a metamethod, the slots are on the VM stack and no array
is allocated. One element or none needs no extra slots.

A key function or a metamethod must keep the array size the same. A size
change can throw `array resized during sort operation`.

## Example

{{example:types.Array.sortby}}
