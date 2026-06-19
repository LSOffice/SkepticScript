#include "runtime.h"
#include "test_runner.h"

#include <stdbool.h>
#include <string.h>

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            return false; \
        } \
    } while (0)

// Builds a boolean runtime value for tests
static Value bool_value(BoolValue value)
{
    Value result;

    result.kind = VALUE_KIND_BOOL;
    result.as.boolean = value;
    return result;
}

// Builds an integer runtime value for tests
static Value int_value(int value)
{
    Value result;

    result.kind = VALUE_KIND_INT;
    result.as.integer = value;
    return result;
}

// Builds a floating-point runtime value for tests
static Value float_value(double value)
{
    Value result;

    result.kind = VALUE_KIND_FLOAT;
    result.as.floating = value;
    return result;
}

// Builds a string runtime value for tests
static Value string_value(char *value)
{
    Value result;

    result.kind = VALUE_KIND_STRING;
    result.as.string = value;
    return result;
}

static bool double_between(double value, double lower, double upper)
{
    return value >= lower && value <= upper;
}

// Checks that equality compares current value representations
static bool test_runtime_equal_compares_representations(void)
{
    CHECK(runtime_equal(bool_value(VALUE_TRUE), bool_value(VALUE_TRUE)));
    CHECK(!runtime_equal(bool_value(VALUE_TRUE), bool_value(VALUE_FALSE)));
    CHECK(runtime_equal(int_value(42), int_value(42)));
    CHECK(!runtime_equal(int_value(42), int_value(41)));
    CHECK(runtime_equal(float_value(3.5), float_value(3.5)));
    CHECK(!runtime_equal(float_value(3.5), float_value(3.6)));
    CHECK(runtime_equal(string_value("alive"), string_value("alive")));
    CHECK(!runtime_equal(string_value("alive"), string_value("laive")));
    CHECK(!runtime_equal(int_value(1), string_value("1")));

    return true;
}

static bool test_runtime_orders_numeric_values(void)
{
    CHECK(runtime_less(int_value(41), int_value(42)));
    CHECK(runtime_less(float_value(3.5), int_value(4)));
    CHECK(runtime_less_equal(int_value(42), float_value(42.0)));
    CHECK(runtime_greater(int_value(43), int_value(42)));
    CHECK(runtime_greater(float_value(4.5), int_value(4)));
    CHECK(runtime_greater_equal(float_value(42.0), int_value(42)));
    CHECK(!runtime_less(string_value("a"), string_value("b")));
    CHECK(!runtime_greater(bool_value(VALUE_TRUE), bool_value(VALUE_FALSE)));

    return true;
}

static bool test_runtime_integer_bounds(void)
{
    int lower;
    int upper;

    CHECK(runtime_integer_bounds(int_value(100), &lower, &upper));
    CHECK(lower == 93);
    CHECK(upper == 107);
    CHECK(!runtime_integer_bounds(float_value(3.5), &lower, &upper));

    return true;
}

// Checks that stored runtime values can be loaded back by name
static bool test_store_and_load_round_trips_values(void)
{
    Runtime runtime = runtime_create();
    Value loaded;

    CHECK(runtime != NULL);

    runtime_store(runtime, "alive", bool_value(VALUE_TRUE));
    loaded = runtime_load(runtime, "alive");
    CHECK(loaded.kind == VALUE_KIND_BOOL);

    runtime_store(runtime, "count", int_value(100));
    loaded = runtime_load(runtime, "count");
    CHECK(loaded.kind == VALUE_KIND_INT);
    CHECK(loaded.as.integer >= 93);
    CHECK(loaded.as.integer <= 107);

    runtime_store(runtime, "weight", float_value(3.5));
    loaded = runtime_load(runtime, "weight");
    CHECK(loaded.kind == VALUE_KIND_FLOAT);
    CHECK(double_between(loaded.as.floating, 3.3, 3.7));

    runtime_store(runtime, "key", string_value("alive"));
    loaded = runtime_load(runtime, "key");
    CHECK(loaded.kind == VALUE_KIND_STRING);
    CHECK(loaded.as.string != NULL);
    CHECK(strlen(loaded.as.string) == strlen("alive"));

    runtime_destroy(runtime);
    return true;
}

// Checks that later stores replace earlier values for the same name
static bool test_store_replaces_existing_value(void)
{
    Runtime runtime = runtime_create();
    Value loaded;

    CHECK(runtime != NULL);

    runtime_store(runtime, "answer", int_value(41));
    runtime_store(runtime, "answer", int_value(42));
    loaded = runtime_load(runtime, "answer");

    CHECK(loaded.kind == VALUE_KIND_INT);
    CHECK(loaded.as.integer >= 38);
    CHECK(loaded.as.integer <= 46);

    runtime_destroy(runtime);
    return true;
}

// Checks that runtime_store copies string inputs instead of aliasing them
static bool test_store_copies_string_values(void)
{
    Runtime runtime = runtime_create();
    char text[] = "alive";
    Value loaded;

    CHECK(runtime != NULL);

    runtime_store(runtime, "key", string_value(text));
    text[0] = 'x';

    loaded = runtime_load(runtime, "key");
    CHECK(loaded.kind == VALUE_KIND_STRING);
    CHECK(loaded.as.string != NULL);
    CHECK(strlen(loaded.as.string) == strlen("alive"));
    CHECK(loaded.as.string[0] != 'x');

    runtime_destroy(runtime);
    return true;
}

// Checks that repeated loads eventually trigger boolean mutation
static bool test_load_eventually_applies_boolean_mutation(void)
{
    Runtime runtime = runtime_create();
    int i;
    bool saw_false = false;

    CHECK(runtime != NULL);

    runtime_store(runtime, "alive", bool_value(VALUE_TRUE));

    for (i = 0; i < 100; i++) {
        Value loaded = runtime_load(runtime, "alive");

        CHECK(loaded.kind == VALUE_KIND_BOOL);
        if (loaded.as.boolean == VALUE_FALSE) {
            saw_false = true;
            break;
        }
    }

    runtime_destroy(runtime);
    CHECK(saw_false);
    return true;
}

static bool test_load_eventually_applies_float_mutation(void)
{
    Runtime runtime = runtime_create();
    bool saw_change = false;

    CHECK(runtime != NULL);

    runtime_store(runtime, "weight", float_value(39.42));

    for (int i = 0; i < 100; i++) {
        Value loaded = runtime_load(runtime, "weight");

        CHECK(loaded.kind == VALUE_KIND_FLOAT);
        if (loaded.as.floating != 39.42) {
            CHECK(double_between(loaded.as.floating, 39.38, 39.46));
            saw_change = true;
            break;
        }
    }

    runtime_destroy(runtime);
    CHECK(saw_change);
    return true;
}

// Checks that assume scopes return a stable value without mutation
static bool test_assume_scope_stabilises_loads(void)
{
    Runtime runtime = runtime_create();

    CHECK(runtime != NULL);

    runtime_store(runtime, "count", int_value(100));
    runtime_assume_begin(runtime, "count", int_value(100));

    for (int i = 0; i < 100; i++) {
        Value loaded = runtime_load(runtime, "count");

        CHECK(loaded.kind == VALUE_KIND_INT);
        CHECK(loaded.as.integer == 100);
    }

    runtime_assume_end(runtime, "count");
    runtime_destroy(runtime);
    return true;
}

// Checks that stores cannot modify variables inside assume scopes
static bool test_assume_scope_rejects_stores(void)
{
    Runtime runtime = runtime_create();
    Value loaded;

    CHECK(runtime != NULL);

    runtime_store(runtime, "alive", bool_value(VALUE_TRUE));
    runtime_assume_begin(runtime, "alive", bool_value(VALUE_TRUE));
    runtime_store(runtime, "alive", bool_value(VALUE_FALSE));

    loaded = runtime_load(runtime, "alive");
    CHECK(loaded.kind == VALUE_KIND_BOOL);
    CHECK(loaded.as.boolean == VALUE_TRUE);

    runtime_assume_end(runtime, "alive");
    runtime_destroy(runtime);
    return true;
}

// Runs runtime tests through the shared pass/fail counter
int main(void)
{
    struct TestRunner runner;

    test_runner_init(&runner, "runtime_tests");
    test_runner_run(&runner, "runtime_equal_compares_representations",
                    test_runtime_equal_compares_representations);
    test_runner_run(&runner, "runtime_orders_numeric_values",
                    test_runtime_orders_numeric_values);
    test_runner_run(&runner, "runtime_integer_bounds",
                    test_runtime_integer_bounds);
    test_runner_run(&runner, "store_and_load_round_trips_values",
                    test_store_and_load_round_trips_values);
    test_runner_run(&runner, "store_replaces_existing_value",
                    test_store_replaces_existing_value);
    test_runner_run(&runner, "store_copies_string_values",
                    test_store_copies_string_values);
    test_runner_run(&runner, "load_eventually_applies_boolean_mutation",
                    test_load_eventually_applies_boolean_mutation);
    test_runner_run(&runner, "load_eventually_applies_float_mutation",
                    test_load_eventually_applies_float_mutation);
    test_runner_run(&runner, "assume_scope_stabilises_loads",
                    test_assume_scope_stabilises_loads);
    test_runner_run(&runner, "assume_scope_rejects_stores",
                    test_assume_scope_rejects_stores);

    return test_runner_finish(&runner);
}
