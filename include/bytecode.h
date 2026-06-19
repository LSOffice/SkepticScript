#ifndef SKEPTICSCRIPT_BYTECODE_H
#define SKEPTICSCRIPT_BYTECODE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Bytecode operations consumed by the VM
typedef enum {
    OP_LOAD,
    OP_STORE_TARGET,
    OP_STORE_CONST,
    OP_STORE_ACC,
    OP_EQ,
    OP_LT,
    OP_LTE,
    OP_GT,
    OP_GTE,
    OP_JUMP_FALSE,
    OP_JUMP_TRUE,
    OP_JUMP,
    OP_CALL,
    OP_RETURN,
    OP_ASSUME_BEGIN,
    OP_ASSUME_END,
    OP_PRINT_LOWER_BOUND,
    OP_PRINT_UPPER_BOUND,
    OP_PRINT,
    OP_HALT
} OpCode;

// Constant pool entry kinds used by bytecode operands
typedef enum {
    CONST_BOOL,
    CONST_INT,
    CONST_FLOAT,
    CONST_STRING
} ConstantKind;

typedef struct Instruction *Instruction;
typedef struct Constant *Constant;
typedef struct Bytecode *Bytecode;

// Represents one VM instruction and its integer operand
struct Instruction {
    OpCode op;
    int operand;
};

// Represents one bool, integer, or string constant
struct Constant {
    ConstantKind kind;
    union {
        bool bool_val;
        int64_t int_val;
        double float_val;
        char *str_val;
    } as;
};

// Owns emitted instructions, constants, and variable names
struct Bytecode {
    Instruction *instructions;
    size_t instruction_count;
    size_t instruction_capacity;
    Constant *pool;
    size_t pool_count;
    size_t pool_capacity;
    char **names;
    size_t name_count;
    size_t name_capacity;
};

// Allocates an empty bytecode object
Bytecode bytecode_create(void);

// Frees bytecode instructions, constants, names, and the bytecode object
void bytecode_destroy(Bytecode bytecode);

#endif
