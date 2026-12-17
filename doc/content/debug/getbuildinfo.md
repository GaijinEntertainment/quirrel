Returns a table describing the Quirrel build.

## Return value

A table with these keys:

- `version` - the Quirrel version string
- `charsize` - `sizeof(char)` in the build, in bytes
- `intsize` - `sizeof(SQInteger)` in the build, in bytes
- `floatsize` - `sizeof(SQFloat)` in the build, in bytes
- `gc` - `"enabled"` or `"disabled"`

## Notes

`intsize` reports the size of the native `SQInteger` type, always 8 bytes.
`floatsize` is always 4 bytes.

## Example

The values are build properties and would not stay the same across builds, so
the example below only checks the shape of the table, never a value from it.

{{example:debug.getbuildinfo}}
