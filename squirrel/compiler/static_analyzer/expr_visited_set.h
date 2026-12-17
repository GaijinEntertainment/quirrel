#pragma once

#include "compiler/ast.h"
#include <vector>

namespace SQCompilation
{

class ExprVisitedSet {
  static constexpr int inlineCapacity = 16;
  const Expr *inlineItems[inlineCapacity] = {};
  int inlineCount = 0;
  std::vector<const Expr *> moreItems;

public:
  bool insert(const Expr *e) {
    for (int i = 0; i < inlineCount; ++i)
      if (inlineItems[i] == e)
        return false;
    for (const Expr *m : moreItems)
      if (m == e)
        return false;
    if (inlineCount < inlineCapacity)
      inlineItems[inlineCount++] = e;
    else
      moreItems.push_back(e);
    return true;
  }
};

}
