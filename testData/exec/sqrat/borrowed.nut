// Borrowed instances: C++ owns the object, the script only points to it

from "test.sqrat" import get_item, item_value

let a = get_item(0)
println($"same instance for one pointer: {a == get_item(0)}")
println($"other pointer, other instance: {a == get_item(1)}")
a.value = 42
println($"write reaches C++: {item_value(0)}")
println($"read sees C++: {get_item(0).value}")
