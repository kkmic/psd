#include <string.h>
#include "stm32f4xx_hal.h"
#include "usbd_core.h"
#include "usbd_desc.h"
#include "usbd_customhid.h"

/* STM32F411 factory calibration constants in system memory (measured at 3.3V VDDA) */
// They are defined in system headers
// #define VREFINT_CAL_ADDR       ((uint16_t *)((uint32_t)0x1FFF7A2A)) /* Raw VREFINT at 3.3V */
// #define TEMPSENSOR_CAL1_ADDR   ((uint16_t *)((uint32_t)0x1FFF7A2C)) /* Raw Temp at 30 C */
// #define TEMPSENSOR_CAL2_ADDR   ((uint16_t *)((uint32_t)0x1FFF7A2E)) /* Raw Temp at 110 C */
// #define TEMPSENSOR_CAL1_TEMP   30.0f
// #define TEMPSENSOR_CAL2_TEMP   110.0f

ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef hdma_adc1;
TIM_HandleTypeDef htim2;
USBD_HandleTypeDef hUsbDeviceFS;
extern PCD_HandleTypeDef hpcd_USB_OTG_FS;

/* DMA target buffer: [0] = VREFINT (Rank 1), [1] = TEMPSENSOR (Rank 2) */
static volatile uint16_t adc_dma_buf[2] = {0, 0};

/* 21-byte CustomHID Report Descriptor: 4-byte Input Report (1x 32-bit float) */
__ALIGN_BEGIN static uint8_t CUSTOM_HID_ReportDesc_FS[USBD_CUSTOM_HID_REPORT_DESC_SIZE] __ALIGN_END =
{
    0x06, 0x00, 0xFF,       /* USAGE_PAGE (Vendor Defined Page 1) */
    0x09, 0x01,             /* USAGE (Vendor Usage 1) */
    0xA1, 0x01,             /* COLLECTION (Application) */
    0x09, 0x02,             /*   USAGE (Vendor Usage 2) */
    0x15, 0x00,             /*   LOGICAL_MINIMUM (0) */
    0x26, 0xFF, 0x00,       /*   LOGICAL_MAXIMUM (255) */
    0x75, 0x08,             /*   REPORT_SIZE (8 bits) */
    0x95, 0x04,             /*   REPORT_COUNT (4 bytes = sizeof(float)) */
    0x81, 0x02,             /*   INPUT (Data,Var,Abs) */
    0xC0                    /* END_COLLECTION */
};

static int8_t CUSTOM_HID_Init_FS(void)   { return USBD_OK; }
static int8_t CUSTOM_HID_DeInit_FS(void) { return USBD_OK; }
static int8_t CUSTOM_HID_OutEvent_FS(uint8_t event_idx, uint8_t state)
{
    UNUSED(event_idx);
    UNUSED(state);
    return USBD_OK;
}

static USBD_CUSTOM_HID_ItfTypeDef USBD_CustomHID_fops_FS =
{
    CUSTOM_HID_ReportDesc_FS,
    CUSTOM_HID_Init_FS,
    CUSTOM_HID_DeInit_FS,
    CUSTOM_HID_OutEvent_FS
};

void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_ADC1_Init(void);
static void MX_TIM2_Init(void);
static void MX_USB_DEVICE_Init(void);
void Error_Handler(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();

    MX_GPIO_Init();
    MX_DMA_Init();
    MX_ADC1_Init();
    MX_TIM2_Init();
    MX_USB_DEVICE_Init();

    /* Start ADC1 2-channel DMA circular transfer (waits for TIM2 TRGO) */
    if (HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_dma_buf, 2) != HAL_OK)
    {
        Error_Handler();
    }

    /* Start TIM2 at 2 Hz to trigger ADC scan sequences */
    if (HAL_TIM_Base_Start(&htim2) != HAL_OK)
    {
        Error_Handler();
    }

    while (1)
    {
        __WFI();
    }
}

/* Fires after both VREFINT and TEMPSENSOR conversions complete via DMA */
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
    if (hadc->Instance == ADC1)
    {
        uint16_t raw_vref = adc_dma_buf[0];
        uint16_t raw_temp = adc_dma_buf[1];

        if (raw_vref == 0U)
        {
            return;
        }

        float vref_cal = (float)(*VREFINT_CAL_ADDR);
        float ts_cal1  = (float)(*TEMPSENSOR_CAL1_ADDR);
        float ts_cal2  = (float)(*TEMPSENSOR_CAL2_ADDR);

        /* Normalize raw temperature ADC reading to 3.3V reference using VREFINT */
        float temp_comp = (float)raw_temp * (vref_cal / (float)raw_vref);

        /* Factory-calibrated temperature in degrees Celsius */
        float temp_c = ((TEMPSENSOR_CAL2_TEMP - TEMPSENSOR_CAL1_TEMP) / (ts_cal2 - ts_cal1))
                       * (temp_comp - ts_cal1) + TEMPSENSOR_CAL1_TEMP;

        /* Toggle onboard LED on each 2 Hz sample */
        HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);

        /* Send 4-byte IEEE-754 float packet if USB HID is configured */
        if (hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED)
        {
            uint8_t hid_report[4];
            memcpy(hid_report, &temp_c, sizeof(float));
            USBD_CUSTOM_HID_SendReport(&hUsbDeviceFS, hid_report, sizeof(hid_report));
        }
    }
}

/* Interrupt Handlers */
void SysTick_Handler(void)         { HAL_IncTick(); }
void DMA2_Stream0_IRQHandler(void) { HAL_DMA_IRQHandler(&hdma_adc1); }
void OTG_FS_IRQHandler(void)       { HAL_PCD_IRQHandler(&hpcd_USB_OTG_FS); }

void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    /* 25 MHz HSE -> 96 MHz SYSCLK, 48 MHz USB OTG FS */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = 25;
    RCC_OscInitStruct.PLL.PLLN = 192;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2; /* 96 MHz SYSCLK */
    RCC_OscInitStruct.PLL.PLLQ = 4;             /* 48 MHz USB */
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        Error_Handler();
    }

    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK

                                | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;   /* 96 MHz */
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;    /* 48 MHz (TIM2 = 96 MHz) */
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;    /* 96 MHz */

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK)
    {
        Error_Handler();
    }
}

static void MX_TIM2_Init(void)
{
    TIM_MasterConfigTypeDef sMasterConfig = {0};

    __HAL_RCC_TIM2_CLK_ENABLE();

    /* 96 MHz / 9600 = 10 kHz; 10 kHz / 5000 = 2 Hz update event */
    htim2.Instance = TIM2;
    htim2.Init.Prescaler = 9600 - 1;
    htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim2.Init.Period = 5000 - 1;
    htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
    {
        Error_Handler();
    }

    sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
    sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
    {
        Error_Handler();
    }
}

static void MX_DMA_Init(void)
{
    __HAL_RCC_DMA2_CLK_ENABLE();

    /* MemInc MUST be ENABLED for multi-channel ADC scan (2 halfwords per trigger) */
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
    if (HAL_DMA_Init(&hdma_adc1) != HAL_OK)
    {
        Error_Handler();
    }

    __HAL_LINKDMA(&hadc1, DMA_Handle, hdma_adc1);

    HAL_NVIC_SetPriority(DMA2_Stream0_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(DMA2_Stream0_IRQn);
}

static void MX_ADC1_Init(void)
{
    ADC_ChannelConfTypeDef sConfig = {0};

    __HAL_RCC_ADC1_CLK_ENABLE();

    /* ADCCLK = APB2 (96 MHz) / 4 = 24 MHz.
     * ScanConvMode = ENABLE with 2 conversions (VREFINT + TEMPSENSOR) per trigger. */
    hadc1.Instance = ADC1;
    hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
    hadc1.Init.Resolution = ADC_RESOLUTION_12B;
    hadc1.Init.ScanConvMode = ENABLE;
    hadc1.Init.ContinuousConvMode = DISABLE;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_RISING;
    hadc1.Init.ExternalTrigConv = ADC_EXTERNALTRIGCONV_T2_TRGO;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion = 2;
    hadc1.Init.DMAContinuousRequests = ENABLE;
    hadc1.Init.EOCSelection = ADC_EOC_SEQ_CONV;
    if (HAL_ADC_Init(&hadc1) != HAL_OK)
    {
        Error_Handler();
    }

    /* Rank 1: Internal Voltage Reference (VREFINT, >= 10 us sample time -> 20 us) */
    sConfig.Channel = ADC_CHANNEL_VREFINT;
    sConfig.Rank = 1;
    sConfig.SamplingTime = ADC_SAMPLETIME_480CYCLES;
    if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
    {
        Error_Handler();
    }

    /* Rank 2: Internal Temperature Sensor (TEMPSENSOR, >= 10 us sample time -> 20 us) */
    sConfig.Channel = ADC_CHANNEL_TEMPSENSOR;
    sConfig.Rank = 2;
    sConfig.SamplingTime = ADC_SAMPLETIME_480CYCLES;
    if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
    {
        Error_Handler();
    }
}

static void MX_USB_DEVICE_Init(void)
{
    if (USBD_Init(&hUsbDeviceFS, &FS_Desc, 0) != USBD_OK)
    {
        Error_Handler();
    }
    if (USBD_RegisterClass(&hUsbDeviceFS, &USBD_CUSTOM_HID) != USBD_OK)
    {
        Error_Handler();
    }
    if (USBD_CUSTOM_HID_RegisterInterface(&hUsbDeviceFS, &USBD_CustomHID_fops_FS) != USBD_OK)
    {
        Error_Handler();
    }
    if (USBD_Start(&hUsbDeviceFS) != USBD_OK)
    {
        Error_Handler();
    }
}

static void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOC_CLK_ENABLE();
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);

    GPIO_InitStruct.Pin = GPIO_PIN_13;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}
