#include "../include/runtime.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// variable decl
typedef struct {
    char *name;
    Value value;
} RuntimeVariable;

// runtime struct: really just a dynamically resizing array
struct Runtime {
    RuntimeVariable *variables;
    size_t count;
    size_t capacity;
    uint32_t rng_state;
};

static char *runtime_strdup(const char *text)
{
    size_t length;
    char *copy;

    if (text == NULL) {
        return NULL;
    }

    length = strlen(text);
    copy = malloc(length + 1);
    if (copy == NULL) {
        return NULL;
    }

    memcpy(copy, text, length + 1);
    return copy;
}

static Value runtime_default_value(void)
{
    Value value;

    value.kind = VALUE_KIND_BOOL;
    value.as.boolean = VALUE_FALSE;
    return value;
}

static Value runtime_copy_value(Value value)
{
    Value copy = value;

    if (value.kind == VALUE_KIND_STRING) {
        copy.as.string = runtime_strdup(value.as.string);
    }

    return copy;
}

static void runtime_destroy_value(Value value)
{
    if (value.kind == VALUE_KIND_STRING) {
        free(value.as.string);
    }
}

static uint32_t runtime_random(Runtime runtime)
{
    runtime->rng_state = runtime->rng_state * 1664525u + 1013904223u;
    return runtime->rng_state;
}

static int runtime_random_bounded(Runtime runtime, int bound)
{
    if (bound <= 0) {
        return 0;
    }

    return (int)(runtime_random(runtime) % (uint32_t)bound);
}

static int runtime_integer_epsilon(int value)
{
    long long magnitude = value;

    if (magnitude < 0) {
        magnitude = -magnitude;
    }

    return (int)(magnitude / 20) + 2;
}

static void runtime_mutate_integer(Runtime runtime, Value *value)
{
    int epsilon = runtime_integer_epsilon(value->as.integer);
    int span = epsilon * 2 + 1;
    int offset = runtime_random_bounded(runtime, span) - epsilon;

    value->as.integer += offset;
}

static void runtime_mutate_string(Runtime runtime, Value *value)
{
    char *string = value->as.string;
    size_t length;
    size_t i;

    if (string == NULL) {
        return;
    }

    length = strlen(string);
    if (length < 2) {
        return;
    }

    for (i = length - 1; i > 0; i--) {
        size_t j = (size_t)runtime_random_bounded(runtime, (int)i + 1);
        char tmp = string[i];
        string[i] = string[j];
        string[j] = tmp;
    }
}

static void runtime_mutate_value(Runtime runtime, Value *value)
{
    switch (value->kind) {
    case VALUE_KIND_BOOL:
        value->as.boolean = value->as.boolean == VALUE_TRUE
            ? VALUE_FALSE
            : VALUE_TRUE;
        break;
    case VALUE_KIND_INT:
        runtime_mutate_integer(runtime, value);
        break;
    case VALUE_KIND_STRING:
        runtime_mutate_string(runtime, value);
        break;
    }
}

static RuntimeVariable *runtime_find_variable(Runtime runtime, const char *name)
{
    size_t i;

    if (runtime == NULL || name == NULL) {
        return NULL;
    }

    for (i = 0; i < runtime->count; i++) {
        if (strcmp(runtime->variables[i].name, name) == 0) {
            return &runtime->variables[i];
        }
    }

    return NULL;
}

static bool runtime_grow_variables(Runtime runtime)
{
    size_t capacity = runtime->capacity == 0 ? 8 : runtime->capacity * 2;
    RuntimeVariable *variables = realloc(
        runtime->variables,
        capacity * sizeof(*variables)
    );

    if (variables == NULL) {
        return false;
    }

    runtime->variables = variables;
    runtime->capacity = capacity;
    return true;
}

Runtime runtime_create(void)
{
    Runtime runtime = calloc(1, sizeof(*runtime));
    uintptr_t address_bits = (uintptr_t)runtime;

    if (runtime == NULL) {
        return NULL;
    }

    runtime->rng_state = (uint32_t)time(NULL)
        ^ (uint32_t)clock()
        ^ (uint32_t)address_bits
        ^ (uint32_t)(address_bits >> 32);

    if (runtime->rng_state == 0) {
        runtime->rng_state = 1;
    }

    return runtime;
}

void runtime_destroy(Runtime runtime)
{
    size_t i;

    if (runtime == NULL) {
        return;
    }

    for (i = 0; i < runtime->count; i++) {
        free(runtime->variables[i].name);
        runtime_destroy_value(runtime->variables[i].value);
    }

    free(runtime->variables);
    free(runtime);
}

Value runtime_load(Runtime runtime, const char *name)
{
    RuntimeVariable *variable = runtime_find_variable(runtime, name);

    if (variable == NULL) {
        return runtime_default_value();
    }

    if (runtime_random_bounded(runtime, 100) == 0) {
        runtime_mutate_value(runtime, &variable->value);
    }

    return variable->value;
}

// variable assignment
void runtime_store(Runtime runtime, const char *name, Value value)
{
    RuntimeVariable *variable;
    Value stored_value;

    if (runtime == NULL || name == NULL) {
        return;
    }

    // malloc if necessary
    stored_value = runtime_copy_value(value);

    // case: out of memory
    if (value.kind == VALUE_KIND_STRING && stored_value.as.string == NULL
        && value.as.string != NULL) {
        return;
    }

    // reassignment: free old value and assign
    variable = runtime_find_variable(runtime, name);
    if (variable != NULL) {
        runtime_destroy_value(variable->value);
        variable->value = stored_value;
        return;
    }

    // dynarray can't grow - give up the assignment
    if (runtime->count == runtime->capacity && !runtime_grow_variables(runtime)) {
        runtime_destroy_value(stored_value);
        return;
    }

    // variable not previously existing - new instantiation
    variable = &runtime->variables[runtime->count];
    variable->name = runtime_strdup(name);
    if (variable->name == NULL) {
        runtime_destroy_value(stored_value);
        return;
    }

    // carry through with fresh assignment
    variable->value = stored_value;
    runtime->count++;
}

bool runtime_equal(Value left, Value right)
{
    if (left.kind != right.kind) {
        return false;
    }

    switch (left.kind) {
    case VALUE_KIND_BOOL:
        return left.as.boolean == right.as.boolean;
    case VALUE_KIND_INT:
        return left.as.integer == right.as.integer;
    case VALUE_KIND_STRING:
        if (left.as.string == NULL || right.as.string == NULL) {
            return left.as.string == right.as.string;
        }
        return strcmp(left.as.string, right.as.string) == 0;
    }

    return false;
}

void runtime_print(Runtime runtime, const char *message)
{
    (void)runtime;

    if (message == NULL) {
        return;
    }

    puts(message);
}
