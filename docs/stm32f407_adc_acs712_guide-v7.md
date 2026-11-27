# STM32F407 + ACS712-05B Current Sensing & CMSIS-DSP FFT Guide

Complete hardware, clock tree, timing, and firmware reference for measuring AC current with an **Allegro ACS712-05B (±5 A)** sensor on an **STM32F407 Discovery board** (`8 MHz` HSE crystal, **$V_{\text{DD}} = V_{\text{REF}} = 3.0\text{ V}$**) running at **$144\text{ MHz}$**, sampling at **$8,192\text{ Hz}$** with circular ping-pong DMA and a **4096-point Real FFT**.

---

## 1. Power & Clock Tree (`144 MHz` SYSCLK)

### Internal Voltage Regulator Scaling (`PWR_CR`)
The STM32F407 internal voltage regulator supports two scaling modes controlled by the `VOS` bit (bit 14) in `PWR_CR`:

| Voltage Scale | `PWR_CR` `VOS` Bit | Max `HCLK` Frequency | Nominal Core Voltage ($V_{12}$) |
| :--- | :--- | :--- | :--- |
| **Scale 2** | `0` | **$\le 144\text{ MHz}$** | ~$1.14\text{ V}$ |
| **Scale 1** (default) | `1` | **$\le 168\text{ MHz}$** ($144\text{ MHz} < f_{\text{HCLK}} \le 168\text{ MHz}$) | ~$1.26\text{ V}$ |

* **Scale 2 Operation:** Because `HCLK = 144 MHz`, the regulator runs in **Scale 2** (`PWR_REGULATOR_VOLTAGE_SCALE2`) with **4 Flash wait states** (`FLASH_LATENCY_4`) at $V_{\text{DD}} = 3.0\text{ V}$.
* **PLL Configuration (`8 MHz` HSE $\rightarrow$ `144 MHz`):** `PLLM = 8` ($1\text{ MHz}$ VCO input), `PLLN = 288` ($288\text{ MHz}$ VCO), `PLLP = /2` ($144\text{ MHz}$ `SYSCLK`), `PLLQ = 6` ($48\text{ MHz}$ USB/SDIO).

### Bus & Timer Clock Multiplier Rules
Whenever an APB prescaler (`PPRE1` or `PPRE2`) is set to anything other than `/1`, the STM32F407 RCC automatically inserts a **$\times 2$ multiplier** into the corresponding timer clock path:

| Clock Domain | Prescaler | Peripheral Bus Clock (`PCLKx`) | Timer Multiplier | Derived Peripheral / Timer Clock |
| :--- | :--- | :--- | :--- | :--- |
| **APB1** (`TIM2–TIM7`) | `PPRE1 = /4` | **$36\text{ MHz}$** (max $42\text{ MHz}$) | **$\times 2$** | **`TIM2` Clock = $72\text{ MHz}$** |
| **APB2** (`ADC1`, `TIM1`) | `PPRE2 = /2` | **$72\text{ MHz}$** (max $84\text{ MHz}$) | **$\times 2$** | **`ADC1` Clock = $36\text{ MHz}$** (`ADCPRE = /2`) |

---

## 2. ADC Sample Time (`SMPx`) & RC Charging Principles

Inside the STM32F4 ADC, an external source impedance ($R_{\text{AIN}}$) charges an internal sample-and-hold capacitor ($C_{\text{ADC}} \approx 4\text{ pF}$) through an internal switch resistance ($R_{\text{ADC}} \le 6\text{ k}\Omega$). Increasing `SMPx` above 3 cycles prevents incomplete settling and voltage drop when $R_{\text{AIN}}$ is non-negligible.

| Sample Time (`SMPx`) | Window at $36\text{ MHz}$ $f_{\text{ADC}}$ | Max Source Impedance ($R_{\text{AIN}}$) | Total Conversion (`SMP + 12`) |
| :--- | :--- | :--- | :--- |
| **3 cycles** | $83.3\text{ ns}$ | **$\approx 50\text{ }\Omega$** | 15 cycles ($0.42\text{ }\mu\text{s}$) |
| **15 cycles** | $417\text{ ns}$ | **$\approx 2.2\text{ k}\Omega$** | 27 cycles ($0.75\text{ }\mu\text{s}$) |
| **28 cycles** | $778\text{ ns}$ | **$\approx 4.7\text{ k}\Omega$** | 40 cycles ($1.11\text{ }\mu\text{s}$) |
| **56 cycles** | $1.56\text{ }\mu\text{s}$ | **$\approx 10\text{ k}\Omega$** | 68 cycles ($1.89\text{ }\mu\text{s}$) |
| **84 cycles** *(Selected)* | **$2.33\text{ }\mu\text{s}$** | **$\approx 15\text{ k}\Omega$** | **96 cycles ($2.67\text{ }\mu\text{s}$ / $375\text{ kSPS}$)** |
| **144 cycles** | $4.00\text{ }\mu\text{s}$ | **$\approx 25\text{ k}\Omega$** | 156 cycles ($4.33\text{ }\mu\text{s}$) |
| **480 cycles** | $13.33\text{ }\mu\text{s}$ | **$\approx 50\text{ k}\Omega$** | 492 cycles ($13.67\text{ }\mu\text{s}$) |

---

## 3. ACS712-05B Analog Front-End (`VREF = VDD = 3.0 V`)

### `3:5` Voltage Divider ($K_{\text{div}} = 0.600$)
The ACS712 is powered from **$5.0\text{ V}$**, requires a minimum resistive load of **$4.7\text{ k}\Omega$**, and tolerates a maximum capacitive load of **$10\text{ nF}$** on `VIOUT`. To map $0\text{–}5.0\text{ V}$ onto the STM32F407's **$0\text{–}3.0\text{ V}$** ADC input without clipping or overvoltage, use a **`3:5` ($K_{\text{div}} = 0.600$)** resistor divider:

| Divider Pair ($R_{\text{top}} + R_{\text{bot}}$) | Total Load on ACS712 | Divider Ratio ($K_{\text{div}}$) | Effective $R_{\text{AIN}}$ ($R_{\text{top}} \parallel R_{\text{bot}}$) | `SMPx` Setting |
| :--- | :--- | :--- | :--- | :--- |
| **`2.2 kΩ + 3.3 kΩ`** *(Recommended)* | **$5.5\text{ k}\Omega$** ($> 4.7\text{ k}\Omega$ min) | **$0.6000$** | **$1.32\text{ k}\Omega$** | **84 cycles** ($2.33\text{ }\mu\text{s}$) |
| **`10 kΩ + 15 kΩ`** *(Low power)* | **$25.0\text{ k}\Omega$** ($> 4.7\text{ k}\Omega$ min) | **$0.6000$** | **$6.00\text{ k}\Omega$** | **84 cycles** ($2.33\text{ }\mu\text{s}$) |

### Optional RC Anti-Aliasing & Noise Filter at `PA1`
With `SMPx = 84 cycles` ($2.33\text{ }\mu\text{s}$ sampling window), you can optionally place a small **$1\text{ nF}$ to $4.7\text{ nF}$** ceramic capacitor (C0G/NP0) across the bottom divider resistor ($R_{\text{bot}}$) right at the `PA1` ADC pin:
* **Noise Filtering:** Forms a low-pass RC filter ($f_c \approx 26\text{ kHz}$ to $120\text{ kHz}$ with $R_{\text{AIN}} = 1.32\text{ k}\Omega$) that suppresses high-frequency switching transients and acts as a local charge reservoir during sampling.
* **Datasheet Compliance:** Keeps total capacitive load on `VIOUT` well below the ACS712's **$10\text{ nF}$ maximum limit**, and recharges completely within the **$122.07\text{ }\mu\text{s}$** ($8,192\text{ Hz}$) trigger period.

### Voltage & ADC Count Operating Points (`ACS712-05B`, $S = 185\text{ mV/A}$)

| Operating Condition | Sensor `VIOUT` | Divider Output at `PA1` | 12-Bit ADC Count ($V_{\text{REF}} = 3.0\text{ V}$) |
| :--- | :--- | :--- | :--- |
| **Absolute Min Rail ($0\text{ V}$ fault)** | $0.000\text{ V}$ | **$0.000\text{ V}$** | `0` |
| **Max Negative Rated (`-5.0 A`)** | $1.575\text{ V}$ | **$0.945\text{ V}$** | `~1290` |
| **Zero Current (`0.0 A` quiescent)** | $2.500\text{ V}$ | **$1.500\text{ V}$** | `~2048` (mid-scale) |
| **Max Positive Rated (`+5.0 A`)** | $3.425\text{ V}$ | **$2.055\text{ V}$** | `~2805` |
| **Absolute Max Rail ($5.0\text{ V}$ fault)** | $5.000\text{ V}$ | **$3.000\text{ V}$** | `4095` |

### Firmware Current Conversion Constant
$$\text{COUNTS\_TO\_AMPS} = \frac{V_{\text{REF}}}{4095 \times K_{\text{div}} \times S_{\text{ACS712}}} = \frac{3.0\text{ V}}{4095 \times 0.600 \times 0.185\text{ V/A}} = \mathbf{0.0066000\text{ A/count}}$$

---

## 4. `8,192 Hz` Timer Trigger & Coherent FFT Sampling

* **`TIM2` Trigger Rate:** With `TIM2` clocked at **$72\text{ MHz}$**, setting `PSC = 0` and `ARR = 8788` yields:
  $$f_s = \frac{72,000,000\text{ Hz}}{(0 + 1) \times (8788 + 1)} = \frac{72,000,000}{8,789} = \mathbf{8,192.058\text{ Hz}}$$
  This matches $8,192\text{ Hz}$ within **$7.1\text{ ppm}$** (smaller than the $8\text{ MHz}$ quartz crystal's own $\pm 20\text{ ppm}$ tolerance) with zero external wiring.
* **Coherent Sampling (`4096` Samples @ `8,192 Hz`):**
  * **Capture Window:** $\frac{4096}{8192\text{ Hz}} = \mathbf{0.500\text{ s}}$ (exact integer **25.0 cycles** of $50\text{ Hz}$ mains).
  * **FFT Bin Resolution:** $\Delta f = \frac{8192\text{ Hz}}{4096} = \mathbf{2.000\text{ Hz/bin}}$ (`Bin 25` = $50\text{ Hz}$, `Bin 75` = $150\text{ Hz}$, `Bin 125` = $250\text{ Hz}$).
* **Mathematical DC Removal (`arm_mean_f32` + `arm_offset_f32`):** Subtracting the live window mean removes the $2.5\text{ V}$ bias, ACS712 internal offset error ($V_{\text{OE}}$), and resistor/rail tolerances—preventing spectral leakage, preserving `float32_t` precision, and ensuring accurate time-domain `arm_rms_f32()`.

---

## 5. Physics & Math Behind RMS ($I_{\text{RMS}}$) and FFT Scaling

### 5.1 Why the Formula Has Those Three Operations (R - M - S)
The Root-Mean-Square ($I_{\text{RMS}}$) formula comes directly from **Joule's heating law**—finding the exact **constant DC current** that dissipates the same average heat (power) in a resistor $R$ as a time-varying AC current $i(t)$:

1. **Square ($i^2(t)$) — Instantaneous Heating Power:**
   At any instant $t$, the power dissipated as heat in a resistor $R$ is:
   $$p(t) = i^2(t) \cdot R$$
   Squaring $i(t)$ ensures that both the positive half-cycle ($+I_{\text{peak}}$) and negative half-cycle ($-I_{\text{peak}}$) contribute **positive** heating power (whereas averaging $i(t)$ directly over a symmetric cycle cancels to `0 A`).

2. **Mean ($\frac{1}{T} \int_0^T \dots dt$) — Average Power Over One Full Cycle:**
   Integrating instantaneous power over one complete period $T$ (for 50 Hz, $T = 20\text{ ms}$) and dividing by $T$ yields average power:
   $$P_{\text{avg}} = \frac{1}{T} \int_0^T p(t)\,dt = R \cdot \left( \frac{1}{T} \int_0^T i^2(t)\,dt \right)$$

3. **Root ($\sqrt{\dots}$) — Converting Back to Equivalent DC Current:**
   Equating $P_{\text{avg}}$ to the power produced by a steady DC current $I_{\text{DC}} = I_{\text{RMS}}$ ($I_{\text{RMS}}^2 \cdot R$) and cancelling $R$ gives:
   $$I_{\text{RMS}} = \sqrt{\frac{1}{T} \int_0^T i^2(t)\,dt}$$

In discrete firmware, `arm_rms_f32()` computes the exact discrete equivalent over $N = 4096$ samples for **any** waveform shape (pure sine or distorted non-linear load):
$$I_{\text{RMS}} = \sqrt{\frac{1}{N} \sum_{n=0}^{N-1} i[n]^2}$$

### 5.2 Sinusoidal Peak-to-RMS Conversion (`0.70710678f`) & Standard AC Ratings
For a pure sinusoidal current $i(t) = I_{\text{peak}} \sin(\omega t)$, substituting $\sin^2(\omega t) = \frac{1 - \cos(2\omega t)}{2}$ into the integral evaluates to:
$$I_{\text{RMS}} = I_{\text{peak}} \sqrt{\frac{1}{2}} = \frac{I_{\text{peak}}}{\sqrt{2}} \approx \mathbf{0.70710678 \times I_{\text{peak}}}$$

* **Standard AC Ratings Are Always RMS:** A device rated at **1.00 A AC** draws **1.00 A RMS**, peaking at **$\pm 1.414\text{ A}$**. Similarly, **220 V / 230 V AC** mains ratings are **RMS voltages**, peaking at **$\pm 311.1\text{ V}$** (`220 V`) or **$\pm 325.3\text{ V}$** (`230 V`).
* **Maximum Pure Sine Current on ACS712-05B:** Because the sensor clips past $\pm 5.0\text{ A}$ instantaneous peak, the maximum undistorted pure sine current is $5.0 / \sqrt{2} \approx \mathbf{3.53\text{ A}_{\text{RMS}}}$.
* **Fundamental vs. Total RMS in Firmware:** `i_50hz_rms = mag_buf[25] * 0.70710678f` isolates the **50 Hz fundamental sine wave**, whereas `i_rms_total` from `arm_rms_f32()` captures **50 Hz plus all higher harmonics**.

---

## 6. Complete STM32 HAL & CMSIS-DSP Firmware

### 6.1 System Clock (`144 MHz`), `TIM2` (`8,192 Hz`), and `ADC1` + `DMA2_Stream0` Setup

```c
#include "stm32f4xx_hal.h"

TIM_HandleTypeDef htim2;
ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef hdma_adc1;

/* 1. Configure System Clock to 144 MHz from 8 MHz HSE (Voltage Scale 2) */
void SystemClock_144MHz_Config(void) {
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = 8;
    RCC_OscInitStruct.PLL.PLLN = 288;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
    RCC_OscInitStruct.PLL.PLLQ = 6;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
        Error_Handler();
    }

    /* HCLK = 144 MHz | PCLK1 = 36 MHz (TIM2 = 72 MHz) | PCLK2 = 72 MHz (ADC = 36 MHz) */
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                  RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK) {
        Error_Handler();
    }
}

/* 2. Configure TIM2 to emit TRGO on Update Event at ~8,192 Hz */
void MX_TIM2_Init(void) {
    TIM_ClockConfigTypeDef sClockSourceConfig = {0};
    TIM_MasterConfigTypeDef sMasterConfig = {0};

    __HAL_RCC_TIM2_CLK_ENABLE();

    htim2.Instance = TIM2;
    htim2.Init.Prescaler = 0;
    htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim2.Init.Period = 8788; /* 72,000,000 / 8,789 = 8,192.058 Hz */
    htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(&htim2) != HAL_OK) {
        Error_Handler();
    }

    sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
    if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK) {
        Error_Handler();
    }

    sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
    sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK) {
        Error_Handler();
    }
}

/* 3. Configure ADC1 + Circular DMA2_Stream0 (transfers automatically on every EOC) */
void MX_ADC1_DMA_Init(void) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    ADC_ChannelConfTypeDef sConfig = {0};

    /* Enable peripheral clocks */
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_ADC1_CLK_ENABLE();
    __HAL_RCC_DMA2_CLK_ENABLE();

    /* Configure PA1 (ADC1_IN1) as Analog Input */
    GPIO_InitStruct.Pin = GPIO_PIN_1;
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* Configure DMA2 Stream 0 (Channel 0) to copy ADC1->DR on every EOC */
    hdma_adc1.Instance = DMA2_Stream0;
    hdma_adc1.Init.Channel = DMA_CHANNEL_0;
    hdma_adc1.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_adc1.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_adc1.Init.MemInc = DMA_MINC_ENABLE;
    hdma_adc1.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    hdma_adc1.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
    hdma_adc1.Init.Mode = DMA_CIRCULAR;
    hdma_adc1.Init.Priority = DMA_PRIORITY_HIGH;
    hdma_adc1.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_adc1) != HAL_OK) {
        Error_Handler();
    }

    /* Link DMA handle to ADC1 handle (required by HAL_ADC_Start_DMA) */
    __HAL_LINKDMA(&hadc1, DMA_Handle, hdma_adc1);

    /* Enable DMA2 Stream 0 interrupts for Half-Transfer & Transfer-Complete callbacks */
    HAL_NVIC_SetPriority(DMA2_Stream0_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(DMA2_Stream0_IRQn);

    /* Configure ADC1 to trigger on TIM2_TRGO rising edge and issue DMA requests on EOC */
    hadc1.Instance = ADC1;
    hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV2; /* 72 MHz / 2 = 36 MHz */
    hadc1.Init.Resolution = ADC_RESOLUTION_12B;
    hadc1.Init.ScanConvMode = DISABLE;
    hadc1.Init.ContinuousConvMode = DISABLE;              /* Triggered externally by TIM2 */
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_RISING;
    hadc1.Init.ExternalTrigConv = ADC_EXTERNALTRIGCONV_T2_TRGO;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion = 1;
    hadc1.Init.DMAContinuousRequests = ENABLE;            /* Keep issuing DMA requests in circular mode */
    hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;        /* Generate EOC & DMA request per sample */
    if (HAL_ADC_Init(&hadc1) != HAL_OK) {
        Error_Handler();
    }

    /* Channel 1 (PA1) with 84-cycle sample time (2.33 us sample, 2.67 us total) */
    sConfig.Channel = ADC_CHANNEL_1;
    sConfig.Rank = 1;
    sConfig.SamplingTime = ADC_SAMPLETIME_84CYCLES;
    if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK) {
        Error_Handler();
    }
}
```

---

### 6.2 CMSIS-DSP Real FFT (`arm_rfft_fast_f32`) & Current Scaling Pipeline

```c
#include "arm_math.h"

#define FFT_SIZE        4096
#define DMA_BUF_LEN     (FFT_SIZE * 2) /* 8,192 samples = two 4,096-sample ping-pong halves */
#define FS_HZ           8192.0f

/* ACS712-05B + 3.0V VREF + 3:5 Divider (2.2k + 3.3k or 10k + 15k) */
#define ADC_VREF        3.0f
#define ADC_MAX_COUNTS  4095.0f
#define R_TOP_OHM       2200.0f
#define R_BOT_OHM       3300.0f
#define DIVIDER_RATIO   (R_BOT_OHM / (R_TOP_OHM + R_BOT_OHM)) /* 0.6000f */
#define ACS_SENSITIVITY 0.185f                                /* 185 mV/A */

/* 3.0 / (4095 * 0.600 * 0.185) = 0.0066000066 A/count */
#define COUNTS_TO_AMPS  (ADC_VREF / (ADC_MAX_COUNTS * DIVIDER_RATIO * ACS_SENSITIVITY))

arm_rfft_fast_instance_f32 rfft_inst;
float32_t time_buf[FFT_SIZE];
float32_t fft_out[FFT_SIZE];
float32_t mag_buf[FFT_SIZE / 2]; /* 2,048 bins: 0 Hz to 4,094 Hz in 2.000 Hz steps */

/* Measured outputs */
volatile float32_t i_rms_total = 0.0f; /* True RMS current across all harmonics (Amps) */
volatile float32_t i_50hz_rms  = 0.0f; /* 50 Hz fundamental RMS current (Amps) */

void ACS712_DSP_Init(void) {
    arm_rfft_fast_init_f32(&rfft_inst, FFT_SIZE);
}

void Process_ACS712_FFT(const uint16_t *raw_adc) {
    float32_t dc_mean_counts = 0.0f;
    float32_t rms_val = 0.0f;

    /* 1. Convert raw 12-bit DMA samples to float32_t */
    for (uint32_t i = 0; i < FFT_SIZE; i++) {
        time_buf[i] = (float32_t)raw_adc[i];
    }

    /* 2. Remove exact DC bias (~2048 counts) */
    arm_mean_f32(time_buf, FFT_SIZE, &dc_mean_counts);
    arm_offset_f32(time_buf, -dc_mean_counts, time_buf, FFT_SIZE);

    /* 3. Scale zero-mean ADC counts directly into instantaneous Amps */
    arm_scale_f32(time_buf, COUNTS_TO_AMPS, time_buf, FFT_SIZE);

    /* 4. Compute True RMS AC current before arm_rfft_fast_f32 overwrites time_buf */
    arm_rms_f32(time_buf, FFT_SIZE, &rms_val);
    i_rms_total = rms_val;

    /* 5. Execute 4096-point Real FFT (note: modifies time_buf in-place) */
    arm_rfft_fast_f32(&rfft_inst, time_buf, fft_out, 0);

    /* 6. Unpack DC (fft_out[0]) and Nyquist (fft_out[1]) before complex magnitude */
    float32_t dc_residual = fft_out[0];
    fft_out[1] = 0.0f;

    /* 7. Compute single-sided magnitude spectrum (bins 0 .. 2047) */
    arm_cmplx_mag_f32(fft_out, mag_buf, FFT_SIZE / 2);

    /* 8. Normalize magnitudes to Peak Amps (2 / N for AC bins, 1 / N for DC bin) */
    arm_scale_f32(mag_buf, 2.0f / (float32_t)FFT_SIZE, mag_buf, FFT_SIZE / 2);
    mag_buf[0] = fabsf(dc_residual) / (float32_t)FFT_SIZE;

    /* 9. Extract 50 Hz fundamental RMS current (Bin 25 = 25 * 2.000 Hz = 50 Hz) */
    i_50hz_rms = mag_buf[25] * 0.70710678f;
}
```

---

### 6.3 Double-Buffered Circular DMA Interrupt Callbacks & `main()` Loop

```c
/* 16 KB circular ping-pong DMA destination buffer (two 4,096-sample halves) */
uint16_t adc_dma_buf[DMA_BUF_LEN];

volatile const uint16_t *ready_half_ptr = NULL;
volatile uint8_t buffer_overrun = 0;

/* Fires when samples [0 .. 4095] are complete (DMA immediately fills [4096 .. 8191]) */
void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef *hadc) {
    if (hadc->Instance == ADC1) {
        if (ready_half_ptr != NULL) {
            buffer_overrun = 1; /* Main loop did not finish previous block within 0.5 s */
        }
        ready_half_ptr = &adc_dma_buf[0];
    }
}

/* Fires when samples [4096 .. 8191] are complete (DMA wraps around to [0 .. 4095]) */
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc) {
    if (hadc->Instance == ADC1) {
        if (ready_half_ptr != NULL) {
            buffer_overrun = 1;
        }
        ready_half_ptr = &adc_dma_buf[FFT_SIZE];
    }
}

/* Required DMA2 Stream 0 IRQ Handler (place in stm32f4xx_it.c) */
void DMA2_Stream0_IRQHandler(void) {
    HAL_DMA_IRQHandler(&hdma_adc1);
}

/* Startup & Main Loop */
void Start_ACS712_DoubleBuffer_Capture(void) {
    ACS712_DSP_Init();
    MX_TIM2_Init();
    MX_ADC1_DMA_Init();

    /* Arm ADC1 with circular DMA (8,192 total length) before starting TIM2 */
    if (HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_dma_buf, DMA_BUF_LEN) != HAL_OK) {
        Error_Handler();
    }
    HAL_TIM_Base_Start(&htim2);
}

int main(void) {
    HAL_Init();
    SystemClock_144MHz_Config();

    Start_ACS712_DoubleBuffer_Capture();

    while (1) {
        if (ready_half_ptr != NULL) {
            const uint16_t *block_to_process = (const uint16_t *)ready_half_ptr;
            ready_half_ptr = NULL;

            /* Executes in ~2.5 ms at 144 MHz with FPU, leaving ~497.5 ms per 0.5 s window */
            Process_ACS712_FFT(block_to_process);
        }
    }
}
```
