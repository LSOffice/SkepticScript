#ifndef E_LEXER_H
#define E_LEXER_H

#include "token.h"

// Converts a source buffer into a growable list of tokens
TokenArray lexer_tokenise(const char *source);

// Frees the token list and every token owned by it
void token_array_destroy(TokenArray tokens);

#endif
