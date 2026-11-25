#include "stm32f4xx_hal.h"
#include "arm_math.h"

#define FFT_SIZE        4096
#define FS_HZ           8192.0f
#define ADC_VREF        3.3f        // Check your Discovery board VDD (3.0V or 3.3V)
#define ADC_MAX_COUNTS  4095.0f
#define DIVIDER_RATIO   (20.0f / (10.0f + 20.0f)) // 0.6667f for 10k + 20k divider
#define ACS_SENSITIVITY 0.100f      // V/A: 0.185f (5A), 0.100f (20A), 0.066f (30A)


TIM_HandleTypeDef htim2;
ADC_HandleTypeDef hadc1;

/* 1. Configure System Clock to 144 MHz from 8 MHz HSE (Scale 2) */
void SystemClock_144MHz_Config(void) {
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    // HCLK <= 144 MHz allows Voltage Regulator Scale 2
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

    // 8 MHz HSE -> PLLM = 8 (1 MHz) -> PLLN = 288 (288 MHz VCO) -> PLLP = /2 (144 MHz)
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = 8;
    RCC_OscInitStruct.PLL.PLLN = 288;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
    RCC_OscInitStruct.PLL.PLLQ = 6; // 288 / 6 = 48 MHz for USB/SDIO
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
        Error_Handler();
    }

    // HCLK = 144 MHz, PCLK1 = 36 MHz (TIM2 = 72 MHz), PCLK2 = 72 MHz (ADC = 36 MHz)
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                  RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4; // 36 MHz -> TIM2 gets 72 MHz
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2; // 72 MHz -> ADC gets 36 MHz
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
    htim2.Init.Period = 8788; // 72,000,000 / 8,789 = 8,192.058 Hz
    htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(&htim2) != HAL_OK) {
        Error_Handler();
    }

    sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
    if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK) {
        Error_Handler();
    }

    // Generate a rising edge on TRGO at every timer overflow (Update Event)
    sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
    sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK) {
        Error_Handler();
    }
}

/* 3. Configure ADC1 to trigger on TIM2_TRGO rising edge */
void MX_ADC1_Init(void) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    ADC_ChannelConfTypeDef sConfig = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_ADC1_CLK_ENABLE();

    // Configure PA1 (ADC1_IN1) as Analog Input for ACS712
    GPIO_InitStruct.Pin = GPIO_PIN_1;
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    hadc1.Instance = ADC1;
    hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV2; // 72 MHz / 2 = 36 MHz
    hadc1.Init.Resolution = ADC_RESOLUTION_12B;
    hadc1.Init.ScanConvMode = DISABLE;
    hadc1.Init.ContinuousConvMode = DISABLE; // Must be DISABLED for external trigger
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_RISING;
    hadc1.Init.ExternalTrigConv = ADC_EXTERNALTRIGCONV_T2_TRGO;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion = 1;
    hadc1.Init.DMAContinuousRequests = ENABLE;
    hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
    if (HAL_ADC_Init(&hadc1) != HAL_OK) {
        Error_Handler();
    }

    sConfig.Channel = ADC_CHANNEL_1;
    sConfig.Rank = 1;
    sConfig.SamplingTime = ADC_SAMPLETIME_84CYCLES; // 2.33 us sample time (2.67 us total)
    if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK) {
        Error_Handler();
    }
}

/* 4. Startup sequence in main() */
void Start_ACS712_Sampling(uint16_t *adc_dma_buf, uint32_t length) {
    MX_TIM2_Init();
    MX_ADC1_Init();

    // Arm ADC1 with DMA first, then start TIM2 to begin generating triggers
    HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_dma_buf, length);
    HAL_TIM_Base_Start(&htim2);
}


arm_rfft_fast_instance_f32 rfft_inst;
float32_t time_buf[FFT_SIZE];
float32_t fft_out[FFT_SIZE];
float32_t mag_buf[FFT_SIZE / 2];

void Process_ACS712_FFT(const uint16_t *raw_adc) {
    float32_t dc_mean = 0.0f;
    float32_t i_rms = 0.0f;

    // 1. Convert raw ADC counts to float32_t
    for (uint32_t i = 0; i < FFT_SIZE; i++) {
        time_buf[i] = (float32_t)raw_adc[i];
    }

    // 2. Remove exact DC offset (2.5V bias + resistor/rail tolerances)
    arm_mean_f32(time_buf, FFT_SIZE, &dc_mean);
    arm_offset_f32(time_buf, -dc_mean, time_buf, FFT_SIZE);

    // 3. Scale directly from ADC counts into instantaneous Amps
    const float32_t counts_to_amps = (ADC_VREF / ADC_MAX_COUNTS) / (DIVIDER_RATIO * ACS_SENSITIVITY);
    arm_scale_f32(time_buf, counts_to_amps, time_buf, FFT_SIZE);

    // 4. Optional: True RMS current directly in time domain (includes all harmonics)
    arm_rms_f32(time_buf, FFT_SIZE, &i_rms);

    // 5. Run 4096-point Real FFT (note: modifies time_buf in-place)
    arm_rfft_fast_f32(&rfft_inst, time_buf, fft_out, 0);

    // 6. Compute magnitude spectrum (bins 0 to 2047 -> 0 Hz to 4094 Hz in 2 Hz steps)
    arm_cmplx_mag_f32(fft_out, mag_buf, FFT_SIZE / 2);

    // 7. Convert bin magnitudes to Peak Amps (multiply by 2 / N for single-sided spectrum)
    arm_scale_f32(mag_buf, 2.0f / (float32_t)FFT_SIZE, mag_buf, FFT_SIZE / 2);
    mag_buf[0] *= 0.5f; // DC bin (0 Hz) is not doubled

    // Example: 50 Hz fundamental peak current is in mag_buf[25] (25 * 2 Hz = 50 Hz)
    // float32_t i_50hz_peak = mag_buf[25];
    // float32_t i_50hz_rms  = mag_buf[25] * 0.70710678f;
}
