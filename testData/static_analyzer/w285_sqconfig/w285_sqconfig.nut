if (__name__ == "__analysis__")
  return

//-file:declared-never-used

// .sqconfig lists topairs in function_can_return_null
function _projectNullable(t) {
  return t.topairs() ?? []
}
