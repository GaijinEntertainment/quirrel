---
see_also: [string.regexp.match, string.regexp.search, string.regexp.capture]
---

Compiles `pattern` into a reusable `regexp` instance.

## Parameters

- `pattern` - the pattern to compile, in this engine's own syntax (see Notes)

## Return value

A reusable compiled pattern. Cloning it throws `cannot clone regexp`.
On an instance created without the constructor, `match`, `search`,
`capture` and `subexpcount` throw `invalid regexp object`.

## Errors

An invalid pattern throws a description of the problem, such as
`unterminated character class`, `expected paren` or `quantifier value too large`.
A NUL byte in `pattern` throws `NUL in regexp pattern`.
`\1`-`\9` throw `backreferences are not supported` outside a character class.
`*?`, `+?` and `??` throw `lazy quantifiers are not supported`.
An excessively large or deeply nested pattern throws `pattern too complex`
or `pattern exceeds maximum allowed nesting depth` during compilation.

## Notes

The engine works on bytes. A UTF-8 literal matches its exact bytes. A class,
dot or quantifier on a single byte does not decode a Unicode character.
Group a multibyte literal before repeating it. The input `str` can contain NUL.

Supported syntax includes the following elements.

- `.` - any byte, including a newline
- `^` at the start of a branch and `$` - the start and end of the search
  range. In `search` and `capture` the range starts at `start` and ends
  at `str.len()`. Each anchor can stand alone.
- `|` - alternation
- `(...)` - a capturing group; `(?:...)` - a group that does not capture
- `[...]`, `[^...]` - a character class and its negation, with `a-z` ranges.
  Both endpoints must be literal bytes. Balanced matches are invalid in classes.
- `*`, `+`, `?`, `{n}`, `{n,}`, `{n,m}` - greedy quantifiers; there is no lazy form, see Errors
- `\d` `\D` `\w` `\W` `\s` `\S` `\a` `\A` `\x` `\X` `\c` `\C` `\p` `\P` - class shorthands for digit, word character, space, letter, hex digit, control and punctuation, and their negations
- `\l`, `\u` - a single lowercase or uppercase letter. Despite the letter used, these match one character; they do not change the case of anything
- `\b`, `\B` - a word boundary, and its negation
- `\m<open><close>`, for example `\m()` or `\m<>` - text balanced between a pair of characters, skipping nested pairs; this is a Quirrel extension with no equivalent in the old table for this engine
- `\t`, `\n`, `\r`, `\f`, `\v`, `\\` - the usual literal escapes

Inside a `[...]` class, `\1` through `\9` match literal digits and `\b` and
`\B` match the letters `b` and `B`. Class shorthands such as `\l` and `\u`
keep their usual meaning.

## Example

{{example:string.regexp.constructor}}
