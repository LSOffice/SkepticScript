#ifndef E_AST_ASSUME_STMT_H
#define E_AST_ASSUME_STMT_H

#include "ast/condition.h"
#include "ast/types.h"

// Represents assume blocks that stabilise the checked value within scope
struct AstAssumeStmt {
    AstCondition condition;
    AstStmt *body;
    size_t body_count;
    size_t body_capacity;
};

#endif
