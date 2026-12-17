let x = {y = 123}
assert($"" == "")
assert($"\{\}" == "{}")
assert($"{3}" == "3")
assert($"\\{0}\\{1}" == "\\0\\1")
assert($"{3}{4}" == "34")
assert($"{"3"}{"4"}" == "34")
assert($"abc{123}def" == "abc123def")
assert($"abc{          123}def" == "abc123def")
assert($"abc{          123  -    3         }def" == "abc120def")
assert($"abc{x.y}\u20" == "abc123 ")
assert($"{x["\u79"] == 123}" == "true")
assert($"'" == "'")
assert($"\\\\" == "\\\\")
assert($"\t\n" == "\t\n")
assert($"/" == "/")
assert($"\}{{s="qwe"}["s"]}\{" == "}qwe{")

function check(s, a, b, c, d) {
  let expected = "".concat(a, b, c, d, s)
  assert($"ab34{s}" == expected)
  assert($"ab3{d}{s}" == expected)
  assert($"ab{c}{d}{s}" == expected)
  assert($"a{b}{c}{d}{s}" == expected)
  assert($"{a}{b}{c}{d}{s}" == expected)
}

let text = "".join(array(70, "x"))
for (local len = 4; len <= 70; len++) {
  check(text.slice(0, len - 4), "a", "b", 3, 4)
  let word = text.slice(0, len)
  assert($"{word}" == word)
  assert($"{word}:{word}" == ":".join(array(2, word)))
  assert($"{word}:{word}:{word}" == ":".join(array(3, word)))
  assert($"{word}:{word}:{word}:{word}" == ":".join(array(4, word)))
  assert($"{word}:{word}:{word}:{word}:{word}" == ":".join(array(5, word)))
}

let longText = "".concat(text, text)
check(longText.slice(0, 124), "a", "b", 3, 4)
check(longText.slice(0, 125), "a", "b", 3, 4)
check(longText, "a", "b", 3, 4)
assert($"{longText}/{longText}/{longText}" == "/".join([longText, longText, longText]))

function mixed(a, b, c, d, e) {
  return $"<{a}> {b} {c} {d} {e}!"
}

assert(mixed("", null, false, 1.25, -42) == "<> null false 1.25 -42!")
assert(mixed("{1}", "{0}", 0, true, "x") == "<{1}> {0} 0 true x!")
let binary = "".concat("a", (0).tochar(), "b")
assert(mixed(0, -9223372036854775807 - 1, 9223372036854775807, binary, "") ==
  "".concat("<0> -9223372036854775808 9223372036854775807 ", binary, " !"))
assert(mixed(text, text, text, text, text) == "".concat("<", text, "> ", " ".join(array(4, text)), "!"))

local calls = 0
class Counter {
  function _tostring() {
    calls++
    return $"[{calls}]"
  }
}

let counter = Counter()
assert($"{counter} {counter}" == "[1] [2]")
assert("{0}/{0}/{name}".subst(counter, { name = counter }) == "[3]/[4]/[5]")
assert("{1}:{0}:{missing}:{}:{{0}}".subst("a", "b") == "b:a:{missing}:{}:{a}") //-w271
assert("{00} {10} {9}".subst(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10) == "0 10 9")
assert("{x} {y} {2}".subst({ x = 1 }, { x = 2, y = 3, ["2"] = 4 }) == "1 3 4")

class Broken {
  function _tostring() { throw "bad" }
}

local errorText = null
try {
  println($"{longText}{Broken()}{counter}")
}
catch (e) {
  errorText = e
}
assert(errorText == "subst: Failed to convert value to string")
assert(calls == 5)
