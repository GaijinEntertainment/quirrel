//-file:no-such-diagnostic
//-file:declared-never-used

function f(x, mod) {
  let y = x // -dlog-warn
  let z = x // warning disable: -w999
  let w = x // warning disable: -declared-never-used -param-position
  let req = mod // -skip-require
  let ctl = x //-disable-warning:-w238
  let n = x - 1 // values below -1 disable the check, see well-known-names
  let dd = x //--iterator-in-lambda
  //-------- section-header --------
  let hint = [] // -w270 -h270 -h999
  let blk = x /* -w999 */
  /*
    -no-such-name
  */
  let fs = x // see the header -file:no-such-name
  let low = x // -w5 -h99 -w099
  let dig = x // disabled on -arm64-v8a builds
  let prose = x // -x-axis points right
  let dot = x // -no-such-name. It is prose
  let comma = x // -no-such-name , see above
  return [y, z, w, req, ctl, n, dd, hint, blk, fs, low, dig, prose, dot, comma]
}

return f
