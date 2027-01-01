#include "alphabet.h"
#include "pattern.h"
#include "run_line.h"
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

/* Every `match` needs a valid pattern. */
static bool check_patterns(const Decl *decls, SemanticError *error) {
    for (const Decl *d = decls; d != NULL; d = d->next) {
        if (d->kind != DECL_MATCH) {
            continue;
        }
        char message[PATTERN_MESSAGE_SIZE];
        Pattern *pattern = pattern_parse(d->pattern, message);
        if (pattern == NULL) {
            error->line = d->line;
            snprintf(error->message, SEMANTIC_MESSAGE_SIZE,
                     "Bad pattern for '%s': %s", d->name, message);
            return false;
        }
        pattern_free(pattern);  /* only checking; step 44 uses the tree */
    }
    return true;
}

/* ---- handlers ---- */

/* True if `c` is a letter from 'a' to 'z'. */
static bool is_lowercase(char c) {
    return c >= 'a' && c <= 'z';
}

/* True if `text` is exactly one lowercase letter. */
static bool is_lowercase_letter(const char *text) {
    return is_lowercase(text[0]) && text[1] == '\0';
}

/* Every handler must be for a lowercase letter, and no letter may have two
 * handlers. A duplicate is reported on the line of the second one. */
static bool check_handlers(const Handler *handlers, SemanticError *error) {
    /* The line of each letter's handler, or 0 if it has none so far. */
    int handler_lines[ALPHABET_SIZE] = {0}; //one spot for each letter in alphabet

    for (const Handler *h = handlers; h != NULL; h = h->next) {
        if (!is_lowercase_letter(h->letter)) {
            error->line = h->line;
            snprintf(error->message, SEMANTIC_MESSAGE_SIZE,
                     "Handler input '%s' is not a lowercase letter.",
                     h->letter);
            return false;
        }

        int index = h->letter[0] - 'a';
        if (handler_lines[index] != 0) {
            error->line = h->line;
            snprintf(error->message, SEMANTIC_MESSAGE_SIZE,
                     "Input '%s' already has a handler on line %d.",
                     h->letter, handler_lines[index]);
            return false;
        }
        handler_lines[index] = h->line; //store this letter's line in the array
    }
    return true;
}

/* ---- run and assert ---- */

/* Every string in the run line, including the ones inside `repeat`, may
 * only contain lowercase letters. */
static bool check_run_items(const RunItem *item, SemanticError *error) {
    for (; item != NULL; item = item->next) {
        if (item->kind == RUN_REPEAT) {
            if (!check_run_items(item->body, error)) {
                return false;
            }
            continue;
        }

        /* RUN_STRING */
        for (const char *c = item->text; *c != '\0'; c++) {
            if (!is_lowercase(*c)) {
                error->line = item->line;
                snprintf(error->message, SEMANTIC_MESSAGE_SIZE,
                         "Run string \"%s\" may only contain lowercase "
                         "letters.", item->text);
                return false;
            }
        }
    }
    return true;
}

/* Nested repeats can multiply to more letters than fit in memory, so the
 * whole run line has a limit. */
static bool check_run_length(const Program *program, SemanticError *error) {
    if (run_line_length(program->run) > MAX_RUN_LETTERS) {
        error->line = program->run_line;
        snprintf(error->message, SEMANTIC_MESSAGE_SIZE,
                 "The run line has more than %d letters.", MAX_RUN_LETTERS);
        return false;
    }
    return true;
}

/* `assert final` is about the end of the run, so it needs a run line. */
static bool check_assert_has_run(const Program *program,
                                 SemanticError *error) {
    if (program->asserts != NULL && !program->has_run) {
        error->line = program->asserts->line;
        snprintf(error->message, SEMANTIC_MESSAGE_SIZE,
                 "'assert' needs a 'run' line in the program.");
        return false;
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

/* ---- every value must have the right type ---- */

static const char *type_name(ValueType type) {
    return type == TYPE_BOOL ? "bool" : "number";
}

static bool find_expr_type(const SymbolTable *table, const Expr *expr,
                           ValueType *type, SemanticError *error);

/* Checks that `expr` has the type `needed`. `user` is the operator or
 * keyword that needs it, for the error message on `line`. */
static bool check_expr_type(const SymbolTable *table, const Expr *expr,
                            ValueType needed, const char *user, int line,
                            SemanticError *error) {
    ValueType actual;
    if (!find_expr_type(table, expr, &actual, error)) {
        return false;
    }
    if (actual != needed) {
        error->line = line;
        snprintf(error->message, SEMANTIC_MESSAGE_SIZE,
                 "'%s' needs a %s, but got a %s.",
                 user, type_name(needed), type_name(actual));
        return false;
    }
    return true;
}

/* == and != work on two numbers or on two bools, but not on a mix. */
static bool check_equality_types(const SymbolTable *table, const Expr *expr,
                                 SemanticError *error) {
    ValueType left;
    ValueType right;
    if (!find_expr_type(table, expr->left, &left, error) ||
        !find_expr_type(table, expr->right, &right, error)) {
        return false;
    }
    if (left != right) {
        error->line = expr->line;
        snprintf(error->message, SEMANTIC_MESSAGE_SIZE,
                 "'%s' cannot compare a %s with a %s.",
                 operator_text(expr->op), type_name(left), type_name(right));
        return false;
    }
    return true;
}

/* Checks the types inside a unary or binary expression, and stores the type
 * of its result in *type. */
static bool find_operator_type(const SymbolTable *table, const Expr *expr,
                               ValueType *type, SemanticError *error) {
    ValueType operand;  /* the type that both sides must have */

    switch (expr->op) {
        case OP_EQ: case OP_NE:
            *type = TYPE_BOOL;
            return check_equality_types(table, expr, error);
        case OP_ADD: case OP_SUB: case OP_NEG:
            operand = TYPE_NUMBER;
            *type = TYPE_NUMBER;
            break;
        case OP_LT: case OP_LE: case OP_GT: case OP_GE:
            operand = TYPE_NUMBER;
            *type = TYPE_BOOL;
            break;
        default:  /* OP_AND, OP_OR, OP_NOT */
            operand = TYPE_BOOL;
            *type = TYPE_BOOL;
            break;
    }

    const char *symbol = operator_text(expr->op);
    if (!check_expr_type(table, expr->left, operand, symbol, expr->line,
                         error)) {
        return false;
    }
    /* A unary operator has no right side. */
    return expr->kind == EXPR_UNARY ||
           check_expr_type(table, expr->right, operand, symbol, expr->line,
                           error);
}

/* Works out the type of `expr` and stores it in *type. Returns false after
 * describing the problem if a type inside `expr` is wrong. Every register
 * must already be known to exist (see check_undeclared_registers). */
static bool find_expr_type(const SymbolTable *table, const Expr *expr,
                           ValueType *type, SemanticError *error) {
    switch (expr->kind) {
        case EXPR_NUMBER:
            *type = TYPE_NUMBER;
            return true;
        case EXPR_BOOL:
            *type = TYPE_BOOL;
            return true;
        case EXPR_REGISTER:
            *type = symbol_table_find(table, expr->name)->type;
            return true;
        default:  /* EXPR_UNARY, EXPR_BINARY */
            return find_operator_type(table, expr, type, error);
    }
}

/* The target must be writable and have the same type as the value. */
static bool check_assignment_types(const SymbolTable *table, const Stmt *stmt,
                                   SemanticError *error) {
    const Symbol *target = symbol_table_find(table, stmt->target); //left side
    if (target->is_match) { //check if assignment is to a match register
        error->line = stmt->line;
        snprintf(error->message, SEMANTIC_MESSAGE_SIZE,
                 "Cannot assign to '%s': '%s' is a match register, "
                 "which is read-only.", target->name, target->name);
        return false;
    }

    ValueType value;
    if (!find_expr_type(table, stmt->value, &value, error)) { //find right side's type 
        return false;
    }
    if (value != target->type) { //compare the two 
        error->line = stmt->line;
        snprintf(error->message, SEMANTIC_MESSAGE_SIZE,
                 "Cannot assign a %s to %s register '%s'.",
                 type_name(value), type_name(target->type), target->name);
        return false;
    }
    return true;
}

/* Checks the types in a list of statements, including nested blocks. */
static bool check_stmt_types(const SymbolTable *table, const Stmt *stmt,
                             SemanticError *error) {
    for (; stmt != NULL; stmt = stmt->next) {
        bool ok;
        if (stmt->kind == STMT_ASSIGN) {
            ok = check_assignment_types(table, stmt, error);
        } else {  /* STMT_IF */
            ok = check_expr_type(table, stmt->condition, TYPE_BOOL, "if",
                                 stmt->line, error) &&
                 check_stmt_types(table, stmt->then_branch, error) &&
                 check_stmt_types(table, stmt->else_branch, error);
        }
        if (!ok) {
            return false;
        }
    }
    return true;
}

/* Checks the types in every handler and assert. */
static bool check_types(const SymbolTable *table, const Program *program,
                        SemanticError *error) {
    for (const Handler *h = program->handlers; h != NULL; h = h->next) {
        if (!check_stmt_types(table, h->body, error)) {
            return false;
        }
    }
    for (const Assertion *a = program->asserts; a != NULL; a = a->next) {
        if (!check_expr_type(table, a->expr, TYPE_BOOL, "assert", a->line,
                             error)) {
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
              check_patterns(program->decls, error) &&
              check_handlers(program->handlers, error) &&
              check_run_items(program->run, error) &&
              check_run_length(program, error) &&
              check_assert_has_run(program, error) &&
              check_undeclared_registers(&table, program, error) &&
              check_types(&table, program, error);

    symbol_table_free(&table);
    return ok;
}

void semantic_print_error(const SemanticError *error, FILE *out) {
    if (error->line > 0) {
        fprintf(out, "line %d: ", error->line);
    }
    fprintf(out, "%s\n", error->message);
}
