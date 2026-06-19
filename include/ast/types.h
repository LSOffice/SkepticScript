#ifndef E_AST_TYPES_H
#define E_AST_TYPES_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    AST_VALUE_BOOL,
    AST_VALUE_INT,
    AST_VALUE_FLOAT,
    AST_VALUE_STRING
} AstValueKind;

typedef enum {
    AST_COMPARE_EQUAL,
    AST_COMPARE_LESS,
    AST_COMPARE_LESS_EQUAL,
    AST_COMPARE_GREATER,
    AST_COMPARE_GREATER_EQUAL
} AstCompareOp;

typedef enum {
    AST_STMT_VARIABLE_DECL,
    AST_STMT_IF,
    AST_STMT_ASSUME,
    AST_STMT_UNTIL,
    AST_STMT_FUNCTION_DECL,
    AST_STMT_FUNCTION_CALL,
    AST_STMT_BOUND_CALL,
    AST_STMT_PRINT
} AstStmtType;

typedef struct AstValue *AstValue;
typedef struct AstCondition *AstCondition;
typedef struct AstVariableDecl *AstVariableDecl;
typedef struct AstIfStmt *AstIfStmt;
typedef struct AstAssumeStmt *AstAssumeStmt;
typedef struct AstUntilStmt *AstUntilStmt;
typedef struct AstFunctionDecl *AstFunctionDecl;
typedef struct AstFunctionCall *AstFunctionCall;
typedef struct AstBoundCall *AstBoundCall;
typedef struct AstPrintStmt *AstPrintStmt;
typedef struct AstStmt *AstStmt;
typedef struct AstProgram *AstProgram;

#endif
