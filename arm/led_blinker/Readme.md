# WeAct Black Pill (STM32F411CEU6) — Timer Blink (96 MHz)

Minimal STM32F4 HAL project configured to run the CPU at **96 MHz** (with an exact **48 MHz** USB OTG FS clock) and blink the onboard `PC13` user LED at **2 Hz** (2 blinks per second) using **TIM2** hardware interrupts.

## Project Files
- `main.c` — System clock configuration (96 MHz SYSCLK / 48 MHz USB), `PC13` GPIO init, `TIM2` interrupt setup, and `__WFI()` sleep loop.
- `stm32f4xx_hal_conf.h` — Enables required HAL modules and sets the `25 MHz` HSE crystal value.
- `startup_stm32f411xe.s` — Arm Cortex-M4 startup code (`Reset_Handler`) and full STM32F411xE interrupt vector table.
- `STM32F411CEUx_FLASH.ld` — Linker script mapping 512 KB Flash (`0x08000000`) and 128 KB SRAM (`0x20000000`).
- `Makefile` — Builds `.elf`, `.hex`, and `.bin` artifacts and flashes via `dfu-util`.

## Prerequisites
- `arm-none-eabi-gcc` toolchain
- `make`
- `dfu-util`
- Local copy of [STM32CubeF4](https://github.com)

## Build
Set `CUBE_DIR` inside `Makefile` (or pass it on the command line) to the absolute path of your `STM32CubeF4` directory:

```bash
make CUBE_DIR=/your/absolute/path/to/STM32CubeF4
```

## Enter DFU Bootloader Mode
1. Connect the Black Pill to your computer via its **USB-C** port.
2. Press and hold the **`BOOT0`** button.
3. Press and release the **`NRST`** (Reset) button while still holding `BOOT0`.
4. Release the **`BOOT0`** button after ~0.5 seconds.
5. Verify the board appears in DFU mode (`0483:df11` STM32 Bootloader):
   ```bash
   dfu-util -l
   ```
   *(You should see `Found DFU: [0483:df11] ... alt=0, name="@Internal Flash  /0x08000000/04*016Kg,01*064Kg,07*128Kg"`)*

## Flash via USB DFU
Once the board is in DFU mode, flash `build/blackpill_blink.bin` to `0x08000000`:

```bash
make flash
```

*(Note: If the LED does not start blinking immediately after `dfu-util` finishes, press the **`NRST`** button once to exit the bootloader.)*
