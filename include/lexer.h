#ifndef E_LEXER_H
#define E_LEXER_H

#include "token.h"

TokenArray lexer_tokenise(const char *source);
void token_array_destroy(TokenArray tokens);

#endif
