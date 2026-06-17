#ifndef E_AST_CONDITION_H
#define E_AST_CONDITION_H

#include "ast/types.h"
#include "ast/value.h"

// Stores equality checks like alive == true using source slices
struct AstCondition {
    const char *name_start;
    size_t name_length;
    AstValue expected_value;
};

#endif
