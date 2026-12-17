#pragma once

namespace SQCompilation
{


class LoopTerminatorCollector : public Visitor {
  bool _firstLevel; // means not under some condition, if, switch or try body
  bool _inSwitch;
  int _codeBlockExprDepth;

  bool caughtByEnclosingCodeBlockExpr() const { return _codeBlockExprDepth > 0; }

  void setTerminator(const Statement *t) {
    if (terminator == nullptr)
      terminator = t;
  }

public:

  bool hasCondBreak;
  bool hasOwnBreak;
  bool hasCondContinue;
  bool hasCondReturn;
  bool hasCondThrow;

  bool hasUnconditionalTerm;
  bool hasUnconditionalContinue;

  const Statement *terminator;

  LoopTerminatorCollector(bool firstLevel)
    : _firstLevel(firstLevel)
    , _inSwitch(false)
    , _codeBlockExprDepth(0)
    , hasCondBreak(false)
    , hasOwnBreak(false)
    , hasCondContinue(false)
    , hasCondReturn(false)
    , hasCondThrow(false)
    , hasUnconditionalTerm(false)
    , hasUnconditionalContinue(false)
    , terminator(nullptr) {}

  void visitReturnStatement(ReturnStatement *stmt) override {
    if (caughtByEnclosingCodeBlockExpr())
      return;
    if (_firstLevel) {
      hasUnconditionalTerm = true;
      setTerminator(stmt);
    }
    else if (!hasUnconditionalTerm)
      hasCondReturn = true;
  }

  void visitThrowStatement(ThrowStatement *stmt) override {
    if (_firstLevel) {
      hasUnconditionalTerm = true;
      setTerminator(stmt);
    }
    else if(!hasUnconditionalTerm)
      hasCondThrow = true;
  }

  void visitBreakStatement(BreakStatement *stmt) override {
    if (caughtByEnclosingCodeBlockExpr())
      return;
    if (!_inSwitch)
      hasOwnBreak = true;
    if (_firstLevel) {
      hasUnconditionalTerm = true;
      setTerminator(stmt);
    }
    else if (!_inSwitch && !hasUnconditionalTerm)
      hasCondBreak = true;
  }

  void visitContinueStatement(ContinueStatement *stmt) override {
    if (_firstLevel) {
      hasUnconditionalTerm = true;
      hasUnconditionalContinue = true;
      setTerminator(stmt);
    }
    else if (!hasUnconditionalTerm)
      hasCondContinue = true;
  }

  void visitIfStatement(IfStatement *stmt) override {
    bool old = _firstLevel;
    _firstLevel = false;
    Visitor::visitIfStatement(stmt);
    _firstLevel = old;
  }

  void visitLoopStatement(LoopStatement *loop) override {
    // skip - nested loops have their own break/continue/return semantics
  }

  void visitFunctionExpr(FunctionExpr *f) override {
    // skip - function expressions have their own return semantics
  }

  void visitCodeBlockExpr(CodeBlockExpr *expr) override {
    ++_codeBlockExprDepth;
    expr->visitChildren(this);
    --_codeBlockExprDepth;
  }

  void visitDecl(Decl *d) override {
    // skip
  }

  static bool endsInThrow(Statement *body) {
    LoopTerminatorCollector collector(true);
    body->visit(&collector);
    return collector.hasUnconditionalTerminator() && collector.terminator->op() == TO_THROW;
  }

  void visitTryStatement(TryStatement *stmt) override {
    bool old = _firstLevel;
    _firstLevel = false;
    stmt->tryStatement()->visit(this);
    // The catch body runs on every path only when the try body always throws.
    _firstLevel = old && endsInThrow(stmt->tryStatement());
    stmt->catchStatement()->visit(this);
    _firstLevel = old;
  }

  void visitSwitchStatement(SwitchStatement *stmt) override {
    bool oldL = _firstLevel;
    bool oldS = _inSwitch;
    _firstLevel = false;
    _inSwitch = true;
    Visitor::visitSwitchStatement(stmt);
    _inSwitch = oldS;
    _firstLevel = oldL;
  }

  bool hasUnconditionalTerminator() const {
    if (hasCondContinue)
      return false;
    return hasUnconditionalTerm;
  }
};


}
