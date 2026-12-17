//-file:statement-on-same-line

function emptyBodies(arr, a) {
  foreach (_v in arr);
  for (local i = 0; i < 10; i++);
  if (a)
    print("x")
  else;
  do ; while (arr.pop())
}

function emptyBracedBodies(arr, a) {
  foreach (_v in arr) {;}
  for (local i = 0; i < 10; i++) { ; ; }
  if (a)
    print("x")
  else {;}
  do {;} while (arr.pop())
}

function destructuringForeach(arr) {
  foreach ([_a, _b] in arr);
  foreach ({_c} in arr);
  foreach ([_d] in arr) { print("y") }
}

function emptyBlocks(arr, a) {
  foreach (_v in arr) {}
  for (local i = 0; i < 10; i++) {}
  if (a)
    print("x")
  else {}
  do {} while (arr.pop())
}

function blocksEndWithSemicolon(arr, a) {
  foreach (v in arr) { print(v); ; }
  for (local i = 0; i < 10; i++) { print(i); ; }
  if (a) { print("x"); ; }
  else { print("z"); ; }
  do { print("w"); ; } while (arr.pop())
}

return [emptyBodies, emptyBracedBodies, destructuringForeach, emptyBlocks, blocksEndWithSemicolon]
