#ifndef E_AST_FUNCTION_CALL_H
#define E_AST_FUNCTION_CALL_H

#include "ast/types.h"

// Represents name() function call statements
struct AstFunctionCall {
    const char *name_start;
    size_t name_length;
    const char **arg_starts;
    size_t *arg_lengths;
    size_t arg_count;
    size_t arg_capacity;
};

#endif
