#ifndef E_AST_H
#define E_AST_H

#include "ast/program.h"

#include <stdbool.h>

// Literal value constructors used by parser expressions and comparisons
AstValue ast_value_bool(bool value);
AstValue ast_value_int(int64_t value);
AstValue ast_value_float(double value);
AstValue ast_value_string(const char *start, size_t length);

// Equality condition constructor for if, assume, and until
AstCondition ast_condition_create(const char *name_start, size_t name_length,
                                  AstValue expected_value);
AstCondition ast_condition_create_with_op(const char *name_start,
                                          size_t name_length,
                                          AstCompareOp op,
                                          AstValue expected_value);

// Statement payload constructors
AstVariableDecl ast_variable_decl_create(const char *name_start,
                                         size_t name_length, AstValue value);
AstIfStmt ast_if_stmt_create(AstCondition condition);
AstAssumeStmt ast_assume_stmt_create(AstCondition condition);
AstUntilStmt ast_until_stmt_create(AstCondition condition);
AstFunctionDecl ast_function_decl_create(const char *name_start,
                                         size_t name_length);
AstFunctionCall ast_function_call_create(const char *name_start,
                                         size_t name_length);
AstBoundCall ast_bound_call_create(AstBoundKind kind, const char *name_start,
                                   size_t name_length);
AstPrintStmt ast_print_stmt_create(const char *message_start,
                                   size_t message_length);

// Tagged statement constructors take ownership of their payload node
AstStmt ast_stmt_variable_decl(AstVariableDecl variable_decl);
AstStmt ast_stmt_if(AstIfStmt if_stmt);
AstStmt ast_stmt_assume(AstAssumeStmt assume_stmt);
AstStmt ast_stmt_until(AstUntilStmt until_stmt);
AstStmt ast_stmt_function_decl(AstFunctionDecl function_decl);
AstStmt ast_stmt_function_call(AstFunctionCall function_call);
AstStmt ast_stmt_bound_call(AstBoundCall bound_call);
AstStmt ast_stmt_print(AstPrintStmt print_stmt);

// Program and block append helpers take ownership of statements on success
AstProgram ast_program_create(void);
bool ast_program_append(AstProgram program, AstStmt statement);
bool ast_if_stmt_append(AstIfStmt if_stmt, AstStmt statement);
bool ast_assume_stmt_append(AstAssumeStmt assume_stmt, AstStmt statement);
bool ast_until_stmt_append(AstUntilStmt until_stmt, AstStmt statement);
bool ast_function_decl_append(AstFunctionDecl function_decl,
                              AstStmt statement);
bool ast_function_decl_append_param(AstFunctionDecl function_decl,
                                    const char *name_start,
                                    size_t name_length);
bool ast_function_call_append_arg(AstFunctionCall function_call,
                                  const char *name_start,
                                  size_t name_length);

// Frees a tagged statement and every node it owns
void ast_free_stmt(AstStmt statement);

void ast_free_program(AstProgram program);

#endif
