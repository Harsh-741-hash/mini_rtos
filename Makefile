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

# The scheduler also runs on the PC, where GCC can check every memory access.
$(BUILD)/host_sched: tests/host_sched.c src/sched.c src/sched.h src/task.h src/list.h Makefile
	@mkdir -p $(@D)
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -Werror -Isrc \
		-fsanitize=address,undefined -fno-sanitize-recover=all \
		tests/host_sched.c src/sched.c -o $@

test: $(TEST_ELFS) $(BUILD)/host_sched
	$(BUILD)/host_sched
	python3 tests/run.py $(TEST_ELFS)

clean:
	rm -rf $(BUILD)

-include $(OBJS:.o=.d) $(TEST_OBJS:.o=.d)

.PHONY: all run test clean
