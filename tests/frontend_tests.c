#include "ast.h"
#include "compiler.h"
#include "lexer.h"
#include "parser.h"
#include "test_runner.h"

#include <stdbool.h>
#include <string.h>

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            return false; \
        } \
    } while (0)

// Compares a token source slice with an expected C string
static bool token_text_equals(Token token, const char *expected) {
    size_t length = strlen(expected);

    return token != NULL && token->length == length &&
           strncmp(token->start, expected, length) == 0;
}

// Compares a parser-owned source slice with an expected C string
static bool source_slice_equals(const char *start, size_t length,
                                const char *expected) {
    size_t expected_length = strlen(expected);

    return start != NULL && length == expected_length &&
           strncmp(start, expected, length) == 0;
}

// Parses source text into an AST program for compiler tests
static AstProgram parse_source(const char *source) {
    TokenArray tokens = lexer_tokenise(source);
    struct ParserError error;
    AstProgram program;

    if (tokens == NULL) {
        return NULL;
    }

    program = parser_parse(tokens, &error);
    token_array_destroy(tokens);

    return program;
}

// Checks that the lexer recognises all v0.1 keywords and literal tokens
static bool test_lexer_recognises_keywords_and_literals(void) {
    const char *source =
        "let alive = true\n"
        "if (alive == false) { print(\"dead\") }\n"
        "assume (alive == true) { print(\"alive\") }\n"
        "until (count == 100) { let count = 100 }\n";
    TokenArray tokens = lexer_tokenise(source);

    CHECK(tokens != NULL);
    CHECK(tokens->count == 41);

    CHECK(tokens->items[0]->type == TOKEN_LET);
    CHECK(tokens->items[1]->type == TOKEN_IDENTIFIER);
    CHECK(token_text_equals(tokens->items[1], "alive"));
    CHECK(tokens->items[2]->type == TOKEN_EQUAL);
    CHECK(tokens->items[3]->type == TOKEN_TRUE);

    CHECK(tokens->items[4]->type == TOKEN_IF);
    CHECK(tokens->items[5]->type == TOKEN_LEFT_PAREN);
    CHECK(tokens->items[7]->type == TOKEN_EQUAL_EQUAL);
    CHECK(tokens->items[8]->type == TOKEN_FALSE);
    CHECK(tokens->items[10]->type == TOKEN_LEFT_BRACE);
    CHECK(tokens->items[11]->type == TOKEN_PRINT);
    CHECK(tokens->items[13]->type == TOKEN_STRING_LITERAL);
    CHECK(token_text_equals(tokens->items[13], "dead"));

    CHECK(tokens->items[16]->type == TOKEN_ASSUME);
    CHECK(tokens->items[32]->type == TOKEN_INT_LITERAL);
    CHECK(tokens->items[32]->int_value == 100);
    CHECK(tokens->items[38]->type == TOKEN_INT_LITERAL);
    CHECK(tokens->items[38]->int_value == 100);
    CHECK(tokens->items[40]->type == TOKEN_EOF);

    token_array_destroy(tokens);
    return true;
}

// Checks that invalid source characters become lexer error tokens
static bool test_lexer_reports_invalid_characters(void) {
    TokenArray tokens = lexer_tokenise("@");

    CHECK(tokens != NULL);
    CHECK(tokens->count == 1);
    CHECK(tokens->items[0]->type == TOKEN_ERROR);

    token_array_destroy(tokens);
    return true;
}

static bool test_lexer_recognises_float_literals(void) {
    TokenArray tokens = lexer_tokenise("let weight = 3.5");

    CHECK(tokens != NULL);
    CHECK(tokens->count == 5);
    CHECK(tokens->items[3]->type == TOKEN_FLOAT_LITERAL);
    CHECK(tokens->items[3]->float_value == 3.5);

    token_array_destroy(tokens);
    return true;
}

static bool test_lexer_recognises_function_keywords(void) {
    TokenArray tokens = lexer_tokenise("do { print(\"x\") } as show(x, y)");

    CHECK(tokens != NULL);
    CHECK(tokens->items[0]->type == TOKEN_DO);
    CHECK(tokens->items[7]->type == TOKEN_AS);
    CHECK(tokens->items[8]->type == TOKEN_IDENTIFIER);
    CHECK(token_text_equals(tokens->items[8], "show"));
    CHECK(tokens->items[10]->type == TOKEN_IDENTIFIER);
    CHECK(tokens->items[11]->type == TOKEN_COMMA);
    CHECK(tokens->items[12]->type == TOKEN_IDENTIFIER);

    token_array_destroy(tokens);
    return true;
}

static bool test_lexer_recognises_comparison_operators(void) {
    TokenArray tokens = lexer_tokenise("a < 1 b <= 2 c > 3 d >= 4");

    CHECK(tokens != NULL);
    CHECK(tokens->items[1]->type == TOKEN_LESS);
    CHECK(tokens->items[4]->type == TOKEN_LESS_EQUAL);
    CHECK(tokens->items[7]->type == TOKEN_GREATER);
    CHECK(tokens->items[10]->type == TOKEN_GREATER_EQUAL);

    token_array_destroy(tokens);
    return true;
}

// Checks that AST constructors can build a nested assume program
static bool test_ast_constructors_build_program_tree(void) {
    AstProgram program = ast_program_create();
    AstValue initial_value = ast_value_bool(true);
    AstVariableDecl variable_decl =
        ast_variable_decl_create("alive", strlen("alive"), initial_value);
    AstStmt variable_stmt = ast_stmt_variable_decl(variable_decl);
    AstCondition condition =
        ast_condition_create("alive", strlen("alive"), ast_value_bool(true));
    AstAssumeStmt assume_stmt = ast_assume_stmt_create(condition);
    AstStmt print_stmt =
        ast_stmt_print(ast_print_stmt_create("alive", strlen("alive")));
    AstStmt assume_wrapper = ast_stmt_assume(assume_stmt);

    CHECK(program != NULL);
    CHECK(variable_stmt != NULL);
    CHECK(assume_stmt != NULL);
    CHECK(print_stmt != NULL);
    CHECK(assume_wrapper != NULL);

    CHECK(ast_assume_stmt_append(assume_stmt, print_stmt));
    CHECK(ast_program_append(program, variable_stmt));
    CHECK(ast_program_append(program, assume_wrapper));

    CHECK(program->count == 2);
    CHECK(program->statements[0]->type == AST_STMT_VARIABLE_DECL);
    CHECK(program->statements[1]->type == AST_STMT_ASSUME);
    CHECK(assume_stmt->body_count == 1);
    CHECK(assume_stmt->body[0]->type == AST_STMT_PRINT);

    ast_free_program(program);
    return true;
}

// Checks constructors for if, until, and integer literal AST nodes
static bool test_ast_constructors_cover_if_until_and_ints(void) {
    AstProgram program = ast_program_create();
    AstCondition if_condition =
        ast_condition_create("count", strlen("count"), ast_value_int(100));
    AstCondition until_condition =
        ast_condition_create("count", strlen("count"), ast_value_int(100));
    AstIfStmt if_stmt = ast_if_stmt_create(if_condition);
    AstUntilStmt until_stmt = ast_until_stmt_create(until_condition);
    AstStmt if_wrapper = ast_stmt_if(if_stmt);
    AstStmt until_wrapper = ast_stmt_until(until_stmt);

    CHECK(program != NULL);
    CHECK(if_stmt != NULL);
    CHECK(until_stmt != NULL);
    CHECK(if_wrapper != NULL);
    CHECK(until_wrapper != NULL);

    CHECK(ast_if_stmt_append(
        if_stmt, ast_stmt_print(ast_print_stmt_create("count", 5))));
    CHECK(ast_until_stmt_append(
        until_stmt,
        ast_stmt_variable_decl(ast_variable_decl_create(
            "count", 5, ast_value_int(100)))));
    CHECK(ast_program_append(program, if_wrapper));
    CHECK(ast_program_append(program, until_wrapper));

    CHECK(program->count == 2);
    CHECK(if_stmt->body_count == 1);
    CHECK(until_stmt->body_count == 1);

    ast_free_program(program);
    return true;
}

static bool test_ast_constructors_cover_floats(void) {
    AstProgram program = ast_program_create();
    AstVariableDecl variable_decl =
        ast_variable_decl_create("weight", strlen("weight"),
                                 ast_value_float(3.5));
    AstStmt variable_stmt = ast_stmt_variable_decl(variable_decl);

    CHECK(program != NULL);
    CHECK(variable_stmt != NULL);
    CHECK(ast_program_append(program, variable_stmt));
    CHECK(program->statements[0]->as.variable_decl->value->kind ==
          AST_VALUE_FLOAT);
    CHECK(program->statements[0]->as.variable_decl->value->as.float_value ==
          3.5);

    ast_free_program(program);
    return true;
}

// Checks that the parser accepts a token stream containing only EOF
static bool test_parser_parse_accepts_empty_program(void) {
    TokenArray tokens = lexer_tokenise("");
    struct ParserError error;
    AstProgram program;

    CHECK(tokens != NULL);

    program = parser_parse(tokens, &error);

    CHECK(program != NULL);
    CHECK(error.status == PARSER_OK);
    CHECK(program->count == 0);

    ast_free_program(program);
    token_array_destroy(tokens);
    return true;
}

// Checks that parser_parse forwards lexer errors into ParserError
static bool test_parser_parse_reports_lexer_errors(void) {
    TokenArray tokens = lexer_tokenise("@");
    struct ParserError error;
    AstProgram program;

    CHECK(tokens != NULL);

    program = parser_parse(tokens, &error);

    CHECK(program == NULL);
    CHECK(error.status == PARSER_ERR_LEXER);
    CHECK(error.token == tokens->items[0]);
    CHECK(strstr(error.message, "lexer produced an invalid token") != NULL);
    CHECK(strstr(error.message, "line 1, column 1") != NULL);

    token_array_destroy(tokens);
    return true;
}

// Checks that unsupported statement grammar reports a useful error
static bool test_parser_parse_reports_unexpected_statement_tokens(void) {
    TokenArray tokens = lexer_tokenise(")");
    struct ParserError error;
    AstProgram program;

    CHECK(tokens != NULL);

    program = parser_parse(tokens, &error);

    CHECK(program == NULL);
    CHECK(error.status == PARSER_ERR_UNEXPECTED_TOKEN);
    CHECK(error.token == tokens->items[0]);
    CHECK(strstr(error.message, "expected statement") != NULL);
    CHECK(strstr(error.message, "found right parenthesis") != NULL);

    token_array_destroy(tokens);
    return true;
}

// Checks that let and print statements produce the expected AST nodes
static bool test_parser_parse_variable_decl_and_print(void) {
    TokenArray tokens = lexer_tokenise("let alive = true print(\"alive\")");
    struct ParserError error;
    AstProgram program;

    CHECK(tokens != NULL);

    program = parser_parse(tokens, &error);

    CHECK(program != NULL);
    CHECK(error.status == PARSER_OK);
    CHECK(program->count == 2);

    CHECK(program->statements[0]->type == AST_STMT_VARIABLE_DECL);
    CHECK(source_slice_equals(
        program->statements[0]->as.variable_decl->name_start,
        program->statements[0]->as.variable_decl->name_length, "alive"));
    CHECK(program->statements[0]->as.variable_decl->value->kind ==
          AST_VALUE_BOOL);
    CHECK(program->statements[0]->as.variable_decl->value->as.bool_value);

    CHECK(program->statements[1]->type == AST_STMT_PRINT);
    CHECK(source_slice_equals(
        program->statements[1]->as.print_stmt->message_start,
        program->statements[1]->as.print_stmt->message_length, "alive"));

    ast_free_program(program);
    token_array_destroy(tokens);
    return true;
}

// Checks that if, assume, and until blocks parse with nested statements
static bool test_parser_parse_control_blocks(void) {
    const char *source =
        "if (alive == true) { print(\"alive\") } "
        "assume (key == \"alive\") { print(\"stable\") } "
        "until (count == 100) { let count = 100 }";
    TokenArray tokens = lexer_tokenise(source);
    struct ParserError error;
    AstProgram program;
    AstIfStmt if_stmt;
    AstAssumeStmt assume_stmt;
    AstUntilStmt until_stmt;

    CHECK(tokens != NULL);

    program = parser_parse(tokens, &error);

    CHECK(program != NULL);
    CHECK(error.status == PARSER_OK);
    CHECK(program->count == 3);

    CHECK(program->statements[0]->type == AST_STMT_IF);
    if_stmt = program->statements[0]->as.if_stmt;
    CHECK(if_stmt->body_count == 1);
    CHECK(if_stmt->body[0]->type == AST_STMT_PRINT);
    CHECK(if_stmt->condition->expected_value->kind == AST_VALUE_BOOL);
    CHECK(if_stmt->condition->expected_value->as.bool_value);

    CHECK(program->statements[1]->type == AST_STMT_ASSUME);
    assume_stmt = program->statements[1]->as.assume_stmt;
    CHECK(assume_stmt->body_count == 1);
    CHECK(assume_stmt->body[0]->type == AST_STMT_PRINT);
    CHECK(assume_stmt->condition->expected_value->kind == AST_VALUE_STRING);
    CHECK(assume_stmt->condition->expected_value->as.string_value.length ==
          strlen("alive"));

    CHECK(program->statements[2]->type == AST_STMT_UNTIL);
    until_stmt = program->statements[2]->as.until_stmt;
    CHECK(until_stmt->body_count == 1);
    CHECK(until_stmt->body[0]->type == AST_STMT_VARIABLE_DECL);
    CHECK(until_stmt->condition->expected_value->kind == AST_VALUE_INT);
    CHECK(until_stmt->condition->expected_value->as.int_value == 100);

    ast_free_program(program);
    token_array_destroy(tokens);
    return true;
}

static bool test_parser_parse_functions_and_builtins(void) {
    const char *source =
        "do { lower_b(value) upper_b(value) } as show_bounds(value) "
        "let count = 100 "
        "show_bounds(count) "
        "lower_b(count) "
        "upper_b(count)";
    TokenArray tokens = lexer_tokenise(source);
    struct ParserError error;
    AstProgram program;

    CHECK(tokens != NULL);

    program = parser_parse(tokens, &error);

    CHECK(program != NULL);
    CHECK(error.status == PARSER_OK);
    CHECK(program->count == 5);
    CHECK(program->statements[0]->type == AST_STMT_FUNCTION_DECL);
    CHECK(source_slice_equals(
        program->statements[0]->as.function_decl->name_start,
        program->statements[0]->as.function_decl->name_length,
        "show_bounds"));
    CHECK(program->statements[0]->as.function_decl->param_count == 1);
    CHECK(source_slice_equals(
        program->statements[0]->as.function_decl->param_starts[0],
        program->statements[0]->as.function_decl->param_lengths[0],
        "value"));
    CHECK(program->statements[0]->as.function_decl->body_count == 2);
    CHECK(program->statements[2]->type == AST_STMT_FUNCTION_CALL);
    CHECK(source_slice_equals(
        program->statements[2]->as.function_call->name_start,
        program->statements[2]->as.function_call->name_length,
        "show_bounds"));
    CHECK(program->statements[2]->as.function_call->arg_count == 1);
    CHECK(source_slice_equals(
        program->statements[2]->as.function_call->arg_starts[0],
        program->statements[2]->as.function_call->arg_lengths[0],
        "count"));
    CHECK(program->statements[3]->type == AST_STMT_BOUND_CALL);
    CHECK(program->statements[3]->as.bound_call->kind == AST_BOUND_LOWER);
    CHECK(program->statements[4]->type == AST_STMT_BOUND_CALL);
    CHECK(program->statements[4]->as.bound_call->kind == AST_BOUND_UPPER);

    ast_free_program(program);
    token_array_destroy(tokens);
    return true;
}

static bool test_parser_rejects_nested_function_declarations(void) {
    TokenArray tokens =
        lexer_tokenise("if (alive == true) { do { print(\"x\") } as bad }");
    struct ParserError error;
    AstProgram program;

    CHECK(tokens != NULL);

    program = parser_parse(tokens, &error);

    CHECK(program == NULL);
    CHECK(error.status == PARSER_ERR_UNEXPECTED_TOKEN);
    CHECK(strstr(error.message, "function declarations must be top-level") !=
          NULL);

    token_array_destroy(tokens);
    return true;
}

// Checks that boolean equality conditions store name and expected value
static bool test_parser_parse_bool_condition(void) {
    TokenArray tokens = lexer_tokenise("if (alive == true) { print(\"ok\") }");
    struct ParserError error;
    AstProgram program;
    AstCondition condition;

    CHECK(tokens != NULL);

    program = parser_parse(tokens, &error);

    CHECK(program != NULL);
    CHECK(error.status == PARSER_OK);
    CHECK(program->count == 1);
    CHECK(program->statements[0]->type == AST_STMT_IF);

    condition = program->statements[0]->as.if_stmt->condition;
    CHECK(source_slice_equals(condition->name_start, condition->name_length,
                              "alive"));
    CHECK(condition->expected_value->kind == AST_VALUE_BOOL);
    CHECK(condition->expected_value->as.bool_value);

    ast_free_program(program);
    token_array_destroy(tokens);
    return true;
}

// Checks that integer equality conditions store name and expected value
static bool test_parser_parse_int_condition(void) {
    TokenArray tokens =
        lexer_tokenise("until (count == 100) { let count = 100 }");
    struct ParserError error;
    AstProgram program;
    AstCondition condition;

    CHECK(tokens != NULL);

    program = parser_parse(tokens, &error);

    CHECK(program != NULL);
    CHECK(error.status == PARSER_OK);
    CHECK(program->count == 1);
    CHECK(program->statements[0]->type == AST_STMT_UNTIL);

    condition = program->statements[0]->as.until_stmt->condition;
    CHECK(source_slice_equals(condition->name_start, condition->name_length,
                              "count"));
    CHECK(condition->expected_value->kind == AST_VALUE_INT);
    CHECK(condition->expected_value->as.int_value == 100);

    ast_free_program(program);
    token_array_destroy(tokens);
    return true;
}

// Checks that string equality conditions store name and expected value
static bool test_parser_parse_string_condition(void) {
    TokenArray tokens =
        lexer_tokenise("assume (key == \"alive\") { print(\"ok\") }");
    struct ParserError error;
    AstProgram program;
    AstCondition condition;

    CHECK(tokens != NULL);

    program = parser_parse(tokens, &error);

    CHECK(program != NULL);
    CHECK(error.status == PARSER_OK);
    CHECK(program->count == 1);
    CHECK(program->statements[0]->type == AST_STMT_ASSUME);

    condition = program->statements[0]->as.assume_stmt->condition;
    CHECK(source_slice_equals(condition->name_start, condition->name_length,
                              "key"));
    CHECK(condition->expected_value->kind == AST_VALUE_STRING);
    CHECK(source_slice_equals(
        condition->expected_value->as.string_value.start,
        condition->expected_value->as.string_value.length, "alive"));

    ast_free_program(program);
    token_array_destroy(tokens);
    return true;
}

static bool test_parser_parse_float_condition(void) {
    TokenArray tokens =
        lexer_tokenise("if (weight == 3.5) { print(\"ok\") }");
    struct ParserError error;
    AstProgram program;
    AstCondition condition;

    CHECK(tokens != NULL);

    program = parser_parse(tokens, &error);

    CHECK(program != NULL);
    CHECK(error.status == PARSER_OK);
    CHECK(program->count == 1);
    CHECK(program->statements[0]->type == AST_STMT_IF);

    condition = program->statements[0]->as.if_stmt->condition;
    CHECK(source_slice_equals(condition->name_start, condition->name_length,
                              "weight"));
    CHECK(condition->expected_value->kind == AST_VALUE_FLOAT);
    CHECK(condition->expected_value->as.float_value == 3.5);

    ast_free_program(program);
    token_array_destroy(tokens);
    return true;
}

static bool test_parser_parse_ordering_conditions(void) {
    TokenArray tokens =
        lexer_tokenise("if (count <= 100) { print(\"ok\") }");
    struct ParserError error;
    AstProgram program;
    AstCondition condition;

    CHECK(tokens != NULL);

    program = parser_parse(tokens, &error);

    CHECK(program != NULL);
    CHECK(error.status == PARSER_OK);
    CHECK(program->count == 1);
    CHECK(program->statements[0]->type == AST_STMT_IF);

    condition = program->statements[0]->as.if_stmt->condition;
    CHECK(source_slice_equals(condition->name_start, condition->name_length,
                              "count"));
    CHECK(condition->op == AST_COMPARE_LESS_EQUAL);
    CHECK(condition->expected_value->kind == AST_VALUE_INT);
    CHECK(condition->expected_value->as.int_value == 100);

    ast_free_program(program);
    token_array_destroy(tokens);
    return true;
}

// Checks that conditions require equality rather than assignment
static bool test_parser_rejects_assignment_in_condition(void) {
    TokenArray tokens = lexer_tokenise("if (alive = true) { print(\"bad\") }");
    struct ParserError error;
    AstProgram program;

    CHECK(tokens != NULL);

    program = parser_parse(tokens, &error);

    CHECK(program == NULL);
    CHECK(error.status == PARSER_ERR_UNEXPECTED_TOKEN);
    CHECK(error.token->type == TOKEN_EQUAL);
    CHECK(strstr(error.message, "expected comparison operator") != NULL);

    token_array_destroy(tokens);
    return true;
}

// Checks that condition right-hand sides must be literals
static bool test_parser_rejects_identifier_condition_values(void) {
    TokenArray tokens =
        lexer_tokenise("if (alive == expected) { print(\"bad\") }");
    struct ParserError error;
    AstProgram program;

    CHECK(tokens != NULL);

    program = parser_parse(tokens, &error);

    CHECK(program == NULL);
    CHECK(error.status == PARSER_ERR_UNEXPECTED_TOKEN);
    CHECK(error.token->type == TOKEN_IDENTIFIER);
    CHECK(strstr(error.message, "expected literal") != NULL);

    token_array_destroy(tokens);
    return true;
}

// Checks that variable declarations compile into store instructions
static bool test_compiler_compiles_variable_declarations(void) {
    AstProgram program = parse_source("let alive = true");
    Bytecode bytecode;

    CHECK(program != NULL);

    bytecode = compiler_compile(program);

    CHECK(bytecode != NULL);
    CHECK(bytecode->instruction_count == 3);
    CHECK(bytecode->instructions[0]->op == OP_STORE_TARGET);
    CHECK(bytecode->instructions[1]->op == OP_STORE_CONST);
    CHECK(bytecode->instructions[2]->op == OP_HALT);
    CHECK(strcmp(bytecode->names[0], "alive") == 0);
    CHECK(bytecode->pool[0]->kind == CONST_BOOL);
    CHECK(bytecode->pool[0]->as.bool_val);

    bytecode_destroy(bytecode);
    ast_free_program(program);
    return true;
}

// Checks that print statements compile into PRINT instructions
static bool test_compiler_compiles_print_statements(void) {
    AstProgram program = parse_source("print(\"alive\")");
    Bytecode bytecode;

    CHECK(program != NULL);

    bytecode = compiler_compile(program);

    CHECK(bytecode != NULL);
    CHECK(bytecode->instruction_count == 2);
    CHECK(bytecode->instructions[0]->op == OP_PRINT);
    CHECK(bytecode->instructions[1]->op == OP_HALT);
    CHECK(bytecode->pool[0]->kind == CONST_STRING);
    CHECK(strcmp(bytecode->pool[0]->as.str_val, "alive") == 0);

    bytecode_destroy(bytecode);
    ast_free_program(program);
    return true;
}

static bool test_compiler_compiles_float_constants(void) {
    AstProgram program = parse_source("let weight = 3.5");
    Bytecode bytecode;

    CHECK(program != NULL);

    bytecode = compiler_compile(program);

    CHECK(bytecode != NULL);
    CHECK(bytecode->instruction_count == 3);
    CHECK(bytecode->instructions[0]->op == OP_STORE_TARGET);
    CHECK(bytecode->instructions[1]->op == OP_STORE_CONST);
    CHECK(bytecode->pool[0]->kind == CONST_FLOAT);
    CHECK(bytecode->pool[0]->as.float_val == 3.5);

    bytecode_destroy(bytecode);
    ast_free_program(program);
    return true;
}

static bool test_compiler_compiles_function_calls(void) {
    AstProgram program =
        parse_source("do { print(\"hello\") } as greet greet()");
    Bytecode bytecode;

    CHECK(program != NULL);

    bytecode = compiler_compile(program);

    CHECK(bytecode != NULL);
    CHECK(bytecode->instruction_count == 5);
    CHECK(bytecode->instructions[0]->op == OP_JUMP);
    CHECK(bytecode->instructions[0]->operand == 3);
    CHECK(bytecode->instructions[1]->op == OP_PRINT);
    CHECK(bytecode->instructions[2]->op == OP_RETURN);
    CHECK(bytecode->instructions[3]->op == OP_CALL);
    CHECK(bytecode->instructions[3]->operand == 1);
    CHECK(bytecode->instructions[4]->op == OP_HALT);

    bytecode_destroy(bytecode);
    ast_free_program(program);
    return true;
}

static bool test_compiler_compiles_function_parameters(void) {
    AstProgram program =
        parse_source("do { lower_b(value) } as show(value) "
                     "let count = 100 show(count)");
    Bytecode bytecode;

    CHECK(program != NULL);

    bytecode = compiler_compile(program);

    CHECK(bytecode != NULL);
    CHECK(bytecode->instruction_count == 10);
    CHECK(bytecode->instructions[0]->op == OP_JUMP);
    CHECK(bytecode->instructions[1]->op == OP_PRINT_LOWER_BOUND);
    CHECK(bytecode->instructions[2]->op == OP_RETURN);
    CHECK(bytecode->instructions[3]->op == OP_STORE_TARGET);
    CHECK(bytecode->instructions[4]->op == OP_STORE_CONST);
    CHECK(bytecode->instructions[5]->op == OP_LOAD);
    CHECK(bytecode->instructions[6]->op == OP_STORE_TARGET);
    CHECK(bytecode->instructions[7]->op == OP_STORE_ACC);
    CHECK(bytecode->instructions[8]->op == OP_CALL);
    CHECK(bytecode->instructions[8]->operand == 1);
    CHECK(bytecode->instructions[9]->op == OP_HALT);

    bytecode_destroy(bytecode);
    ast_free_program(program);
    return true;
}

static bool test_compiler_compiles_bound_builtins(void) {
    AstProgram program =
        parse_source("let count = 100 lower_b(count) upper_b(count)");
    Bytecode bytecode;

    CHECK(program != NULL);

    bytecode = compiler_compile(program);

    CHECK(bytecode != NULL);
    CHECK(bytecode->instruction_count == 5);
    CHECK(bytecode->instructions[0]->op == OP_STORE_TARGET);
    CHECK(bytecode->instructions[1]->op == OP_STORE_CONST);
    CHECK(bytecode->instructions[2]->op == OP_PRINT_LOWER_BOUND);
    CHECK(bytecode->instructions[3]->op == OP_PRINT_UPPER_BOUND);
    CHECK(bytecode->instructions[4]->op == OP_HALT);
    CHECK(strcmp(bytecode->names[0], "count") == 0);

    bytecode_destroy(bytecode);
    ast_free_program(program);
    return true;
}

static bool test_compiler_compiles_ordering_conditions(void) {
    AstProgram less_program =
        parse_source("if (count < 100) { print(\"lt\") }");
    AstProgram less_equal_program =
        parse_source("if (count <= 100) { print(\"lte\") }");
    AstProgram greater_program =
        parse_source("if (count > 100) { print(\"gt\") }");
    AstProgram greater_equal_program =
        parse_source("if (count >= 100) { print(\"gte\") }");
    Bytecode less_bytecode;
    Bytecode less_equal_bytecode;
    Bytecode greater_bytecode;
    Bytecode greater_equal_bytecode;

    CHECK(less_program != NULL);
    CHECK(less_equal_program != NULL);
    CHECK(greater_program != NULL);
    CHECK(greater_equal_program != NULL);

    less_bytecode = compiler_compile(less_program);
    less_equal_bytecode = compiler_compile(less_equal_program);
    greater_bytecode = compiler_compile(greater_program);
    greater_equal_bytecode = compiler_compile(greater_equal_program);

    CHECK(less_bytecode != NULL);
    CHECK(less_equal_bytecode != NULL);
    CHECK(greater_bytecode != NULL);
    CHECK(greater_equal_bytecode != NULL);
    CHECK(less_bytecode->instructions[1]->op == OP_LT);
    CHECK(less_equal_bytecode->instructions[1]->op == OP_LTE);
    CHECK(greater_bytecode->instructions[1]->op == OP_GT);
    CHECK(greater_equal_bytecode->instructions[1]->op == OP_GTE);

    bytecode_destroy(less_bytecode);
    bytecode_destroy(less_equal_bytecode);
    bytecode_destroy(greater_bytecode);
    bytecode_destroy(greater_equal_bytecode);
    ast_free_program(less_program);
    ast_free_program(less_equal_program);
    ast_free_program(greater_program);
    ast_free_program(greater_equal_program);
    return true;
}

// Checks that if statements compile as LOAD, EQ, false jump, body
static bool test_compiler_compiles_if_statements(void) {
    AstProgram program =
        parse_source("if (alive == true) { print(\"alive\") }");
    Bytecode bytecode;

    CHECK(program != NULL);

    bytecode = compiler_compile(program);

    CHECK(bytecode != NULL);
    CHECK(bytecode->instruction_count == 5);
    CHECK(bytecode->instructions[0]->op == OP_LOAD);
    CHECK(bytecode->instructions[1]->op == OP_EQ);
    CHECK(bytecode->instructions[2]->op == OP_JUMP_FALSE);
    CHECK(bytecode->instructions[2]->operand == 4);
    CHECK(bytecode->instructions[3]->op == OP_PRINT);
    CHECK(bytecode->instructions[4]->op == OP_HALT);
    CHECK(strcmp(bytecode->names[0], "alive") == 0);
    CHECK(bytecode->pool[0]->kind == CONST_BOOL);
    CHECK(bytecode->pool[1]->kind == CONST_STRING);

    bytecode_destroy(bytecode);
    ast_free_program(program);
    return true;
}

// Checks that assume statements use condition checks and false jumps
static bool test_compiler_compiles_assume_statements(void) {
    AstProgram program =
        parse_source("assume (key == \"alive\") { print(\"stable\") }");
    Bytecode bytecode;

    CHECK(program != NULL);

    bytecode = compiler_compile(program);

    CHECK(bytecode != NULL);
    CHECK(bytecode->instruction_count == 7);
    CHECK(bytecode->instructions[0]->op == OP_LOAD);
    CHECK(bytecode->instructions[1]->op == OP_EQ);
    CHECK(bytecode->instructions[2]->op == OP_JUMP_FALSE);
    CHECK(bytecode->instructions[2]->operand == 6);
    CHECK(bytecode->instructions[3]->op == OP_ASSUME_BEGIN);
    CHECK(bytecode->instructions[4]->op == OP_PRINT);
    CHECK(bytecode->instructions[5]->op == OP_ASSUME_END);
    CHECK(bytecode->instructions[6]->op == OP_HALT);
    CHECK(strcmp(bytecode->names[0], "key") == 0);
    CHECK(strcmp(bytecode->pool[0]->as.str_val, "alive") == 0);

    bytecode_destroy(bytecode);
    ast_free_program(program);
    return true;
}

// Checks that until statements compile as loop condition, body, back jump
static bool test_compiler_compiles_until_statements(void) {
    AstProgram program =
        parse_source("until (count == 100) { let count = 100 }");
    Bytecode bytecode;

    CHECK(program != NULL);

    bytecode = compiler_compile(program);

    CHECK(bytecode != NULL);
    CHECK(bytecode->instruction_count == 7);
    CHECK(bytecode->instructions[0]->op == OP_LOAD);
    CHECK(bytecode->instructions[1]->op == OP_EQ);
    CHECK(bytecode->instructions[2]->op == OP_JUMP_TRUE);
    CHECK(bytecode->instructions[2]->operand == 6);
    CHECK(bytecode->instructions[3]->op == OP_STORE_TARGET);
    CHECK(bytecode->instructions[4]->op == OP_STORE_CONST);
    CHECK(bytecode->instructions[5]->op == OP_JUMP);
    CHECK(bytecode->instructions[5]->operand == 0);
    CHECK(bytecode->instructions[6]->op == OP_HALT);
    CHECK(strcmp(bytecode->names[0], "count") == 0);
    CHECK(bytecode->pool[0]->kind == CONST_INT);
    CHECK(bytecode->pool[0]->as.int_val == 100);

    bytecode_destroy(bytecode);
    ast_free_program(program);
    return true;
}

// Checks that missing closing braces are reported cleanly
static bool test_parser_reports_unclosed_blocks(void) {
    TokenArray tokens = lexer_tokenise("if (alive == true) { print(\"alive\")");
    struct ParserError error;
    AstProgram program;

    CHECK(tokens != NULL);

    program = parser_parse(tokens, &error);

    CHECK(program == NULL);
    CHECK(error.status == PARSER_ERR_UNEXPECTED_TOKEN);
    CHECK(error.token->type == TOKEN_EOF);
    CHECK(strstr(error.message, "expected }") != NULL);

    token_array_destroy(tokens);
    return true;
}

// Checks that parser_parse handles missing token input defensively
static bool test_parser_reports_null_input(void) {
    struct ParserError error;

    CHECK(parser_parse(NULL, &error) == NULL);
    CHECK(error.status == PARSER_ERR_NULL_INPUT);
    CHECK(strcmp(parser_status_name(error.status), "null input") == 0);

    return true;
}

// Runs frontend tests through the shared pass/fail counter
int main(void) {
    struct TestRunner runner;

    test_runner_init(&runner, "frontend_tests");
    test_runner_run(&runner, "lexer_recognises_keywords_and_literals",
                    test_lexer_recognises_keywords_and_literals);
    test_runner_run(&runner, "lexer_reports_invalid_characters",
                    test_lexer_reports_invalid_characters);
    test_runner_run(&runner, "lexer_recognises_float_literals",
                    test_lexer_recognises_float_literals);
    test_runner_run(&runner, "lexer_recognises_function_keywords",
                    test_lexer_recognises_function_keywords);
    test_runner_run(&runner, "lexer_recognises_comparison_operators",
                    test_lexer_recognises_comparison_operators);
    test_runner_run(&runner, "ast_constructors_build_program_tree",
                    test_ast_constructors_build_program_tree);
    test_runner_run(&runner, "ast_constructors_cover_if_until_and_ints",
                    test_ast_constructors_cover_if_until_and_ints);
    test_runner_run(&runner, "ast_constructors_cover_floats",
                    test_ast_constructors_cover_floats);
    test_runner_run(&runner, "parser_parse_accepts_empty_program",
                    test_parser_parse_accepts_empty_program);
    test_runner_run(&runner, "parser_parse_reports_lexer_errors",
                    test_parser_parse_reports_lexer_errors);
    test_runner_run(&runner, "parser_parse_reports_unexpected_statement_tokens",
                    test_parser_parse_reports_unexpected_statement_tokens);
    test_runner_run(&runner, "parser_parse_variable_decl_and_print",
                    test_parser_parse_variable_decl_and_print);
    test_runner_run(&runner, "parser_parse_control_blocks",
                    test_parser_parse_control_blocks);
    test_runner_run(&runner, "parser_parse_functions_and_builtins",
                    test_parser_parse_functions_and_builtins);
    test_runner_run(&runner, "parser_parse_bool_condition",
                    test_parser_parse_bool_condition);
    test_runner_run(&runner, "parser_parse_int_condition",
                    test_parser_parse_int_condition);
    test_runner_run(&runner, "parser_parse_string_condition",
                    test_parser_parse_string_condition);
    test_runner_run(&runner, "parser_parse_float_condition",
                    test_parser_parse_float_condition);
    test_runner_run(&runner, "parser_parse_ordering_conditions",
                    test_parser_parse_ordering_conditions);
    test_runner_run(&runner, "parser_rejects_assignment_in_condition",
                    test_parser_rejects_assignment_in_condition);
    test_runner_run(&runner, "parser_rejects_identifier_condition_values",
                    test_parser_rejects_identifier_condition_values);
    test_runner_run(&runner, "parser_rejects_nested_function_declarations",
                    test_parser_rejects_nested_function_declarations);
    test_runner_run(&runner, "compiler_compiles_variable_declarations",
                    test_compiler_compiles_variable_declarations);
    test_runner_run(&runner, "compiler_compiles_print_statements",
                    test_compiler_compiles_print_statements);
    test_runner_run(&runner, "compiler_compiles_float_constants",
                    test_compiler_compiles_float_constants);
    test_runner_run(&runner, "compiler_compiles_function_calls",
                    test_compiler_compiles_function_calls);
    test_runner_run(&runner, "compiler_compiles_function_parameters",
                    test_compiler_compiles_function_parameters);
    test_runner_run(&runner, "compiler_compiles_bound_builtins",
                    test_compiler_compiles_bound_builtins);
    test_runner_run(&runner, "compiler_compiles_ordering_conditions",
                    test_compiler_compiles_ordering_conditions);
    test_runner_run(&runner, "compiler_compiles_if_statements",
                    test_compiler_compiles_if_statements);
    test_runner_run(&runner, "compiler_compiles_assume_statements",
                    test_compiler_compiles_assume_statements);
    test_runner_run(&runner, "compiler_compiles_until_statements",
                    test_compiler_compiles_until_statements);
    test_runner_run(&runner, "parser_reports_unclosed_blocks",
                    test_parser_reports_unclosed_blocks);
    test_runner_run(&runner, "parser_reports_null_input",
                    test_parser_reports_null_input);

    return test_runner_finish(&runner);
}
