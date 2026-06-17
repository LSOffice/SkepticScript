#ifndef E_AST_LOOP_STMT_H
#define E_AST_LOOP_STMT_H

#include "ast/condition.h"
#include "ast/types.h"

// Represents until (name == value) retry loops
struct AstUntilStmt {
    AstCondition condition;
    AstStmt *body;
    size_t body_count;
    size_t body_capacity;
};

#endif
