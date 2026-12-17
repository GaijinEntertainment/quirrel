#include "sqpcheader.h"
#include "opcodes.h"
#include "sqstring.h"
#include "sqfuncproto.h"
#include "sqfuncstate.h"
#include "codegen.h"
#include "sqvm.h"
#include "sqtable.h"
#include "sqclass.h"
#include "sqclosure.h"
#include "sqtypeparser.h"


namespace SQCompilation {


Expr *CodeGenVisitor::deparen(Expr *e) const {
    if (e->op() == TO_PAREN)
        return deparen(((UnExpr *)e)->argument());
    else
        return e;
}


unsigned CodeGenVisitor::inferExprTypeMask(Expr *expr) {
#if SQ_RUNTIME_TYPE_CHECK
    if (expr->isTypeInferred())
        return expr->getTypeMask();

    unsigned mask = inferExprTypeMaskImpl(expr);
    expr->setTypeMask(mask);
    expr->setTypeInferred();
    return mask;
#else
    (void)expr;
    return ~0u; // the masks only remove type checks, so do not spend compile time on them
#endif
}


#if SQ_RUNTIME_TYPE_CHECK
unsigned CodeGenVisitor::inferExprTypeMaskImpl(Expr *expr) {
    switch (expr->op()) {
    case TO_LITERAL: {
        LiteralExpr *lit = expr->asLiteral();
        switch (lit->kind()) {
        case LK_INT:    return _RT_INTEGER;
        case LK_FLOAT:  return _RT_FLOAT;
        case LK_STRING: return _RT_STRING;
        case LK_BOOL:   return _RT_BOOL;
        case LK_NULL:   return _RT_NULL;
        }
        return ~0u;
    }

    case TO_TYPEOF:
        return _RT_STRING;

    case TO_NEG: {
        unsigned argMask = inferExprTypeMask(static_cast<UnExpr *>(expr)->argument());
        if (argMask == ~0u) return ~0u;
        if (argMask & _RT_INSTANCE) return ~0u; // _unm metamethod
        return argMask & (_RT_INTEGER | _RT_FLOAT);
    }

    case TO_INC: {
        unsigned argMask = inferExprTypeMask(static_cast<IncExpr *>(expr)->argument());
        if (argMask == ~0u) return ~0u;
        if (argMask & _RT_INSTANCE) return ~0u; // metamethods
        return argMask & (_RT_INTEGER | _RT_FLOAT);
    }

    // Comparisons -> bool
    case TO_EQ:
    case TO_NE:
    case TO_GT:
    case TO_GE:
    case TO_LT:
    case TO_LE:
    case TO_INSTANCEOF:
    case TO_IN:
    case TO_NOT:
        return _RT_BOOL;

    case TO_3CMP:
    // Bitwise -> integer
    case TO_AND: case TO_OR: case TO_XOR:
    case TO_SHL: case TO_SHR: case TO_USHR:
    case TO_BNOT:
        return _RT_INTEGER;

    // Arithmetic
    case TO_MUL: case TO_DIV: case TO_SUB: case TO_MOD: {
        BinExpr *bin = expr->asBinExpr();
        unsigned lm = inferExprTypeMask(bin->lhs());
        unsigned rm = inferExprTypeMask(bin->rhs());
        if (lm == ~0u || rm == ~0u) return ~0u;
        if ((lm | rm) & _RT_INSTANCE) return ~0u; // _mul/_div/_sub/_modulo metamethods
        if ((lm & ~(_RT_INTEGER | _RT_FLOAT)) || (rm & ~(_RT_INTEGER | _RT_FLOAT)))
            return ~0u; // non-numeric operands
        if (lm == _RT_INTEGER && rm == _RT_INTEGER)
            return _RT_INTEGER;
        if ((lm & (_RT_INTEGER | _RT_FLOAT)) && (rm & (_RT_INTEGER | _RT_FLOAT))) {
            if ((lm & _RT_FLOAT) || (rm & _RT_FLOAT))
                return _RT_FLOAT;
            return _RT_INTEGER | _RT_FLOAT;
        }
        return _RT_INTEGER | _RT_FLOAT;
    }

    case TO_ADD: {
        BinExpr *bin = expr->asBinExpr();
        unsigned lm = inferExprTypeMask(bin->lhs());
        unsigned rm = inferExprTypeMask(bin->rhs());
        if (lm == ~0u || rm == ~0u) return ~0u;
        if ((lm | rm) & _RT_INSTANCE) return ~0u; // _add metamethod
        // String concat: if either side is definitely string, result is string
        if (lm == _RT_STRING || rm == _RT_STRING)
            return _RT_STRING;
        if ((lm & ~(_RT_INTEGER | _RT_FLOAT)) || (rm & ~(_RT_INTEGER | _RT_FLOAT)))
            return ~0u; // non-numeric/non-string operands
        if (lm == _RT_INTEGER && rm == _RT_INTEGER)
            return _RT_INTEGER;
        if ((lm & _RT_FLOAT) || (rm & _RT_FLOAT))
            return _RT_FLOAT;
        return _RT_INTEGER | _RT_FLOAT;
    }


    // Logical: short-circuit, result is one of the operands
    case TO_OROR: case TO_ANDAND: {
        BinExpr *bin = expr->asBinExpr();
        unsigned lm = inferExprTypeMask(bin->lhs());
        unsigned rm = inferExprTypeMask(bin->rhs());
        if (lm == ~0u || rm == ~0u) return ~0u;
        return lm | rm;
    }

    // Null-coalesce: lhs if non-null, else rhs
    case TO_NULLC: {
        BinExpr *bin = expr->asBinExpr();
        unsigned lm = inferExprTypeMask(bin->lhs());
        unsigned rm = inferExprTypeMask(bin->rhs());
        if (lm == ~0u || rm == ~0u) return ~0u;
        return (lm & ~_RT_NULL) | rm;
    }

    // Ternary
    case TO_TERNARY: {
        TerExpr *ter = static_cast<TerExpr *>(expr);
        unsigned bm = inferExprTypeMask(ter->b());
        unsigned cm = inferExprTypeMask(ter->c());
        if (bm == ~0u || cm == ~0u) return ~0u;
        // Null-check narrowing: strip _RT_NULL from the appropriate branch
        // to avoid false positives with patterns like `x != null ? x : default`
        Expr *cond = deparen(ter->a());
        if (cond->op() == TO_NE) {
            BinExpr *bin = cond->asBinExpr();
            if ((bin->lhs()->op() == TO_LITERAL && bin->lhs()->asLiteral()->kind() == LK_NULL) ||
                (bin->rhs()->op() == TO_LITERAL && bin->rhs()->asLiteral()->kind() == LK_NULL))
                bm &= ~_RT_NULL;
        } else if (cond->op() == TO_EQ) {
            BinExpr *bin = cond->asBinExpr();
            if ((bin->lhs()->op() == TO_LITERAL && bin->lhs()->asLiteral()->kind() == LK_NULL) ||
                (bin->rhs()->op() == TO_LITERAL && bin->rhs()->asLiteral()->kind() == LK_NULL))
                cm &= ~_RT_NULL;
        }
        return bm | cm;
    }

    // Identifiers: look up declared type
    case TO_ID: {
        NameBinding b = lookupName(expr->asId());
        if (b.kind == NameBinding::LOCAL || b.kind == NameBinding::OUTER) {
            if (b.info.init_type_mask != ~0u)
                return b.info.init_type_mask;
            return b.info.type_mask;
        }
        if (b.kind == NameBinding::CONST) {
            SQObjectType ctype = sq_type(b.value);
            switch (ctype) {
            case OT_INTEGER:       return _RT_INTEGER;
            case OT_FLOAT:         return _RT_FLOAT;
            case OT_STRING:        return _RT_STRING;
            case OT_BOOL:          return _RT_BOOL;
            case OT_NULL:          return _RT_NULL;
            case OT_ARRAY:         return _RT_ARRAY;
            case OT_TABLE:         return _RT_TABLE;
            case OT_CLOSURE:       return _RT_CLOSURE;
            case OT_NATIVECLOSURE: return _RT_NATIVECLOSURE;
            case OT_CLASS:         return _RT_CLASS;
            case OT_INSTANCE:      return _RT_INSTANCE;
            default:               return ~0u;
            }
        }
        return ~0u;
    }

    // Function call: try to determine return type
    case TO_CALL: {
        CallExpr *call = expr->asCallExpr();
        Expr *callee = call->callee();

        // freeze(x) returns the same type as x
        if (isFreezeCall(expr))
            return inferExprTypeMask(call->arguments()[0]);

        unsigned retMask = inferCalleeResultType(callee);

        if (call->isNullable() && retMask != ~0u)
            retMask |= _RT_NULL;
        return retMask;
    }

    // Container/type literals
    case TO_ARRAY:
        return _RT_ARRAY;

    case TO_CLASS:
        return _RT_CLASS;

    case TO_FUNCTION:
        return _RT_CLOSURE | _RT_NATIVECLOSURE;

    case TO_TABLE:
    case TO_ROOT_TABLE_ACCESS:
        return _RT_TABLE;


    case TO_PAREN:
    case TO_CLONE:
    // Inline const wraps a literal
    case TO_INLINE_CONST:
        return inferExprTypeMask(static_cast<UnExpr *>(expr)->argument());

    // Comma expression returns last value
    case TO_COMMA: {
        CommaExpr *comma = static_cast<CommaExpr *>(expr);
        const auto &exprs = comma->expressions();
        if (!exprs.empty())
            return inferExprTypeMask(exprs.back());
        return ~0u;
    }

    case TO_DELETE:
    case TO_RESUME:
    // Compound assign are complex; fall through to runtime
    case TO_PLUSEQ:
    case TO_MINUSEQ:
    case TO_MULEQ:
    case TO_DIVEQ:
    case TO_MODEQ:
    // Unknown at compile time
    case TO_GETFIELD:
    case TO_GETSLOT:
    case TO_SETFIELD:
    case TO_SETSLOT:
    case TO_ASSIGN: case TO_NEWSLOT:
    case TO_CODE_BLOCK_EXPR:
    default:
        return ~0u;
    }
}


unsigned CodeGenVisitor::inferCalleeResultType(Expr *callee) {
    if (callee->op() == TO_FUNCTION)
        return callee->asFunctionExpr()->getResultTypeMask();
    if (callee->op() != TO_ID)
        return ~0u;
    NameBinding b = lookupName(callee->asId());
    if (b.kind == NameBinding::LOCAL || b.kind == NameBinding::OUTER) {
        Expr *init = b.info.initializer;
        if (init && !(b.info.var_flags & VF_ASSIGNABLE)) {
            if (init->op() == TO_FUNCTION)
                return init->asFunctionExpr()->getResultTypeMask();
            if (init->op() == TO_CLASS)
                return _RT_INSTANCE;
        }
    } else if (b.kind == NameBinding::CONST) {
        if (sq_type(b.value) == OT_CLOSURE)
            return _closure(b.value)->_function->_result_type_mask;
        if (sq_type(b.value) == OT_NATIVECLOSURE)
            return _nativeclosure(b.value)->_result_type_mask;
    }
    return ~0u;
}
#endif


bool CodeGenVisitor::checkInferredType(Node *reportNode, Expr *expr, unsigned declaredMask) {
#if SQ_RUNTIME_TYPE_CHECK
    if (declaredMask == ~0u)
        return false;

    unsigned inferredMask = inferExprTypeMask(expr);
    if (inferredMask != ~0u && (inferredMask & ~declaredMask) != 0) {
        char inferredBuf[160], declaredBuf[160];
        sq_stringify_type_mask(inferredBuf, sizeof(inferredBuf), inferredMask);
        sq_stringify_type_mask(declaredBuf, sizeof(declaredBuf), declaredMask);
        _ctx.throwError(reportNode, "expression of type '%s' cannot be assigned to type '%s'",
                   inferredBuf, declaredBuf);
        return false; // unreachable
    }
    return inferredMask != ~0u;
#else
    (void)reportNode;
    (void)expr;
    (void)declaredMask;
    return false;
#endif
}


} // namespace SQCompilation
