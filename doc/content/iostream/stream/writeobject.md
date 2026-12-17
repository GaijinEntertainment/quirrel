---
see_also: [iostream.blob.writeobject, iostream.stream.readobject, iostream.stream.writeblob]
---

Serializes `obj` into a self-contained block of bytes at the cursor, and
advances the cursor past it.

## Parameters

- `obj` - the value to serialize
- `classes` - maps class names to classes. The stream writes `blob` and
  `math.Int64` instances directly.

## Errors

Throws `Unsupported object type for serialization` for a value `writeobject`
cannot encode: a function, generator, thread, weakref, userdata or
userpointer, whether `obj` is that value itself or it turns up nested inside
an array or table.

For instances of other classes, add the class to `classes` and implement
`__getstate`.

- `Unsupported class for serialization` - the instance's class is missing
  from `classes` (including when `classes` was not passed)
- `Instance must have __getstate method for serialization` - the class has
  no `__getstate`
- `Instance method __getstate must be a closure` - the class has a
  `__getstate` slot, but it is not callable
- `Invalid blob for serialization` - the blob is invalid, is the output
  stream, or is 80 MiB or larger
- `String too large for serialization` - the string is 80 MiB or larger
- `Array too large for serialization` or `Table too large for serialization` -
  the value contains at least 83,886,080 elements
- `Failed to write blob to stream` - the stream accepted fewer bytes
  than the blob record needs

## Notes

The same method works on a `file`. Writing past the current `len` grows a
blob to fit, the same as `writen`.
When `obj` is a blob, `writeobject` writes all its bytes from byte 0.

[iostream.stream.readobject](sym:iostream.stream.readobject) reverses this:
pairing the two on the same stream round-trips a value, provided `classes`
lists every class either side needs.

## Example

{{example:iostream.stream.writeobject}}
