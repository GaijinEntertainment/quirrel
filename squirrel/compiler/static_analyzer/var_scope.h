#pragma once

#include "compiler/ast.h"
#include "analyzer_internal.h"


namespace SQCompilation
{

struct ValueRef;
class CheckerVisitor;


struct VarScope
{
  using SymbolTable = std::unordered_map<const char *, ValueRef *, StringHasher, StringEqualer>;

  VarScope(const FunctionExpr *o, VarScope *p = nullptr)
    : owner(o), parent(p), depth(p ? p->depth + 1 : 0), evalId(p ? p->evalId + 1 : 0)
  {}

  ~VarScope()
  {
    if (parent)
      parent->~VarScope();
    symbols.clear();
  }


  int32_t evalId;
  const int32_t depth;
  const FunctionExpr *owner;
  VarScope *parent;
  SymbolTable symbols;
  const SymbolTable *sharedSymbols = nullptr;
  Arena *sharedArena = nullptr;

  void shareReadOnlySymbols(const SymbolTable *shared, Arena *a);
  const ValueRef *findSymbol(const char *name) const;
  ValueRef *findSymbolForWrite(const char *name);

  void intersectScopes(const VarScope *other);

  void merge(const VarScope *other, bool joinFlags = true);
  VarScope *copy(Arena *a, bool forClosure = false) const;
  void copyFrom(const VarScope *other);

  void mergeUnbalanced(const VarScope *other, bool joinFlags = true);

  VarScope *findScope(const FunctionExpr *own);
  void checkUnusedSymbols(CheckerVisitor *v);
};

}
