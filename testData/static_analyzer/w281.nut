if (__name__ == "__analysis__")
  return

//expect:w281
//-file:declared-never-used
//-file:undefined-global


local x = [1, 2]
local z = 555

function fn(arr) {
  return (arr ?? []).extend(x)
//  ::y <- (arr ?? []).extend(x)
}

local tab = {
    watch = (::alertWatched ? ::alertWatched : []).extend(::titleWatched ? ::titleWatched : [])
  }

local getSeasonMainPrizesData = @() (::premiumUnlock.value?.meta.promo ?? [])
  .extend(::basicUnlock.value?.meta.promo ?? [])

function baz(arr) {
  // both are temporaries - no warning needed
  return (x[0] ? [z] : []).extend(x)
}

function appendsToField(cfg, v) {
  let list = cfg?.items ?? []
  list.append(v) //warning:unwanted-modification
  return list.len()
}

function wrapsOrAppends(cfg, v) {
  let m = cfg.behavior
  let list = typeof m == "array" ? m : [m]
  list.append(v) //warning:unwanted-modification
  return list.len()
}

function fillsAccumulator(v, errors = null) {
  errors = errors ?? []
  errors.append(v) // ok, the caller gives the array to fill
  return errors
}

function storesBack(res, k, v) {
  let list = res?[k] ?? []
  list.append(v) // ok, stored back below
  res[k] <- list
}

function storesInTable(comp, v) {
  let list = comp?.behavior ?? []
  list.append(v) // ok, stored in the result
  return comp.__merge({ behavior = list })
}

function appendsToCallResult(getList, v) {
  let list = getList() ?? []
  list.append(v) // ok, a call result is not stored anywhere
  return list.len()
}

function appendsToSlot(cfg, k, v) {
  let list = cfg?[k] ?? []
  list.append(v) //warning:unwanted-modification
  return list.len()
}

function storesBackWithAssign(res, k, v) {
  let list = res?[k] ?? []
  list.append(v) // ok, stored back below
  res[k] = list
}

function appendsAfterSourceChanged(cfg, v) {
  local m = [1]
  let list = v ? m : []
  m = cfg.behavior
  list.append(v) // ok, list holds the local array that m held before
  return list.len()
}

function storesBackFromClosure(res, k, v) {
  let list = res?[k] ?? []
  let add = function() {
    list.append(v) // ok, the outer function stores it back
  }
  add()
  res[k] <- list
}

let rootList = ::rootCfg?.items ?? []
rootList.append(z) //warning:unwanted-modification
