#include "bytecode.h"

#include <stdlib.h>

Bytecode bytecode_create(void) {
    return calloc(1, sizeof(struct Bytecode));
}

void bytecode_destroy(Bytecode bytecode) {
    if (bytecode == NULL) {
        return;
    }

    for (size_t i = 0; i < bytecode->instruction_count; i++) {
        free(bytecode->instructions[i]);
    }

    for (size_t i = 0; i < bytecode->pool_count; i++) {
        if (bytecode->pool[i] != NULL &&
            bytecode->pool[i]->kind == CONST_STRING) {
            free(bytecode->pool[i]->as.str_val);
        }

        free(bytecode->pool[i]);
    }

    for (size_t i = 0; i < bytecode->name_count; i++) {
        free(bytecode->names[i]);
    }

    free(bytecode->instructions);
    free(bytecode->pool);
    free(bytecode->names);
    free(bytecode);
}
