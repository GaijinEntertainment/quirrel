function fact(n, acc) {
  return n <= 1 ? acc : fact(n - 1)
}

function sum(arr, i = 0) {
  return i >= arr.len() ? 0 : arr[i] + sum(arr, i + 1)
}

function nested(n) {
  let deep = function deep(k) {
    return k > 0 ? deep() : 0
  }
  return deep(n)
}

function varargs(a, ...) {
  return a > 0 ? varargs(a - 1, 1, 2, 3) : varargs()
}

function gcd(a, b) {
  return b == 0 ? a : gcd(b, a % b)
}

function walk(node, parent) {
  foreach (child in node.children)
    walk(child, node)
  return parent
}

function swap(a, b) {
  return a - b
}

function useSwap(a, b) {
  return swap(b, a)
}

class Counter {
  function down(n) {
    return n > 0 ? down() : 0
  }
}

return [fact, sum, nested, varargs, gcd, walk, swap, useSwap, Counter]
