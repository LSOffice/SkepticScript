#include "parser.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

typedef struct Parser *Parser;

struct Parser {
    TokenArray tokens;
    size_t current;
    ParserError error;
    bool had_error;
    size_t block_depth;
};

// Resets caller-owned error storage before parsing starts
static void parser_clear_error(ParserError error) {
    if (error == NULL) {
        return;
    }

    error->status = PARSER_OK;
    error->token = NULL;
    error->message[0] = '\0';
}

// Returns the current token without consuming it
static Token parser_peek(Parser parser) {
    if (parser == NULL || parser->tokens == NULL ||
        parser->tokens->count == 0) {
        return NULL;
    }

    if (parser->current >= parser->tokens->count) {
        return parser->tokens->items[parser->tokens->count - 1];
    }

    return parser->tokens->items[parser->current];
}

// Records a parser error with token location when available
static void parser_report(Parser parser, ParserStatus status, Token token,
                          const char *detail) {
    if (parser == NULL) {
        return;
    }

    parser->had_error = true;

    if (parser->error == NULL) {
        return;
    }

    parser->error->status = status;
    parser->error->token = token;

    if (token == NULL) {
        snprintf(parser->error->message, sizeof(parser->error->message),
                 "%s", detail);
        return;
    }

    snprintf(parser->error->message, sizeof(parser->error->message),
             "line %zu, column %zu: %s, found %s", token->line,
             token->column, detail, token_type_name(token->type));
}

// Checks whether the current token has the requested type
static bool parser_check(Parser parser, TokenType type) {
    Token token = parser_peek(parser);

    return token != NULL && token->type == type;
}

// Consumes the current token unless the parser is already at EOF
static Token parser_advance(Parser parser) {
    Token token = parser_peek(parser);

    if (!parser_check(parser, TOKEN_EOF) &&
        parser != NULL && parser->current < parser->tokens->count) {
        parser->current++;
    }

    return token;
}

// Returns the most recently consumed token
static Token parser_previous(Parser parser) {
    if (parser == NULL || parser->tokens == NULL || parser->current == 0) {
        return NULL;
    }

    return parser->tokens->items[parser->current - 1];
}

// Consumes the current token only when it matches the requested type
static bool parser_match(Parser parser, TokenType type) {
    if (!parser_check(parser, type)) {
        return false;
    }

    parser_advance(parser);
    return true;
}

// Consumes an expected token or reports a syntax error
static Token parser_consume(Parser parser, TokenType type, const char *detail) {
    Token token = parser_peek(parser);

    if (token != NULL && token->type == TOKEN_ERROR) {
        parser_report(parser, PARSER_ERR_LEXER, token,
                      "lexer produced an invalid token");
        return NULL;
    }

    if (parser_match(parser, type)) {
        return parser_previous(parser);
    }

    parser_report(parser, PARSER_ERR_UNEXPECTED_TOKEN, token, detail);
    return NULL;
}

// Compares a token source slice against a built-in function name
static bool parser_token_text_equals(Token token, const char *expected) {
    size_t length;

    if (token == NULL || expected == NULL) {
        return false;
    }

    length = strlen(expected);
    return token->length == length &&
           strncmp(token->start, expected, length) == 0;
}

// Checks whether the current token can begin a literal
static bool parser_check_literal(Parser parser) {
    return parser_check(parser, TOKEN_TRUE) ||
           parser_check(parser, TOKEN_FALSE) ||
           parser_check(parser, TOKEN_INT_LITERAL) ||
           parser_check(parser, TOKEN_FLOAT_LITERAL) ||
           parser_check(parser, TOKEN_STRING_LITERAL);
}

// Consumes a literal token used in declarations and equality checks
static Token parser_parse_literal_token(Parser parser) {
    Token token = parser_peek(parser);

    if (token != NULL && token->type == TOKEN_ERROR) {
        parser_report(parser, PARSER_ERR_LEXER, token,
                      "lexer produced an invalid token");
        return NULL;
    }

    if (!parser_check_literal(parser)) {
        parser_report(parser, PARSER_ERR_UNEXPECTED_TOKEN, token,
                      "expected literal");
        return NULL;
    }

    return parser_advance(parser);
}

// Builds an AST literal from a consumed literal token
static AstValue parser_value_from_token(Parser parser, Token token) {
    AstValue value = NULL;

    if (token == NULL) {
        return NULL;
    }

    switch (token->type) {
        case TOKEN_TRUE:
            value = ast_value_bool(true);
            break;
        case TOKEN_FALSE:
            value = ast_value_bool(false);
            break;
        case TOKEN_INT_LITERAL:
            value = ast_value_int(token->int_value);
            break;
        case TOKEN_FLOAT_LITERAL:
            value = ast_value_float(token->float_value);
            break;
        case TOKEN_STRING_LITERAL:
            value = ast_value_string(token->start, token->length);
            break;
        default:
            parser_report(parser, PARSER_ERR_UNEXPECTED_TOKEN, token,
                          "expected literal");
            return NULL;
    }

    if (value == NULL) {
        parser_report(parser, PARSER_ERR_OUT_OF_MEMORY, token,
                      "could not allocate AST value");
    }

    return value;
}

// Converts comparison tokens into AST comparison operators
static AstCompareOp parser_compare_op_from_token(Token token) {
    switch (token->type) {
        case TOKEN_LESS:
            return AST_COMPARE_LESS;
        case TOKEN_LESS_EQUAL:
            return AST_COMPARE_LESS_EQUAL;
        case TOKEN_GREATER:
            return AST_COMPARE_GREATER;
        case TOKEN_GREATER_EQUAL:
            return AST_COMPARE_GREATER_EQUAL;
        case TOKEN_EQUAL_EQUAL:
        default:
            return AST_COMPARE_EQUAL;
    }
}

// Parses a comparison operator token
static Token parser_parse_compare_token(Parser parser) {
    Token token = parser_peek(parser);

    if (parser_match(parser, TOKEN_EQUAL_EQUAL) ||
        parser_match(parser, TOKEN_LESS) ||
        parser_match(parser, TOKEN_LESS_EQUAL) ||
        parser_match(parser, TOKEN_GREATER) ||
        parser_match(parser, TOKEN_GREATER_EQUAL)) {
        return parser_previous(parser);
    }

    parser_report(parser, PARSER_ERR_UNEXPECTED_TOKEN, token,
                  "expected comparison operator");
    return NULL;
}

// Parses name op literal conditions into name, operator, and expected value
static bool parser_parse_condition_tokens(Parser parser, Token *name,
                                          Token *operator_token,
                                          Token *value) {
    if (name == NULL || operator_token == NULL || value == NULL) {
        parser_report(parser, PARSER_ERR_NULL_INPUT, parser_peek(parser),
                      "parser condition output was missing");
        return false;
    }

    *name = parser_consume(parser, TOKEN_IDENTIFIER,
                           "expected condition name");
    if (*name == NULL) {
        return false;
    }

    *operator_token = parser_parse_compare_token(parser);
    if (*operator_token == NULL) {
        return false;
    }

    *value = parser_parse_literal_token(parser);
    return *value != NULL;
}

// Builds an AST condition from previously consumed condition tokens
static AstCondition parser_build_condition(Parser parser, Token name,
                                           Token operator_token,
                                           Token value_token) {
    AstValue value = parser_value_from_token(parser, value_token);

    if (value == NULL) {
        return NULL;
    }

    AstCondition condition =
        ast_condition_create_with_op(
            name->start, name->length,
            parser_compare_op_from_token(operator_token), value);

    if (condition == NULL) {
        parser_report(parser, PARSER_ERR_OUT_OF_MEMORY, name,
                      "could not allocate AST condition");
    }

    return condition;
}

// Appends a parsed child statement to a block statement
static bool parser_append_block_statement(Parser parser, AstStmt block,
                                          AstStmt child) {
    bool appended = false;

    switch (block->type) {
        case AST_STMT_IF:
            appended = ast_if_stmt_append(block->as.if_stmt, child);
            break;
        case AST_STMT_ASSUME:
            appended = ast_assume_stmt_append(block->as.assume_stmt, child);
            break;
        case AST_STMT_UNTIL:
            appended = ast_until_stmt_append(block->as.until_stmt, child);
            break;
        case AST_STMT_FUNCTION_DECL:
            appended =
                ast_function_decl_append(block->as.function_decl, child);
            break;
        default:
            parser_report(parser, PARSER_ERR_UNEXPECTED_TOKEN,
                          parser_peek(parser),
                          "expected block statement owner");
            return false;
    }

    if (!appended) {
        ast_free_stmt(child);
        parser_report(parser, PARSER_ERR_OUT_OF_MEMORY, parser_peek(parser),
                      "could not append statement to block");
    }

    return appended;
}

static AstStmt parser_parse_statement(Parser parser);

// Parses a brace-delimited block body into an existing block statement
static bool parser_parse_block(Parser parser, AstStmt block) {
    if (parser_consume(parser, TOKEN_LEFT_BRACE, "expected {") == NULL) {
        return false;
    }

    parser->block_depth++;

    while (!parser_check(parser, TOKEN_RIGHT_BRACE) &&
           !parser_check(parser, TOKEN_EOF)) {
        AstStmt child = parser_parse_statement(parser);

        if (child == NULL) {
            parser->block_depth--;
            return false;
        }

        if (!parser_append_block_statement(parser, block, child)) {
            parser->block_depth--;
            return false;
        }
    }

    parser->block_depth--;
    return parser_consume(parser, TOKEN_RIGHT_BRACE, "expected }") != NULL;
}

// Parses let declarations into variable declaration statements
static AstStmt parser_parse_let_statement(Parser parser) {
    parser_advance(parser);

    Token name =
        parser_consume(parser, TOKEN_IDENTIFIER, "expected variable name");
    if (name == NULL) {
        return NULL;
    }

    if (parser_consume(parser, TOKEN_EQUAL, "expected =") == NULL) {
        return NULL;
    }

    Token literal = parser_parse_literal_token(parser);
    AstValue value = parser_value_from_token(parser, literal);

    if (value == NULL) {
        return NULL;
    }

    AstStmt statement = ast_stmt_variable_decl(
        ast_variable_decl_create(name->start, name->length, value));

    if (statement == NULL) {
        parser_report(parser, PARSER_ERR_OUT_OF_MEMORY, name,
                      "could not allocate variable declaration");
    }

    return statement;
}

// Parses print calls that contain a single string literal
static AstStmt parser_parse_print_statement(Parser parser) {
    parser_advance(parser);

    if (parser_consume(parser, TOKEN_LEFT_PAREN, "expected (") == NULL) {
        return NULL;
    }

    Token message =
        parser_consume(parser, TOKEN_STRING_LITERAL, "expected string literal");
    if (message == NULL) {
        return NULL;
    }

    if (parser_consume(parser, TOKEN_RIGHT_PAREN, "expected )") == NULL) {
        return NULL;
    }

    AstStmt statement =
        ast_stmt_print(ast_print_stmt_create(message->start,
                                             message->length));

    if (statement == NULL) {
        parser_report(parser, PARSER_ERR_OUT_OF_MEMORY, message,
                      "could not allocate print statement");
    }

    return statement;
}

// Parses do { ... } as name top-level function declarations
static AstStmt parser_parse_function_decl(Parser parser) {
    Token keyword = parser_advance(parser);
    AstFunctionDecl function_decl;
    AstStmt statement;
    Token name;

    if (parser->block_depth > 0) {
        parser_report(parser, PARSER_ERR_UNEXPECTED_TOKEN, keyword,
                      "function declarations must be top-level");
        return NULL;
    }

    function_decl = ast_function_decl_create(NULL, 0);
    statement = ast_stmt_function_decl(function_decl);

    if (statement == NULL) {
        parser_report(parser, PARSER_ERR_OUT_OF_MEMORY, keyword,
                      "could not allocate function declaration");
        return NULL;
    }

    if (!parser_parse_block(parser, statement)) {
        ast_free_stmt(statement);
        return NULL;
    }

    if (parser_consume(parser, TOKEN_AS, "expected as") == NULL) {
        ast_free_stmt(statement);
        return NULL;
    }

    name = parser_consume(parser, TOKEN_IDENTIFIER,
                          "expected function name");
    if (name == NULL) {
        ast_free_stmt(statement);
        return NULL;
    }

    function_decl->name_start = name->start;
    function_decl->name_length = name->length;

    if (parser_match(parser, TOKEN_LEFT_PAREN)) {
        if (!parser_check(parser, TOKEN_RIGHT_PAREN)) {
            do {
                Token param =
                    parser_consume(parser, TOKEN_IDENTIFIER,
                                   "expected parameter name");
                if (param == NULL) {
                    ast_free_stmt(statement);
                    return NULL;
                }

                if (!ast_function_decl_append_param(function_decl,
                                                    param->start,
                                                    param->length)) {
                    parser_report(parser, PARSER_ERR_OUT_OF_MEMORY, param,
                                  "could not append function parameter");
                    ast_free_stmt(statement);
                    return NULL;
                }
            } while (parser_match(parser, TOKEN_COMMA));
        }

        if (parser_consume(parser, TOKEN_RIGHT_PAREN, "expected )") == NULL) {
            ast_free_stmt(statement);
            return NULL;
        }
    }

    return statement;
}

// Parses lower_b(name) and upper_b(name) builtin statements
static AstStmt parser_parse_bound_call(Parser parser, Token callee,
                                       AstBoundKind kind) {
    Token name;
    AstStmt statement;

    if (parser_consume(parser, TOKEN_LEFT_PAREN, "expected (") == NULL) {
        return NULL;
    }

    name = parser_consume(parser, TOKEN_IDENTIFIER,
                          "expected variable name");
    if (name == NULL) {
        return NULL;
    }

    if (parser_consume(parser, TOKEN_RIGHT_PAREN, "expected )") == NULL) {
        return NULL;
    }

    statement =
        ast_stmt_bound_call(ast_bound_call_create(kind, name->start,
                                                  name->length));
    if (statement == NULL) {
        parser_report(parser, PARSER_ERR_OUT_OF_MEMORY, callee,
                      "could not allocate builtin call");
    }

    return statement;
}

// Parses function_name() statements and known builtin calls
static AstStmt parser_parse_identifier_statement(Parser parser) {
    Token callee = parser_advance(parser);
    AstFunctionCall function_call;
    AstStmt statement;

    if (parser_token_text_equals(callee, "lower_b")) {
        return parser_parse_bound_call(parser, callee, AST_BOUND_LOWER);
    }

    if (parser_token_text_equals(callee, "upper_b")) {
        return parser_parse_bound_call(parser, callee, AST_BOUND_UPPER);
    }

    if (parser_consume(parser, TOKEN_LEFT_PAREN, "expected (") == NULL) {
        return NULL;
    }

    function_call = ast_function_call_create(callee->start, callee->length);
    statement = ast_stmt_function_call(function_call);
    if (statement == NULL) {
        parser_report(parser, PARSER_ERR_OUT_OF_MEMORY, callee,
                      "could not allocate function call");
        return NULL;
    }

    if (!parser_check(parser, TOKEN_RIGHT_PAREN)) {
        do {
            Token arg =
                parser_consume(parser, TOKEN_IDENTIFIER,
                               "expected argument name");
            if (arg == NULL) {
                ast_free_stmt(statement);
                return NULL;
            }

            if (!ast_function_call_append_arg(function_call, arg->start,
                                              arg->length)) {
                parser_report(parser, PARSER_ERR_OUT_OF_MEMORY, arg,
                              "could not append function argument");
                ast_free_stmt(statement);
                return NULL;
            }
        } while (parser_match(parser, TOKEN_COMMA));
    }

    if (parser_consume(parser, TOKEN_RIGHT_PAREN, "expected )") == NULL) {
        ast_free_stmt(statement);
        return NULL;
    }

    return statement;
}

// Parses if, assume, and until block statements
static AstStmt parser_parse_control_statement(Parser parser) {
    Token keyword = parser_advance(parser);
    Token condition_name;
    Token condition_operator;
    Token expected_value;

    if (parser_consume(parser, TOKEN_LEFT_PAREN, "expected (") == NULL) {
        return NULL;
    }

    if (!parser_parse_condition_tokens(parser, &condition_name,
                                       &condition_operator,
                                       &expected_value)) {
        return NULL;
    }

    if (parser_consume(parser, TOKEN_RIGHT_PAREN, "expected )") == NULL) {
        return NULL;
    }

    AstCondition condition =
        parser_build_condition(parser, condition_name, condition_operator,
                               expected_value);
    if (condition == NULL) {
        return NULL;
    }

    AstStmt statement = NULL;

    switch (keyword->type) {
        case TOKEN_IF:
            statement = ast_stmt_if(ast_if_stmt_create(condition));
            break;
        case TOKEN_ASSUME:
            statement = ast_stmt_assume(ast_assume_stmt_create(condition));
            break;
        case TOKEN_UNTIL:
            statement = ast_stmt_until(ast_until_stmt_create(condition));
            break;
        default:
            parser_report(parser, PARSER_ERR_UNEXPECTED_TOKEN, keyword,
                          "expected block statement");
            return NULL;
    }

    if (statement == NULL) {
        parser_report(parser, PARSER_ERR_OUT_OF_MEMORY, keyword,
                      "could not allocate block statement");
        return NULL;
    }

    if (!parser_parse_block(parser, statement)) {
        ast_free_stmt(statement);
        return NULL;
    }

    return statement;
}

// Dispatches statement parsing by leading keyword
static AstStmt parser_parse_statement(Parser parser) {
    Token token = parser_peek(parser);

    if (token != NULL && token->type == TOKEN_ERROR) {
        parser_report(parser, PARSER_ERR_LEXER, token,
                      "lexer produced an invalid token");
        return NULL;
    }

    if (parser_check(parser, TOKEN_LET)) {
        return parser_parse_let_statement(parser);
    }

    if (parser_check(parser, TOKEN_PRINT)) {
        return parser_parse_print_statement(parser);
    }

    if (parser_check(parser, TOKEN_DO)) {
        return parser_parse_function_decl(parser);
    }

    if (parser_check(parser, TOKEN_IDENTIFIER)) {
        return parser_parse_identifier_statement(parser);
    }

    if (parser_check(parser, TOKEN_IF) ||
        parser_check(parser, TOKEN_ASSUME) ||
        parser_check(parser, TOKEN_UNTIL)) {
        return parser_parse_control_statement(parser);
    }

    parser_report(parser, PARSER_ERR_UNEXPECTED_TOKEN, token,
                  "expected statement");
    return NULL;
}

// Parses the top-level statement list until EOF
static AstProgram parser_parse_program(Parser parser) {
    AstProgram program = ast_program_create();

    if (program == NULL) {
        parser_report(parser, PARSER_ERR_OUT_OF_MEMORY, parser_peek(parser),
                      "could not allocate AST program");
        return NULL;
    }

    while (!parser_check(parser, TOKEN_EOF)) {
        AstStmt statement = parser_parse_statement(parser);

        if (statement == NULL) {
            ast_free_program(program);
            return NULL;
        }

        if (!ast_program_append(program, statement)) {
            parser_report(parser, PARSER_ERR_OUT_OF_MEMORY,
                          parser_peek(parser),
                          "could not append statement to AST program");
            ast_free_program(program);
            return NULL;
        }
    }

    parser_match(parser, TOKEN_EOF);
    return program;
}

AstProgram parser_parse(TokenArray tokens, ParserError error) {
    parser_clear_error(error);

    if (tokens == NULL || tokens->count == 0) {
        if (error != NULL) {
            error->status = PARSER_ERR_NULL_INPUT;
            snprintf(error->message, sizeof(error->message),
                     "%s", "parser received no tokens");
        }

        return NULL;
    }

    struct Parser parser = {
        .tokens = tokens,
        .current = 0,
        .error = error,
        .had_error = false,
        .block_depth = 0
    };

    AstProgram program = parser_parse_program(&parser);

    if (parser.had_error) {
        return NULL;
    }

    return program;
}

const char *parser_status_name(ParserStatus status) {
    switch (status) {
        case PARSER_OK:
            return "ok";
        case PARSER_ERR_NULL_INPUT:
            return "null input";
        case PARSER_ERR_LEXER:
            return "lexer error";
        case PARSER_ERR_UNEXPECTED_TOKEN:
            return "unexpected token";
        case PARSER_ERR_OUT_OF_MEMORY:
            return "out of memory";
    }

    return "unknown parser status";
}
