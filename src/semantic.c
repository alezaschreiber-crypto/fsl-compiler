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

bool semantic_check(const Program *program, SemanticError *error) {
    error->line = 0;
    error->message[0] = '\0';

    SymbolTable table;
    if (!symbol_table_build(&table, program->decls)) {
        snprintf(error->message, SEMANTIC_MESSAGE_SIZE, "Out of memory.");
        return false;
    }

    /* Later steps add more checks here, joined with &&. */
    bool ok = check_duplicate_registers(&table, error);

    symbol_table_free(&table);
    return ok;
}

void semantic_print_error(const SemanticError *error, FILE *out) {
    if (error->line > 0) {
        fprintf(out, "line %d: ", error->line);
    }
    fprintf(out, "%s\n", error->message);
}
