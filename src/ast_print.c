#include "ast_print.h"

#define INDENT_WIDTH 2

static void print_indent(int depth, FILE *out) {
    fprintf(out, "%*s", depth * INDENT_WIDTH, "");
}

/* ---- expressions ---- */

/* Returns the symbol for `op` as it is written in FSL. */
static const char *operator_text(Operator op) {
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

static void print_expr(const Expr *expr, FILE *out);

/* Prints an expression that sits inside another one. A binary expression
 * gets parentheses, so the grouping is always visible and the printer does
 * not need to know the parser's precedence rules. */
static void print_operand(const Expr *expr, FILE *out) {
    if (expr->kind == EXPR_BINARY) {
        fprintf(out, "(");
        print_expr(expr, out);
        fprintf(out, ")");
    } else {
        print_expr(expr, out);
    }
}

static void print_expr(const Expr *expr, FILE *out) {
    switch (expr->kind) {
        case EXPR_NUMBER:
            fprintf(out, "%d", expr->number);
            break;
        case EXPR_BOOL:
            fprintf(out, "%s", expr->boolean ? "true" : "false");
            break;
        case EXPR_REGISTER:
            fprintf(out, "%s", expr->name);
            break;
        case EXPR_UNARY:
            fprintf(out, "%s", operator_text(expr->op));
            print_operand(expr->left, out);
            break;
        case EXPR_BINARY:
            print_operand(expr->left, out);
            fprintf(out, " %s ", operator_text(expr->op));
            print_operand(expr->right, out);
            break;
    }
}

/* ---- statements ---- */

/* Prints a list of statements, one per line, indented `depth` levels. */
static void print_statements(const Stmt *stmt, int depth, FILE *out) {
    for (; stmt != NULL; stmt = stmt->next) {
        print_indent(depth, out);
        if (stmt->kind == STMT_ASSIGN) {
            fprintf(out, "%s = ", stmt->target);
            print_expr(stmt->value, out);
            fprintf(out, "\n");
            continue;
        }

        /* STMT_IF */
        fprintf(out, "if ");
        print_expr(stmt->condition, out);
        fprintf(out, " {\n");
        print_statements(stmt->then_branch, depth + 1, out);
        print_indent(depth, out);
        fprintf(out, "}");
        if (stmt->else_branch != NULL) {
            fprintf(out, " else {\n");
            print_statements(stmt->else_branch, depth + 1, out);
            print_indent(depth, out);
            fprintf(out, "}");
        }
        fprintf(out, "\n");
    }
}

/* ---- top-level items ---- */

static void print_declaration(const Decl *decl, FILE *out) {
    if (decl->kind == DECL_MATCH) {
        fprintf(out, "match %s /%s/\n", decl->name, decl->pattern);
    } else if (decl->is_bool) {
        fprintf(out, "reg %s : bool = %s\n", decl->name,
                decl->initial ? "true" : "false");
    } else {
        fprintf(out, "reg %s : %d..%d = %d\n", decl->name,
                decl->low, decl->high, decl->initial);
    }
}

/* Prints run items on one line, each with a space before it. */
static void print_run_items(const RunItem *item, FILE *out) {
    for (; item != NULL; item = item->next) {
        if (item->kind == RUN_STRING) {
            fprintf(out, " \"%s\"", item->text);
        } else {
            fprintf(out, " repeat %d {", item->count);
            print_run_items(item->body, out);
            fprintf(out, " }");
        }
    }
}

void ast_print_program(const Program *program, FILE *out) {
    fprintf(out, "machine %s\n", program->machine_name);

    if (program->decls != NULL) {
        fprintf(out, "\n");
    }
    for (const Decl *d = program->decls; d != NULL; d = d->next) {
        print_declaration(d, out);
    }

    for (const Handler *h = program->handlers; h != NULL; h = h->next) {
        fprintf(out, "\non %s {\n", h->letter);
        print_statements(h->body, 1, out);
        fprintf(out, "}\n");
    }

    if (program->has_run) {
        fprintf(out, "\nrun");
        print_run_items(program->run, out);
        fprintf(out, "\n");
    }

    if (program->asserts != NULL) {
        fprintf(out, "\n");
    }
    for (const Assertion *a = program->asserts; a != NULL; a = a->next) {
        fprintf(out, "assert final ");
        print_expr(a->expr, out);
        fprintf(out, "\n");
    }
}
