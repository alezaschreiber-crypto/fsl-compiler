#include <stdlib.h>
#include <string.h>

#include "symbol_table.h"

static int count_decls(const Decl *decls) {
    int count = 0;
    for (const Decl *d = decls; d != NULL; d = d->next) {
        count++;
    }
    return count;
}

/* Describes one declaration. */
static Symbol symbol_from_decl(const Decl *decl) {
    Symbol symbol;
    symbol.name = decl->name;
    symbol.line = decl->line;
    symbol.is_match = decl->kind == DECL_MATCH;

    if (symbol.is_match || decl->is_bool) {
        symbol.type = TYPE_BOOL;
        symbol.low = 0;
        symbol.high = 1;
    } else {
        symbol.type = TYPE_NUMBER;
        symbol.low = decl->low;
        symbol.high = decl->high;
    }
    return symbol;
}

bool symbol_table_build(SymbolTable *table, const Decl *decls) { 
    table->symbols = NULL;
    table->count = 0;

    int count = count_decls(decls); //see how much memory to allocate
    if (count == 0) {
        return true;  /* a program with no registers is fine */
    }
    table->symbols = malloc((size_t)count * sizeof(Symbol)); //number of rows times size of one row
    if (table->symbols == NULL) {
        return false;
    }
    for (const Decl *d = decls; d != NULL; d = d->next) {
        table->symbols[table->count] = symbol_from_decl(d);
        table->count++;
    }
    return true;
}

const Symbol *symbol_table_find(const SymbolTable *table, const char *name) {
    for (int i = 0; i < table->count; i++) { //searches each row for register you asked for
        if (strcmp(table->symbols[i].name, name) == 0) { //if 0, it's a match
            return &table->symbols[i]; 
        }
    }
    return NULL;
}

void symbol_table_free(SymbolTable *table) {
    free(table->symbols);
    table->symbols = NULL;
    table->count = 0;
}
