# STM32 Alternatives for Fast Floating-Point FFTs with Exact 8192 Hz Timer & USB

The best STM32 alternatives for fast single- or double-precision floating-point FFTs alongside an exact **8192.000 Hz** internal timer and **48.000 MHz USB** clock are the **STM32H7**, **STM32H5**, **STM32G4**, and **STM32U5** series.

If you specifically need **hardware double-precision (`float64_t`)** acceleration, you must choose a **Cortex-M7** part (**STM32H7**). If **single-precision (`float32_t`)** is sufficient, **Cortex-M33** (**STM32H5**, **STM32U5**) and **Cortex-M4** (**STM32G4**) parts also achieve an exact **0.000 ppm** 8192 Hz timer + 48 MHz USB clock.

---

## 1. Top STM32 Alternatives Comparison

| MCU Family (Example Part) | Core & Max Clock | Hardware FPU | Exact 8192 Hz Timer + USB Setup (8 / 16 MHz HSE) | Key FFT & DSP Advantages |
| :--- | :--- | :--- | :--- | :--- |
| **STM32H7** *(e.g., STM32H750VBT6, STM32H743VIT6)* | **Cortex-M7** @ **480 MHz** | **Single + Double Precision** (`FPv5-D16`) | **PLL1 (`VCO = 384 MHz`):**<br>• **256 MHz** CPU / **128 MHz** Timers via `PLL1P` + **48 MHz USB** via `PLL1Q` or **HSI48**<br>• `TIM2`: `128 MHz / 15625` = **8192.000 Hz** | Fastest FFT execution (dual-issue superscalar pipeline + L1 D/I-cache + up to 1 MB SRAM). Only option here with **hardware `double` (`f64`) FPU**. |
| **STM32H5** *(e.g., STM32H562RGT6, STM32H563ZIT6)* | **Cortex-M33** @ **250 MHz** | **Single Precision** (`FPv5-SP-D16`) | **PLL1 (`VCO = 384 MHz` or `512 MHz`):**<br>• `PLL1R = 2` on 512 MHz VCO → **256 MHz** (or `PLL1R = 3` on 384 MHz → **128 MHz**)<br>• USB via **HSI48 + CRS** or `PLL1Q = 8` (**48 MHz**)<br>• `TIM2`: `128 MHz / 15625` = **8192.000 Hz** | Direct successor to STM32F4 with 250 MHz Cortex-M33, 640 KB SRAM, and modern flexible PLLs. |
| **STM32G4** *(e.g., STM32G474RET6, STM32G431CBU6)* | **Cortex-M4** @ **170 MHz** | **Single Precision** (`FPv4-SP-D16`) | **PLL (`VCO = 256 MHz`):**<br>• `PLLR` supports `/2, /4, /6, /8`, **AND** includes internal **HSI48 + CRS** for USB<br>• Run PLL at **128 MHz** (`256 MHz / 2`) for CPU/Timers, and **HSI48** for USB | Includes **FMAC** (Filter Math Accelerator) and **CORDIC** hardware coprocessors for trig/magnitude math after FFT; inexpensive and widely available. |
| **STM32U5** *(e.g., STM32U585CIU6, STM32U5A5)* | **Cortex-M33** @ **160 MHz** | **Single Precision** (`FPv5-SP-D16`) | **PLL1 (`VCO = 384 MHz`):**<br>• `PLL1R = 3` → **128.000 MHz** CPU/Timers<br>• `PLL1Q = 8` → **48.000 MHz** USB (or **HSI48**)<br>• `TIM2`: `128 MHz / 15625` = **8192.000 Hz** | Lowest power consumption, huge SRAM (786 KB–2.5 MB) for massive multi-channel FFT buffers. |

### Selection Recommendations
1. **If you need Double-Precision (`double` / `arm_cfft_f64`) or maximum throughput:** Go with **STM32H750VBT6** or **STM32H743VIT6** (available on inexpensive WeAct MiniSTM32H7xx boards). Its Cortex-M7 core executes a 1024-point `float32` RFFT in ~15–20 µs and accelerates `float64` in hardware.
2. **If you want the best modern replacement for STM32F4 (`float32`):** Go with **STM32H562 / STM32H563** (250 MHz) or **STM32U585** (160 MHz). Both run CMSIS-DSP `float32` FFTs significantly faster per MHz than an STM32F4 due to improved bus matrices and instruction caches.
3. **If cost and availability are top priorities (`float32`):** Go with **STM32G474** (or **STM32G431**). Because it has an internal **48 MHz RC oscillator with USB Clock Recovery System (HSI48 + CRS)**, your main PLL is completely freed from USB's 48 MHz constraint and can run cleanly at **128.000 MHz**.

---

## 2. Crystal Compatibility Investigation for Single-Precision CPUs (25 MHz HSE)

Out of the single-precision STM32 families (**STM32H5**, **STM32U5**, and **STM32G4**), **only the STM32H5** can generate both an exact **0 ppm 8192.000 Hz** internal timer and a **48.000 MHz** USB clock directly from a **25 MHz crystal** using integer PLL math.

### Why `PLLM = 25` is the Deciding Factor
A **25 MHz** crystal contains a factor of $5^2$, which must be divided out by `PLLM = 25` to produce a clean **1 MHz** VCO reference clock. Once you have a 1 MHz reference, you need a multiplier `PLLN` that is a multiple of **128** (or **384** for a single-PLL USB+Timer setup).

| Single-Precision MCU Family | `PLLM` Range | `PLLN` Range | Can 25 MHz Hit Exact 8192 Hz Timer + USB? | Exact Clock Tree Math (25 MHz HSE) |
| :--- | :--- | :--- | :--- | :--- |
| **STM32H5** *(e.g., STM32H562 / STM32H563)* | **1 to 63** | **4 to 512** | **Yes (0 ppm exact, 1 PLL)** | • `PLLM = 25` → **1 MHz** VCO input<br>• `PLLN = 384` → **384 MHz** VCO<br>• `PLL1Q = 8` → **48.000 MHz** USB<br>• `PLL1R = 3` → **128.000 MHz** CPU & Timers<br>• `TIM2`: `128 MHz / (125 × 125)` = **8192.000 Hz** *(or use `PLL1` at 250 MHz + `PLL2` at 128 MHz for `LPTIM1` with `HSI48` for USB)* |
| **STM32U5** *(e.g., STM32U585)* | **1 to 16** | **4 to 512** | **No** *(from 25 MHz HSE alone; requires 32.768 kHz LSE)* | `PLLM` maxes out at **16**, so the lowest VCO input from 25 MHz is **5 MHz** (`M = 5`), which cannot multiply by an integer (`N ≤ 512`) to reach a multiple of 8192 Hz. *(Workaround: use `LPTIM1` + 32.768 kHz LSE crystal).* |
| **STM32G4** *(e.g., STM32G474)* | **1 to 16** | **8 to 127** | **No** *(from 25 MHz HSE alone)* | Both `PLLM` (max 16) and `PLLN` (max 127) are too narrow to divide out 25 and multiply up to a 128 MHz+ power-of-two VCO. *(Closest at 125 MHz SYSCLK: `125MHz / 15259 = 8191.887 Hz`, **-13.8 ppm** error).* |

### Conclusion for 25 MHz Crystal Boards
If your board uses a **25 MHz crystal** (common on WeAct Studio boards such as the **WeAct STM32H562RGT6 / STM32H563**), choose the **STM32H5**:
* **Single-PLL Mode:** Runs the Cortex-M33 at **128 MHz**, USB at **48.000 MHz**, and `TIM2` at **8192.000 Hz (0 ppm)** using only `PLL1`.
* **Max-Speed Mode (250 MHz):** Use **HSI48 + CRS** for USB, run `PLL1` at **250 MHz** (`M=25, N=500, R=2`) for maximum FFT throughput, and configure `PLL2` (`M=25, N=256, R=2`) to feed **128.000 MHz** into `LPTIM1` for an exact **8192.000 Hz** ADC trigger.

---

## 3. Crystal Compatibility Investigation for Single-Precision CPUs (8 MHz & 16 MHz HSE)

With an **8 MHz or 16 MHz crystal**, **all three** single-precision STM32 families (**STM32H5**, **STM32U5**, and **STM32G4**) can generate an exact **0 ppm 8192.000 Hz** internal timer and a working **48 MHz USB** clock.

Because 8 MHz and 16 MHz already contain large power-of-two factors ($8	ext{ MHz} = 2^8 	imes 5^6$, $16	ext{ MHz} = 2^9 	imes 5^6$), dividing them by `PLLM = 1` (for 8 MHz) or `PLLM = 2` (for 16 MHz) yields a clean **8 MHz** VCO input—well within the `PLLM ≤ 16` limit of every family.

| Single-Precision MCU Family | `PLLM` (8 MHz / 16 MHz) | `PLLN` & VCO Frequency | USB Clock (48.000 MHz) | CPU & Timer Clock | Exact 8192.000 Hz Timer Setup (`TIM2` / `LPTIM1`) |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **STM32H5**<br>*(e.g., STM32H562 / STM32H563, 250 MHz max)* | `1` (8 MHz)<br>`2` (16 MHz)<br>→ **8 MHz** VCO in | **Option A (1 PLL):**<br>`N = 48` → **384 MHz**<br><br>**Option B (Max Speed):**<br>`N = 62` → **496 MHz** (`PLL1`)<br>+ `PLL2` at **128 MHz** | **Option A:** `PLL1Q = 8` (**48.000 MHz** crystal-locked)<br><br>**Option B:** `HSI48 + CRS` or `PLL2Q` | **Option A:** `PLL1R = 3` → **128.000 MHz**<br><br>**Option B:** `PLL1R = 2` → **248.000 MHz** CPU + `LPTIM1` on `PLL2R` (**128 MHz**) | **Option A (`TIM2` @ 128 MHz):**<br>`PSC = 124`, `ARR = 124`<br>(`128M / 15625 = 8192.000 Hz`)<br><br>**Option B (`LPTIM1` @ 128 MHz):**<br>`PSC = 128`, `ARR = 124` |
| **STM32U5**<br>*(e.g., STM32U585, 160 MHz max)* | `1` (8 MHz)<br>`2` (16 MHz)<br>→ **8 MHz** VCO in | `N = 48` → **384 MHz** VCO | `PLL1Q = 8` → **48.000 MHz** (crystal-locked, 1 PLL) | `PLL1R = 3` → **128.000 MHz** CPU & Timers | `PSC = 124`, `ARR = 124`<br>(`128M / 15625 = 8192.000 Hz`) |
| **STM32G4**<br>*(e.g., STM32G474, 170 MHz max)* | `1` (8 MHz)<br>`2` (16 MHz)<br>→ **8 MHz** VCO in | `N = 32` → **256 MHz** VCO | **`HSI48` + USB CRS**<br>*(Internal 48 MHz RC synced to USB SOF frames; frees PLL from 48 MHz constraint)* | `PLLR = 2` → **128.000 MHz** CPU & Timers | `PSC = 124`, `ARR = 124`<br>(`128M / 15625 = 8192.000 Hz`) |

### Key Takeaways for 8 MHz & 16 MHz Crystals
* **STM32H5 & STM32U5 (Single-PLL Crystal-Locked USB):** Both can run **128.000 MHz** SYSCLK/Timers and **48.000 MHz** USB off a single 384 MHz VCO (`N = 48, Q = 8, R = 3`). If you want near-maximum **248 MHz** CPU speed on the STM32H5 for faster FFTs, use `PLL1` at 248 MHz and feed **128.000 MHz** from `PLL2` into `LPTIM1` (which directly triggers ADC conversions on STM32H5).
* **STM32G4 (Requires `HSI48 + CRS` for USB):** Because the STM32G4's `PLLR` divider only supports `/2, /4, /6, /8` (like the STM32F4), it cannot divide a 384 MHz VCO by 3. However, unlike the STM32F4, the STM32G4 includes an internal **HSI48** oscillator with automatic **USB Clock Recovery System (CRS)** synchronization, allowing `PLL` to run cleanly at **128.000 MHz** (`N = 32, R = 2`) for exact 8192 Hz timers.
