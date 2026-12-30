#include <stdlib.h>
#include <string.h>

#include "output.h"

void write_fsm(const Machine *machine, FILE *out) {
    for (int i = 0; i < machine->transition_count; i++) {
        const Transition *t = &machine->transitions[i];
        fprintf(out, "%d:%c>%d\n", t->from, t->letter, t->to);
    }
}

void write_inputs(const RunItem *run, FILE *out) {
    /* `repeat` is added in step 40. Until then main.c rejects it. */
    for (const RunItem *item = run; item != NULL; item = item->next) {
        for (const char *c = item->text; *c != '\0'; c++) {
            fprintf(out, "%c\n", *c);
        }
    }
}

/* Writes one register and its value, such as " locked=true". */
static void write_register(const Decl *decl, int value, FILE *out) {
    if (decl->is_bool || decl->kind == DECL_MATCH) {
        fprintf(out, " %s=%s", decl->name, value ? "true" : "false");
    } else {
        fprintf(out, " %s=%d", decl->name, value);
    }
}

void write_map(const Machine *machine, const Decl *decls, FILE *out) {
    for (int i = 0; i < machine->state_count; i++) {
        fprintf(out, "%d", i);
        int slot = 0;  /* values are in the same order as declarations */
        for (const Decl *d = decls; d != NULL; d = d->next) {
            write_register(d, machine->states[i].values[slot], out);
            slot++;
        }
        fprintf(out, "\n");
    }
}

/* Creates the file for one kind of output, such as examples/turnstile.fsm
 * for the source examples/turnstile.fsl. Returns NULL if that fails. */
static FILE *open_output(const char *source_path, const char *machine_name,
                         const char *extension) {
    /* The directory is everything up to and including the last slash. */
    const char *slash = strrchr(source_path, '/'); //point to the last slash
    size_t directory_length = 0;
    if (slash != NULL) {
        directory_length = (size_t)(slash - source_path) + 1;
    }

    size_t size = directory_length + strlen(machine_name) +
                  strlen(extension) + 1;  /* + 1 for the '\0' */
    char *path = malloc(size);
    if (path == NULL) {
        return NULL;
    }
    snprintf(path, size, "%.*s%s%s", (int)directory_length, source_path,
             machine_name, extension);

    FILE *file = fopen(path, "w");
    free(path);
    return file;
}

/* Closes an output file. Returns false if any write to it failed, for
 * example because the disk is full. */
static bool close_output(FILE *file) {
    bool ok = !ferror(file);
    return fclose(file) == 0 && ok;
}

bool write_output_files(const char *source_path, const Program *program,
                        const Machine *machine) {
    FILE *file = open_output(source_path, program->machine_name, ".fsm");
    if (file == NULL) {
        return false;
    }
    write_fsm(machine, file);
    if (!close_output(file)) {
        return false;
    }

    file = open_output(source_path, program->machine_name, ".inputs");
    if (file == NULL) {
        return false;
    }
    write_inputs(program->run, file);
    if (!close_output(file)) {
        return false;
    }

    file = open_output(source_path, program->machine_name, ".map");
    if (file == NULL) {
        return false;
    }
    write_map(machine, program->decls, file);
    return close_output(file);
}
