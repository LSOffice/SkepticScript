#include "lexer.h"

#include <ctype.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/*
 * The lexer walks through the source buffer one character at a time
 * It skips whitespace, groups characters into tokens, and stores token text as
 * slices pointing back into the original source
 */


typedef struct Lexer *Lexer;

struct Lexer {
    const char *start;
    const char *current;
    size_t line;
    size_t column;
    size_t token_line;
    size_t token_column;
};

// Stops scanning when the current pointer reaches the string terminator
static bool is_at_end(Lexer lexer) {
    return *lexer->current == '\0';
}

// Consumes one character and keeps source position tracking in sync
static char advance(Lexer lexer) {
    char current = *lexer->current++;

    if (current == '\n') {
        lexer->line++;
        lexer->column = 1;
    } else {
        lexer->column++;
    }

    return current;
}

// Reads the current character without consuming it
static char peek(Lexer lexer) {
    return *lexer->current;
}

// Consumes an expected character when a two-character token is possible
static bool match(Lexer lexer, char expected) {
    if (is_at_end(lexer) || *lexer->current != expected) {
        return false;
    }

    advance(lexer);
    return true;
}

// Ignores whitespace while still updating line and column positions
static void skip_whitespace(Lexer lexer) {
    for (;;) {
        char current = peek(lexer);

        if (current == ' ' || current == '\r' || current == '\t' ||
            current == '\n') {
            advance(lexer);
            continue;
        }

        return;
    }
}

// Allocates a token using the current source slice
static Token make_token(Lexer lexer, TokenType type) {
    Token token = malloc(sizeof(*token));

    if (token == NULL) {
        return NULL;
    }

    token->type = type;
    token->start = lexer->start;
    token->length = (size_t)(lexer->current - lexer->start);
    token->line = lexer->token_line;
    token->column = lexer->token_column;
    token->int_value = 0;

    return token;
}

// Reports invalid source using the same position data as normal tokens
static Token make_error_token(Lexer lexer) {
    return make_token(lexer, TOKEN_ERROR);
}

// Appends a token and grows the backing array when needed
static bool token_array_push(TokenArray tokens, Token token) {
    if (token == NULL) {
        return false;
    }

    if (tokens->count == tokens->capacity) {
        size_t new_capacity = tokens->capacity < 8 ? 8 : tokens->capacity * 2;
        Token *new_items = realloc(tokens->items, new_capacity * sizeof(*new_items));

        if (new_items == NULL) {
            return false;
        }

        tokens->items = new_items;
        tokens->capacity = new_capacity;
    }

    tokens->items[tokens->count++] = token;
    return true;
}

// Identifiers may start with letters or underscores
static bool is_identifier_start(char current) {
    return isalpha((unsigned char)current) || current == '_';
}

// Identifier tails may also contain digits
static bool is_identifier_part(char current) {
    return isalnum((unsigned char)current) || current == '_';
}

// Distinguishes reserved words from ordinary identifiers
static TokenType keyword_type(const char *start, size_t length) {
    if (length == 2 && strncmp(start, "if", length) == 0) {
        return TOKEN_IF;
    }
    if (length == 2 && strncmp(start, "as", length) == 0) {
        return TOKEN_AS;
    }
    if (length == 2 && strncmp(start, "do", length) == 0) {
        return TOKEN_DO;
    }
    if (length == 3 && strncmp(start, "let", length) == 0) {
        return TOKEN_LET;
    }
    if (length == 4 && strncmp(start, "true", length) == 0) {
        return TOKEN_TRUE;
    }
    if (length == 5 && strncmp(start, "false", length) == 0) {
        return TOKEN_FALSE;
    }
    if (length == 5 && strncmp(start, "print", length) == 0) {
        return TOKEN_PRINT;
    }
    if (length == 5 && strncmp(start, "until", length) == 0) {
        return TOKEN_UNTIL;
    }
    if (length == 6 && strncmp(start, "assume", length) == 0) {
        return TOKEN_ASSUME;
    }

    return TOKEN_IDENTIFIER;
}

// Scans an identifier and upgrades it to a keyword token when needed
static Token identifier(Lexer lexer) {
    while (is_identifier_part(peek(lexer))) {
        advance(lexer);
    }

    size_t length = (size_t)(lexer->current - lexer->start);
    return make_token(lexer, keyword_type(lexer->start, length));
}

// Scans a whole-number or decimal-point number literal
static Token number(Lexer lexer) {
    int64_t value = lexer->start[0] - '0';

    while (isdigit((unsigned char)peek(lexer))) {
        value = value * 10 + (advance(lexer) - '0');
    }

    if (peek(lexer) == '.') {
        double divisor = 10.0;
        double float_value = (double)value;

        advance(lexer);

        if (!isdigit((unsigned char)peek(lexer))) {
            return make_error_token(lexer);
        }

        while (isdigit((unsigned char)peek(lexer))) {
            float_value += (double)(advance(lexer) - '0') / divisor;
            divisor *= 10.0;
        }

        Token token = make_token(lexer, TOKEN_FLOAT_LITERAL);

        if (token != NULL) {
            token->float_value = float_value;
        }

        return token;
    }

    Token token = make_token(lexer, TOKEN_INT_LITERAL);

    if (token != NULL) {
        token->int_value = value;
    }

    return token;
}

// Scans a quoted string and stores only the content between the quotes
static Token string(Lexer lexer) {
    while (!is_at_end(lexer) && peek(lexer) != '"') {
        advance(lexer);
    }

    if (is_at_end(lexer)) {
        return make_error_token(lexer);
    }

    advance(lexer);

    Token token = make_token(lexer, TOKEN_STRING_LITERAL);

    if (token != NULL) {
        token->start++;
        token->length -= 2;
    }

    return token;
}

// Produces the next token from the current scanner position
static Token next_token(Lexer lexer) {
    skip_whitespace(lexer);

    lexer->start = lexer->current;
    lexer->token_line = lexer->line;
    lexer->token_column = lexer->column;

    if (is_at_end(lexer)) {
        return make_token(lexer, TOKEN_EOF);
    }

    char current = advance(lexer);

    if (is_identifier_start(current)) {
        return identifier(lexer);
    }

    if (isdigit((unsigned char)current)) {
        return number(lexer);
    }

    switch (current) {
        case '"':
            return string(lexer);
        case '(':
            return make_token(lexer, TOKEN_LEFT_PAREN);
        case ')':
            return make_token(lexer, TOKEN_RIGHT_PAREN);
        case '{':
            return make_token(lexer, TOKEN_LEFT_BRACE);
        case '}':
            return make_token(lexer, TOKEN_RIGHT_BRACE);
        case ',':
            return make_token(lexer, TOKEN_COMMA);
        case '=':
            return make_token(lexer,
                              match(lexer, '=') ? TOKEN_EQUAL_EQUAL
                                                : TOKEN_EQUAL);
        case '<':
            return make_token(lexer,
                              match(lexer, '=') ? TOKEN_LESS_EQUAL
                                                : TOKEN_LESS);
        case '>':
            return make_token(lexer,
                              match(lexer, '=') ? TOKEN_GREATER_EQUAL
                                                : TOKEN_GREATER);
        default:
            return make_error_token(lexer);
    }
}

TokenArray lexer_tokenise(const char *source) {
    if (source == NULL) {
        return NULL;
    }

    struct Lexer lexer = {
        .start = source,
        .current = source,
        .line = 1,
        .column = 1,
        .token_line = 1,
        .token_column = 1
    };

    TokenArray tokens = calloc(1, sizeof(*tokens));

    if (tokens == NULL) {
        return NULL;
    }

    for (;;) {
        Token token = next_token(&lexer);

        if (!token_array_push(tokens, token)) {
            free(token);
            token_array_destroy(tokens);
            return NULL;
        }

        if (token->type == TOKEN_EOF || token->type == TOKEN_ERROR) {
            break;
        }
    }

    return tokens;
}

void token_array_destroy(TokenArray tokens) {
    if (tokens == NULL) {
        return;
    }

    for (size_t i = 0; i < tokens->count; i++) {
        free(tokens->items[i]);
    }

    free(tokens->items);
    free(tokens);
}

const char *token_type_name(TokenType type) {
    switch (type) {
        case TOKEN_EOF:
            return "end of file";
        case TOKEN_ERROR:
            return "error";
        case TOKEN_IDENTIFIER:
            return "identifier";
        case TOKEN_INT_LITERAL:
            return "integer literal";
        case TOKEN_FLOAT_LITERAL:
            return "float literal";
        case TOKEN_STRING_LITERAL:
            return "string literal";
        case TOKEN_TRUE:
            return "true";
        case TOKEN_FALSE:
            return "false";
        case TOKEN_LET:
            return "let";
        case TOKEN_IF:
            return "if";
        case TOKEN_ASSUME:
            return "assume";
        case TOKEN_UNTIL:
            return "until";
        case TOKEN_DO:
            return "do";
        case TOKEN_AS:
            return "as";
        case TOKEN_PRINT:
            return "print";
        case TOKEN_LEFT_PAREN:
            return "left parenthesis";
        case TOKEN_RIGHT_PAREN:
            return "right parenthesis";
        case TOKEN_LEFT_BRACE:
            return "left brace";
        case TOKEN_RIGHT_BRACE:
            return "right brace";
        case TOKEN_COMMA:
            return "comma";
        case TOKEN_EQUAL:
            return "equal";
        case TOKEN_EQUAL_EQUAL:
            return "equal equal";
        case TOKEN_LESS:
            return "less";
        case TOKEN_LESS_EQUAL:
            return "less equal";
        case TOKEN_GREATER:
            return "greater";
        case TOKEN_GREATER_EQUAL:
            return "greater equal";
    }

    return "unknown token";
}
