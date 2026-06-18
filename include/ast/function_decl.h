#ifndef E_AST_FUNCTION_DECL_H
#define E_AST_FUNCTION_DECL_H

#include "ast/types.h"

// Represents do { ... } as name function declarations
struct AstFunctionDecl {
    const char *name_start;
    size_t name_length;
    const char **param_starts;
    size_t *param_lengths;
    size_t param_count;
    size_t param_capacity;
    AstStmt *body;
    size_t body_count;
    size_t body_capacity;
};

#endif
