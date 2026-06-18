#ifndef E_AST_PROGRAM_H
#define E_AST_PROGRAM_H

#include "ast/assume_stmt.h"
#include "ast/bound_call.h"
#include "ast/function_call.h"
#include "ast/function_decl.h"
#include "ast/if_stmt.h"
#include "ast/loop_stmt.h"
#include "ast/print_stmt.h"
#include "ast/types.h"
#include "ast/variable_decl.h"

// Tagged wrapper used for every statement in a program or block body
struct AstStmt {
    AstStmtType type;
    union {
        AstVariableDecl variable_decl;
        AstIfStmt if_stmt;
        AstAssumeStmt assume_stmt;
        AstUntilStmt until_stmt;
        AstFunctionDecl function_decl;
        AstFunctionCall function_call;
        AstBoundCall bound_call;
        AstPrintStmt print_stmt;
    } as;
};

// Top-level statement list produced by the parser
struct AstProgram {
    AstStmt *statements;
    size_t count;
    size_t capacity;
};

#endif
