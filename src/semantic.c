#include "semantic.h"
#include "symbol_table.h"

/* Every register name may be declared only once, whether by `reg` or by
 * `match`. The error is on the line of the second declaration. */
static bool check_duplicate_registers(const SymbolTable *table,
                                      SemanticError *error) {
    for (int i = 0; i < table->count; i++) {
        const Symbol *symbol = &table->symbols[i];
        const Symbol *first = symbol_table_find(table, symbol->name);
        if (first != symbol) {
            error->line = symbol->line;
            snprintf(error->message, SEMANTIC_MESSAGE_SIZE,
                     "Register '%s' is already declared on line %d.",
                     symbol->name, first->line);
            return false;
        }
    }
    return true;
}

/* A number register needs LOW <= HIGH and an initial value inside that
 * range. The parser already made sure that a bool register starts as `true`
 * or `false`, and `match` registers have no initial value. */
static bool check_initial_values(const Decl *decls, SemanticError *error) {
    for (const Decl *d = decls; d != NULL; d = d->next) { //skip anything that isn't a number register
        if (d->kind != DECL_REG || d->is_bool) {
            continue;
        }
        if (d->low > d->high) { //is the range backwards?
            error->line = d->line;
            snprintf(error->message, SEMANTIC_MESSAGE_SIZE,
                     "Range %d..%d for register '%s' is backwards.",
                     d->low, d->high, d->name);
            return false;
        }
        if (d->initial < d->low || d->initial > d->high) { //is initial value inside the range?
            error->line = d->line;
            snprintf(error->message, SEMANTIC_MESSAGE_SIZE,
                     "Initial value %d for register '%s' is outside its "
                     "range %d..%d.",
                     d->initial, d->name, d->low, d->high);
            return false;
        }
    }
    return true;
}

/* ---- every register that is used must be declared ---- */

/* Reports an error on `line` if no register is called `name`. */
static bool check_name_declared(const SymbolTable *table, const char *name, //checking this specific name
                                int line, SemanticError *error) {
    if (symbol_table_find(table, name) != NULL) {
        return true;
    }
    error->line = line;
    snprintf(error->message, SEMANTIC_MESSAGE_SIZE,
             "Register '%s' is not declared.", name);
    return false;
}

/* Checks every register name inside `expr`, from left to right. A NULL
 * expression (the missing child of a leaf or unary node) is fine. */
static bool check_expr_names(const SymbolTable *table, const Expr *expr, //checks each name inside expression
                             SemanticError *error) {
    if (expr == NULL) { 
        return true;
    }
    if (expr->kind == EXPR_REGISTER) { //if node is a name, check it
        return check_name_declared(table, expr->name, expr->line, error);
    }
    return check_expr_names(table, expr->left, error) && //otherwise check its children
           check_expr_names(table, expr->right, error);
}

/* Checks every register name in a list of statements, including the ones
 * inside nested blocks. */
static bool check_stmt_names(const SymbolTable *table, const Stmt *stmt, //check each statement in list of statements
                             SemanticError *error) {
    for (; stmt != NULL; stmt = stmt->next) {
        bool ok;
        if (stmt->kind == STMT_ASSIGN) {
            ok = check_name_declared(table, stmt->target, stmt->line, error) &&
                 check_expr_names(table, stmt->value, error);
        } else {  /* STMT_IF */
            ok = check_expr_names(table, stmt->condition, error) &&
                 check_stmt_names(table, stmt->then_branch, error) &&
                 check_stmt_names(table, stmt->else_branch, error);
        }
        if (!ok) {
            return false;
        }
    }
    return true;
}

/* Registers are used in two places: handler bodies and asserts. */
static bool check_undeclared_registers(const SymbolTable *table, //the main program
                                       const Program *program,
                                       SemanticError *error) {
    for (const Handler *h = program->handlers; h != NULL; h = h->next) {
        if (!check_stmt_names(table, h->body, error)) {
            return false;
        }
    }
    for (const Assertion *a = program->asserts; a != NULL; a = a->next) {
        if (!check_expr_names(table, a->expr, error)) {
            return false;
        }
    }
    return true;
}

bool semantic_check(const Program *program, SemanticError *error) {
    error->line = 0;
    error->message[0] = '\0';

    SymbolTable table;
    if (!symbol_table_build(&table, program->decls)) {
        snprintf(error->message, SEMANTIC_MESSAGE_SIZE, "Out of memory.");
        return false;
    }

    /* Later steps add more checks here, joined with &&. */
    bool ok = check_duplicate_registers(&table, error) &&
              check_initial_values(program->decls, error) &&
              check_undeclared_registers(&table, program, error);

    symbol_table_free(&table);
    return ok;
}

void semantic_print_error(const SemanticError *error, FILE *out) {
    if (error->line > 0) {
        fprintf(out, "line %d: ", error->line);
    }
    fprintf(out, "%s\n", error->message);
}
