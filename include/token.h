#ifndef E_TOKEN_H
#define E_TOKEN_H

#include <stddef.h>
#include <stdint.h>

// Token kinds emitted by the lexer and consumed by the parser
typedef enum {
    TOKEN_EOF,
    TOKEN_ERROR,

    TOKEN_IDENTIFIER,
    TOKEN_INT_LITERAL,
    TOKEN_FLOAT_LITERAL,
    TOKEN_STRING_LITERAL,

    TOKEN_TRUE,
    TOKEN_FALSE,

    TOKEN_LET,
    TOKEN_IF,
    TOKEN_ASSUME,
    TOKEN_UNTIL,
    TOKEN_DO,
    TOKEN_AS,
    TOKEN_PRINT,

    TOKEN_LEFT_PAREN,
    TOKEN_RIGHT_PAREN,
    TOKEN_LEFT_BRACE,
    TOKEN_RIGHT_BRACE,

    TOKEN_COMMA,
    TOKEN_EQUAL,
    TOKEN_EQUAL_EQUAL,
    TOKEN_LESS,
    TOKEN_LESS_EQUAL,
    TOKEN_GREATER,
    TOKEN_GREATER_EQUAL
} TokenType;

typedef struct Token *Token;

// Points into the original source buffer instead of copying token text
struct Token {
    TokenType type;
    const char *start;
    size_t length;
    size_t line;
    size_t column;
    int64_t int_value;
    double float_value;
};

typedef struct TokenArray *TokenArray;

// Growable token list produced from one source file
struct TokenArray {
    Token *items;
    size_t count;
    size_t capacity;
};

// Converts token types into stable names for diagnostics and tests
const char *token_type_name(TokenType type);

#endif
