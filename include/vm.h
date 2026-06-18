#ifndef SKEPTIC_VM_H
#define SKEPTIC_VM_H

#include "bytecode.h"
#include "runtime.h"

typedef enum {
    VM_OK              = 0,
    VM_ERR_NULLPTR     = 1,
    VM_ERR_UNKNOWN_OP  = 2,
    VM_ERR_BAD_OPERAND = 3,
} VmResult;

int vm_run(Bytecode bytecode, Runtime runtime);

#endif
