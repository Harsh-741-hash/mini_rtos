CC    := arm-none-eabi-gcc
HOSTCC := gcc
SIZE  := arm-none-eabi-size
QEMU  := qemu-system-arm

BUILD := build
ELF   := $(BUILD)/mini-rtos.elf
SRCS  := $(wildcard src/*.c)
OBJS  := $(SRCS:src/%.c=$(BUILD)/%.o)

# Every test is its own program: everything in src except main, plus test.c.
TEST_SRCS := $(wildcard tests/test_*.c tests/selftest_*.c)
TEST_ELFS := $(TEST_SRCS:tests/%.c=$(BUILD)/tests/%.elf)
TEST_OBJS := $(TEST_ELFS:.elf=.o) $(BUILD)/tests/test.o
TEST_BASE := $(filter-out $(BUILD)/main.o,$(OBJS)) $(BUILD)/tests/test.o

CPU     := -mcpu=cortex-m3 -mthumb
CFLAGS  := $(CPU) -std=gnu11 -O1 -g -ffreestanding -Wall -Wextra -Werror
CFLAGS  += -ffunction-sections -fdata-sections
# Stop GCC turning the startup loops into memcpy/memset calls, which we don't have.
CFLAGS  += -fno-tree-loop-distribute-patterns
LDFLAGS := $(CPU) -nostdlib -T linker.ld -Wl,--gc-sections,--fatal-warnings

all: $(ELF)

$(ELF): $(OBJS) linker.ld
	$(CC) $(LDFLAGS) -Wl,-Map=$(BUILD)/mini-rtos.map $(OBJS) -lgcc -o $@
	$(SIZE) $@

$(BUILD)/%.o: src/%.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/tests/%.o: tests/%.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -Isrc -MMD -MP -c $< -o $@

$(TEST_ELFS): %.elf: %.o $(TEST_BASE) linker.ld
	$(CC) $(LDFLAGS) $(filter %.o,$^) -lgcc -o $@

# Quit QEMU with Ctrl-A, then X.
run: $(ELF)
	$(QEMU) -M mps2-an385 -nographic -kernel $(ELF)

# The scheduling logic also runs on the PC, where GCC can check every memory
# access.
HOST_TESTS := $(BUILD)/host_sched $(BUILD)/host_mutex

$(BUILD)/host_sched: tests/host_sched.c src/sched.c
$(BUILD)/host_mutex: tests/host_mutex.c src/mutex.c src/sched.c

$(HOST_TESTS): $(wildcard src/*.h) Makefile
	@mkdir -p $(@D)
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -Werror -Isrc \
		-fsanitize=address,undefined -fno-sanitize-recover=all \
		$(filter %.c,$^) -o $@

test: $(ELF) $(TEST_ELFS) $(HOST_TESTS)
	$(BUILD)/host_sched
	$(BUILD)/host_mutex
	python3 tests/run.py $(ELF) $(TEST_ELFS)

# Lets GCC follow the paths through the code and look for mistakes, with more
# warnings than the normal build.
analyze: $(SRCS:src/%.c=analyze-%)

analyze-%: src/%.c
	$(CC) $(CFLAGS) -O2 -fanalyzer -Wshadow -Wconversion -Wundef \
		-Wstrict-prototypes -Wcast-align=strict -c $< -o /dev/null

# Shows priority inversion and how the mutex avoids it, from a real run.
timeline: $(BUILD)/tests/test_inversion.elf
	$(QEMU) -M mps2-an385 -display none -monitor none -serial stdio \
		-semihosting -icount shift=5,sleep=off -kernel $< < /dev/null \
		> $(BUILD)/trace.txt
	python3 tools/timeline.py $(BUILD)/timeline.svg \
		--panel "With a semaphore as the lock" 198 262 \
		--panel "With a mutex, which passes on the priority" 398 462 \
		< $(BUILD)/trace.txt

clean:
	rm -rf $(BUILD)

-include $(OBJS:.o=.d) $(TEST_OBJS:.o=.d)

.PHONY: all run test analyze timeline clean
