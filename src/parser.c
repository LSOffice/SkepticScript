#include "parser.h"

#include <stdbool.h>
#include <stdio.h>

typedef struct Parser *Parser;

struct Parser {
    TokenArray tokens;
    size_t current;
    ParserError error;
    bool had_error;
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

// Consumes the current token only when it matches the requested type
static bool parser_match(Parser parser, TokenType type) {
    if (!parser_check(parser, type)) {
        return false;
    }

    parser_advance(parser);
    return true;
}

// Dispatches statement parsing once statement grammars are implemented
static AstStmt parser_parse_statement(Parser parser) {
    Token token = parser_peek(parser);

    if (token != NULL && token->type == TOKEN_ERROR) {
        parser_report(parser, PARSER_ERR_LEXER, token,
                      "lexer produced an invalid token");
        return NULL;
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
        .had_error = false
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
