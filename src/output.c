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

/* ---- creating the files ---- */

/* The files that the compiler creates, as indexes into an array. */
enum { FSM_FILE, INPUTS_FILE, MAP_FILE, FILE_COUNT };

/* In the same order as the enum above. */
static const char *const extensions[FILE_COUNT] = {".fsm", ".inputs", ".map"};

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
                        const Machine *machine) {
    OutputFile outputs[FILE_COUNT] = {{NULL, NULL}};
    bool ok = true;

    /* Create all of the files before writing to any of them. */
    for (int i = 0; ok && i < FILE_COUNT; i++) {
        ok = open_output(&outputs[i], source_path, program->machine_name,
                         extensions[i]);
    }

    if (ok) {
        write_fsm(machine, outputs[FSM_FILE].file);
        write_inputs(program->run, outputs[INPUTS_FILE].file);
        write_map(machine, program->decls, outputs[MAP_FILE].file);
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
