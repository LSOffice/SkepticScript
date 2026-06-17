#ifndef E_TOKEN_H
#define E_TOKEN_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    TOKEN_EOF,
    TOKEN_ERROR,

    TOKEN_IDENTIFIER,
    TOKEN_INT_LITERAL,
    TOKEN_STRING_LITERAL,

    TOKEN_TRUE,
    TOKEN_FALSE,

    TOKEN_LET,
    TOKEN_IF,
    TOKEN_ASSUME,
    TOKEN_UNTIL,
    TOKEN_PRINT,

    TOKEN_LEFT_PAREN,
    TOKEN_RIGHT_PAREN,
    TOKEN_LEFT_BRACE,
    TOKEN_RIGHT_BRACE,

    TOKEN_EQUAL,
    TOKEN_EQUAL_EQUAL
} TokenType;

typedef struct {
    TokenType type;
    const char *start;
    size_t length;
    size_t line;
    size_t column;
    int64_t int_value;
} Token;

typedef struct {
    Token *items;
    size_t count;
    size_t capacity;
} TokenArray;

const char *token_type_name(TokenType type);

#endif
