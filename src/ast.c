#include "ast.h"

#include <stdlib.h>

static void ast_free_value(AstValue value);
static void ast_free_condition(AstCondition condition);
static void ast_free_variable_decl(AstVariableDecl variable_decl);
static void ast_free_if_stmt(AstIfStmt if_stmt);
static void ast_free_assume_stmt(AstAssumeStmt assume_stmt);
static void ast_free_until_stmt(AstUntilStmt until_stmt);
static void ast_free_function_decl(AstFunctionDecl function_decl);
static void ast_free_function_call(AstFunctionCall function_call);
static void ast_free_bound_call(AstBoundCall bound_call);
static void ast_free_print_stmt(AstPrintStmt print_stmt);

// Shared growable-array append logic for programs and block bodies
static bool append_statement(AstStmt **body, size_t *count, size_t *capacity,
                             AstStmt statement) {
    if (body == NULL || count == NULL || capacity == NULL ||
        statement == NULL) {
        return false;
    }

    if (*count == *capacity) {
        size_t new_capacity = *capacity < 8 ? 8 : *capacity * 2;
        AstStmt *new_body = realloc(*body, new_capacity * sizeof(*new_body));

        if (new_body == NULL) {
            return false;
        }

        *body = new_body;
        *capacity = new_capacity;
    }

    (*body)[(*count)++] = statement;
    return true;
}

// Shared append logic for source-slice name lists
static bool append_name_slice(const char ***starts, size_t **lengths,
                              size_t *count, size_t *capacity,
                              const char *name_start, size_t name_length) {
    if (starts == NULL || lengths == NULL || count == NULL ||
        capacity == NULL || name_start == NULL) {
        return false;
    }

    if (*count == *capacity) {
        size_t new_capacity = *capacity < 4 ? 4 : *capacity * 2;
        const char **new_starts = malloc(new_capacity * sizeof(*new_starts));
        size_t *new_lengths = malloc(new_capacity * sizeof(*new_lengths));

        if (new_starts == NULL || new_lengths == NULL) {
            free(new_starts);
            free(new_lengths);
            return false;
        }

        for (size_t i = 0; i < *count; i++) {
            new_starts[i] = (*starts)[i];
            new_lengths[i] = (*lengths)[i];
        }

        free(*starts);
        free(*lengths);
        *starts = new_starts;
        *lengths = new_lengths;
        *capacity = new_capacity;
    }

    (*starts)[*count] = name_start;
    (*lengths)[*count] = name_length;
    (*count)++;
    return true;
}

AstValue ast_value_bool(bool value) {
    AstValue ast_value = malloc(sizeof(*ast_value));

    if (ast_value == NULL) {
        return NULL;
    }

    ast_value->kind = AST_VALUE_BOOL;
    ast_value->as.bool_value = value;

    return ast_value;
}

AstValue ast_value_int(int64_t value) {
    AstValue ast_value = malloc(sizeof(*ast_value));

    if (ast_value == NULL) {
        return NULL;
    }

    ast_value->kind = AST_VALUE_INT;
    ast_value->as.int_value = value;

    return ast_value;
}

AstValue ast_value_float(double value) {
    AstValue ast_value = malloc(sizeof(*ast_value));

    if (ast_value == NULL) {
        return NULL;
    }

    ast_value->kind = AST_VALUE_FLOAT;
    ast_value->as.float_value = value;

    return ast_value;
}

AstValue ast_value_string(const char *start, size_t length) {
    AstValue ast_value = malloc(sizeof(*ast_value));

    if (ast_value == NULL) {
        return NULL;
    }

    ast_value->kind = AST_VALUE_STRING;
    ast_value->as.string_value.start = start;
    ast_value->as.string_value.length = length;

    return ast_value;
}

AstCondition ast_condition_create(const char *name_start, size_t name_length,
                                  AstValue expected_value) {
    return ast_condition_create_with_op(name_start, name_length,
                                        AST_COMPARE_EQUAL,
                                        expected_value);
}

AstCondition ast_condition_create_with_op(const char *name_start,
                                          size_t name_length,
                                          AstCompareOp op,
                                          AstValue expected_value) {
    if (expected_value == NULL) {
        return NULL;
    }

    AstCondition condition = malloc(sizeof(*condition));

    if (condition == NULL) {
        ast_free_value(expected_value);
        return NULL;
    }

    condition->name_start = name_start;
    condition->name_length = name_length;
    condition->op = op;
    condition->expected_value = expected_value;

    return condition;
}

AstVariableDecl ast_variable_decl_create(const char *name_start,
                                         size_t name_length, AstValue value) {
    if (value == NULL) {
        return NULL;
    }

    AstVariableDecl variable_decl = malloc(sizeof(*variable_decl));

    if (variable_decl == NULL) {
        ast_free_value(value);
        return NULL;
    }

    variable_decl->name_start = name_start;
    variable_decl->name_length = name_length;
    variable_decl->value = value;

    return variable_decl;
}

AstIfStmt ast_if_stmt_create(AstCondition condition) {
    if (condition == NULL) {
        return NULL;
    }

    AstIfStmt if_stmt = calloc(1, sizeof(*if_stmt));

    if (if_stmt == NULL) {
        ast_free_condition(condition);
        return NULL;
    }

    if_stmt->condition = condition;
    return if_stmt;
}

AstAssumeStmt ast_assume_stmt_create(AstCondition condition) {
    if (condition == NULL) {
        return NULL;
    }

    AstAssumeStmt assume_stmt = calloc(1, sizeof(*assume_stmt));

    if (assume_stmt == NULL) {
        ast_free_condition(condition);
        return NULL;
    }

    assume_stmt->condition = condition;
    return assume_stmt;
}

AstUntilStmt ast_until_stmt_create(AstCondition condition) {
    if (condition == NULL) {
        return NULL;
    }

    AstUntilStmt until_stmt = calloc(1, sizeof(*until_stmt));

    if (until_stmt == NULL) {
        ast_free_condition(condition);
        return NULL;
    }

    until_stmt->condition = condition;
    return until_stmt;
}

AstFunctionDecl ast_function_decl_create(const char *name_start,
                                         size_t name_length) {
    AstFunctionDecl function_decl = calloc(1, sizeof(*function_decl));

    if (function_decl == NULL) {
        return NULL;
    }

    function_decl->name_start = name_start;
    function_decl->name_length = name_length;
    return function_decl;
}

AstFunctionCall ast_function_call_create(const char *name_start,
                                         size_t name_length) {
    AstFunctionCall function_call = calloc(1, sizeof(*function_call));

    if (function_call == NULL) {
        return NULL;
    }

    function_call->name_start = name_start;
    function_call->name_length = name_length;
    return function_call;
}

AstBoundCall ast_bound_call_create(AstBoundKind kind, const char *name_start,
                                   size_t name_length) {
    AstBoundCall bound_call = malloc(sizeof(*bound_call));

    if (bound_call == NULL) {
        return NULL;
    }

    bound_call->kind = kind;
    bound_call->name_start = name_start;
    bound_call->name_length = name_length;
    return bound_call;
}

AstPrintStmt ast_print_stmt_create(const char *message_start,
                                   size_t message_length) {
    AstPrintStmt print_stmt = malloc(sizeof(*print_stmt));

    if (print_stmt == NULL) {
        return NULL;
    }

    print_stmt->message_start = message_start;
    print_stmt->message_length = message_length;

    return print_stmt;
}

AstStmt ast_stmt_variable_decl(AstVariableDecl variable_decl) {
    if (variable_decl == NULL) {
        return NULL;
    }

    AstStmt statement = malloc(sizeof(*statement));

    if (statement == NULL) {
        ast_free_variable_decl(variable_decl);
        return NULL;
    }

    statement->type = AST_STMT_VARIABLE_DECL;
    statement->as.variable_decl = variable_decl;

    return statement;
}

AstStmt ast_stmt_if(AstIfStmt if_stmt) {
    if (if_stmt == NULL) {
        return NULL;
    }

    AstStmt statement = malloc(sizeof(*statement));

    if (statement == NULL) {
        ast_free_if_stmt(if_stmt);
        return NULL;
    }

    statement->type = AST_STMT_IF;
    statement->as.if_stmt = if_stmt;

    return statement;
}

AstStmt ast_stmt_assume(AstAssumeStmt assume_stmt) {
    if (assume_stmt == NULL) {
        return NULL;
    }

    AstStmt statement = malloc(sizeof(*statement));

    if (statement == NULL) {
        ast_free_assume_stmt(assume_stmt);
        return NULL;
    }

    statement->type = AST_STMT_ASSUME;
    statement->as.assume_stmt = assume_stmt;

    return statement;
}

AstStmt ast_stmt_until(AstUntilStmt until_stmt) {
    if (until_stmt == NULL) {
        return NULL;
    }

    AstStmt statement = malloc(sizeof(*statement));

    if (statement == NULL) {
        ast_free_until_stmt(until_stmt);
        return NULL;
    }

    statement->type = AST_STMT_UNTIL;
    statement->as.until_stmt = until_stmt;

    return statement;
}

AstStmt ast_stmt_function_decl(AstFunctionDecl function_decl) {
    if (function_decl == NULL) {
        return NULL;
    }

    AstStmt statement = malloc(sizeof(*statement));

    if (statement == NULL) {
        ast_free_function_decl(function_decl);
        return NULL;
    }

    statement->type = AST_STMT_FUNCTION_DECL;
    statement->as.function_decl = function_decl;

    return statement;
}

AstStmt ast_stmt_function_call(AstFunctionCall function_call) {
    if (function_call == NULL) {
        return NULL;
    }

    AstStmt statement = malloc(sizeof(*statement));

    if (statement == NULL) {
        ast_free_function_call(function_call);
        return NULL;
    }

    statement->type = AST_STMT_FUNCTION_CALL;
    statement->as.function_call = function_call;

    return statement;
}

AstStmt ast_stmt_bound_call(AstBoundCall bound_call) {
    if (bound_call == NULL) {
        return NULL;
    }

    AstStmt statement = malloc(sizeof(*statement));

    if (statement == NULL) {
        ast_free_bound_call(bound_call);
        return NULL;
    }

    statement->type = AST_STMT_BOUND_CALL;
    statement->as.bound_call = bound_call;

    return statement;
}

AstStmt ast_stmt_print(AstPrintStmt print_stmt) {
    if (print_stmt == NULL) {
        return NULL;
    }

    AstStmt statement = malloc(sizeof(*statement));

    if (statement == NULL) {
        ast_free_print_stmt(print_stmt);
        return NULL;
    }

    statement->type = AST_STMT_PRINT;
    statement->as.print_stmt = print_stmt;

    return statement;
}

AstProgram ast_program_create(void) {
    return calloc(1, sizeof(struct AstProgram));
}

bool ast_program_append(AstProgram program, AstStmt statement) {
    if (program == NULL) {
        return false;
    }

    return append_statement(&program->statements, &program->count,
                            &program->capacity, statement);
}

bool ast_if_stmt_append(AstIfStmt if_stmt, AstStmt statement) {
    if (if_stmt == NULL) {
        return false;
    }

    return append_statement(&if_stmt->body, &if_stmt->body_count,
                            &if_stmt->body_capacity, statement);
}

bool ast_assume_stmt_append(AstAssumeStmt assume_stmt, AstStmt statement) {
    if (assume_stmt == NULL) {
        return false;
    }

    return append_statement(&assume_stmt->body, &assume_stmt->body_count,
                            &assume_stmt->body_capacity, statement);
}

bool ast_until_stmt_append(AstUntilStmt until_stmt, AstStmt statement) {
    if (until_stmt == NULL) {
        return false;
    }

    return append_statement(&until_stmt->body, &until_stmt->body_count,
                            &until_stmt->body_capacity, statement);
}

bool ast_function_decl_append(AstFunctionDecl function_decl,
                              AstStmt statement) {
    if (function_decl == NULL) {
        return false;
    }

    return append_statement(&function_decl->body,
                            &function_decl->body_count,
                            &function_decl->body_capacity, statement);
}

bool ast_function_decl_append_param(AstFunctionDecl function_decl,
                                    const char *name_start,
                                    size_t name_length) {
    if (function_decl == NULL) {
        return false;
    }

    return append_name_slice(&function_decl->param_starts,
                             &function_decl->param_lengths,
                             &function_decl->param_count,
                             &function_decl->param_capacity,
                             name_start, name_length);
}

bool ast_function_call_append_arg(AstFunctionCall function_call,
                                  const char *name_start,
                                  size_t name_length) {
    if (function_call == NULL) {
        return false;
    }

    return append_name_slice(&function_call->arg_starts,
                             &function_call->arg_lengths,
                             &function_call->arg_count,
                             &function_call->arg_capacity,
                             name_start, name_length);
}

// Frees a literal node without touching source text slices
static void ast_free_value(AstValue value) {
    free(value);
}

// Frees an equality condition and the expected literal it owns
static void ast_free_condition(AstCondition condition) {
    if (condition == NULL) {
        return;
    }

    ast_free_value(condition->expected_value);
    free(condition);
}

// Frees a variable declaration and its assigned literal
static void ast_free_variable_decl(AstVariableDecl variable_decl) {
    if (variable_decl == NULL) {
        return;
    }

    ast_free_value(variable_decl->value);
    free(variable_decl);
}

// Recursively frees a list of statements owned by a program or block
static void ast_free_block(AstStmt *body, size_t count) {
    for (size_t i = 0; i < count; i++) {
        ast_free_stmt(body[i]);
    }

    free(body);
}

// Frees an if statement, including condition and nested body
static void ast_free_if_stmt(AstIfStmt if_stmt) {
    if (if_stmt == NULL) {
        return;
    }

    ast_free_condition(if_stmt->condition);
    ast_free_block(if_stmt->body, if_stmt->body_count);
    free(if_stmt);
}

// Frees an assume statement, including stable-scope condition and body
static void ast_free_assume_stmt(AstAssumeStmt assume_stmt) {
    if (assume_stmt == NULL) {
        return;
    }

    ast_free_condition(assume_stmt->condition);
    ast_free_block(assume_stmt->body, assume_stmt->body_count);
    free(assume_stmt);
}

// Frees an until loop, including condition and retry body
static void ast_free_until_stmt(AstUntilStmt until_stmt) {
    if (until_stmt == NULL) {
        return;
    }

    ast_free_condition(until_stmt->condition);
    ast_free_block(until_stmt->body, until_stmt->body_count);
    free(until_stmt);
}

// Frees a function declaration and its body
static void ast_free_function_decl(AstFunctionDecl function_decl) {
    if (function_decl == NULL) {
        return;
    }

    free(function_decl->param_starts);
    free(function_decl->param_lengths);
    ast_free_block(function_decl->body, function_decl->body_count);
    free(function_decl);
}

// Frees a function call without touching source text slices
static void ast_free_function_call(AstFunctionCall function_call) {
    if (function_call == NULL) {
        return;
    }

    free(function_call->arg_starts);
    free(function_call->arg_lengths);
    free(function_call);
}

// Frees a builtin bound call without touching source text slices
static void ast_free_bound_call(AstBoundCall bound_call) {
    free(bound_call);
}

// Frees a print statement without touching source text slices
static void ast_free_print_stmt(AstPrintStmt print_stmt) {
    free(print_stmt);
}

void ast_free_stmt(AstStmt statement) {
    if (statement == NULL) {
        return;
    }

    switch (statement->type) {
        case AST_STMT_VARIABLE_DECL:
            ast_free_variable_decl(statement->as.variable_decl);
            break;
        case AST_STMT_IF:
            ast_free_if_stmt(statement->as.if_stmt);
            break;
        case AST_STMT_ASSUME:
            ast_free_assume_stmt(statement->as.assume_stmt);
            break;
        case AST_STMT_UNTIL:
            ast_free_until_stmt(statement->as.until_stmt);
            break;
        case AST_STMT_FUNCTION_DECL:
            ast_free_function_decl(statement->as.function_decl);
            break;
        case AST_STMT_FUNCTION_CALL:
            ast_free_function_call(statement->as.function_call);
            break;
        case AST_STMT_BOUND_CALL:
            ast_free_bound_call(statement->as.bound_call);
            break;
        case AST_STMT_PRINT:
            ast_free_print_stmt(statement->as.print_stmt);
            break;
    }

    free(statement);
}

void ast_free_program(AstProgram program) {
    if (program == NULL) {
        return;
    }

    ast_free_block(program->statements, program->count);
    free(program);
}
