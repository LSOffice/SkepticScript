#ifndef E_AST_CONDITION_H
#define E_AST_CONDITION_H

#include "ast/types.h"
#include "ast/value.h"

// Stores comparisons like alive == true or count <= 100 using source slices
struct AstCondition {
    const char *name_start;
    size_t name_length;
    AstCompareOp op;
    AstValue expected_value;
};

#endif
