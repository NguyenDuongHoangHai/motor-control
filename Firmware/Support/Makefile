FIRMWARE_DIR := Firmware
SUPPORT_DIR := $(FIRMWARE_DIR)/Support
VENDOR_DIR := $(FIRMWARE_DIR)/Vendor

TOOLCHAIN ?= $(SUPPORT_DIR)/Toolchain/bin/arm-none-eabi-
CC := $(TOOLCHAIN)gcc.exe
OBJCOPY := $(TOOLCHAIN)objcopy.exe
SIZE := $(TOOLCHAIN)size.exe

BUILD_DIR := $(FIRMWARE_DIR)/Build
TARGET := $(BUILD_DIR)/motor-control-prototype
LINKER_SCRIPT := $(SUPPORT_DIR)/Linker/STM32G474RETX_FLASH.ld

INCLUDES := -I$(FIRMWARE_DIR)/Inc \
            -I$(VENDOR_DIR)/CMSIS/Device/ST/STM32G4xx/Include \
            -I$(VENDOR_DIR)/CMSIS/Core/ARM/CMSIS_5/CMSIS/Core/Include

CFLAGS := -std=c11 -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard \
          -DSTM32G474xx -Wall -Wextra -Werror -ffunction-sections -fdata-sections \
          -fno-math-errno -Og -g3
LDFLAGS := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard \
           -T$(LINKER_SCRIPT) -Wl,--gc-sections,-Map,$(TARGET).map --specs=nano.specs --specs=nosys.specs

C_SOURCES := \
    Firmware/Src/main.c \
    Firmware/Src/motor_control_app.c \
    Firmware/Src/platform.c \
    Firmware/Src/foc_current_loop.c \
    Firmware/Src/tim1_pwm.c \
    Firmware/Src/adc_current.c \
    $(VENDOR_DIR)/CMSIS/Device/ST/STM32G4xx/Source/Templates/system_stm32g4xx.c

STARTUP := $(VENDOR_DIR)/CMSIS/Device/ST/STM32G4xx/Source/Templates/gcc/startup_stm32g474xx.s

.PHONY: all clean size

all: $(TARGET).elf $(TARGET).bin size

$(BUILD_DIR):
	@powershell -NoProfile -Command "New-Item -ItemType Directory -Force -Path '$(BUILD_DIR)' | Out-Null"

$(TARGET).elf: $(C_SOURCES) $(STARTUP) $(LINKER_SCRIPT) | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) $(C_SOURCES) $(STARTUP) $(LDFLAGS) -o $@

$(TARGET).bin: $(TARGET).elf
	$(OBJCOPY) -O binary $< $@

size: $(TARGET).elf
	$(SIZE) $<

clean:
	@powershell -NoProfile -Command "if (Test-Path '$(BUILD_DIR)') { Remove-Item -Recurse -Force '$(BUILD_DIR)' }"
