#ifndef E_AST_BOUND_CALL_H
#define E_AST_BOUND_CALL_H

#include "ast/types.h"

typedef enum {
    AST_BOUND_LOWER,
    AST_BOUND_UPPER
} AstBoundKind;

// Represents lower_b(name) and upper_b(name) builtin statements
struct AstBoundCall {
    AstBoundKind kind;
    const char *name_start;
    size_t name_length;
};

#endif
