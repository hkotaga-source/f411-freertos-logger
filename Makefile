# FreeRTOS temperature logger for STM32F411CEU6 (Black Pill)

FREERTOS_TAG = V11.1.0
FREERTOS     = FreeRTOS-Kernel
PORT         = $(FREERTOS)/portable/GCC/ARM_CM4F

CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size

CFLAGS  = -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard \
          -O2 -g -Wall -Wextra -ffreestanding -fno-tree-loop-distribute-patterns -ffunction-sections -fdata-sections \
          -Iinclude -Isrc -I$(FREERTOS)/include -I$(PORT)
LDFLAGS = -T linker.ld -nostdlib -Wl,--gc-sections -lgcc

SRC = src/main.c src/board.c src/startup.c src/lib.c \
      $(FREERTOS)/tasks.c $(FREERTOS)/queue.c $(FREERTOS)/list.c \
      $(FREERTOS)/timers.c $(FREERTOS)/portable/MemMang/heap_4.c \
      $(PORT)/port.c

BUILD = build

all: $(BUILD)/firmware.bin

$(FREERTOS)/tasks.c:
	git clone --depth 1 --branch $(FREERTOS_TAG) https://github.com/FreeRTOS/FreeRTOS-Kernel.git $(FREERTOS)

$(BUILD)/firmware.elf: $(FREERTOS)/tasks.c $(SRC) linker.ld include/FreeRTOSConfig.h
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(SRC) $(LDFLAGS) -o $@
	$(SIZE) $@

$(BUILD)/firmware.bin: $(BUILD)/firmware.elf
	$(OBJCOPY) -O binary $< $@

flash: $(BUILD)/firmware.bin
	dfu-util -a 0 -s 0x08000000:leave -D $<

clean:
	rm -rf $(BUILD)

.PHONY: all flash clean
