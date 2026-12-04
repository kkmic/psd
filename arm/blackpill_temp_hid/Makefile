# ==============================================================================
# SET THIS TO YOUR ABSOLUTE PATH TO STM32CubeF4
# ==============================================================================
CUBE_DIR = /home/kirill/work/STM32CubeF4

TARGET = blackpill_temp_hid
BUILD_DIR = build

CC      = arm-none-eabi-gcc
AS      = arm-none-eabi-gcc -x assembler-with-cpp
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size

MCU = -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
DEFS = -DSTM32F411xE -DUSE_HAL_DRIVER -DHSE_VALUE=25000000U

USB_MW = $(CUBE_DIR)/Middlewares/ST/STM32_USB_Device_Library

INCLUDES = \
  -I. \
  -I$(CUBE_DIR)/Drivers/STM32F4xx_HAL_Driver/Inc \
  -I$(CUBE_DIR)/Drivers/STM32F4xx_HAL_Driver/Inc/Legacy \
  -I$(CUBE_DIR)/Drivers/CMSIS/Device/ST/STM32F4xx/Include \
  -I$(CUBE_DIR)/Drivers/CMSIS/Include \
  -I$(USB_MW)/Core/Inc \
  -I$(USB_MW)/Class/CustomHID/Inc

HAL_SRC = $(CUBE_DIR)/Drivers/STM32F4xx_HAL_Driver/Src

C_SOURCES = \
  main.c \
  usbd_conf.c \
  usbd_desc.c \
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
  $(HAL_SRC)/stm32f4xx_hal_adc.c \
  $(HAL_SRC)/stm32f4xx_hal_adc_ex.c \
  $(HAL_SRC)/stm32f4xx_hal_tim.c \
  $(HAL_SRC)/stm32f4xx_hal_tim_ex.c \
  $(HAL_SRC)/stm32f4xx_hal_pcd.c \
  $(HAL_SRC)/stm32f4xx_hal_pcd_ex.c \
  $(HAL_SRC)/stm32f4xx_ll_usb.c \
  $(USB_MW)/Core/Src/usbd_core.c \
  $(USB_MW)/Core/Src/usbd_ctlreq.c \
  $(USB_MW)/Core/Src/usbd_ioreq.c \
  $(USB_MW)/Class/CustomHID/Src/usbd_customhid.c

ASM_SOURCES = startup_stm32f411xe.s

CFLAGS  = $(MCU) $(DEFS) $(INCLUDES) -O2 -g3 -Wall -fdata-sections -ffunction-sections
ASFLAGS = $(MCU) -g3 -fdata-sections -ffunction-sections
LDSCRIPT = STM32F411CEUx_FLASH.ld
LDFLAGS = $(MCU) -specs=nano.specs -specs=nosys.specs -T$(LDSCRIPT) \
          -Wl,-Map=$(BUILD_DIR)/$(TARGET).map,--cref -Wl,--gc-sections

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

flash: $(BUILD_DIR)/$(TARGET).bin
# 	cp $< $(BUILD_DIR)/$(TARGET).dfu
# 	dfu-suffix -v 0483 -p df11 -a $(BUILD_DIR)/$(TARGET).dfu
	dfu-util -a 0 -s 0x08000000:leave -D $(BUILD_DIR)/$(TARGET).bin

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all clean flash
