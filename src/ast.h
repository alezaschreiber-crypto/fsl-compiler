#ifndef AST_H
#define AST_H

#include <stdbool.h>

/* ---- Expressions: 1 + credit, !locked, a == 2 && b ---- */

typedef enum {
    EXPR_NUMBER,    /* 42 */
    EXPR_BOOL,      /* true, false */
    EXPR_REGISTER,  /* credit */
    EXPR_UNARY,     /* !x, -x */
    EXPR_BINARY     /* x + y, x == y, x && y */
} ExprKind;

typedef enum {
    OP_ADD, OP_SUB,
    OP_EQ, OP_NE, OP_LT, OP_LE, OP_GT, OP_GE,
    OP_AND, OP_OR,
    OP_NOT, OP_NEG  /* the two unary operators */
} Operator;

/*
 * One node of an expression tree. Only the fields that match `kind` are
 * meaningful; the rest are zero/NULL. Unary expressions keep their operand
 * in `left`.
 */
typedef struct Expr {
    ExprKind kind;
    int line;
    int number;            /* EXPR_NUMBER */
    bool boolean;          /* EXPR_BOOL */
    char *name;            /* EXPR_REGISTER (owned copy) */
    Operator op;           /* EXPR_UNARY, EXPR_BINARY */
    struct Expr *left;     /* EXPR_UNARY (operand), EXPR_BINARY */
    struct Expr *right;    /* EXPR_BINARY */
} Expr;

/* ---- Statements: assignments and if/else, kept as linked lists ---- */

typedef enum {
    STMT_ASSIGN,  /* credit = credit + 1 */
    STMT_IF       /* if cond { ... } else { ... } */
} StmtKind;

typedef struct Stmt {
    StmtKind kind;
    int line;
    char *target;               /* STMT_ASSIGN: register being assigned */
    Expr *value;                /* STMT_ASSIGN */
    Expr *condition;            /* STMT_IF */
    struct Stmt *then_branch;   /* STMT_IF: first statement, or NULL */
    struct Stmt *else_branch;   /* STMT_IF: NULL when there is no else */
    struct Stmt *next;          /* the following statement in the block */
} Stmt;

/* ---- Declarations: reg and match ---- */

typedef enum {
    DECL_REG,    /* reg NAME : LOW..HIGH = INITIAL   or   reg NAME : bool = V */
    DECL_MATCH   /* match NAME /PATTERN/ */
} DeclKind;

typedef struct Decl {
    DeclKind kind;
    int line;
    char *name;
    bool is_bool;      /* DECL_REG: true for a bool register */
    int low, high;     /* DECL_REG, number registers */
    int initial;       /* DECL_REG: the number, or 0/1 for a bool */
    char *pattern;     /* DECL_MATCH: text between the slashes */
    struct Decl *next; /* declarations stay in source order */
} Decl;

/* ---- Handlers: on LETTER { ... } ---- */

typedef struct Handler {
    int line;
    char *letter;          /* kept as text so a bad letter can be reported */
    Stmt *body;
    struct Handler *next;
} Handler;

/* ---- Run line: "ccp" repeat 2 { "cp" } ---- */

typedef enum {
    RUN_STRING,
    RUN_REPEAT
} RunKind;

typedef struct RunItem {
    RunKind kind;
    int line;
    char *text;             /* RUN_STRING: letters between the quotes */
    int count;              /* RUN_REPEAT */
    struct RunItem *body;   /* RUN_REPEAT: the items to repeat */
    struct RunItem *next;
} RunItem;

/* ---- assert final EXPR ---- */

typedef struct Assertion {
    int line;
    Expr *expr;
    struct Assertion *next;
} Assertion;

/* ---- The whole program ---- */

typedef struct {
    char *machine_name;
    int machine_line;
    Decl *decls;
    Handler *handlers;
    bool has_run;
    int run_line;
    RunItem *run;
    Assertion *asserts;
} Program;

/*
 * Constructors. Names and text are passed as (pointer, length) pairs, the
 * same shape as a Token, and are copied. Constructors that take child nodes
 * take ownership of them: if allocation fails they free the children and
 * return NULL, so the caller never has to clean up after a failed call.
 */
Expr *expr_number(int value, int line);
Expr *expr_bool(bool value, int line);
Expr *expr_register(const char *name, int length, int line);
Expr *expr_unary(Operator op, Expr *operand, int line);
Expr *expr_binary(Operator op, Expr *left, Expr *right, int line);

Stmt *stmt_assign(const char *target, int length, Expr *value, int line);
Stmt *stmt_if(Expr *condition, Stmt *then_branch, Stmt *else_branch, int line);

Decl *decl_number_reg(const char *name, int length,
                      int low, int high, int initial, int line);
Decl *decl_bool_reg(const char *name, int length, bool initial, int line);
Decl *decl_match(const char *name, int length,
                 const char *pattern, int pattern_length, int line);

Handler *handler_new(const char *letter, int length, Stmt *body, int line);

RunItem *run_string(const char *text, int length, int line);
RunItem *run_repeat(int count, RunItem *body, int line);

Assertion *assertion_new(Expr *expr, int line);

void program_init(Program *program);

/* Destructors. The list versions free the node and every `next` after it.
 * All of them accept NULL. */
void expr_free(Expr *expr);
void stmt_free(Stmt *stmt);
void decl_free(Decl *decl);
void handler_free(Handler *handler);
void run_free(RunItem *item);
void assertion_free(Assertion *assertion);
void program_free(Program *program);

#endif