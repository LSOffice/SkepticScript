#include "ast.h"
#include "lexer.h"

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static bool token_text_equals(Token token, const char *expected) {
    size_t length = strlen(expected);

    return token != NULL && token->length == length &&
           strncmp(token->start, expected, length) == 0;
}

static void test_lexer_recognises_keywords_and_literals(void) {
    const char *source =
        "let alive = true\n"
        "if (alive == false) { print(\"dead\") }\n"
        "assume (alive == true) { print(\"alive\") }\n"
        "until (count == 100) { let count = 100 }\n";
    TokenArray tokens = lexer_tokenise(source);

    assert(tokens != NULL);
    assert(tokens->count == 41);

    assert(tokens->items[0]->type == TOKEN_LET);
    assert(tokens->items[1]->type == TOKEN_IDENTIFIER);
    assert(token_text_equals(tokens->items[1], "alive"));
    assert(tokens->items[2]->type == TOKEN_EQUAL);
    assert(tokens->items[3]->type == TOKEN_TRUE);

    assert(tokens->items[4]->type == TOKEN_IF);
    assert(tokens->items[5]->type == TOKEN_LEFT_PAREN);
    assert(tokens->items[7]->type == TOKEN_EQUAL_EQUAL);
    assert(tokens->items[8]->type == TOKEN_FALSE);
    assert(tokens->items[10]->type == TOKEN_LEFT_BRACE);
    assert(tokens->items[11]->type == TOKEN_PRINT);
    assert(tokens->items[13]->type == TOKEN_STRING_LITERAL);
    assert(token_text_equals(tokens->items[13], "dead"));

    assert(tokens->items[16]->type == TOKEN_ASSUME);
    assert(tokens->items[32]->type == TOKEN_INT_LITERAL);
    assert(tokens->items[32]->int_value == 100);
    assert(tokens->items[38]->type == TOKEN_INT_LITERAL);
    assert(tokens->items[38]->int_value == 100);
    assert(tokens->items[40]->type == TOKEN_EOF);

    token_array_destroy(tokens);
}

static void test_lexer_reports_invalid_characters(void) {
    TokenArray tokens = lexer_tokenise("@");

    assert(tokens != NULL);
    assert(tokens->count == 1);
    assert(tokens->items[0]->type == TOKEN_ERROR);

    token_array_destroy(tokens);
}

static void test_ast_constructors_build_program_tree(void) {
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

    assert(program != NULL);
    assert(variable_stmt != NULL);
    assert(assume_stmt != NULL);
    assert(print_stmt != NULL);
    assert(assume_wrapper != NULL);

    assert(ast_assume_stmt_append(assume_stmt, print_stmt));
    assert(ast_program_append(program, variable_stmt));
    assert(ast_program_append(program, assume_wrapper));

    assert(program->count == 2);
    assert(program->statements[0]->type == AST_STMT_VARIABLE_DECL);
    assert(program->statements[1]->type == AST_STMT_ASSUME);
    assert(assume_stmt->body_count == 1);
    assert(assume_stmt->body[0]->type == AST_STMT_PRINT);

    ast_free_program(program);
}

static void test_ast_constructors_cover_if_until_and_ints(void) {
    AstProgram program = ast_program_create();
    AstCondition if_condition =
        ast_condition_create("count", strlen("count"), ast_value_int(100));
    AstCondition until_condition =
        ast_condition_create("count", strlen("count"), ast_value_int(100));
    AstIfStmt if_stmt = ast_if_stmt_create(if_condition);
    AstUntilStmt until_stmt = ast_until_stmt_create(until_condition);
    AstStmt if_wrapper = ast_stmt_if(if_stmt);
    AstStmt until_wrapper = ast_stmt_until(until_stmt);

    assert(program != NULL);
    assert(if_stmt != NULL);
    assert(until_stmt != NULL);
    assert(if_wrapper != NULL);
    assert(until_wrapper != NULL);

    assert(ast_if_stmt_append(
        if_stmt, ast_stmt_print(ast_print_stmt_create("count", 5))));
    assert(ast_until_stmt_append(
        until_stmt,
        ast_stmt_variable_decl(ast_variable_decl_create(
            "count", 5, ast_value_int(100)))));
    assert(ast_program_append(program, if_wrapper));
    assert(ast_program_append(program, until_wrapper));

    assert(program->count == 2);
    assert(if_stmt->body_count == 1);
    assert(until_stmt->body_count == 1);

    ast_free_program(program);
}

int main(void) {
    test_lexer_recognises_keywords_and_literals();
    test_lexer_reports_invalid_characters();
    test_ast_constructors_build_program_tree();
    test_ast_constructors_cover_if_until_and_ints();

    puts("frontend_tests: ok");
    return 0;
}
