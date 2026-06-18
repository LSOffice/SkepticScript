#include "vm.h"
#include "bytecode.h"
#include "runtime.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct VmState *VmState;

struct VmState {
    Value       accumulator;
    Value       last_loaded;
    bool        acc_valid;
    bool        last_loaded_valid;
    const char *store_target;
    size_t      pc;
};

static Value constant_to_value(Constant constant) {
    Value v;
    switch (constant->kind) {
        case CONST_BOOL:
            v.kind = VALUE_KIND_BOOL;
            v.as.boolean = constant->as.bool_val ? VALUE_TRUE : VALUE_FALSE;
            break;
        case CONST_INT:
            v.kind = VALUE_KIND_INT;
            v.as.integer = (int)constant->as.int_val;
            break;
        case CONST_FLOAT:
            v.kind = VALUE_KIND_FLOAT;
            v.as.floating = constant->as.float_val;
            break;
        case CONST_STRING:
            v.kind = VALUE_KIND_STRING;
            v.as.string = constant->as.str_val;
            break;
        default:
            v.kind = VALUE_KIND_BOOL;
            v.as.boolean = VALUE_FALSE;
            break;
    }
    return v;
}

static VmResult vm_execute(Bytecode bytecode, Runtime runtime, VmState state) {
    while (state->pc < bytecode->instruction_count) {
        Instruction instr = bytecode->instructions[state->pc];
        state->pc++;

        switch (instr->op) {
            case OP_LOAD: {
                if ((size_t)instr->operand >= bytecode->name_count) {
                    return VM_ERR_BAD_OPERAND;
                }
                state->accumulator = runtime_load(runtime, bytecode->names[instr->operand]);
                state->last_loaded = state->accumulator;
                state->acc_valid = true;
                state->last_loaded_valid = true;
                break;
            }

            case OP_STORE_TARGET: {
                if ((size_t)instr->operand >= bytecode->name_count) {
                    return VM_ERR_BAD_OPERAND;
                }
                state->store_target = bytecode->names[instr->operand];
                break;
            }

            case OP_STORE_CONST: {
                if ((size_t)instr->operand >= bytecode->pool_count) {
                    return VM_ERR_BAD_OPERAND;
                }
                if (state->store_target == NULL) {
                    return VM_ERR_BAD_OPERAND;
                }
                Value v = constant_to_value(bytecode->pool[instr->operand]);
                runtime_store(runtime, state->store_target, v);
                state->store_target = NULL;
                break;
            }

            case OP_EQ: {
                if (!state->acc_valid) {
                    return VM_ERR_BAD_OPERAND;
                }
                if ((size_t)instr->operand >= bytecode->pool_count) {
                    return VM_ERR_BAD_OPERAND;
                }
                Value rhs = constant_to_value(bytecode->pool[instr->operand]);
                bool result = runtime_equal(state->accumulator, rhs);
                state->accumulator.kind = VALUE_KIND_BOOL;
                state->accumulator.as.boolean = result ? VALUE_TRUE : VALUE_FALSE;
                break;
            }

            case OP_JUMP_FALSE: {
                if (!state->acc_valid) {
                    return VM_ERR_BAD_OPERAND;
                }
                if (state->accumulator.kind == VALUE_KIND_BOOL &&
                    state->accumulator.as.boolean == VALUE_FALSE) {
                    if ((size_t)instr->operand >= bytecode->instruction_count) {
                        return VM_ERR_BAD_OPERAND;
                    }
                    state->pc = (size_t)instr->operand;
                }
                break;
            }

            case OP_JUMP_TRUE: {
                if (!state->acc_valid) {
                    return VM_ERR_BAD_OPERAND;
                }
                if (state->accumulator.kind == VALUE_KIND_BOOL &&
                    state->accumulator.as.boolean == VALUE_TRUE) {
                    if ((size_t)instr->operand >= bytecode->instruction_count) {
                        return VM_ERR_BAD_OPERAND;
                    }
                    state->pc = (size_t)instr->operand;
                }
                break;
            }

            case OP_JUMP: {
                if ((size_t)instr->operand >= bytecode->instruction_count) {
                    return VM_ERR_BAD_OPERAND;
                }
                state->pc = (size_t)instr->operand;
                break;
            }

            case OP_ASSUME_BEGIN: {
                if ((size_t)instr->operand >= bytecode->name_count) {
                    return VM_ERR_BAD_OPERAND;
                }
                if (!state->last_loaded_valid) {
                    return VM_ERR_BAD_OPERAND;
                }
                runtime_assume_begin(runtime, bytecode->names[instr->operand],
                                     state->last_loaded);
                break;
            }

            case OP_ASSUME_END: {
                if ((size_t)instr->operand >= bytecode->name_count) {
                    return VM_ERR_BAD_OPERAND;
                }
                runtime_assume_end(runtime, bytecode->names[instr->operand]);
                break;
            }

            case OP_PRINT: {
                if ((size_t)instr->operand >= bytecode->pool_count) {
                    return VM_ERR_BAD_OPERAND;
                }
                if (bytecode->pool[instr->operand]->kind != CONST_STRING) {
                    return VM_ERR_BAD_OPERAND;
                }
                runtime_print(runtime, bytecode->pool[instr->operand]->as.str_val);
                break;
            }

            case OP_HALT:
                return VM_OK;

            default:
                return VM_ERR_UNKNOWN_OP;
        }
    }
    return VM_OK;
}

int vm_run(Bytecode bytecode, Runtime runtime) {
    if (bytecode == NULL || runtime == NULL) {
        return VM_ERR_NULLPTR;
    }

    struct VmState state = {
        .acc_valid    = false,
        .last_loaded_valid = false,
        .store_target = NULL,
        .pc           = 0,
    };

    return (int)vm_execute(bytecode, runtime, &state);
}
