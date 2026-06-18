#ifndef E_PARSER_H
#define E_PARSER_H

#include "ast.h"
#include "token.h"

#include <stddef.h>

// Parser result codes used by parser_parse and parser diagnostics
typedef enum {
    PARSER_OK,
    PARSER_ERR_NULL_INPUT,
    PARSER_ERR_LEXER,
    PARSER_ERR_UNEXPECTED_TOKEN,
    PARSER_ERR_OUT_OF_MEMORY
} ParserStatus;

typedef struct ParserError *ParserError;

// Stores the first parser error with source position and a short message
struct ParserError {
    ParserStatus status;
    Token token;
    char message[128];
};

// Parses a token array into an AST program and records the first error
AstProgram parser_parse(TokenArray tokens, ParserError error);

// Converts parser status values into stable diagnostic names
const char *parser_status_name(ParserStatus status);

#endif
