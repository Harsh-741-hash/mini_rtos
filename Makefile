CC    := arm-none-eabi-gcc
SIZE  := arm-none-eabi-size
QEMU  := qemu-system-arm

BUILD := build
ELF   := $(BUILD)/mini-rtos.elf
SRCS  := $(wildcard src/*.c)
OBJS  := $(SRCS:src/%.c=$(BUILD)/%.o)

CPU     := -mcpu=cortex-m3 -mthumb
CFLAGS  := $(CPU) -std=gnu11 -O1 -g -ffreestanding -Wall -Wextra -Werror
CFLAGS  += -ffunction-sections -fdata-sections
# Stop GCC turning the startup loops into memcpy/memset calls, which we don't have.
CFLAGS  += -fno-tree-loop-distribute-patterns
LDFLAGS := $(CPU) -nostdlib -T linker.ld -Wl,--gc-sections,--fatal-warnings
LDFLAGS += -Wl,-Map=$(BUILD)/mini-rtos.map

all: $(ELF)

$(ELF): $(OBJS) linker.ld
	$(CC) $(LDFLAGS) $(OBJS) -lgcc -o $@
	$(SIZE) $@

$(BUILD)/%.o: src/%.c Makefile | $(BUILD)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD):
	mkdir -p $@

# Quit QEMU with Ctrl-A, then X.
run: $(ELF)
	$(QEMU) -M mps2-an385 -nographic -kernel $(ELF)

clean:
	rm -rf $(BUILD)

-include $(OBJS:.o=.d)

.PHONY: all run clean
