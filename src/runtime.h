#ifndef SKEPTICSCRIPT_RUNTIME_H
#define SKEPTICSCRIPT_RUNTIME_H

#include <stdbool.h>

typedef enum {
    VALUE_KIND_BOOL,
    VALUE_KIND_INT,
    VALUE_KIND_STRING
} ValueKind;

typedef enum {
    VALUE_TRUE,
    VALUE_FALSE
} BoolValue;

typedef struct {
    ValueKind kind;
    union {
        BoolValue boolean;
        int integer;
        char *string;
    } as;
} Value;

typedef struct Runtime Runtime;

Runtime *runtime_create(void);
void runtime_destroy(Runtime *runtime);

Value runtime_load(Runtime *runtime, const char *name);
void runtime_store(Runtime *runtime, const char *name, Value value);

bool runtime_equal(Value left, Value right);
void runtime_print(Runtime *runtime, const char *message);

#endif
