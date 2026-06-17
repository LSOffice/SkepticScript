#ifndef E_AST_VALUE_H
#define E_AST_VALUE_H

#include "ast/types.h"

// Represents boolean, integer, and string literals in the source program
struct AstValue {
    AstValueKind kind;
    union {
        int bool_value;
        int64_t int_value;
        struct {
            const char *start;
            size_t length;
        } string_value;
    } as;
};

#endif
