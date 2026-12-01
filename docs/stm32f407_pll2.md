# STM32F407 Second PLL (`PLLI2S`) Configuration for Exact 8,192 Hz ADC Sampling & 48 MHz USB

This guide configures the **STM32F407VG (STM32F4 Discovery)** with its onboard **8 MHz HSE crystal** to run the CPU at **144 MHz** (Voltage Scale 2), keep **USB OTG FS at 48.000 MHz**, and trigger **`ADC1` at an exact 8,192.000 Hz** (0 ppm mathematical error).

---

## 1. Clock Tree Math (8 MHz HSE)

### Main PLL (`PLL`) → CPU (144 MHz) & USB (48 MHz)
* **VCO Input (`PLLM = 8`):** $8\text{ MHz} / 8 = 1.000\text{ MHz}$
* **VCO Output (`PLLN = 288`):** $1.000\text{ MHz} \times 288 = 288.000\text{ MHz}$
* **SYSCLK (`PLLP = 2`):** $288.000\text{ MHz} / 2 = 144.000\text{ MHz}$ *(Allows Regulator Voltage Scale 2)*
* **USB OTG FS (`PLLQ = 6`):** $288.000\text{ MHz} / 6 = 48.000\text{ MHz}$

### Second PLL (`PLLI2S`) → Exact 8,192 Hz Base Clock
*(On the STM32F407, `PLLI2S` shares `PLLM = 8` with the Main PLL, giving a 1.000 MHz VCO input.)*
* **VCO Output (`PLLI2SN = 256`):** $1.000\text{ MHz} \times 256 = 256.000\text{ MHz}$
* **`PLLI2S_R` Output (`PLLI2SR = 5`):** $256.000\text{ MHz} / 5 = 51.200\text{ MHz}$

---

## 2. Signal Routing on the STM32F4 Discovery

Because the STM32F407 cannot route `PLLI2S` directly into a timer internally, route **`PLLI2S` → `MCO2` (`PC9`) → `TIM2_ETR` (`PA15`)** using a single jumper wire:

1. **`MCO2` (`PC9`):** Outputs `PLLI2S / 5` = $51.200\text{ MHz} / 5 = 10.240\text{ MHz}$.
2. **Jumper Wire:** Connect **`PC9`** to **`PA15`** (`TIM2_ETR`) on the Discovery board headers *(avoid `PA0`, which is connected to the blue User button `B1` and its pull-down resistor)*.
3. **`TIM2` (External Clock Mode 2):** Counts rising edges on `PA15` ($10.240\text{ MHz}$) with `PSC = 0` and **`ARR = 1249`** (divides by 1250):
   $$\frac{10,240,000\text{ Hz}}{1250} = 8,192.000\text{ Hz (exact)}$$
4. **`ADC1`:** Triggered on **`TIM2_TRGO`** (Update Event).

---

## 3. Complete C Initialization Code (STM32F407 HAL)

```c
#include "stm32f4xx_hal.h"

TIM_HandleTypeDef htim2;
ADC_HandleTypeDef hadc1;

void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
    RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};

    /* Enable Power Control clock and set Voltage Scale 2 (valid up to 144 MHz) */
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

    /* Main PLL: 8 MHz HSE / 8 * 288 / 2 = 144 MHz SYSCLK, / 6 = 48 MHz USB */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = 8;
    RCC_OscInitStruct.PLL.PLLN = 288;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
    RCC_OscInitStruct.PLL.PLLQ = 6;
    HAL_RCC_OscConfig(&RCC_OscInitStruct);

    /* Bus clocks: HCLK = 144 MHz, PCLK1 = 36 MHz (max 42 MHz), PCLK2 = 72 MHz (max 84 MHz) */
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;
    HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4);

    /* Second PLL (PLLI2S): 1 MHz VCO_in * 256 / 5 = 51.200 MHz */
    PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_I2S;
    PeriphClkInitStruct.PLLI2S.PLLI2SN = 256;
    PeriphClkInitStruct.PLLI2S.PLLI2SR = 5;
    HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct);

    /* Output PLLI2S / 5 = 10.240 MHz on MCO2 (PC9) */
    HAL_RCC_MCOConfig(RCC_MCO2, RCC_MCO2SOURCE_PLLI2SCLK, RCC_MCODIV_5);
}

void MX_TIM2_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    TIM_ClockConfigTypeDef sClockSourceConfig = {0};
    TIM_MasterConfigTypeDef sMasterConfig = {0};

    __HAL_RCC_TIM2_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    /* Configure PA15 as TIM2_ETR (AF1) */
    GPIO_InitStruct.Pin = GPIO_PIN_15;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF1_TIM2;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* Divide 10.240 MHz external clock by 1250 -> 8,192.000 Hz */
    htim2.Instance = TIM2;
    htim2.Init.Prescaler = 0;
    htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim2.Init.Period = 1249;
    htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    HAL_TIM_Base_Init(&htim2);

    /* Select External Clock Mode 2 (ETR2) */
    sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_ETRMODE2;
    sClockSourceConfig.ClockPolarity = TIM_CLOCKPOLARITY_NONINVERTED;
    sClockSourceConfig.ClockPrescaler = TIM_CLOCKPRESCALER_DIV1;
    sClockSourceConfig.ClockFilter = 0;
    HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig);

    /* Output Update Event on TRGO to trigger ADC1 */
    sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
    sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig);
}

void MX_ADC1_Init(void)
{
    ADC_ChannelConfTypeDef sConfig = {0};

    __HAL_RCC_ADC1_CLK_ENABLE();

    /* PCLK2 = 72 MHz / 4 = 18 MHz ADCCLK (within 36 MHz max spec) */
    hadc1.Instance = ADC1;
    hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
    hadc1.Init.Resolution = ADC_RESOLUTION_12B;
    hadc1.Init.ScanConvMode = DISABLE;
    hadc1.Init.ContinuousConvMode = DISABLE;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_RISING;
    hadc1.Init.ExternalTrigConv = ADC_EXTERNALTRIGCONV_T2_TRGO;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion = 1;
    hadc1.Init.DMAContinuousRequests = ENABLE;
    hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
    HAL_ADC_Init(&hadc1);

    /* Example: Channel 1 (PA1) */
    sConfig.Channel = ADC_CHANNEL_1;
    sConfig.Rank = 1;
    sConfig.SamplingTime = ADC_SAMPLETIME_15CYCLES;
    HAL_ADC_ConfigChannel(&hadc1, &sConfig);
}
```

---

## 4. STM32F4 Discovery Hardware Checklist

* **Pin `PA15` (JTAG Remap):** `PA15` defaults to `JTDI` out of reset. Calling `HAL_GPIO_Init()` with `GPIO_AF1_TIM2` frees `PA15` for `TIM2_ETR` while leaving SWD debugging (`PA13`/`PA14`) intact.
* **Pin `PC9` (Audio DAC Shared Pin):** `PC9` is also wired to `I2S_MCK` on the onboard CS43L22 audio DAC; keep `I2S3` disabled so `PC9` remains free for `MCO2`.
* **Voltage Scale 2:** Running at **144 MHz** permits `PWR_REGULATOR_VOLTAGE_SCALE2` with `FLASH_LATENCY_4` (for $3.0\text{ V}–3.6\text{ V}$ $V_{\text{DD}}$), reducing core power consumption.
