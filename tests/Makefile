CC ?= gcc
CFLAGS ?= -Wall -Wextra -g
CPPFLAGS ?= -I../src

RUNTIME_SRC = ../src/runtime.c
TEST_SRC = runtime_tests.c
TARGET = runtime_tests

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(TEST_SRC) $(RUNTIME_SRC) ../include/runtime.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(TEST_SRC) $(RUNTIME_SRC) -o $(TARGET)

test: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET)
