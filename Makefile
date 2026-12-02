CC = clang
CSTD ?= c2x
CPPFLAGS = -Iinclude
WARNINGS = -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wstrict-prototypes
COMMON_FLAGS = -std=$(CSTD) $(WARNINGS)
DEBUG_FLAGS = -O0 -g -fsanitize=address,undefined -fno-omit-frame-pointer
RELEASE_FLAGS = -O2 -DNDEBUG
ISA_FILES = src/isa.c include/tinyisa/isa.h

.PHONY: all debug release check test-debug test-release demo-debug demo-release clean

all: debug release

debug: build/debug/test_isa build/debug/isa_demo

release: build/release/test_isa build/release/isa_demo

build/debug/test_isa: $(ISA_FILES) tests/test_isa.c
	@mkdir -p build/debug
	$(CC) $(CPPFLAGS) $(COMMON_FLAGS) $(DEBUG_FLAGS) src/isa.c tests/test_isa.c -o $@

build/debug/isa_demo: $(ISA_FILES) tools/isa_demo.c
	@mkdir -p build/debug
	$(CC) $(CPPFLAGS) $(COMMON_FLAGS) $(DEBUG_FLAGS) src/isa.c tools/isa_demo.c -o $@

build/release/test_isa: $(ISA_FILES) tests/test_isa.c
	@mkdir -p build/release
	$(CC) $(CPPFLAGS) $(COMMON_FLAGS) $(RELEASE_FLAGS) src/isa.c tests/test_isa.c -o $@

build/release/isa_demo: $(ISA_FILES) tools/isa_demo.c
	@mkdir -p build/release
	$(CC) $(CPPFLAGS) $(COMMON_FLAGS) $(RELEASE_FLAGS) src/isa.c tools/isa_demo.c -o $@

test-debug: build/debug/test_isa
	./build/debug/test_isa

test-release: build/release/test_isa
	./build/release/test_isa

check: test-debug test-release

demo-debug: build/debug/isa_demo
	./build/debug/isa_demo

demo-release: build/release/isa_demo
	./build/release/isa_demo

clean:
	rm -rf build
