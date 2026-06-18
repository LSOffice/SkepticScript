CC ?= gcc
CFLAGS ?= -std=c17 -Wall -Wextra -pedantic -g
CPPFLAGS ?= -Iinclude -Isrc

BUILD_DIR := build

SKEPTIC      := $(BUILD_DIR)/skeptic
RUNTIME_TEST := $(BUILD_DIR)/runtime_tests
FRONTEND_TEST := $(BUILD_DIR)/frontend_tests

SKEPTIC_SRC := src/main.c src/vm.c src/lexer.c src/ast.c src/parser.c src/bytecode.c src/compiler.c src/runtime.c src/var_bst.c
TEST_RUNNER_SRC := tests/test_runner.c
RUNTIME_TEST_SRC := tests/runtime_tests.c src/runtime.c src/var_bst.c $(TEST_RUNNER_SRC)
FRONTEND_TEST_SRC := tests/frontend_tests.c src/lexer.c src/ast.c src/parser.c src/bytecode.c src/compiler.c $(TEST_RUNNER_SRC)

.PHONY: all test clean

all: $(SKEPTIC) $(RUNTIME_TEST) $(FRONTEND_TEST)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(SKEPTIC): $(SKEPTIC_SRC) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SKEPTIC_SRC) -o $(SKEPTIC)

$(RUNTIME_TEST): $(RUNTIME_TEST_SRC) include/runtime.h include/var_bst.h tests/test_runner.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(RUNTIME_TEST_SRC) -o $(RUNTIME_TEST)

$(FRONTEND_TEST): $(FRONTEND_TEST_SRC) include/lexer.h include/token.h include/ast.h include/parser.h include/bytecode.h include/compiler.h src/ast.c src/parser.c src/bytecode.c src/compiler.c tests/test_runner.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(FRONTEND_TEST_SRC) -o $(FRONTEND_TEST)

test: all
	./$(RUNTIME_TEST)
	./$(FRONTEND_TEST)

clean:
	rm -rf $(BUILD_DIR)
