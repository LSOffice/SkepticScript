#include "vm.h"
#include "bytecode.h"
#include "runtime.h"

#include <stdbool.h>
#include <stddef.h>

#define VM_MAX_CALL_DEPTH 64

typedef struct VmState *VmState;

struct VmState {
    Value       accumulator;
    Value       last_loaded;
    bool        acc_valid;
    bool        last_loaded_valid;
    const char *store_target;
    size_t      return_stack[VM_MAX_CALL_DEPTH];
    size_t      return_count;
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

// Applies one comparison opcode to the accumulator and constant operand
static VmResult vm_compare(Bytecode bytecode, VmState state, Instruction instr)
{
    Value rhs;
    bool result;

    if (!state->acc_valid) {
        return VM_ERR_BAD_OPERAND;
    }

    if ((size_t)instr->operand >= bytecode->pool_count) {
        return VM_ERR_BAD_OPERAND;
    }

    rhs = constant_to_value(bytecode->pool[instr->operand]);

    switch (instr->op) {
        case OP_EQ:
            result = runtime_equal(state->accumulator, rhs);
            break;
        case OP_LT:
            result = runtime_less(state->accumulator, rhs);
            break;
        case OP_LTE:
            result = runtime_less_equal(state->accumulator, rhs);
            break;
        case OP_GT:
            result = runtime_greater(state->accumulator, rhs);
            break;
        case OP_GTE:
            result = runtime_greater_equal(state->accumulator, rhs);
            break;
        default:
            return VM_ERR_UNKNOWN_OP;
    }

    state->accumulator.kind = VALUE_KIND_BOOL;
    state->accumulator.as.boolean = result ? VALUE_TRUE : VALUE_FALSE;
    return VM_OK;
}

// Loads an integer variable and prints either uncertainty bound
static VmResult vm_print_bound(Bytecode bytecode, Runtime runtime,
                               Instruction instr, bool upper_bound) {
    Value value;
    int lower;
    int upper;

    if ((size_t)instr->operand >= bytecode->name_count) {
        return VM_ERR_BAD_OPERAND;
    }

    value = runtime_load(runtime, bytecode->names[instr->operand]);
    if (!runtime_integer_bounds(value, &lower, &upper)) {
        return VM_ERR_BAD_OPERAND;
    }

    runtime_print_int(runtime, upper_bound ? upper : lower);
    return VM_OK;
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

            case OP_STORE_ACC: {
                if (state->store_target == NULL || !state->acc_valid) {
                    return VM_ERR_BAD_OPERAND;
                }

                runtime_store(runtime, state->store_target,
                              state->accumulator);
                state->store_target = NULL;
                break;
            }

            case OP_EQ:
            case OP_LT:
            case OP_LTE:
            case OP_GT:
            case OP_GTE: {
                VmResult result = vm_compare(bytecode, state, instr);
                if (result != VM_OK) {
                    return result;
                }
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

            case OP_CALL: {
                if ((size_t)instr->operand >= bytecode->instruction_count ||
                    state->return_count == VM_MAX_CALL_DEPTH) {
                    return VM_ERR_BAD_OPERAND;
                }

                state->return_stack[state->return_count++] = state->pc;
                state->pc = (size_t)instr->operand;
                break;
            }

            case OP_RETURN: {
                if (state->return_count == 0) {
                    return VM_ERR_BAD_OPERAND;
                }

                state->return_count--;
                state->pc = state->return_stack[state->return_count];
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

            case OP_PRINT_LOWER_BOUND: {
                VmResult result =
                    vm_print_bound(bytecode, runtime, instr, false);
                if (result != VM_OK) {
                    return result;
                }
                break;
            }

            case OP_PRINT_UPPER_BOUND: {
                VmResult result =
                    vm_print_bound(bytecode, runtime, instr, true);
                if (result != VM_OK) {
                    return result;
                }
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
        .return_count = 0,
        .pc           = 0,
    };

    return (int)vm_execute(bytecode, runtime, &state);
}
