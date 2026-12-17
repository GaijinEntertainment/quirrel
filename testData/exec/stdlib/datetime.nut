from "datetime" import clock, time, date
from "math" import Int64

assert(typeof clock() == "float")
assert(clock() >= 0.0)

assert(typeof time() == "integer")
assert(time() > 0)

let d = date()
assert(typeof d == "table")
assert("sec" in d)
assert("min" in d)
assert("hour" in d)
assert("day" in d)
assert("month" in d)
assert("year" in d)
assert("wday" in d)
assert("yday" in d)
assert(d.sec >= 0 && d.sec <= 60)
assert(d.min >= 0 && d.min <= 59)
assert(d.hour >= 0 && d.hour <= 23)
assert(d.day >= 1 && d.day <= 31)
assert(d.month >= 0 && d.month <= 11)
assert(d.year >= 2020)
assert(d.wday >= 0 && d.wday <= 6)
assert(d.yday >= 0 && d.yday <= 365)

let t = time()
let dLocal = date(t, 'l')
let dUtc = date(t, 'u')
assert(typeof dLocal == "table")
assert(typeof dUtc == "table")
assert(dLocal.year >= 2020)
assert(dUtc.year >= 2020)

function mustThrow(label, fn, expected = null) {
  try { fn() }
  catch (e) {
    assert(expected == null || e == expected, label)
    return
  }
  assert(false, label)
}

mustThrow("date.1", @() date(null))
mustThrow("date.2", @() date(t, null))

let after2038 = date(Int64("2147483648"), 'u')
assert(after2038.year == 2038 && after2038.month == 0 && after2038.day == 19 && after2038.sec == 8)
let after2106 = date(Int64("4294967296"), 'u')
assert(after2106.year == 2106 && after2106.month == 1 && after2106.day == 7 && after2106.sec == 16)
assert(date(Int64(t)).hour == dLocal.hour && date(Int64(t), 'l').day == dLocal.day)
foreach (value in [Int64("-9223372036854775808"), Int64("9223372036854775807")])
  mustThrow("calendar range", @() date(value, 'u'), "crt api failure")
mustThrow("wrong timestamp class", @() date((class {})()), "date expects an integer or math.Int64 timestamp")

println("ok")
