#ifndef E_AST_PRINT_STMT_H
#define E_AST_PRINT_STMT_H

#include "ast/types.h"

// Represents print("message") statements
struct AstPrintStmt {
    const char *message_start;
    size_t message_length;
};

#endif
