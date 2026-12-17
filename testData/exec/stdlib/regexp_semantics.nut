let { regexp } = require("string")
let { blob } = require("iostream")

function expectError(fn, message) {
  try {
    fn()
  }
  catch (e) {
    assert(e == message, e)
    return
  }
  throw $"expected {message}"
}

function span(p, text, slot, first, last) {
  let m = regexp(p).capture(text)[slot]
  assert(m.begin == first && m.end == last, $"{p} slot {slot} got {m.begin}..{m.end}")
}

foreach (p in ["((a)?b)+", "((a{1})?b)+", "((a)?b)+b", "((a)*b)+"])
  span(p, "abb", 2, 0, 1)
span("((a)?b)+", "abb", 1, 2, 3)
span("((a)?b)+", "bb", 2, 0, 0)
span("((a)?a)+$", "aaa", 2, 0, 1)
span("(a)*a", "a", 1, 0, 0)
span("(?:a?|b){2,3}a", "baa", 0, 0, 2)
span("(a?|b){2,}$", "b", 1, 1, 1)
span("(a?|b){2,3}$", "b", 1, 0, 1)
span("(a?|b){2,4}$", "b", 1, 1, 1)
span("(a?|b){2}$", "b", 1, 0, 1)
assert(regexp("(?:a?){10000}").match(""))
assert(regexp("^(?:a?){24}aaaaaaaaaaaa$").match("aaaaaaaaaaaa"))
assert(regexp("^(?:a?){2000}a$").match("a"))
assert(regexp("^(a?){2000}a$").match("a"))
assert(regexp("^(a?){24}aaaaaaaaaaaa$").match("aaaaaaaaaaaa"))
span("^(a?){24}b$", "aab", 1, 2, 2)
span("^(a?){2}b$", "aab", 1, 1, 2)
span("^(a?){2}a$", "aa", 1, 1, 1)
assert(regexp("(?:(?:(?:(?:(?:a?)+)+)+)+)+b|$").match(""))
assert(regexp("(?:(?:(?:(?:(?:a?)+)+)+)+)+b|x").match("x"))
assert(!regexp("^(?:[ab]?){24}c$").match("aaaaaaaaaaaa"))
assert(regexp("((?:a?|b){2,4})+b").search("aaaa") == null)
assert(regexp("((?:a?|b){2,}){2,}a").search("bbbb") == null)
assert(!regexp("^(?:a?){2}$").match("aaa"))
span("^(?:a?){2}(a)$", "aa", 1, 1, 2)
assert(regexp("^(a|^){2}$").match("a"))
local nested = "a?"
for (local i = 0; i < 20; i++)
  nested = "".concat("(?:", nested, ")+")
assert(regexp(nested).match(""))
assert(regexp("(?:(?:a?){65534}b){128}").match("".join(array(128, "b"))))
span("(?:(a?|c){65534}b){128}", "".join(array(128, "cb")), 1, 254, 255)
let emptyBody = "".join(array(14, "a?"))
assert(regexp("".concat("(?:", emptyBody, "){65534}")).match(""))
span("".concat("(", emptyBody, "|b){65534}$"), "b", 1, 0, 1)

foreach (n in [63, 64, 65]) {
  let text = "".concat("".join(array(n + 1, "a")), "b")
  span("^((a+)|(a+)){2}b$", text, 2, n, n + 1)
  span("^((a+)|(a+)){2}b$", text, 3, 0, 0)
}
span("^", "abc", 0, 0, 0)
span("(^)", "abc", 1, 0, 0)
span("a|^", "b", 0, 0, 0)
span("^|a", "a", 0, 0, 0)
assert(regexp("a^b").match("a^b"))
assert(regexp("^").search("abc", 2).begin == 2)
assert(!regexp("^").match("abc"))
assert(regexp("^").match(""))
expectError(@() regexp(""), "letter expected")
expectError(@() regexp(@"[0-\d]"), "cannot use character classes in ranges")
expectError(@() regexp(@"[\d-9]"), "cannot use character classes in ranges")
expectError(@() regexp(@"[\m()]"), "balanced match in character class")
expectError(@() regexp(@"[a-\m()]"), "balanced match in character class")
assert(regexp(@"[a-\b]").match("b"))
expectError(@() regexp(@"[^\m()]"), "balanced match in character class")
let unbalanced = "".join(array(220, "("))
expectError(@() regexp(@"^.*.*\m()").match(unbalanced), "regexp match aborted: pattern too complex for this input")
assert(regexp(@"[a-\z]").match("m"))
assert(regexp(@"[\t-\r]").match("\n"))
let huge = "".concat("[", "".join(array(2100, "x")), "]")
expectError(@() regexp(huge), "pattern too complex")
let limit = "".concat("[", "".join(array(1997, "x")), "a-z")
assert(regexp("".concat(limit, "]")).match("m"))
expectError(@() regexp("".concat(limit, "x]")), "pattern too complex")

let bytes = blob(3)
bytes[0] = 97
bytes[1] = 0
bytes[2] = 98
let s = bytes.as_string()
assert(s.len() == 3)
assert(!regexp("a").match(s))
assert(regexp("a.b").match(s))
assert(regexp(@"a\cb").match(s))
let suffix = regexp("b").search(s)
assert(suffix.begin == 2 && suffix.end == 3)
let fromNul = regexp("^.b").search(s, 1)
assert(fromNul.begin == 1 && fromNul.end == 3)
span("$", s, 0, 3, 3)
span("a(.)b", s, 1, 1, 2)
expectError(@() regexp(s), "NUL in regexp pattern")

let utf = "\xC3\xA9"
assert(utf.len() == 2)
assert(regexp(utf).match(utf))
assert(regexp("[\xC3\xA9]+").match(utf))
assert(regexp("\\\xFF").match("\xFF"))
assert(regexp("[\x80-\xFF]+").match(utf))
assert(regexp("[a-\xFF]+").match("a\x7F\x80\xFF"))
expectError(@() regexp("[\x80-\x7E]"), "invalid range")
span(utf, "".concat("x", utf), 0, 1, 3)

let valid = regexp("a")
expectError(@() clone valid, "cannot clone regexp")
assert(valid.match("a"))
let raw = regexp.instance()
expectError(@() raw.match("a"), "invalid regexp object")
expectError(@() raw.search("a"), "invalid regexp object")
expectError(@() raw.capture("a"), "invalid regexp object")
expectError(@() raw.subexpcount(), "invalid regexp object")

println("regexp semantics OK")
