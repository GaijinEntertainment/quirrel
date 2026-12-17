local seed = 0
function rnd(n) {
  seed = (seed * 1103515245 + 12345) & 0x7fffffff
  return (seed >> 8) % n
}

function check(t, expected, keyOf) {
  local count = 0
  foreach (i, v in expected) {
    if (v == null)
      assert(keyOf(i) not in t)
    else {
      count++
      assert(t?[keyOf(i)] == v)
    }
  }
  local seen = 0
  foreach (_k, _v in t)
    seen++
  assert(t.len() == count && seen == count)
}

function run(range, ops, removeShare, keyOf) {
  let t = {}
  let expected = array(range, null)
  for (local op = 0; op < ops; op++) {
    let i = rnd(range)
    if (rnd(100) < removeShare) {
      t.$rawdelete(keyOf(i))
      expected[i] = null
    } else {
      let lenBefore = t.len()
      t[keyOf(i)] <- op
      assert(t.len() == lenBefore + (expected[i] == null ? 1 : 0))
      expected[i] = op
    }
    if (op % 97 == 0)
      check(t, expected, keyOf)
  }
  check(t, expected, keyOf)
}

let floatKey = @(i) i * 0.5
let mixedKey = @(i) (i % 3 == 0) ? i : ((i % 3 == 1) ? $"k{i}" : i * 0.25)

foreach (s in [12345, 777, 4242]) {
  foreach (range in [3, 5, 8, 9, 17, 64]) {
    foreach (share in [10, 30, 50]) {
      seed = s
      run(range, 3000, share, floatKey)
      seed = s
      run(range, 3000, share, mixedKey)
    }
  }
}

for (local n = 1; n <= 1024; n *= 2) {
  let t = {}
  for (local i = 0; i < n; i++)
    t[i] <- i
  t[n] <- n
  t[-1] <- -1
  for (local i = -1; i <= n; i++)
    assert(t[i] == i)
  assert(t.len() == n + 2 && (clone t).len() == n + 2)
}

println("ok")
