#include <stdlib.h>
#include <string.h>

#include "ast.h"

/* ---- helpers ---- */

/* Returns a heap copy of the first `length` characters, or NULL. */
char *copy_text(const char *text, int length) { //copies text to store it in tree, like register name
//(make into real string so strcmp, and its own string so don't have to rely on pointer that might point to a block of memmory that has been freed)  )
    char *copy = malloc((size_t)length + 1);
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, text, (size_t)length);
    copy[length] = '\0';
    return copy;
}

static Expr *new_expr(ExprKind kind, int line) { //to build an expression node
    Expr *expr = calloc(1, sizeof(Expr));
    if (expr != NULL) {
        expr->kind = kind;
        expr->line = line;
    }
    return expr;
}

/* ---- expressions ---- */

const char *operator_text(Operator op) {
    switch (op) {
        case OP_ADD: return "+";
        case OP_SUB: return "-";
        case OP_EQ:  return "==";
        case OP_NE:  return "!=";
        case OP_LT:  return "<";
        case OP_LE:  return "<=";
        case OP_GT:  return ">";
        case OP_GE:  return ">=";
        case OP_AND: return "&&";
        case OP_OR:  return "||";
        case OP_NOT: return "!";
        case OP_NEG: return "-";
    }
    return "?";  /* unreachable: every Operator is handled above */
}

Expr *expr_number(int value, int line) {
    Expr *expr = new_expr(EXPR_NUMBER, line);
    if (expr != NULL) { //if allocation succeeded
        expr->number = value; //store value in number field
    }
    return expr;
}

Expr *expr_bool(bool value, int line) {
    Expr *expr = new_expr(EXPR_BOOL, line);
    if (expr != NULL) {
        expr->boolean = value;
    }
    return expr;
}

Expr *expr_register(const char *name, int length, int line) {
    Expr *expr = new_expr(EXPR_REGISTER, line);
    if (expr == NULL) {
        return NULL;
    }
    expr->name = copy_text(name, length);
    if (expr->name == NULL) {
        free(expr);
        return NULL;
    }
    return expr;
}

Expr *expr_unary(Operator op, Expr *operand, int line) {
    Expr *expr = new_expr(EXPR_UNARY, line);
    if (expr == NULL) {
        expr_free(operand);
        return NULL;
    }
    expr->op = op;
    expr->left = operand;
    return expr;
}

Expr *expr_binary(Operator op, Expr *left, Expr *right, int line) {
    Expr *expr = new_expr(EXPR_BINARY, line);
    if (expr == NULL) {
        expr_free(left);
        expr_free(right);
        return NULL;
    }
    expr->op = op;
    expr->left = left;
    expr->right = right;
    return expr;
}

void expr_free(Expr *expr) {
    if (expr == NULL) {
        return;
    }
    free(expr->name); //copied name
    expr_free(expr->left); //recursively free left subtree
    expr_free(expr->right); //right
    free(expr);
}

/* ---- statements ---- */

Stmt *stmt_assign(const char *target, int length, Expr *value, int line) {
    Stmt *stmt = calloc(1, sizeof(Stmt));
    if (stmt != NULL) {
        stmt->target = copy_text(target, length);
    }
    if (stmt == NULL || stmt->target == NULL) {
        free(stmt);
        expr_free(value);
        return NULL;
    }
    stmt->kind = STMT_ASSIGN;
    stmt->line = line;
    stmt->value = value;
    return stmt;
}

Stmt *stmt_if(Expr *condition, Stmt *then_branch, Stmt *else_branch,
              int line) {
    Stmt *stmt = calloc(1, sizeof(Stmt));
    if (stmt == NULL) {
        expr_free(condition);
        stmt_free(then_branch);
        stmt_free(else_branch);
        return NULL;
    }
    stmt->kind = STMT_IF;
    stmt->line = line;
    stmt->condition = condition;
    stmt->then_branch = then_branch;
    stmt->else_branch = else_branch;
    return stmt;
}

void stmt_free(Stmt *stmt) {
    while (stmt != NULL) {
        Stmt *next = stmt->next;
        free(stmt->target);
        expr_free(stmt->value);
        expr_free(stmt->condition);
        stmt_free(stmt->then_branch);
        stmt_free(stmt->else_branch);
        free(stmt);
        stmt = next;
    }
}

/* ---- declarations ---- */

/* Allocates a Decl and copies its name; returns NULL on failure. */
static Decl *new_decl(DeclKind kind, const char *name, int length, int line) {
    Decl *decl = calloc(1, sizeof(Decl));
    if (decl == NULL) {
        return NULL;
    }
    decl->name = copy_text(name, length);
    if (decl->name == NULL) {
        free(decl);
        return NULL;
    }
    decl->kind = kind;
    decl->line = line;
    return decl;
}

Decl *decl_number_reg(const char *name, int length,
                      int low, int high, int initial, int line) {
    Decl *decl = new_decl(DECL_REG, name, length, line);
    if (decl != NULL) {
        decl->is_bool = false;
        decl->low = low;
        decl->high = high;
        decl->initial = initial;
    }
    return decl;
}

Decl *decl_bool_reg(const char *name, int length, bool initial, int line) {
    Decl *decl = new_decl(DECL_REG, name, length, line);
    if (decl != NULL) {
        decl->is_bool = true;
        decl->initial = initial ? 1 : 0;
    }
    return decl;
}

Decl *decl_match(const char *name, int length,
                 const char *pattern, int pattern_length, int line) {
    Decl *decl = new_decl(DECL_MATCH, name, length, line);
    if (decl == NULL) {
        return NULL;
    }
    decl->pattern = copy_text(pattern, pattern_length);
    if (decl->pattern == NULL) {
        decl_free(decl);
        return NULL;
    }
    return decl;
}

void decl_free(Decl *decl) {
    while (decl != NULL) {
        Decl *next = decl->next;
        free(decl->name);
        free(decl->pattern);
        free(decl);
        decl = next;
    }
}

/* ---- handlers ---- */

Handler *handler_new(const char *letter, int length, Stmt *body, int line) {
    Handler *handler = calloc(1, sizeof(Handler));
    if (handler != NULL) {
        handler->letter = copy_text(letter, length);
    }
    if (handler == NULL || handler->letter == NULL) {
        free(handler);
        stmt_free(body);
        return NULL;
    }
    handler->line = line;
    handler->body = body;
    return handler;
}

void handler_free(Handler *handler) {
    while (handler != NULL) {
        Handler *next = handler->next;
        free(handler->letter);
        stmt_free(handler->body);
        free(handler);
        handler = next;
    }
}

/* ---- run items ---- */

RunItem *run_string(const char *text, int length, int line) {
    RunItem *item = calloc(1, sizeof(RunItem));
    if (item != NULL) {
        item->text = copy_text(text, length);
    }
    if (item == NULL || item->text == NULL) {
        free(item);
        return NULL;
    }
    item->kind = RUN_STRING;
    item->line = line;
    return item;
}

RunItem *run_repeat(int count, RunItem *body, int line) {
    RunItem *item = calloc(1, sizeof(RunItem));
    if (item == NULL) {
        run_free(body);
        return NULL;
    }
    item->kind = RUN_REPEAT;
    item->line = line;
    item->count = count;
    item->body = body;
    return item;
}

void run_free(RunItem *item) {
    while (item != NULL) {
        RunItem *next = item->next;
        free(item->text);
        run_free(item->body);
        free(item);
        item = next;
    }
}

/* ---- assertions ---- */

Assertion *assertion_new(Expr *expr, int line) {
    Assertion *assertion = calloc(1, sizeof(Assertion));
    if (assertion == NULL) {
        expr_free(expr);
        return NULL;
    }
    assertion->line = line;
    assertion->expr = expr;
    return assertion;
}

void assertion_free(Assertion *assertion) {
    while (assertion != NULL) {
        Assertion *next = assertion->next;
        expr_free(assertion->expr);
        free(assertion);
        assertion = next;
    }
}

/* ---- program ---- */

void program_init(Program *program) {
    memset(program, 0, sizeof(*program)); //sets all fields to 0
}

void program_free(Program *program) {
    free(program->machine_name);
    decl_free(program->decls);
    handler_free(program->handlers);
    run_free(program->run);
    assertion_free(program->asserts);
    program_init(program);
}