#ifndef E_AST_IF_STMT_H
#define E_AST_IF_STMT_H

#include "ast/condition.h"
#include "ast/types.h"

// Represents if (name == value) block statements
struct AstIfStmt {
    AstCondition condition;
    AstStmt *body;
    size_t body_count;
    size_t body_capacity;
};

#endif
