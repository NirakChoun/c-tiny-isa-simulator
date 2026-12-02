ifeq ($(origin CC),default)
CC := clang
endif
CC ?= clang
CSTD ?= c23
WARNINGS ?= -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wstrict-prototypes
CFLAGS ?= -Werror
COMMON_FLAGS = -std=$(CSTD) $(WARNINGS) $(CFLAGS)
DEBUG_FLAGS ?= -O0 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined
RELEASE_FLAGS ?= -O2

SOURCES = src/isa.c src/machine.c tests/test_isa.c tests/test_machine.c tools/isa_demo.c
DEBUG_OBJECTS = $(addprefix build/debug/,$(SOURCES:.c=.o))
RELEASE_OBJECTS = $(addprefix build/release/,$(SOURCES:.c=.o))
DEPS = $(DEBUG_OBJECTS:.o=.d) $(RELEASE_OBJECTS:.o=.d)

.PHONY: all debug release check test test-debug test-release demo-debug demo-release clean

all: debug release

debug: build/debug/test_isa build/debug/test_machine build/debug/isa_demo
release: build/release/test_isa build/release/test_machine build/release/isa_demo

# Separate object trees allow parallel and incremental builds. Keep assertions on.
build/debug/%.o: %.c Makefile
	@mkdir -p $(dir $@)
	$(CC) -Iinclude $(CPPFLAGS) $(COMMON_FLAGS) $(DEBUG_FLAGS) -UNDEBUG -MMD -MP -c $< -o $@

build/release/%.o: %.c Makefile
	@mkdir -p $(dir $@)
	$(CC) -Iinclude $(CPPFLAGS) $(COMMON_FLAGS) $(RELEASE_FLAGS) -UNDEBUG -MMD -MP -c $< -o $@

build/debug/test_isa: build/debug/src/isa.o build/debug/tests/test_isa.o
	$(CC) $(DEBUG_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/debug/test_machine: build/debug/src/machine.o build/debug/tests/test_machine.o
	$(CC) $(DEBUG_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/debug/isa_demo: build/debug/src/isa.o build/debug/tools/isa_demo.o
	$(CC) $(DEBUG_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/release/test_isa: build/release/src/isa.o build/release/tests/test_isa.o
	$(CC) $(RELEASE_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/release/test_machine: build/release/src/machine.o build/release/tests/test_machine.o
	$(CC) $(RELEASE_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/release/isa_demo: build/release/src/isa.o build/release/tools/isa_demo.o
	$(CC) $(RELEASE_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

test-debug: build/debug/test_isa build/debug/test_machine
	./build/debug/test_isa
	./build/debug/test_machine

test-release: build/release/test_isa build/release/test_machine
	./build/release/test_isa
	./build/release/test_machine

check test: test-debug test-release

demo-debug: build/debug/isa_demo
	./build/debug/isa_demo

demo-release: build/release/isa_demo
	./build/release/isa_demo

clean:
	rm -rf build

-include $(DEPS)
