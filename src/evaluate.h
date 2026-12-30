#ifndef EVALUATE_H
#define EVALUATE_H

#include "ast.h"
#include "state.h"
#include "symbol_table.h"

/*
 * Works out what `expr` equals when the registers hold the values in
 * `state`. A bool result is 0 or 1. The result is not wrapped, because an
 * expression has no range of its own; see wrap_to_range.
 *
 * The program must have passed semantic_check, so every name is declared
 * and every type is right. `table` and `state` must come from that program.
 */
long long evaluate_expr(const Expr *expr, const SymbolTable *table,
                        const State *state);

/* Wraps `value` around into low..high, so for 0..3, 4 becomes 0 and -1
 * becomes 3. `low` must not be greater than `high`. */
int wrap_to_range(long long value, int low, int high);

#endif
