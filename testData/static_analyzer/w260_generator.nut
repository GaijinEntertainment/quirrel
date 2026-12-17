function getItems(arr) {
  foreach (x in arr)
    yield x
}

function isReady(arr) {
  foreach (x in arr)
    yield x
}

function getFirst(arr) {
  foreach (x in arr)
    if (x)
      yield x
}

function getYieldInNested(arr) {
  let gen = function() {
    foreach (x in arr)
      yield x
  }
  arr.append(gen)
}

function pick(x) {
  if (x)
    return 1
  yield 2
}

function mix(x) {
  if (x)
    return 1
  yield 2
  return "s"
}

return [getItems, isReady, getFirst, getYieldInNested, pick, mix]
