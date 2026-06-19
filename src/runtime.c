#include "../include/runtime.h"
#include "../include/var_bst.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <assert.h>

// SECTION ONE: RUNTIME AND VALUE BASIC INTERACTION
struct RuntimeAssumption {
    char *name;
    Value value;
    struct RuntimeAssumption *previous;
};
typedef struct RuntimeAssumption *RuntimeAssumption;

// runtime struct: stores variables and active stable assume scopes
struct Runtime {
    bintreeroot vartree;
    RuntimeAssumption assumptions;
    size_t count;
    size_t capacity;
    uint32_t rng_state;
};

// helper: string duplication for variable assignments
static char *runtime_strdup(const char *text)
{
    size_t length;
    char *copy;

    if (text == NULL) {
        return NULL;
    }

    length = strlen(text);
    copy = malloc(length + 1);

    // propagate if heap is full
    if (copy == NULL) {
        return NULL;
    }

    memcpy(copy, text, length + 1);
    return copy;
}

// more general helper for variable duplication
static Value runtime_copy_value(Value value)
{
    Value copy = value;

    if (value.kind == VALUE_KIND_STRING) {
        copy.as.string = runtime_strdup(value.as.string);
    }

    return copy;
}

// conditional free for strings
static void runtime_destroy_value(Value value)
{
    if (value.kind == VALUE_KIND_STRING) {
        free(value.as.string);
    }
}

// freeing assumption stack helper
static void runtime_destroy_assumptions(Runtime runtime)
{
    RuntimeAssumption current = runtime->assumptions;

    while (current != NULL) {
        RuntimeAssumption previous = current->previous;

        free(current->name);
        runtime_destroy_value(current->value);
        free(current);

        current = previous;
    }

    runtime->assumptions = NULL;
}

// find the innermost active assumption for a name
static RuntimeAssumption runtime_find_assumption(Runtime runtime,
                                                 const char *name)
{
    RuntimeAssumption current;

    assert(runtime != NULL && name != NULL);

    for (current = runtime->assumptions; current != NULL;
         current = current->previous) {
        if (strcmp(current->name, name) == 0) {
            return current;
        }
    }

    return NULL;
}






// SECTION 2: RUNTIMEVARIABLE HELPERS 

// variable decl, and the relevant helpers below
// because the RuntimeVariable type is what ends up being the BST element
struct RuntimeVariable {
    char *name;
    Value value;
};
typedef struct RuntimeVariable *RuntimeVariable;

static void free_runtimevar( BST_ELEMENT var ) {
    RuntimeVariable v = var;
    free(v->name);
    runtime_destroy_value(v->value);
}

static int cmp_runtimevar( const char *key, BST_ELEMENT el ) {
    RuntimeVariable e = el;
    return strcmp(key, e->name);
}

static const char *key_runtimevar( BST_ELEMENT el ) {
    RuntimeVariable e = el;
    return e->name;
}






// SECTION 3: MUTATION LOGIC

// use runtime seed for a random value
static uint32_t runtime_random(Runtime runtime)
{
    runtime->rng_state = runtime->rng_state * 1664525u + 1013904223u;
    return runtime->rng_state;
}

// produce a bounded random value
static int runtime_random_bounded(Runtime runtime, int bound)
{
    if (bound <= 0) {
        return 0;
    }

    return (int)(runtime_random(runtime) % (uint32_t)bound);
}

// produce integer epsilon range - scales with magnitude (as in the sciences)
static int runtime_integer_epsilon(int value)
{
    long long magnitude = value;

    if (magnitude < 0) {
        magnitude = -magnitude;
    }

    return (int)(magnitude / 20) + 2;
}

// format the float, trim trailing zeroes, then read decimal digits as an int
// produce the fractional digits and scale used for float uncertainty
static void runtime_float_fraction(double value, int *fraction, int *scale)
{
    char buffer[64];
    char *point;
    char *end;
    int digits = 0;
    int parsed_fraction = 0;
    int parsed_scale = 1;
    double magnitude = value < 0.0 ? -value : value;

    snprintf(buffer, sizeof(buffer), "%.9f", magnitude);

    point = strchr(buffer, '.');
    if (point == NULL) {
        *fraction = 0;
        *scale = 10;
        return;
    }

    end = point + strlen(point) - 1;
    while (end > point && *end == '0') {
        *end = '\0';
        end--;
    }

    for (char *cursor = point + 1; *cursor != '\0'; cursor++) {
        parsed_fraction = parsed_fraction * 10 + (*cursor - '0');
        parsed_scale *= 10;
        digits++;
    }

    if (digits == 0) {
        parsed_scale = 10;
    }

    *fraction = parsed_fraction;
    *scale = parsed_scale;
}

// previous helpers build up to integer mutation impl
static void runtime_mutate_integer(Runtime runtime, Value *value)
{
    int epsilon = runtime_integer_epsilon(value->as.integer);
    int span = epsilon * 2 + 1;
    int offset = runtime_random_bounded(runtime, span) - epsilon;

    value->as.integer += offset;
}

// add bounded decimal drift to a floating-point value
static void runtime_mutate_float(Runtime runtime, Value *value)
{
    int fraction;
    int scale;
    int epsilon;
    int offset;

    runtime_float_fraction(value->as.floating, &fraction, &scale);
    epsilon = runtime_integer_epsilon(fraction);
    offset = runtime_random_bounded(runtime, epsilon * 2 + 1) - epsilon;

    value->as.floating += (double)offset / (double)scale;
}

// string jumbling
// NOTE: REWORK THIS TO BE MORE TAME FOR HASH KEY ACCESSES
static void runtime_mutate_string(Runtime runtime, Value *value)
{
    char *string = value->as.string;
    size_t length;
    size_t i;

    assert(string != NULL);

    length = strlen(string);
    if (length < 2) {
        return;
    }

    // character jumbling
    for (i = length - 1; i > 0; i--) {
        size_t j = (size_t)runtime_random_bounded(runtime, (int)i + 1);
        char tmp = string[i];
        string[i] = string[j];
        string[j] = tmp;
    }
}

// buildup to variable mutation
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
    case VALUE_KIND_FLOAT:
        runtime_mutate_float(runtime, value);
        break;
    case VALUE_KIND_STRING:
        runtime_mutate_string(runtime, value);
        break;
    }
}






// SECTION 4: RUNTIME OUTSIDE-FACING FUNCTIONALITY

// linear search
static RuntimeVariable runtime_find_variable(Runtime runtime, const char *name)
{
    assert(runtime != NULL && name != NULL);

    return bintree_find(runtime->vartree, name);
}

// initialise runtime
Runtime runtime_create(void)
{
    Runtime runtime = malloc(sizeof(*runtime));
    uintptr_t address_bits = (uintptr_t)runtime;

    // propagate error
    if (runtime == NULL) {
        return NULL;
    }

    runtime->vartree = (bintreeroot){ .tree = NULL, .fef = &free_runtimevar, .cmpf = &cmp_runtimevar, .keyf = &key_runtimevar };

    // generate rng seed
    runtime->rng_state = (uint32_t)time(NULL)
        ^ (uint32_t)clock()
        ^ (uint32_t)address_bits
        ^ (uint32_t)(address_bits >> 32);

    if (runtime->rng_state == 0) {
        runtime->rng_state = 1;
    }

    return runtime;
}

// freeing runtime structure helper.
static void runtime_free_vars(Runtime runtime) {
    free_bintree( runtime->vartree );
}

// free runtime
void runtime_destroy(Runtime runtime)
{
    if (runtime == NULL) {
        return;
    }

    runtime_destroy_assumptions(runtime);

    // free variable structure, whatever it may be
    runtime_free_vars(runtime);

    // free runtime struct
    free(runtime);
}

// variable access
Value runtime_load(Runtime runtime, const char *name)
{
    RuntimeAssumption assumption;

    assert(runtime != NULL && name != NULL);

    assumption = runtime_find_assumption(runtime, name);
    if (assumption != NULL) {
        return assumption->value;
    }

    // runtime and name assertions are done in helper
    RuntimeVariable variable = runtime_find_variable(runtime, name);

    // program ought to break if I access an unknown variable name
    assert(variable != NULL);

    // mutation logic
    if (runtime_random_bounded(runtime, 10) == 0) {
        runtime_mutate_value(runtime, &variable->value);
    }

    return variable->value;
}

// variable assignment
void runtime_store(Runtime runtime, const char *name, Value value)
{
    Value stored_value;

    assert(runtime != NULL && name != NULL);

    if (runtime_find_assumption(runtime, name) != NULL) {
        return;
    }

    // malloc if necessary
    stored_value = runtime_copy_value(value);

    // case: out of memory
    if (value.kind == VALUE_KIND_STRING && stored_value.as.string == NULL
        && value.as.string != NULL) {
        return;
    }

    // this is an element and is therefore freed within var_bst
    RuntimeVariable variable = malloc(sizeof(struct RuntimeVariable));
    if (variable == NULL) return;

    variable->name = runtime_strdup(name);
    if (variable->name == NULL) {
        runtime_destroy_value(stored_value);
        free(variable);
        return;
    }

    variable->value = stored_value;

    // attempt reassignment or fresh assignment
    bool success = bintree_set(&runtime->vartree, variable);
    // malloc failed
    if (success == false) {
        free_runtimevar(variable);
        free(variable);
        return;
    }

    runtime->count++;
}

// begin an assume scope by copying the value that passed the condition
void runtime_assume_begin(Runtime runtime, const char *name, Value value)
{
    RuntimeAssumption assumption;
    Value stored_value;

    assert(runtime != NULL && name != NULL);

    stored_value = runtime_copy_value(value);
    if (value.kind == VALUE_KIND_STRING && stored_value.as.string == NULL
        && value.as.string != NULL) {
        return;
    }

    assumption = malloc(sizeof(*assumption));
    if (assumption == NULL) {
        runtime_destroy_value(stored_value);
        return;
    }

    assumption->name = runtime_strdup(name);
    if (assumption->name == NULL) {
        runtime_destroy_value(stored_value);
        free(assumption);
        return;
    }

    assumption->value = stored_value;
    assumption->previous = runtime->assumptions;
    runtime->assumptions = assumption;
}

// end the innermost matching assume scope
void runtime_assume_end(Runtime runtime, const char *name)
{
    RuntimeAssumption current;
    RuntimeAssumption previous = NULL;

    assert(runtime != NULL && name != NULL);

    current = runtime->assumptions;
    while (current != NULL) {
        if (strcmp(current->name, name) == 0) {
            if (previous == NULL) {
                runtime->assumptions = current->previous;
            } else {
                previous->previous = current->previous;
            }

            free(current->name);
            runtime_destroy_value(current->value);
            free(current);
            return;
        }

        previous = current;
        current = current->previous;
    }
}

// calculate integer uncertainty bounds without changing the value
bool runtime_integer_bounds(Value value, int *lower, int *upper)
{
    int epsilon;

    if (lower == NULL || upper == NULL || value.kind != VALUE_KIND_INT) {
        return false;
    }

    epsilon = runtime_integer_epsilon(value.as.integer);
    *lower = value.as.integer - epsilon;
    *upper = value.as.integer + epsilon;
    return true;
}

// equality check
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
        case VALUE_KIND_FLOAT:
            return left.as.floating == right.as.floating;
        case VALUE_KIND_STRING:
            if (left.as.string == NULL || right.as.string == NULL) {
                return left.as.string == right.as.string;
            }
            return strcmp(left.as.string, right.as.string) == 0;
    }

    return false;
}

// convert numeric values to double for ordering comparisons
static bool runtime_numeric_value(Value value, double *result)
{
    if (result == NULL) {
        return false;
    }

    switch (value.kind) {
        case VALUE_KIND_INT:
            *result = (double)value.as.integer;
            return true;
        case VALUE_KIND_FLOAT:
            *result = value.as.floating;
            return true;
        default:
            return false;
    }
}

bool runtime_less(Value left, Value right)
{
    double left_value;
    double right_value;

    if (!runtime_numeric_value(left, &left_value) ||
        !runtime_numeric_value(right, &right_value)) {
        return false;
    }

    return left_value < right_value;
}

bool runtime_less_equal(Value left, Value right)
{
    double left_value;
    double right_value;

    if (!runtime_numeric_value(left, &left_value) ||
        !runtime_numeric_value(right, &right_value)) {
        return false;
    }

    return left_value <= right_value;
}

bool runtime_greater(Value left, Value right)
{
    double left_value;
    double right_value;

    if (!runtime_numeric_value(left, &left_value) ||
        !runtime_numeric_value(right, &right_value)) {
        return false;
    }

    return left_value > right_value;
}

bool runtime_greater_equal(Value left, Value right)
{
    double left_value;
    double right_value;

    if (!runtime_numeric_value(left, &left_value) ||
        !runtime_numeric_value(right, &right_value)) {
        return false;
    }

    return left_value >= right_value;
}

// print item
void runtime_print(Runtime runtime, const char *message)
{
    (void)runtime;

    assert(message != NULL);

    puts(message);
}

// print integer item
void runtime_print_int(Runtime runtime, int value)
{
    (void)runtime;

    printf("%d\n", value);
}
