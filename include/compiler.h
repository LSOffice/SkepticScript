#ifndef SKEPTICSCRIPT_COMPILER_H
#define SKEPTICSCRIPT_COMPILER_H

#include "ast.h"
#include "bytecode.h"

// Compiles an AST program into VM bytecode
Bytecode compiler_compile(AstProgram program);

#endif
