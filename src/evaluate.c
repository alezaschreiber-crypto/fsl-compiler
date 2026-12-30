#include "evaluate.h"

/* Returns the value that the register called `name` has in `state`. */
static int register_value(const char *name, const SymbolTable *table,
                          const State *state) {
    const Symbol *symbol = symbol_table_find(table, name);
    /* Subtracting the start of the array gives the symbol's index, which is
     * also the index of its value in the state. */
    return state->values[symbol - table->symbols];
}

static long long evaluate_unary(const Expr *expr, const SymbolTable *table,
                                const State *state) {
    long long operand = evaluate_expr(expr->left, table, state);
    if (expr->op == OP_NOT) {
        return !operand;
    }
    return -operand;  /* OP_NEG */
}

static long long evaluate_binary(const Expr *expr, const SymbolTable *table,
                                 const State *state) {
    long long left = evaluate_expr(expr->left, table, state);
    long long right = evaluate_expr(expr->right, table, state);

    /* In C, a comparison or logical operator gives 1 for true and 0 for
     * false, which is how a State stores bools too. */
    switch (expr->op) {
        case OP_ADD: return left + right;
        case OP_SUB: return left - right;
        case OP_EQ:  return left == right;
        case OP_NE:  return left != right;
        case OP_LT:  return left < right;
        case OP_LE:  return left <= right;
        case OP_GT:  return left > right;
        case OP_GE:  return left >= right;
        case OP_AND: return left && right;
        default:     return left || right;  /* OP_OR */
    }
}

long long evaluate_expr(const Expr *expr, const SymbolTable *table,
                        const State *state) {
    switch (expr->kind) {
        case EXPR_NUMBER:
            return expr->number;
        case EXPR_BOOL:
            return expr->boolean;
        case EXPR_REGISTER:
            return register_value(expr->name, table, state);
        case EXPR_UNARY:
            return evaluate_unary(expr, table, state);
        default:  /* EXPR_BINARY */
            return evaluate_binary(expr, table, state);
    }
}

int wrap_to_range(long long value, int low, int high) {
    long long size = (long long)high - low + 1;  /* how many values fit */
    long long offset = (value - low) % size;     /* distance above low */
    if (offset < 0) {
        offset += size;  /* in C, % of a negative number is not positive */
    }
    return (int)(low + offset);
}
