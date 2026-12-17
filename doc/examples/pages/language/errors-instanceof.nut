class AmmoError {
  reason = ""
  constructor(reason) { this.reason = reason }
}

function reload(ammoLeft) {
  if (ammoLeft <= 0)
    throw AmmoError("empty belt")
  return ammoLeft - 1
}

// one catch takes every value: handle the known class, rethrow the rest
try {
  reload(0)
} catch (e) {
  if (e instanceof AmmoError)
    println("ammo problem:", e.reason)
  else
    throw e
}
