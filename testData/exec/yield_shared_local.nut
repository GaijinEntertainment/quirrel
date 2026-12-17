from "debug" import collectgarbage

function counter(start) {
  local value = start
  local step = 1
  let add = @(n) value += n
  let setStep = @(n) step = n
  yield { add, setStep }
  value += step
  yield @() value
  value += step
  return value
}

let g = counter(1)
let edit = resume g
edit.add(10)
edit.setStep(2)
collectgarbage()
let read = newthread(@() resume g).call()
println(read())
edit.add(20)
println(resume g)
println(read())

function abandoned() {
  local start = 5
  let increment = @() ++start
  let pending = counter(start)
  let edit = resume pending
  increment()
  println(start)
  return edit
}
let escaped = abandoned()
println(escaped.add(2))

function receiver() {
  let readThis = function() { return this }
  yield readThis
  return this
}
function park() {
  let env = {}
  let parked = receiver.call(env)
  let nested = resume parked
  assert(nested.call(env) == env)
  return parked
}
let parked = park()
collectgarbage()
println(typeof (resume parked))

function savedArray() {
  local values = null
  {
    let store = @(items) values = items
    store([42])
  }
  yield null
  return values[0]
}
let saved = savedArray()
resume saved
collectgarbage()
println(resume saved)
