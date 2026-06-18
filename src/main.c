#include <stdio.h>
#include <stdlib.h>

#include "lexer.h"
#include "parser.h"
#include "compiler.h"
#include "runtime.h"
#include "vm.h"

static char *read_source_file(const char *path) {
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "skeptic: cannot open '%s'\n", path);
        return NULL;
    }

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }

    long size = ftell(f);
    if (size < 0) {
        fclose(f);
        return NULL;
    }

    rewind(f);

    char *buf = malloc((size_t)size + 1);
    if (buf == NULL) {
        fclose(f);
        return NULL;
    }

    size_t nread = fread(buf, 1, (size_t)size, f);
    buf[nread] = '\0';
    fclose(f);
    return buf;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: skeptic <file.sk>\n");
        return EXIT_FAILURE;
    }

    char *source = read_source_file(argv[1]);
    if (source == NULL) {
        return EXIT_FAILURE;
    }

    TokenArray tokens = lexer_tokenise(source);
    if (tokens == NULL) {
        free(source);
        return EXIT_FAILURE;
    }

    struct ParserError error = {0};
    AstProgram program = parser_parse(tokens, &error);
    if (program == NULL) {
        fprintf(stderr, "skeptic: parse error: %s\n", error.message);
        token_array_destroy(tokens);
        free(source);
        return EXIT_FAILURE;
    }

    Bytecode bytecode = compiler_compile(program);
    if (bytecode == NULL) {
        ast_free_program(program);
        token_array_destroy(tokens);
        free(source);
        return EXIT_FAILURE;
    }

    Runtime runtime = runtime_create();
    if (runtime == NULL) {
        bytecode_destroy(bytecode);
        ast_free_program(program);
        token_array_destroy(tokens);
        free(source);
        return EXIT_FAILURE;
    }

    int result = vm_run(bytecode, runtime);

    runtime_destroy(runtime);
    bytecode_destroy(bytecode);
    ast_free_program(program);
    token_array_destroy(tokens);
    free(source);

    return result == VM_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
