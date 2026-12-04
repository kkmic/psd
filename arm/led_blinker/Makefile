# ==============================================================================
# SET THIS TO YOUR ABSOLUTE PATH TO STM32CubeF4
# ==============================================================================
CUBE_DIR = /home/kirill/work/STM32CubeF4

TARGET = blackpill_blink
BUILD_DIR = build

# Toolchain
CC      = arm-none-eabi-gcc
AS      = arm-none-eabi-gcc -x assembler-with-cpp
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size

# MCU flags (Cortex-M4 with hardware single-precision FPU)
MCU = -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard

# Preprocessor defines (25 MHz HSE crystal on WeAct Black Pill)
DEFS = -DSTM32F411xE -DUSE_HAL_DRIVER -DHSE_VALUE=25000000U

# Include directories
INCLUDES = \
  -I. \
  -I$(CUBE_DIR)/Drivers/STM32F4xx_HAL_Driver/Inc \
  -I$(CUBE_DIR)/Drivers/STM32F4xx_HAL_Driver/Inc/Legacy \
  -I$(CUBE_DIR)/Drivers/CMSIS/Device/ST/STM32F4xx/Include \
  -I$(CUBE_DIR)/Drivers/CMSIS/Include

# C source files (Application + CMSIS system init + minimal required HAL drivers)
HAL_SRC = $(CUBE_DIR)/Drivers/STM32F4xx_HAL_Driver/Src
C_SOURCES = \
  main.c \
  $(CUBE_DIR)/Drivers/CMSIS/Device/ST/STM32F4xx/Source/Templates/system_stm32f4xx.c \
  $(HAL_SRC)/stm32f4xx_hal.c \
  $(HAL_SRC)/stm32f4xx_hal_cortex.c \
  $(HAL_SRC)/stm32f4xx_hal_rcc.c \
  $(HAL_SRC)/stm32f4xx_hal_rcc_ex.c \
  $(HAL_SRC)/stm32f4xx_hal_flash.c \
  $(HAL_SRC)/stm32f4xx_hal_flash_ex.c \
  $(HAL_SRC)/stm32f4xx_hal_pwr.c \
  $(HAL_SRC)/stm32f4xx_hal_pwr_ex.c \
  $(HAL_SRC)/stm32f4xx_hal_gpio.c \
  $(HAL_SRC)/stm32f4xx_hal_dma.c \
  $(HAL_SRC)/stm32f4xx_hal_tim.c \
  $(HAL_SRC)/stm32f4xx_hal_tim_ex.c

ASM_SOURCES = startup_stm32f411xe.s

# Compiler & Linker flags
CFLAGS  = $(MCU) $(DEFS) $(INCLUDES) -O2 -g3 -Wall -fdata-sections -ffunction-sections
ASFLAGS = $(MCU) -g3 -fdata-sections -ffunction-sections
LDSCRIPT = STM32F411CEUx_FLASH.ld
LDFLAGS = $(MCU) -specs=nano.specs -specs=nosys.specs -T$(LDSCRIPT) \
          -Wl,-Map=$(BUILD_DIR)/$(TARGET).map,--cref -Wl,--gc-sections

# Object files
OBJECTS  = $(addprefix $(BUILD_DIR)/,$(notdir $(C_SOURCES:.c=.o)))
vpath %.c $(sort $(dir $(C_SOURCES)))
OBJECTS += $(addprefix $(BUILD_DIR)/,$(notdir $(ASM_SOURCES:.s=.o)))
vpath %.s $(sort $(dir $(ASM_SOURCES)))

all: $(BUILD_DIR)/$(TARGET).elf $(BUILD_DIR)/$(TARGET).bin #$(BUILD_DIR)/$(TARGET).hex

$(BUILD_DIR)/%.o: %.c Makefile | $(BUILD_DIR)
	$(CC) -c $(CFLAGS) $< -o $@

$(BUILD_DIR)/%.o: %.s Makefile | $(BUILD_DIR)
	$(AS) -c $(ASFLAGS) $< -o $@

$(BUILD_DIR)/$(TARGET).elf: $(OBJECTS) Makefile
	$(CC) $(OBJECTS) $(LDFLAGS) -o $@
	$(SIZE) $@

# $(BUILD_DIR)/%.hex: $(BUILD_DIR)/%.elf | $(BUILD_DIR)
# 	$(OBJCOPY) -O ihex $< $@

$(BUILD_DIR)/%.bin: $(BUILD_DIR)/%.elf | $(BUILD_DIR)
	$(OBJCOPY) -O binary -S $< $@

$(BUILD_DIR):
	mkdir -p $@

# stflash: $(BUILD_DIR)/$(TARGET).bin
# 	st-flash --reset write $< 0x08000000

flash: $(BUILD_DIR)/$(TARGET).bin
	cp $< $(BUILD_DIR)/$(TARGET).dfu
	dfu-suffix -v 0483 -p df11 -a $(BUILD_DIR)/$(TARGET).dfu
	dfu-util -a 0 -s 0x08000000:leave -D $<

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all clean flash
