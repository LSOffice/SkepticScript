#ifndef SKEPTICSCRIPT_TEST_RUNNER_H
#define SKEPTICSCRIPT_TEST_RUNNER_H

#include <stdbool.h>
#include <stddef.h>

typedef struct TestRunner *TestRunner;
typedef bool (*TestFunction)(void);

struct TestRunner {
    const char *suite_name;
    size_t passed;
    size_t failed;
};

void test_runner_init(TestRunner runner, const char *suite_name);
void test_runner_run(TestRunner runner, const char *test_name,
                     TestFunction test_function);
int test_runner_finish(TestRunner runner);

#endif
