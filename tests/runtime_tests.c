#include "../include/runtime.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static Value bool_value(BoolValue value)
{
    Value result;

    result.kind = VALUE_KIND_BOOL;
    result.as.boolean = value;
    return result;
}

static Value int_value(int value)
{
    Value result;

    result.kind = VALUE_KIND_INT;
    result.as.integer = value;
    return result;
}

static Value string_value(char *value)
{
    Value result;

    result.kind = VALUE_KIND_STRING;
    result.as.string = value;
    return result;
}

static void test_runtime_equal_compares_representations(void)
{
    assert(runtime_equal(bool_value(VALUE_TRUE), bool_value(VALUE_TRUE)));
    assert(!runtime_equal(bool_value(VALUE_TRUE), bool_value(VALUE_FALSE)));
    assert(runtime_equal(int_value(42), int_value(42)));
    assert(!runtime_equal(int_value(42), int_value(41)));
    assert(runtime_equal(string_value("alive"), string_value("alive")));
    assert(!runtime_equal(string_value("alive"), string_value("laive")));
    assert(!runtime_equal(int_value(1), string_value("1")));
}

static void test_store_and_load_round_trips_values(void)
{
    Runtime runtime = runtime_create();
    Value loaded;

    assert(runtime != NULL);

    runtime_store(runtime, "alive", bool_value(VALUE_TRUE));
    loaded = runtime_load(runtime, "alive");
    assert(loaded.kind == VALUE_KIND_BOOL);

    runtime_store(runtime, "count", int_value(100));
    loaded = runtime_load(runtime, "count");
    assert(loaded.kind == VALUE_KIND_INT);
    assert(loaded.as.integer >= 93);
    assert(loaded.as.integer <= 107);

    runtime_store(runtime, "key", string_value("alive"));
    loaded = runtime_load(runtime, "key");
    assert(loaded.kind == VALUE_KIND_STRING);
    assert(loaded.as.string != NULL);
    assert(strlen(loaded.as.string) == strlen("alive"));

    runtime_destroy(runtime);
}

static void test_store_replaces_existing_value(void)
{
    Runtime runtime = runtime_create();
    Value loaded;

    assert(runtime != NULL);

    runtime_store(runtime, "answer", int_value(41));
    runtime_store(runtime, "answer", int_value(42));
    loaded = runtime_load(runtime, "answer");

    assert(loaded.kind == VALUE_KIND_INT);
    assert(loaded.as.integer >= 40);
    assert(loaded.as.integer <= 44);

    runtime_destroy(runtime);
}

static void test_store_copies_string_values(void)
{
    Runtime runtime = runtime_create();
    char text[] = "alive";
    Value loaded;

    assert(runtime != NULL);

    runtime_store(runtime, "key", string_value(text));
    text[0] = 'x';

    loaded = runtime_load(runtime, "key");
    assert(loaded.kind == VALUE_KIND_STRING);
    assert(loaded.as.string != NULL);
    assert(strlen(loaded.as.string) == strlen("alive"));
    assert(loaded.as.string[0] != 'x');

    runtime_destroy(runtime);
}

static void test_load_eventually_applies_boolean_mutation(void)
{
    Runtime runtime = runtime_create();
    int i;
    bool saw_false = false;

    assert(runtime != NULL);

    runtime_store(runtime, "alive", bool_value(VALUE_TRUE));

    for (i = 0; i < 20000; i++) {
        Value loaded = runtime_load(runtime, "alive");

        assert(loaded.kind == VALUE_KIND_BOOL);
        if (loaded.as.boolean == VALUE_FALSE) {
            saw_false = true;
            break;
        }
    }

    assert(saw_false);
    runtime_destroy(runtime);
}

int main(void)
{
    test_runtime_equal_compares_representations();
    test_store_and_load_round_trips_values();
    test_store_replaces_existing_value();
    test_store_copies_string_values();
    test_load_eventually_applies_boolean_mutation();

    puts("runtime_tests: ok");
    return 0;
}
