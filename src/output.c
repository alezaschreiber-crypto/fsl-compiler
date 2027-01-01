#include <stdlib.h>
#include <string.h>

#include "output.h"

void write_fsm(const Machine *machine, FILE *out) {
    for (int i = 0; i < machine->transition_count; i++) {
        const Transition *t = &machine->transitions[i];
        fprintf(out, "%d:%c>%d\n", t->from, t->letter, t->to);
    }
}

void write_inputs(const char *letters, FILE *out) {
    for (const char *c = letters; *c != '\0'; c++) {
        fprintf(out, "%c\n", *c);
    }
}

/* Writes one register and its value, such as locked=true. */
static void write_register(const Decl *decl, int value, FILE *out) {
    if (decl->is_bool || decl->kind == DECL_MATCH) {
        fprintf(out, "%s=%s", decl->name, value ? "true" : "false");
    } else {
        fprintf(out, "%s=%d", decl->name, value);
    }
}

void write_state(const Machine *machine, int number, const Decl *decls,
                 const char *separator, FILE *out) {
    fprintf(out, "%d", number);
    int slot = 0;  /* values are in the same order as declarations */
    for (const Decl *d = decls; d != NULL; d = d->next) {
        fprintf(out, "%s", separator);
        write_register(d, machine->states[number].values[slot], out);
        slot++;
    }
}

void write_map(const Machine *machine, const Decl *decls, FILE *out) {
    for (int i = 0; i < machine->state_count; i++) {
        write_state(machine, i, decls, " ", out);
        fprintf(out, "\n");
    }
}

void write_dot(const Machine *machine, const Program *program, FILE *out) {
    fprintf(out, "digraph \"%s\" {\n", program->machine_name);
    for (int i = 0; i < machine->state_count; i++) { //one line per state
        fprintf(out, "  %d [label=\"", i);
        /* "\\n" writes \n, which Graphviz draws as a new line. */
        write_state(machine, i, program->decls, "\\n", out);
        fprintf(out, "\"];\n");
    }
    for (int i = 0; i < machine->transition_count; i++) { //one line per transition
        const Transition *t = &machine->transitions[i];
        fprintf(out, "  %d -> %d [label=\"%c\"];\n", t->from, t->to,
                t->letter);
    }
    fprintf(out, "}\n");
}

/* ---- creating the files ---- */

/* The files that the compiler creates, as indexes into an array. */
enum { FSM_FILE, INPUTS_FILE, MAP_FILE, DOT_FILE, FILE_COUNT };

/* In the same order as the enum above. */
static const char *const extensions[FILE_COUNT] = {
    ".fsm", ".inputs", ".map", ".dot"
};

/* One output file. Both fields are NULL if it was not created. */
typedef struct {
    char *path;  /* owned */
    FILE *file;
} OutputFile;

/* Creates the file for one kind of output, such as examples/turnstile.fsm
 * for the source examples/turnstile.fsl. Returns false if that fails. */
static bool open_output(OutputFile *output, const char *source_path,
                        const char *machine_name, const char *extension) {
    /* The directory is everything up to and including the last slash. */
    const char *slash = strrchr(source_path, '/');
    size_t directory_length = 0;
    if (slash != NULL) {
        directory_length = (size_t)(slash - source_path) + 1;
    }

    size_t size = directory_length + strlen(machine_name) +
                  strlen(extension) + 1;  /* + 1 for the '\0' */
    char *path = malloc(size);
    if (path == NULL) {
        return false;
    }
    snprintf(path, size, "%.*s%s%s", (int)directory_length, source_path,
             machine_name, extension);

    FILE *file = fopen(path, "w");
    if (file == NULL) {
        free(path);
        return false;
    }
    output->path = path;
    output->file = file;
    return true;
}

/* Closes an output file. Returns false if any write to it failed, for
 * example because the disk is full. */
static bool close_output(OutputFile *output) {
    bool ok = !ferror(output->file);
    return fclose(output->file) == 0 && ok;
}

bool write_output_files(const char *source_path, const Program *program,
                        const Machine *machine, const char *letters) {
    OutputFile outputs[FILE_COUNT] = {{NULL, NULL}};
    bool ok = true;

    /* Create all of the files before writing to any of them. */
    for (int i = 0; ok && i < FILE_COUNT; i++) {
        ok = open_output(&outputs[i], source_path, program->machine_name,
                         extensions[i]);
    }

    if (ok) {
        write_fsm(machine, outputs[FSM_FILE].file);
        write_inputs(letters, outputs[INPUTS_FILE].file);
        write_map(machine, program->decls, outputs[MAP_FILE].file);
        write_dot(machine, program, outputs[DOT_FILE].file);
    }

    /* Every file that was created must be closed, even after a failure. */
    for (int i = 0; i < FILE_COUNT; i++) {
        if (outputs[i].file != NULL && !close_output(&outputs[i])) {
            ok = false;
        }
    }

    for (int i = 0; i < FILE_COUNT; i++) {
        if (!ok && outputs[i].path != NULL) {
            remove(outputs[i].path);
        }
        free(outputs[i].path);
    }
    return ok;
}
