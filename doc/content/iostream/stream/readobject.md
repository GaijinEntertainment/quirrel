---
see_also: [iostream.blob.readobject, iostream.stream.writeobject, iostream.stream.readblob]
---

Deserializes a value from the block of bytes at the cursor, advances the
cursor past it, and returns the value.

## Parameters

- `classes` - maps class names to classes. The stream reads `blob` and
  `math.Int64` instances directly.

## Return value

The value `writeobject` encoded: `null`, a `bool`, an `int`, a `float`, a
string, an array, a `table`, a `blob`, a `math.Int64`, or an instance of a
class named in `classes`. For an instance named in that table, the reader
calls the constructor and then `__setstate` with the saved state.
A returned blob starts at byte 0.

## Errors

Throws `Unexpected end of data during deserialization` when the stream runs
out of bytes before a complete value has been read, including when nothing
is left, and `Invalid start marker during deserialization` or
`Invalid end marker during deserialization` when the bytes at the cursor are
not what `writeobject` produces, for example a stream not created by it, or
one read from the wrong position.

An Int64 tag from `0x81` through `0x8F` raises
`Invalid Int64 tag during deserialization`. The valid Int64 tag is `0x80`.
A blob raises `Invalid blob tag during deserialization` for a reserved tag,
`Blob too large during deserialization` for a length of 80 MiB or more,
or `Failed to create blob during deserialization` if the receiving VM cannot
create it, for example when `iostream` is missing.

For instances of classes other than `blob` and `math.Int64`, add the class
to `classes` and implement `__setstate`.

- `Instance found during deserialization, but available classes not set or
  not a table` - `classes` is missing or not a table
- `Class not found in available classes during deserialization` - `classes`
  does not have the serialized class's name as a key
- `Class must have __setstate method for deserialization` - the class has no
  `__setstate`

## Notes

The same method works on a `file`. Pairing `writeobject` and `readobject` on
the same stream round-trips a value, provided `classes` lists every class
either side needs; see
[iostream.stream.writeobject](sym:iostream.stream.writeobject) for what it
can encode.

## Example

{{example:iostream.stream.readobject}}
