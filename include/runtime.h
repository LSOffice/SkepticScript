#ifndef SKEPTICSCRIPT_RUNTIME_H
#define SKEPTICSCRIPT_RUNTIME_H

#include <stdbool.h>

// our simple language has scalar values and strings for now.
typedef enum {
    VALUE_KIND_BOOL,
    VALUE_KIND_INT,
    VALUE_KIND_FLOAT,
    VALUE_KIND_STRING
} ValueKind;

// initially 3-value logic, now scrapped. NOTE: FACTOR THIS OUT LATER
typedef enum {
    VALUE_TRUE,
    VALUE_FALSE
} BoolValue;

// representing a value with a union'd type.
typedef struct {
    ValueKind kind;
    union {
        BoolValue boolean;
        int integer;
        double floating;
        char *string;
    } as;
} Value;

// runtime typedef. Should only be one global decl, so a pointer is idiomatic
typedef struct Runtime *Runtime;

// initialise & destroy
Runtime runtime_create(void);
void runtime_destroy(Runtime runtime);

// assignment and accesses include mutation logic in them
Value runtime_load(Runtime runtime, const char *name);
void runtime_store(Runtime runtime, const char *name, Value value);

// begin and end stable assumed values within local assume scopes
void runtime_assume_begin(Runtime runtime, const char *name, Value value);
void runtime_assume_end(Runtime runtime, const char *name);

// calculate integer uncertainty bounds for a loaded value
bool runtime_integer_bounds(Value value, int *lower, int *upper);

// simple functions on the wrapped values for now.
// NOTE: CONSIDER APPLYING MUTATION LOGIC HERE
bool runtime_equal(Value left, Value right);
bool runtime_less(Value left, Value right);
bool runtime_less_equal(Value left, Value right);
bool runtime_greater(Value left, Value right);
bool runtime_greater_equal(Value left, Value right);
void runtime_print(Runtime runtime, const char *message);
void runtime_print_int(Runtime runtime, int value);

#endif
