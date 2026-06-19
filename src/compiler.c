#include "compiler.h"

#include <stdlib.h>
#include <string.h>

typedef struct Compiler *Compiler;

struct Compiler {
    Bytecode bytecode;
    char **function_names;
    size_t *function_addresses;
    AstFunctionDecl *function_decls;
    size_t function_count;
    size_t function_name_capacity;
    size_t function_address_capacity;
    size_t function_decl_capacity;
    bool had_error;
};

static bool compiler_compile_statement(Compiler compiler, AstStmt statement);

// Copies an AST source slice into a null-terminated bytecode string
static char *compiler_copy_slice(const char *start, size_t length) {
    char *copy;

    if (start == NULL) {
        return NULL;
    }

    copy = malloc(length + 1);
    if (copy == NULL) {
        return NULL;
    }

    memcpy(copy, start, length);
    copy[length] = '\0';

    return copy;
}

// Grows a pointer array to hold at least one more item
static bool compiler_grow_array(void ***items, size_t *capacity,
                                size_t item_count) {
    size_t new_capacity;
    void **new_items;

    if (items == NULL || capacity == NULL) {
        return false;
    }

    if (item_count < *capacity) {
        return true;
    }

    new_capacity = *capacity < 8 ? 8 : *capacity * 2;
    new_items = realloc(*items, new_capacity * sizeof(*new_items));
    if (new_items == NULL) {
        return false;
    }

    *items = new_items;
    *capacity = new_capacity;
    return true;
}

// Grows a size_t array to hold at least one more item
static bool compiler_grow_size_array(size_t **items, size_t *capacity,
                                     size_t item_count) {
    size_t new_capacity;
    size_t *new_items;

    if (items == NULL || capacity == NULL) {
        return false;
    }

    if (item_count < *capacity) {
        return true;
    }

    new_capacity = *capacity < 8 ? 8 : *capacity * 2;
    new_items = realloc(*items, new_capacity * sizeof(*new_items));
    if (new_items == NULL) {
        return false;
    }

    *items = new_items;
    *capacity = new_capacity;
    return true;
}

// Finds a registered function by source-slice name
static int compiler_find_function(Compiler compiler, const char *start,
                                  size_t length) {
    if (compiler == NULL || start == NULL) {
        return -1;
    }

    for (size_t i = 0; i < compiler->function_count; i++) {
        if (strlen(compiler->function_names[i]) == length &&
            strncmp(compiler->function_names[i], start, length) == 0) {
            return (int)i;
        }
    }

    return -1;
}

// Registers a top-level function name before bodies are compiled
static bool compiler_register_function(Compiler compiler,
                                       AstFunctionDecl function_decl) {
    char *name;

    if (compiler == NULL || function_decl == NULL ||
        function_decl->name_start == NULL) {
        return false;
    }

    if (compiler_find_function(compiler, function_decl->name_start,
                               function_decl->name_length) >= 0) {
        compiler->had_error = true;
        return false;
    }

    if (!compiler_grow_array((void ***)&compiler->function_names,
                             &compiler->function_name_capacity,
                             compiler->function_count) ||
        !compiler_grow_size_array(&compiler->function_addresses,
                                  &compiler->function_address_capacity,
                                  compiler->function_count) ||
        !compiler_grow_array((void ***)&compiler->function_decls,
                             &compiler->function_decl_capacity,
                             compiler->function_count)) {
        compiler->had_error = true;
        return false;
    }

    name = compiler_copy_slice(function_decl->name_start,
                               function_decl->name_length);
    if (name == NULL) {
        compiler->had_error = true;
        return false;
    }

    compiler->function_names[compiler->function_count] = name;
    compiler->function_addresses[compiler->function_count] = 0;
    compiler->function_decls[compiler->function_count] = function_decl;
    compiler->function_count++;
    return true;
}

// Frees the compiler-owned function name table
static void compiler_free_functions(Compiler compiler) {
    if (compiler == NULL) {
        return;
    }

    for (size_t i = 0; i < compiler->function_count; i++) {
        free(compiler->function_names[i]);
    }

    free(compiler->function_names);
    free(compiler->function_addresses);
    free(compiler->function_decls);
}

// Emits one instruction and returns its bytecode index
static size_t compiler_emit(Compiler compiler, OpCode op, int operand) {
    Instruction instruction;
    size_t index;

    if (compiler == NULL || compiler->had_error) {
        return 0;
    }

    if (!compiler_grow_array((void ***)&compiler->bytecode->instructions,
                             &compiler->bytecode->instruction_capacity,
                             compiler->bytecode->instruction_count)) {
        compiler->had_error = true;
        return 0;
    }

    instruction = malloc(sizeof(*instruction));
    if (instruction == NULL) {
        compiler->had_error = true;
        return 0;
    }

    instruction->op = op;
    instruction->operand = operand;

    index = compiler->bytecode->instruction_count;
    compiler->bytecode->instructions[index] = instruction;
    compiler->bytecode->instruction_count++;

    return index;
}

// Patches a previously emitted jump operand
static void compiler_patch_jump(Compiler compiler, size_t instruction_index,
                                size_t target_index) {
    if (compiler == NULL ||
        instruction_index >= compiler->bytecode->instruction_count) {
        return;
    }

    compiler->bytecode->instructions[instruction_index]->operand =
        (int)target_index;
}

// Adds a copied variable name to the bytecode name table
static int compiler_add_name(Compiler compiler, const char *start,
                             size_t length) {
    char *name;
    int index;

    if (compiler == NULL || compiler->had_error) {
        return 0;
    }

    if (!compiler_grow_array((void ***)&compiler->bytecode->names,
                             &compiler->bytecode->name_capacity,
                             compiler->bytecode->name_count)) {
        compiler->had_error = true;
        return 0;
    }

    name = compiler_copy_slice(start, length);
    if (name == NULL) {
        compiler->had_error = true;
        return 0;
    }

    index = (int)compiler->bytecode->name_count;
    compiler->bytecode->names[index] = name;
    compiler->bytecode->name_count++;

    return index;
}

// Adds one constant object to the bytecode constant pool
static int compiler_add_constant(Compiler compiler, Constant constant) {
    int index;

    if (compiler == NULL || compiler->had_error || constant == NULL) {
        return 0;
    }

    if (!compiler_grow_array((void ***)&compiler->bytecode->pool,
                             &compiler->bytecode->pool_capacity,
                             compiler->bytecode->pool_count)) {
        if (constant->kind == CONST_STRING) {
            free(constant->as.str_val);
        }

        free(constant);
        compiler->had_error = true;
        return 0;
    }

    index = (int)compiler->bytecode->pool_count;
    compiler->bytecode->pool[index] = constant;
    compiler->bytecode->pool_count++;

    return index;
}

// Converts an AST literal into a bytecode constant pool index
static int compiler_add_value(Compiler compiler, AstValue value) {
    Constant constant;

    if (value == NULL) {
        if (compiler != NULL) {
            compiler->had_error = true;
        }

        return 0;
    }

    constant = malloc(sizeof(*constant));
    if (constant == NULL) {
        compiler->had_error = true;
        return 0;
    }

    switch (value->kind) {
        case AST_VALUE_BOOL:
            constant->kind = CONST_BOOL;
            constant->as.bool_val = value->as.bool_value;
            break;
        case AST_VALUE_INT:
            constant->kind = CONST_INT;
            constant->as.int_val = value->as.int_value;
            break;
        case AST_VALUE_FLOAT:
            constant->kind = CONST_FLOAT;
            constant->as.float_val = value->as.float_value;
            break;
        case AST_VALUE_STRING:
            constant->kind = CONST_STRING;
            constant->as.str_val = compiler_copy_slice(
                value->as.string_value.start,
                value->as.string_value.length);
            if (constant->as.str_val == NULL) {
                free(constant);
                compiler->had_error = true;
                return 0;
            }
            break;
    }

    return compiler_add_constant(compiler, constant);
}

// Adds a print string constant and returns its pool index
static int compiler_add_print_message(Compiler compiler, AstPrintStmt print) {
    Constant constant;

    constant = malloc(sizeof(*constant));
    if (constant == NULL) {
        compiler->had_error = true;
        return 0;
    }

    constant->kind = CONST_STRING;
    constant->as.str_val =
        compiler_copy_slice(print->message_start, print->message_length);
    if (constant->as.str_val == NULL) {
        free(constant);
        compiler->had_error = true;
        return 0;
    }

    return compiler_add_constant(compiler, constant);
}

// Emits LOAD and EQ for an equality condition and returns the name index
static OpCode compiler_compare_opcode(AstCompareOp op) {
    switch (op) {
        case AST_COMPARE_LESS:
            return OP_LT;
        case AST_COMPARE_LESS_EQUAL:
            return OP_LTE;
        case AST_COMPARE_GREATER:
            return OP_GT;
        case AST_COMPARE_GREATER_EQUAL:
            return OP_GTE;
        case AST_COMPARE_EQUAL:
        default:
            return OP_EQ;
    }
}

// Emits LOAD and comparison for a condition and returns the name index
static int compiler_compile_condition(Compiler compiler,
                                       AstCondition condition) {
    int name_index;
    int value_index;

    name_index = compiler_add_name(compiler, condition->name_start,
                                   condition->name_length);
    value_index = compiler_add_value(compiler, condition->expected_value);

    compiler_emit(compiler, OP_LOAD, name_index);
    compiler_emit(compiler, compiler_compare_opcode(condition->op),
                  value_index);

    return name_index;
}

// Emits all statements in a block body
static bool compiler_compile_block(Compiler compiler, AstStmt *body,
                                   size_t body_count) {
    for (size_t i = 0; i < body_count; i++) {
        if (!compiler_compile_statement(compiler, body[i])) {
            return false;
        }
    }

    return true;
}

// Compiles let declarations as STORE_TARGET and STORE_CONST
static bool compiler_compile_variable_decl(Compiler compiler,
                                           AstVariableDecl variable_decl) {
    int name_index;
    int value_index;

    name_index = compiler_add_name(compiler, variable_decl->name_start,
                                   variable_decl->name_length);
    value_index = compiler_add_value(compiler, variable_decl->value);

    compiler_emit(compiler, OP_STORE_TARGET, name_index);
    compiler_emit(compiler, OP_STORE_CONST, value_index);

    return !compiler->had_error;
}

// Compiles if statements using a false jump over the body
static bool compiler_compile_if(Compiler compiler, AstIfStmt if_stmt) {
    size_t jump_index;

    compiler_compile_condition(compiler, if_stmt->condition);
    jump_index = compiler_emit(compiler, OP_JUMP_FALSE, 0);

    if (!compiler_compile_block(compiler, if_stmt->body,
                                if_stmt->body_count)) {
        return false;
    }

    compiler_patch_jump(compiler, jump_index,
                        compiler->bytecode->instruction_count);
    return !compiler->had_error;
}

// Compiles assume statements as condition-guarded blocks
static bool compiler_compile_assume(Compiler compiler,
                                    AstAssumeStmt assume_stmt) {
    size_t jump_index;
    int name_index;

    name_index = compiler_compile_condition(compiler, assume_stmt->condition);
    jump_index = compiler_emit(compiler, OP_JUMP_FALSE, 0);
    compiler_emit(compiler, OP_ASSUME_BEGIN, name_index);

    if (!compiler_compile_block(compiler, assume_stmt->body,
                                assume_stmt->body_count)) {
        return false;
    }

    compiler_emit(compiler, OP_ASSUME_END, name_index);
    compiler_patch_jump(compiler, jump_index,
                        compiler->bytecode->instruction_count);
    return !compiler->had_error;
}

// Compiles until loops as condition, exit-if-true, body, jump-to-start
static bool compiler_compile_until(Compiler compiler,
                                   AstUntilStmt until_stmt) {
    size_t loop_start;
    size_t exit_jump;

    loop_start = compiler->bytecode->instruction_count;
    compiler_compile_condition(compiler, until_stmt->condition);
    exit_jump = compiler_emit(compiler, OP_JUMP_TRUE, 0);

    if (!compiler_compile_block(compiler, until_stmt->body,
                                until_stmt->body_count)) {
        return false;
    }

    compiler_emit(compiler, OP_JUMP, (int)loop_start);
    compiler_patch_jump(compiler, exit_jump,
                        compiler->bytecode->instruction_count);

    return !compiler->had_error;
}

// Compiles print statements as PRINT string-constant instructions
static bool compiler_compile_print(Compiler compiler, AstPrintStmt print) {
    int message_index = compiler_add_print_message(compiler, print);

    compiler_emit(compiler, OP_PRINT, message_index);
    return !compiler->had_error;
}

// Compiles a function call by jumping to the registered function body
static bool compiler_compile_function_call(Compiler compiler,
                                           AstFunctionCall function_call) {
    int function_index;
    AstFunctionDecl function_decl;

    function_index =
        compiler_find_function(compiler, function_call->name_start,
                               function_call->name_length);
    if (function_index < 0) {
        compiler->had_error = true;
        return false;
    }

    function_decl = compiler->function_decls[function_index];
    if (function_call->arg_count != function_decl->param_count) {
        compiler->had_error = true;
        return false;
    }

    for (size_t i = 0; i < function_call->arg_count; i++) {
        int arg_index =
            compiler_add_name(compiler, function_call->arg_starts[i],
                              function_call->arg_lengths[i]);
        int param_index =
            compiler_add_name(compiler, function_decl->param_starts[i],
                              function_decl->param_lengths[i]);

        compiler_emit(compiler, OP_LOAD, arg_index);
        compiler_emit(compiler, OP_STORE_TARGET, param_index);
        compiler_emit(compiler, OP_STORE_ACC, 0);
    }

    compiler_emit(compiler, OP_CALL, -function_index - 1);
    return !compiler->had_error;
}

// Compiles lower_b and upper_b builtin calls as bound-print instructions
static bool compiler_compile_bound_call(Compiler compiler,
                                        AstBoundCall bound_call) {
    int name_index;

    name_index = compiler_add_name(compiler, bound_call->name_start,
                                   bound_call->name_length);

    compiler_emit(compiler,
                  bound_call->kind == AST_BOUND_LOWER
                      ? OP_PRINT_LOWER_BOUND
                      : OP_PRINT_UPPER_BOUND,
                  name_index);
    return !compiler->had_error;
}

// Compiles a function body and records its bytecode address
static bool compiler_compile_function_decl(Compiler compiler,
                                           AstFunctionDecl function_decl) {
    int function_index;

    function_index =
        compiler_find_function(compiler, function_decl->name_start,
                               function_decl->name_length);
    if (function_index < 0) {
        compiler->had_error = true;
        return false;
    }

    compiler->function_addresses[function_index] =
        compiler->bytecode->instruction_count;

    if (!compiler_compile_block(compiler, function_decl->body,
                                function_decl->body_count)) {
        return false;
    }

    compiler_emit(compiler, OP_RETURN, 0);
    return !compiler->had_error;
}

// Dispatches compilation by AST statement type
static bool compiler_compile_statement(Compiler compiler, AstStmt statement) {
    if (compiler == NULL || statement == NULL) {
        return false;
    }

    switch (statement->type) {
        case AST_STMT_VARIABLE_DECL:
            return compiler_compile_variable_decl(
                compiler, statement->as.variable_decl);
        case AST_STMT_IF:
            return compiler_compile_if(compiler, statement->as.if_stmt);
        case AST_STMT_ASSUME:
            return compiler_compile_assume(compiler,
                                           statement->as.assume_stmt);
        case AST_STMT_UNTIL:
            return compiler_compile_until(compiler,
                                          statement->as.until_stmt);
        case AST_STMT_FUNCTION_DECL:
            return true;
        case AST_STMT_FUNCTION_CALL:
            return compiler_compile_function_call(
                compiler, statement->as.function_call);
        case AST_STMT_BOUND_CALL:
            return compiler_compile_bound_call(compiler,
                                               statement->as.bound_call);
        case AST_STMT_PRINT:
            return compiler_compile_print(compiler, statement->as.print_stmt);
    }

    return false;
}

// Registers top-level function declarations before code generation
static bool compiler_register_functions(Compiler compiler,
                                        AstProgram program) {
    for (size_t i = 0; i < program->count; i++) {
        AstStmt statement = program->statements[i];

        if (statement->type == AST_STMT_FUNCTION_DECL &&
            !compiler_register_function(compiler,
                                        statement->as.function_decl)) {
            return false;
        }
    }

    return true;
}

// Emits function bodies before top-level code and skips them at startup
static bool compiler_compile_functions(Compiler compiler,
                                       AstProgram program) {
    size_t entry_jump;

    if (compiler->function_count == 0) {
        return true;
    }

    entry_jump = compiler_emit(compiler, OP_JUMP, 0);

    for (size_t i = 0; i < program->count; i++) {
        AstStmt statement = program->statements[i];

        if (statement->type == AST_STMT_FUNCTION_DECL &&
            !compiler_compile_function_decl(compiler,
                                            statement->as.function_decl)) {
            return false;
        }
    }

    compiler_patch_jump(compiler, entry_jump,
                        compiler->bytecode->instruction_count);
    return !compiler->had_error;
}

// Patches deferred function call operands to concrete bytecode addresses
static bool compiler_patch_function_calls(Compiler compiler) {
    for (size_t i = 0; i < compiler->bytecode->instruction_count; i++) {
        Instruction instruction = compiler->bytecode->instructions[i];
        int function_index;

        if (instruction->op != OP_CALL || instruction->operand >= 0) {
            continue;
        }

        function_index = -instruction->operand - 1;
        if (function_index < 0 ||
            (size_t)function_index >= compiler->function_count) {
            compiler->had_error = true;
            return false;
        }

        instruction->operand =
            (int)compiler->function_addresses[function_index];
    }

    return true;
}

Bytecode compiler_compile(AstProgram program) {
    Bytecode bytecode;
    struct Compiler compiler;

    if (program == NULL) {
        return NULL;
    }

    bytecode = bytecode_create();
    if (bytecode == NULL) {
        return NULL;
    }

    compiler.bytecode = bytecode;
    compiler.function_names = NULL;
    compiler.function_addresses = NULL;
    compiler.function_decls = NULL;
    compiler.function_count = 0;
    compiler.function_name_capacity = 0;
    compiler.function_address_capacity = 0;
    compiler.function_decl_capacity = 0;
    compiler.had_error = false;

    if (!compiler_register_functions(&compiler, program) ||
        !compiler_compile_functions(&compiler, program)) {
        compiler_free_functions(&compiler);
        bytecode_destroy(bytecode);
        return NULL;
    }

    if (!compiler_compile_block(&compiler, program->statements,
                                program->count)) {
        compiler_free_functions(&compiler);
        bytecode_destroy(bytecode);
        return NULL;
    }

    if (!compiler_patch_function_calls(&compiler)) {
        compiler_free_functions(&compiler);
        bytecode_destroy(bytecode);
        return NULL;
    }

    compiler_emit(&compiler, OP_HALT, 0);

    if (compiler.had_error) {
        compiler_free_functions(&compiler);
        bytecode_destroy(bytecode);
        return NULL;
    }

    compiler_free_functions(&compiler);
    return bytecode;
}
