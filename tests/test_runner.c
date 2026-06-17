#include "test_runner.h"

#include <stdio.h>

void test_runner_init(TestRunner runner, const char *suite_name) {
    if (runner == NULL) {
        return;
    }

    runner->suite_name = suite_name;
    runner->passed = 0;
    runner->failed = 0;
}

void test_runner_run(TestRunner runner, const char *test_name,
                     TestFunction test_function) {
    bool passed;

    if (runner == NULL || test_function == NULL) {
        return;
    }

    passed = test_function();

    if (passed) {
        runner->passed++;
        printf("PASS %s\n", test_name);
    } else {
        runner->failed++;
        printf("FAIL %s\n", test_name);
    }
}

int test_runner_finish(TestRunner runner) {
    size_t total;

    if (runner == NULL) {
        return 1;
    }

    total = runner->passed + runner->failed;

    printf("%s: %zu/%zu passed, %zu/%zu failed\n", runner->suite_name,
           runner->passed, total, runner->failed, total);

    return runner->failed == 0 ? 0 : 1;
}
