CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2
CPPFLAGS ?= -Iinclude
LDFLAGS ?=

TARGET := build/aetheros
TEST_TARGET := build/test_ai_protocol
HEADERS := include/aetheros.h include/ai_protocol.h
SOURCES := src/main.c src/system_info.c src/process_manager.c src/process_monitor.c src/ai_protocol.c src/ai_client.c
OBJECTS := $(SOURCES:src/%.c=build/%.o)

.PHONY: all clean run test

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(OBJECTS) $(LDFLAGS) -o $@

build/%.o: src/%.c $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(TEST_TARGET): tests/test_ai_protocol.c src/ai_protocol.c $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_ai_protocol.c src/ai_protocol.c -o $@

test: $(TEST_TARGET)
	./$(TEST_TARGET)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -rf build
