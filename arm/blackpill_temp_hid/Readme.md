# WeAct Black Pill (STM32F411CEU6) — Internal Temp Sensor over USB CustomHID

STM32F4 HAL project configured to run the CPU at **96 MHz** (with an exact **48 MHz** USB OTG FS clock), trigger **ADC1** at **2 Hz** via **TIM2**, sample the internal die temperature sensor using **DMA**, and transmit the calibrated `float` temperature (°C) over **USB CustomHID** (`0483:5750`).

## Key Hardware & Timing Details
* **Internal Temperature Sensor Setup:** On the STM32F411, the temperature sensor is internally connected to `ADC1_IN18` (`ADC_CHANNEL_TEMPSENSOR`) and requires a minimum sampling time of **10 µs**. With `APB2 = 96 MHz` and `ADC_CLOCK_SYNC_PCLK_DIV4`, `ADCCLK = 24 MHz`, so `ADC_SAMPLETIME_480CYCLES` provides **20 µs** sampling time.
* **Factory Calibration Calculation:** Rather than relying on rough nominal slopes, this implementation uses ST's factory-calibrated 12-bit readings stored in system memory (`*TEMPSENSOR_CAL1_ADDR` at 30 °C and `*TEMPSENSOR_CAL2_ADDR` at 110 °C, both measured at $V_{\text{DDA}} = 3.3\text{ V}$):

$$T(^\circ\text{C}) = \frac{110.0 - 30.0}{\text{TS\_CAL2} - \text{TS\_CAL1}} \times (\text{ADC\_RAW} - \text{TS\_CAL1}) + 30.0$$

* **USB CustomHID Packet:** Uses a 4-byte Input Report (`0x06, 0x00, 0xFF` vendor-defined usage page) carrying the IEEE-754 little-endian `float` temperature value every 500 ms (2 Hz).

## Project Files
- `main.c` — System clock configuration (96 MHz SYSCLK / 48 MHz USB), `TIM2` 2 Hz trigger, `ADC1` + `DMA2` circular transfer, factory temperature calibration, and USB CustomHID report transmission.
- `usbd_conf.h` / `usbd_conf.c` — USB OTG FS low-level PCD hardware interface (`PA11`/`PA12`, VBUS sensing disabled).
- `usbd_desc.h` / `usbd_desc.c` — USB Device and String descriptors (VID `0x0483`, PID `0x5750`).
- `stm32f4xx_hal_conf.h` — Enables required HAL modules (`ADC`, `DMA`, `TIM`, `PCD`, `GPIO`, `RCC`) and sets the `25 MHz` HSE crystal value.
- `startup_stm32f411xe.s` — Arm Cortex-M4 startup code (`Reset_Handler`) and full STM32F411xE interrupt vector table.
- `STM32F411CEUx_FLASH.ld` — Linker script mapping 512 KB Flash (`0x08000000`) and 128 KB SRAM (`0x20000000`).
- `Makefile` — Builds `.elf`, `.hex`, and `.bin` artifacts and flashes via `dfu-util`.

## Prerequisites
- `arm-none-eabi-gcc` toolchain
- `make`
- `dfu-util` (including `dfu-suffix`)
- Local copy of [STM32CubeF4](https://github.com)

## Linux `udev` Rules (Non-Root USB Access)
To run `make flash` (`dfu-util`) and read CustomHID reports (`hidapi`) without `sudo`, add a `udev` rule granting access to both the STM32 DFU bootloader (`0483:df11`) and the CustomHID device (`0483:5750`):

```bash
sudo tee /etc/udev/rules.d/99-stm32-blackpill.rules << 'EOF'
# STM32 ROM DFU Bootloader (0483:df11)
SUBSYSTEM=="usb", ATTRS{idVendor}=="0483", ATTRS{idProduct}=="df11", MODE="0666", TAG+="uaccess"

# STM32F411 CustomHID Firmware (0483:5750)
SUBSYSTEM=="usb", ATTRS{idVendor}=="0483", ATTRS{idProduct}=="5750", MODE="0666", TAG+="uaccess"
KERNEL=="hidraw*", ATTRS{idVendor}=="0483", ATTRS{idProduct}=="5750", MODE="0666", TAG+="uaccess"
EOF

sudo udevadm control --reload-rules && sudo udevadm trigger
```

*(Note: Unplug and re-plug the USB-C cable once after applying the rules. `TAG+="uaccess"` grants dynamic access via `systemd-logind` to the active local desktop session, while `MODE="0666"` ensures compatibility over SSH or non-`systemd` setups.)*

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
Once the board is in DFU mode, append the DFU suffix and flash `build/blackpill_temp_hid.dfu` to `0x08000000`:

```bash
make flash
```

*(Note: If the board does not enumerate as a CustomHID device immediately after `dfu-util` finishes, press the **`NRST`** button once to exit the bootloader.)*

## Reading Temperature Data on Host (Python)
Install `hidapi` (`pip install hidapi`) and run:

```python
import hid, struct

dev = hid.device()
dev.open(0x0483, 0x5750)
print("Connected:", dev.get_product_string())

while True:
    data = dev.read(4)  # Blocks until next 2 Hz report arrives
    if len(data) == 4:
        temp_c = struct.unpack("<f", bytes(data))
        print(f"Die Temperature: {temp_c:.2f} °C")
```
