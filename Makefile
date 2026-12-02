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

SOURCES = src/isa.c src/machine.c src/execute.c tests/test_execute.c tests/test_isa.c tests/test_machine.c tools/isa_demo.c tests/test_run.c tools/run_demo.c src/program.c tests/test_program.c tests/test_program_faults.c tools/load_demo.c src/bitfield.c tests/test_bitfield.c tests/test_bitfield_unsupported.c tools/bitfield_demo.c tools/tinyisa.c
DEBUG_OBJECTS = $(addprefix build/debug/,$(SOURCES:.c=.o))
RELEASE_OBJECTS = $(addprefix build/release/,$(SOURCES:.c=.o))
DEPS = $(DEBUG_OBJECTS:.o=.d) $(RELEASE_OBJECTS:.o=.d) build/debug/src/program_fault.d build/release/src/program_fault.d build/debug/src/bitfield_unsupported.d build/release/src/bitfield_unsupported.d

.PHONY: all debug release check test test-debug test-release demo-debug demo-release run-demo-debug run-demo-release load-demo-debug load-demo-release clean bitfield-demo-debug bitfield-demo-release

all: debug release

debug: build/debug/tinyisa build/debug/test_isa build/debug/test_machine build/debug/test_execute build/debug/isa_demo build/debug/test_run build/debug/run_demo build/debug/test_program build/debug/test_program_faults build/debug/load_demo build/debug/test_bitfield build/debug/test_bitfield_unsupported build/debug/bitfield_demo
release: build/release/tinyisa build/release/test_isa build/release/test_machine build/release/test_execute build/release/isa_demo build/release/test_run build/release/run_demo build/release/test_program build/release/test_program_faults build/release/load_demo build/release/test_bitfield build/release/test_bitfield_unsupported build/release/bitfield_demo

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

build/debug/test_execute: build/debug/src/isa.o build/debug/src/machine.o build/debug/src/execute.o build/debug/tests/test_execute.o
	$(CC) $(DEBUG_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/debug/test_run: build/debug/src/isa.o build/debug/src/machine.o build/debug/src/execute.o build/debug/tests/test_run.o
	$(CC) $(DEBUG_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/debug/run_demo: build/debug/src/isa.o build/debug/src/machine.o build/debug/src/execute.o build/debug/tools/run_demo.o
	$(CC) $(DEBUG_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

# Fault injection is confined to a separate loader object used by one test.
build/debug/src/program_fault.o: src/program.c Makefile
	@mkdir -p $(dir $@)
	$(CC) -Iinclude $(CPPFLAGS) $(COMMON_FLAGS) $(DEBUG_FLAGS) -UNDEBUG -MMD -MP -DTINYISA_TEST_FAULTS -c $< -o $@

build/debug/test_program: build/debug/src/isa.o build/debug/src/machine.o build/debug/src/execute.o build/debug/src/program.o build/debug/tests/test_program.o
	$(CC) $(DEBUG_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/debug/test_program_faults: build/debug/src/machine.o build/debug/src/program_fault.o build/debug/tests/test_program_faults.o
	$(CC) $(DEBUG_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/debug/load_demo: build/debug/src/isa.o build/debug/src/machine.o build/debug/src/execute.o build/debug/src/program.o build/debug/tools/load_demo.o
	$(CC) $(DEBUG_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/debug/isa_demo: build/debug/src/isa.o build/debug/tools/isa_demo.o
	$(CC) $(DEBUG_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/release/test_isa: build/release/src/isa.o build/release/tests/test_isa.o
	$(CC) $(RELEASE_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/release/test_machine: build/release/src/machine.o build/release/tests/test_machine.o
	$(CC) $(RELEASE_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/release/test_execute: build/release/src/isa.o build/release/src/machine.o build/release/src/execute.o build/release/tests/test_execute.o
	$(CC) $(RELEASE_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/release/test_run: build/release/src/isa.o build/release/src/machine.o build/release/src/execute.o build/release/tests/test_run.o
	$(CC) $(RELEASE_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/release/run_demo: build/release/src/isa.o build/release/src/machine.o build/release/src/execute.o build/release/tools/run_demo.o
	$(CC) $(RELEASE_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

# Fault injection is confined to a separate loader object used by one test.
build/release/src/program_fault.o: src/program.c Makefile
	@mkdir -p $(dir $@)
	$(CC) -Iinclude $(CPPFLAGS) $(COMMON_FLAGS) $(RELEASE_FLAGS) -UNDEBUG -MMD -MP -DTINYISA_TEST_FAULTS -c $< -o $@

build/release/test_program: build/release/src/isa.o build/release/src/machine.o build/release/src/execute.o build/release/src/program.o build/release/tests/test_program.o
	$(CC) $(RELEASE_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/release/test_program_faults: build/release/src/machine.o build/release/src/program_fault.o build/release/tests/test_program_faults.o
	$(CC) $(RELEASE_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/release/load_demo: build/release/src/isa.o build/release/src/machine.o build/release/src/execute.o build/release/src/program.o build/release/tools/load_demo.o
	$(CC) $(RELEASE_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/release/isa_demo: build/release/src/isa.o build/release/tools/isa_demo.o
	$(CC) $(RELEASE_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

test-debug: build/debug/tinyisa build/debug/test_isa build/debug/test_machine build/debug/test_execute build/debug/test_run build/debug/test_program build/debug/test_program_faults build/debug/test_bitfield build/debug/test_bitfield_unsupported
	./build/debug/test_isa
	./build/debug/test_machine
	./build/debug/test_execute
	./build/debug/test_run
	./build/debug/test_program
	./build/debug/test_program_faults
	./build/debug/test_bitfield
	./build/debug/test_bitfield_unsupported
	sh tests/test_cli.sh build/debug/tinyisa

test-release: build/release/tinyisa build/release/test_isa build/release/test_machine build/release/test_execute build/release/test_run build/release/test_program build/release/test_program_faults build/release/test_bitfield build/release/test_bitfield_unsupported
	./build/release/test_isa
	./build/release/test_machine
	./build/release/test_execute
	./build/release/test_run
	./build/release/test_program
	./build/release/test_program_faults
	./build/release/test_bitfield
	./build/release/test_bitfield_unsupported
	sh tests/test_cli.sh build/release/tinyisa

check test: test-debug test-release

demo-debug: build/debug/isa_demo
	./build/debug/isa_demo

demo-release: build/release/isa_demo
	./build/release/isa_demo

run-demo-debug: build/debug/run_demo
	./build/debug/run_demo

run-demo-release: build/release/run_demo
	./build/release/run_demo

load-demo-debug: build/debug/load_demo
	./build/debug/load_demo

load-demo-release: build/release/load_demo
	./build/release/load_demo

# Exercise the unsupported-layout path without altering normal builds.
build/debug/src/bitfield_unsupported.o: src/bitfield.c Makefile
	@mkdir -p $(dir $@)
	$(CC) -Iinclude $(CPPFLAGS) $(COMMON_FLAGS) $(DEBUG_FLAGS) -UNDEBUG -MMD -MP -DTINYISA_TEST_INCOMPATIBLE_LAYOUT -c $< -o $@

build/debug/test_bitfield: build/debug/src/isa.o build/debug/src/bitfield.o build/debug/tests/test_bitfield.o
	$(CC) $(DEBUG_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/debug/test_bitfield_unsupported: build/debug/src/isa.o build/debug/src/bitfield_unsupported.o build/debug/tests/test_bitfield_unsupported.o
	$(CC) $(DEBUG_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/debug/bitfield_demo: build/debug/src/isa.o build/debug/src/bitfield.o build/debug/tools/bitfield_demo.o
	$(CC) $(DEBUG_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

bitfield-demo-debug: build/debug/bitfield_demo
	./build/debug/bitfield_demo

# Exercise the unsupported-layout path without altering normal builds.
build/release/src/bitfield_unsupported.o: src/bitfield.c Makefile
	@mkdir -p $(dir $@)
	$(CC) -Iinclude $(CPPFLAGS) $(COMMON_FLAGS) $(RELEASE_FLAGS) -UNDEBUG -MMD -MP -DTINYISA_TEST_INCOMPATIBLE_LAYOUT -c $< -o $@

build/release/test_bitfield: build/release/src/isa.o build/release/src/bitfield.o build/release/tests/test_bitfield.o
	$(CC) $(RELEASE_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/release/test_bitfield_unsupported: build/release/src/isa.o build/release/src/bitfield_unsupported.o build/release/tests/test_bitfield_unsupported.o
	$(CC) $(RELEASE_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/release/bitfield_demo: build/release/src/isa.o build/release/src/bitfield.o build/release/tools/bitfield_demo.o
	$(CC) $(RELEASE_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

bitfield-demo-release: build/release/bitfield_demo
	./build/release/bitfield_demo

build/debug/tinyisa: build/debug/src/isa.o build/debug/src/machine.o build/debug/src/execute.o build/debug/src/program.o build/debug/tools/tinyisa.o
	$(CC) $(DEBUG_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/release/tinyisa: build/release/src/isa.o build/release/src/machine.o build/release/src/execute.o build/release/src/program.o build/release/tools/tinyisa.o
	$(CC) $(RELEASE_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

clean:
	rm -rf build

-include $(DEPS)
