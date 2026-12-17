//-file:statement-on-same-line

function onlyEmptyStatements(x) {
  while (x) { ; ; }
  while (x) {;}
  if (x) { ; ; }
  if (x) {;}
}

function lastStatementIsEmpty(x) {
  while (x) { print(x); ; }
  if (x) { print(x); ; }
}

function firstStatementIsEmpty(x) {
  while (x) { ; print(x); }
  if (x) { ; print(x); }
}

function emptyBlocks(x) {
  while (x) {}
  if (x) {}
  while (x) { {} }
}

function nestedBlocks(x) {
  while (x) { { ; } }
  while (x) { {} ; }
  if (x) { {} ; }
  if (x) { { print(x); } ; }
}

return [onlyEmptyStatements, lastStatementIsEmpty, firstStatementIsEmpty, emptyBlocks,
  nestedBlocks]
