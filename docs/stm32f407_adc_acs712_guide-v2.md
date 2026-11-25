# STM32F407 Voltage Scaling & ADC Configuration Guide for ACS712

This guide summarizes the internal voltage regulator scaling rules, ADC sample-time physics, and exact peripheral settings for interfacing an **ACS712** current sensor with an **STM32F407** running at **144 MHz** (STM32F4 Discovery board with an 8 MHz HSE crystal).

---

## 1. Internal Voltage Regulator Scaling (`PWR_CR`)

The STM32F407 internal voltage regulator supports two voltage scaling modes controlled by the `VOS` bit (bit 14) in the `PWR_CR` register to balance performance and power consumption:

| Voltage Scale | `PWR_CR` `VOS` Bit | Max HCLK Frequency | Nominal Core Voltage ($V_{12}$) |
| :--- | :--- | :--- | :--- |
| **Scale 2** | `0` | **<= 144 MHz** | ~1.14 V |
| **Scale 1** (default) | `1` | **<= 168 MHz** ($144\text{ MHz} < f_{\text{HCLK}} \le 168\text{ MHz}$) | ~1.26 V |

### Key Implementation Rules
* **Reset Default:** After reset, the regulator starts in **Scale 1** (`VOS = 1`), allowing full-speed operation up to 168 MHz immediately.
* **Changing Scale:** You can only modify the `VOS` bit while the main PLL is **disabled** (`PLLON = 0` in `RCC_CR`). The selected voltage takes effect only after the PLL is turned back on and locks (`PLLRDY = 1`).
* **Flash Latency:** Changing `HCLK` requires updating the Flash wait states (`LATENCY` in `FLASH_ACR`) according to $f_{\text{HCLK}}$ and your supply voltage ($V_{\text{DD}}$):
  * **144 MHz** at $V_{\text{DD}} = 2.7\text{ V} - 3.6\text{ V}$ requires **4 wait states (WS)** (Scale 2 is valid here).
  * **168 MHz** at $V_{\text{DD}} = 2.7\text{ V} - 3.6\text{ V}$ requires **5 wait states (WS)** (Scale 1 required).
* **Regulator Bypass Mode:** If the internal regulator is disabled (`BYPASS_REG` high) and $V_{12}$ is supplied externally via `VCAP_1`/`VCAP_2`, you must match the external voltage to your target clock frequency manually.

---

## 2. Why Increase ADC Sample Time (`SMPx`) Above 3 Cycles?

Inside the STM32F4 ADC, an internal sample-and-hold capacitor ($C_{\text{ADC}} \approx 4\text{ pF}$) charges through an internal switch resistance ($R_{\text{ADC}} \le 6\text{ k}\Omega$) plus your external signal source resistance ($R_{\text{AIN}}$).

### The RC Charging Problem
* **RC Low-Pass Filter:** $R_{\text{AIN}} + R_{\text{ADC}}$ forms an RC charging circuit with $C_{\text{ADC}}$.
* **Incomplete Settling:** At the maximum 36 MHz ADC clock, **3 cycles** is only **83.3 ns**. If $R_{\text{AIN}}$ is large (e.g., from a voltage divider or unbuffered sensor), $C_{\text{ADC}}$ will not finish charging before the sampling switch opens, causing ADC readings to drop inaccurately low or suffer crosstalk from the previous multiplexed channel.

### Maximum Source Impedance ($R_{\text{AIN}}$) by Sample Time
For 12-bit accuracy (settling within $0.5\text{ LSB}$, or $\approx 9.01 \times \tau$) at $f_{\text{ADC}} = 36\text{ MHz}$:

| Sample Time (`SMPx`) | Duration at 36 MHz | Max Source Impedance ($R_{\text{AIN}}$) | Typical Use Case |
| :--- | :--- | :--- | :--- |
| **3 cycles** | 83.3 ns | **~50 $\Omega$** | Low-impedance op-amp buffer output |
| **15 cycles** | 417 ns | **~2.2 k**$\Omega$ | Fast sensors, low-resistance dividers |
| **28 cycles** | 778 ns | **~4.7 k**$\Omega$ | General-purpose analog inputs |
| **56 cycles** | 1.56 $\mu\text{s}$ | **~10 k**$\Omega$ | Standard voltage dividers, potentiometers |
| **84 cycles** | 2.33 $\mu\text{s}$ | **~15 k**$\Omega$ | Medium-impedance sensors & dividers |
| **112 cycles** | 3.11 $\mu\text{s}$ | **~20 k**$\Omega$ | Higher-resistance dividers |
| **144 cycles** | 4.00 $\mu\text{s}$ | **~25 k**$\Omega$ | Thermistors, slow resistive sensors |
| **480 cycles** | 13.33 $\mu\text{s}$ | **~50 k**$\Omega$ | Internal channels (`VREFINT`, Temp sensor, `VBAT`) |

### Special Cases
* **Internal Channels:** The STM32F407 datasheet requires a minimum sampling time (typically **10 $\mu\text{s}$** for `VREFINT` and the internal temperature sensor), which requires **480 cycles** at 36 MHz.
* **Lower ADC Clock ($f_{\text{ADC}}$):** Lowering `ADCPRE` (e.g., running $f_{\text{ADC}}$ at 18 MHz instead of 36 MHz) doubles the physical sampling window in nanoseconds for the same cycle count.
* **External Capacitor Reservoir:** Placing a **10 nF – 100 nF** capacitor directly at the ADC pin acts as a local charge reservoir for high-impedance dividers, provided the sampling rate is slow enough for the external capacitor to recharge between conversions.

---

## 3. ACS712 Setup on STM32F407 Discovery (144 MHz SYSCLK)

### Clock Tree Configuration
* **HSE Crystal:** `8 MHz` (on-board STM32F4 Discovery resonator)
* **SYSCLK / HCLK:** `144 MHz` (Regulator Scale 2, 4 Flash WS)
* **APB2 Prescaler (`PPRE2`):** `/2` -> **`PCLK2 = 72 MHz`** (max allowed is 84 MHz)
* **ADC Prescaler (`ADCPRE`):** `/2` -> **`f_ADC = 36 MHz`** (max rated ADC clock for STM32F407)

### Input Impedance & Sample Time Selection
The **ACS712** is powered by **5 V** and centers its output at **2.5 V** (swinging up to ~4.5 V at full positive current), which exceeds the STM32F407's 3.3 V analog limit unless scaled down. Note that the ACS712 requires a minimum load resistance of **4.7 k**$\Omega$ and a maximum capacitive load of **10 nF** on `VIOUT`.

| Input Wiring Setup | Effective Source Impedance ($R_{\text{AIN}}$) | Minimum `SMPx` Setting | Sampling Window | Total Conversion Time (`SMP + 12`) |
| :--- | :--- | :--- | :--- | :--- |
| **Direct connection** (only safe if current swing keeps $V_{\text{OUT}} < 3.3\text{ V}$) | Low (< 100 $\Omega$ from ACS712 output buffer) | **15 cycles** (3 cycles works, 15 adds margin) | 417 ns | 27 cycles (**750 ns** / ~1.33 MSPS) |
| **Voltage divider** (e.g., 10 $k\Omega$ + 20 $k\Omega$ to scale 5 V -> 3.3 V) | **~6.67  k**$\Omega$ ($10\text{ k}\Omega \parallel 20\text{ k}\Omega$) | **56 cycles** (use **84 cycles** for safety margin) | 1.56 – 2.33 $\mu\text{s}$ | 68–96 cycles (**1.89–2.67 $\mu\text{s}$**) |
| **High-value divider** (e.g., 47  $k\Omega + 100  $k\Omega) + **10 nF filter cap** | **~32 k**$\Omega$ | **480 cycles** | 13.33 $\mu\text{s}$ | 492 cycles (**13.67 $\mu\text{s}$**) |

### Recommended ADC Configuration
* **Resolution:** `12-bit`
* **Clock Prescaler:** `PCLK2 divided by 2` (`36 MHz`)
* **Data Alignment:** `Right alignment`
* **Scan / Continuous Mode:** `Enabled` (for continuous DMA monitoring) or `Disabled` (when triggered by a timer such as `TIM2` at a fixed rate for AC RMS calculations)
* **Sampling Time:** `84 Cycles` (recommended for a 10 $k\Omega$ / 20 $k\Omega$: 5 V-to-3.3 V divider)

---

## 4. Exact Timing Breakdown for `SMPx = 84 Cycles`

At the maximum **36 MHz** ADC clock ($f_{\text{ADC}}$):

* **Sampling Phase (`SMPx`):**
  $$T_{\text{sample}} = \frac{84\text{ cycles}}{36\text{ MHz}} = \mathbf{2.33\text{ }\mu\text{s}}$$

* **SAR Conversion Phase (12-bit):**
  $$T_{\text{SAR}} = \frac{12\text{ cycles}}{36\text{ MHz}} = \mathbf{0.33\text{ }\mu\text{s}}$$

* **Total Conversion Time ($T_{\text{conv}}$):**
  $$T_{\text{conv}} = \frac{84 + 12}{36\text{ MHz}} = \frac{96}{36\text{ MHz}} = \mathbf{2.67\text{ }\mu\text{s}}$$

* **Maximum Continuous Sampling Rate:**
  $$f_{\text{sample(max)}} = \frac{1}{2.67\text{ }\mu\text{s}} = \mathbf{375\text{ kSPS}}$$

*(Note: If `ADCPRE` is set to `/4` so $f_{\text{ADC}} = 18\text{ MHz}$, the sampling window doubles to **4.67 $\mu\text{s}$** and total conversion time becomes **5.33 $\mu\text{s}$**.)*
