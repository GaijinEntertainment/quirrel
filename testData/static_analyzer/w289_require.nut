//expect:w289
let { setItem } = require("testData/static_analyzer/module_param_names.nut")

let item_id = 1
let isVisible = true
return [
  setItem(isVisible, item_id)
  setItem(item_id, item_id)
]
