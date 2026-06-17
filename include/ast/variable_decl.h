#ifndef E_AST_VARIABLE_DECL_H
#define E_AST_VARIABLE_DECL_H

#include "ast/types.h"
#include "ast/value.h"

// Represents let name = value declarations
struct AstVariableDecl {
    const char *name_start;
    size_t name_length;
    AstValue value;
};

#endif
