#include <assert.h>
#include <vector>
#include <algorithm>

#include "var_scope.h"
#include "value_ref.h"
#include "symbol_info.h"
#include "naming.h"
#include "checker_visitor.h"
#include "compiler/compilationcontext.h"
#include "compiler/sourceloc.h"

namespace SQCompilation
{


static const ValueRef *findInTable(const VarScope::SymbolTable *table, const char *name) {
  if (!table)
    return nullptr;
  auto it = table->find(name);
  return it != table->end() ? it->second : nullptr;
}

template <typename Op>
static void applyToOwnCopiesOfSharedOnlyInLeft(VarScope *l, const VarScope *r, Op op) {
  if (!l->sharedSymbols)
    return;
  assert(l->sharedSymbols == r->sharedSymbols && "Scope corruption");
  for (auto &kv : l->symbols) {
    if (r->symbols.count(kv.first))
      continue;
    const ValueRef *shared = findInTable(l->sharedSymbols, kv.first);
    if (shared && shared->info == kv.second->info)
      op(kv.second, shared);
  }
}

void VarScope::shareReadOnlySymbols(const SymbolTable *shared, Arena *a) {
  sharedSymbols = shared;
  sharedArena = a;
}

const ValueRef *VarScope::findSymbol(const char *name) const {
  if (const ValueRef *v = findInTable(&symbols, name))
    return v;
  return findInTable(sharedSymbols, name);
}

ValueRef *VarScope::findSymbolForWrite(const char *name) {
  auto it = symbols.find(name);
  if (it != symbols.end())
    return it->second;

  if (!sharedSymbols)
    return nullptr;

  auto shared = sharedSymbols->find(name);
  if (shared == sharedSymbols->end())
    return nullptr;

  void *mem = sharedArena->allocate(sizeof(ValueRef));
  ValueRef *v = new (mem) ValueRef(*shared->second);
  symbols[shared->first] = v;
  return v;
}

void VarScope::copyFrom(const VarScope *other) {
  VarScope *l = this;
  const VarScope *r = other;

  while (l) {
    assert(l->owner == r->owner && "Scope corruption");

    auto &thisSymbols = l->symbols;
    auto &otherSymbols = r->symbols;
    auto it = otherSymbols.begin();
    auto ie = otherSymbols.end();

    while (it != ie) {
      thisSymbols[it->first] = it->second;
      ++it;
    }

    if (l->sharedSymbols) {
      for (auto own = thisSymbols.begin(); own != thisSymbols.end();) {
        if (!otherSymbols.count(own->first) && l->sharedSymbols->count(own->first))
          own = thisSymbols.erase(own);
        else
          ++own;
      }
    }

    l = l->parent;
    r = r->parent;
  }
}

void VarScope::intersectScopes(const VarScope *other) {
  VarScope *l = this;
  const VarScope *r = other;

  while (l) {
    assert(l->owner == r->owner && "Scope corruption");

    for (const auto &kv : r->symbols) {
      ValueRef *f = l->findSymbolForWrite(kv.first);
      if (f && kv.second->info == f->info)
        f->intersectValue(kv.second);
    }

    applyToOwnCopiesOfSharedOnlyInLeft(l, r, [](ValueRef *own, const ValueRef *shared) { own->intersectValue(shared); });

    l = l->parent;
    r = r->parent;
  }
  evalId = std::max(evalId, other->evalId) + 1; // -V522
}


void VarScope::mergeUnbalanced(const VarScope *other, bool joinFlags) {
  VarScope *lhs = this;
  const VarScope *rhs = other;

  while (lhs->depth > rhs->depth) {
    lhs = lhs->parent;
  }

  while (rhs->depth > lhs->depth) {
    rhs = rhs->parent;
  }

  lhs->merge(rhs, joinFlags);
}

void VarScope::merge(const VarScope *other, bool joinFlags) {
  VarScope *l = this;
  const VarScope *r = other;

  while (l) {
    assert(l->depth == r->depth && "Scope corruption");
    assert(l->owner == r->owner && "Scope corruption");

    for (const auto &kv : r->symbols) {
      ValueRef *origin = l->findSymbolForWrite(kv.first);
      if (origin) {
        // Lambdas declared on the same line could have same names
        if (origin->info == kv.second->info) {
          origin->merge(kv.second, joinFlags);
        }
      }
      // Otherwise (would be under `else`) the symbol only exists in branch
      // (e.g., lambda created in ternary) - it's local to that branch,
      // don't propagate to origin scope
    }

    applyToOwnCopiesOfSharedOnlyInLeft(l, r, [joinFlags](ValueRef *own, const ValueRef *shared) { own->merge(shared, joinFlags); });

    l = l->parent;
    r = r->parent;
  }

  evalId = std::max(evalId, other->evalId) + 1;
}

VarScope *VarScope::findScope(const FunctionExpr *own) {
  VarScope *s = this;

  while (s) {
    if (s->owner == own) {
      return s;
    }
    s = s->parent;
  }

  return nullptr;
}

VarScope *VarScope::copy(Arena *a, bool forClosure) const {
  VarScope *parentCopy = parent ? parent->copy(a, forClosure) : nullptr;
  void *mem = a->allocate(sizeof(VarScope));
  VarScope *thisCopy = new(mem) VarScope(owner, parentCopy);
  thisCopy->shareReadOnlySymbols(sharedSymbols, sharedArena);

  for (auto &kv : symbols) {
    const char *k = kv.first;
    ValueRef *v = kv.second;
    void *mem = a->allocate(sizeof(ValueRef));
    ValueRef *vcopy = new(mem) ValueRef(v->info, v->evalIndex);

    if (!v->isConstant() && forClosure) {
      // if we analyze closure we cannot rely on existed assignable values
      vcopy->state = VRS_UNKNOWN;
      vcopy->expression = nullptr;
      vcopy->flagsNegative = vcopy->flagsPositive = 0;
      vcopy->assigned = v->assigned;
    }
    else {
      memcpy(vcopy, v, sizeof(ValueRef));
      vcopy->assigned = false;
    }
    thisCopy->symbols[k] = vcopy;
  }

  return thisCopy;
}


static SourceLoc getSymbolLocation(const ValueRef *v) {
  const SymbolInfo *info = v->info;
  if (info->kind == SK_IMPORT) {
    assert(info->declarator.imp);
    return {info->declarator.imp->line, info->declarator.imp->column};
  }
  const Node *node = info->extractPointedNode();
  if (!node)
    return SourceLoc::invalid();
  return {node->lineStart(), node->columnStart()};
}

void VarScope::checkUnusedSymbols(CheckerVisitor *checker) {
  std::vector<std::pair<const char *, ValueRef *>> sorted(symbols.begin(), symbols.end());
  std::sort(sorted.begin(), sorted.end(), [](const auto &a, const auto &b) {
    SourceLoc locA = getSymbolLocation(a.second);
    SourceLoc locB = getSymbolLocation(b.second);
    if (locA.line != locB.line)
      return locA.line < locB.line;
    return locA.column < locB.column;
  });

  for (auto &s : sorted) {
    const char *n = s.first;
    const ValueRef *v = s.second;

    if (strcmp(n, "this") == 0 || n[0] == '@')
      continue;

    SymbolInfo *info = v->info;

    if (info->kind == SK_ENUM_CONST)
      continue;

    if (info->kind != SK_IMPORT && !info->extractPointedNode())
      continue;

    if (!info->used && n[0] != '_') {
      if (info->kind == SK_IMPORT) {
        const ImportInfo *import = info->declarator.imp;
        assert(import);
        checker->report(import->line, import->column, (int)strlen(import->name),
          DiagnosticsId::DI_IMPORTED_NEVER_USED, import->name);
      }
      else {
        checker->report(info->extractPointedNode(), DiagnosticsId::DI_DECLARED_NEVER_USED, info->contextName(), n);
        // TODO: add hint for param/exception name about silencing it with '_' prefix
      }
    }
    else if (info->used && n[0] == '_') {
      if (info->kind == SK_PARAM || info->kind == SK_FOREACH)
        checker->report(info->extractPointedNode(), DiagnosticsId::DI_INVALID_UNDERSCORE, info->contextName(), n);
    }
  }
}

}
