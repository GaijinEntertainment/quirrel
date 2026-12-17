//-file:declared-never-used

let getWindowForClient = @(idx) { x = idx % 2, y = idx / 2 }
let clientCfg = @(clnt, idx = 0) $"{clnt.name} {getWindowForClient(idx)}"
let showRow = @(rowIndex) rowIndex + 1
let describeUnit = @(unit) unit.name

function mkClient(users, idx, rows, rowIndex, units, unit) {
  let a = clientCfg(users[idx], users[idx]) //warning:element-as-index
  let b = clientCfg(users[idx], users?[idx]) //warning:element-as-index
  let c = showRow(rows[rowIndex]) //warning:element-as-index
  let d = clientCfg(users[idx], idx)
  let e = describeUnit(units[unit])
  let f = showRow(rows[idx])
  return [a, b, c, d, e, f]
}
