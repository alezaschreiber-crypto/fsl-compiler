#ifndef SYMBOL_TABLE_H
#define SYMBOL_TABLE_H

#include <stdbool.h>

#include "ast.h"

/* The type of a register, and later of any expression. */
typedef enum {
    TYPE_NUMBER,
    TYPE_BOOL
} ValueType;

/* What the compiler knows about one declared register. */
typedef struct {
    const char *name;  /* points into the AST; not owned */
    ValueType type;
    bool is_match;     /* true for `match` registers, which are read-only */
    int low, high;     /* allowed values; 0 and 1 for a bool */
    int line;          /* where it was declared */
} Symbol;

/* All declared registers, in source order. */
typedef struct {
    Symbol *symbols;   /* heap array of `count` entries, or NULL if empty */
    int count;
} SymbolTable;

/*
 * Fills `table` with one symbol per declaration in `decls`. Returns false if
 * memory runs out, leaving the table empty. The names point into the AST, so
 * the AST must outlive the table. The caller must call symbol_table_free.
 */
bool symbol_table_build(SymbolTable *table, const Decl *decls);

/* Returns the first symbol called `name`, or NULL if there is none. */
const Symbol *symbol_table_find(const SymbolTable *table, const char *name);

/* Frees the table and leaves it empty. Does not free the AST's names. */
void symbol_table_free(SymbolTable *table);

#endif
