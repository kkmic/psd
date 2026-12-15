# STM32H562RGT6 Firmware Configuration (WeAct Studio 64-Pin CoreBoard)

**Target MCU:** `STM32H562RGT6` (LQFP64, 8 MHz External HSE Resonator)  
**Clock Profile:** Option A — Spec-Safe **192 MHz SYSCLK** + **48 MHz PLL1Q USB** + **128 MHz PLL1R**  
**Sampling Rate:** Exact **8192.000 Hz** (`TIM2` TRGO → `ADC1` + `GPDMA1` Circular Ping-Pong Buffer)  
**DMA Ping-Pong Buffer:** `8192` samples total (`4096` samples / `8192` bytes per half, producing a full **4096-sample block every `500.0 ms`**)  
**USB Class:** USB Full-Speed Device in **Custom HID** Mode (`USBX` Standalone / `HAL_PCD`)

---

## 1. Clock Tree Overview

| Parameter | Value / Configuration | Notes |
|---|---|---|
| **HSE Input** | `8.000 MHz` | External crystal/resonator on `PH0`/`PH1` |
| **PLL1 Input (`PLLM`)** | `/ 2` → `4.000 MHz` | `RCC_PLL1_VCIRANGE_2` (4–8 MHz) |
| **PLL1 VCO (`PLLN`)** | `× 96` → `384.000 MHz` | `RCC_PLL1_VCORANGE_WIDE` (192–836 MHz) |
| **SYSCLK (`PLL1P`)** | `/ 2` → `192.000 MHz` | Spec-safe (≤ 250 MHz max rating), `VOS0`, `FLASH_LATENCY_4` |
| **AHB / HCLK** | `/ 1` → `192.000 MHz` | Core, SRAM, `GPDMA1` |
| **APB1 / APB2 / APB3** | `/ 2` → `96.000 MHz` | APB1/APB2 timer clocks = `192.000 MHz` |
| **USB Clock (`PLL1Q`)** | `/ 8` → `48.000 MHz` | Exact 48 MHz derived directly from HSE |
| **PLL1R Output (`PLL1R`)** | `/ 3` → `128.000 MHz` | Output via `MCO1` (`PA8`) to feed `TIM2_ETR` (`PA0`) |
| **ADC Kernel Clock** | `HCLK / 4` = `48.000 MHz` | Within STM32H5 ADC max kernel clock (`75 MHz`) |

> **Important Note on `TIM2` Clocking:**  
> On the STM32H562, `TIM2` sits on APB1 and its internal clock (`tim_ker_ck`) comes from `APB1_Timer_Clock` (**192 MHz** when `SYSCLK = 192 MHz` and `APB1 = /2`), **not** directly from `PLL1R`.  
> - At `192 MHz`, `192,000,000 / 8192 = 23,437.5` (which has a `.5` fractional remainder).  
> - To achieve **exact `8192.000 Hz`** using your `128 MHz / 15625` ratio while keeping `PLL1Q = 48 MHz`, either:  
>   1. **Route `PLL1R` (128 MHz) from `MCO1` (`PA8`) into `TIM2_ETR` (`PA0`)** as an external clock source (included in the code below for an exact `128,000,000 / 15,625 = 8192.000 Hz`), **or**  
>   2. Set `PLLN = 64` (`256 MHz` VCO), `PLLP = 2` (`128 MHz` SYSCLK), and clock USB from `HSI48 + CRS`.

---

## 2. RCC Configuration (`SystemClock_Config`)

Configures `VOS0`, `HSE = 8 MHz`, `PLL1` (`384 MHz` VCO → `192 MHz` SYSCLK, `48 MHz` USB, `128 MHz` PLL1R), `ADC` kernel clock (`48 MHz`), `VDDUSB` supply isolation, and `MCO1` (`PA8`) outputting `PLL1R` (`128 MHz`) to feed `TIM2_ETR` (`PA0`).

```c
#include "stm32h5xx_hal.h"

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};

  /* 1. Enable VOS0 voltage scaling (required for SYSCLK > 150 MHz) */
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE0);
  while (!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

  /* 2. Configure HSE (8 MHz) and PLL1 (VCO = 384 MHz) */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLL1_SOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 2;    /* 8 MHz / 2 = 4 MHz VCO input */
  RCC_OscInitStruct.PLL.PLLN = 96;   /* 4 MHz * 96 = 384 MHz VCO */
  RCC_OscInitStruct.PLL.PLLP = 2;    /* 384 / 2 = 192 MHz SYSCLK */
  RCC_OscInitStruct.PLL.PLLQ = 8;    /* 384 / 8 = 48.000 MHz USB */
  RCC_OscInitStruct.PLL.PLLR = 3;    /* 384 / 3 = 128.000 MHz PLL1R */
  RCC_OscInitStruct.PLL.PLLRGE = RCC_PLL1_VCIRANGE_2;
  RCC_OscInitStruct.PLL.PLLVCOSEL = RCC_PLL1_VCORANGE_WIDE;
  RCC_OscInitStruct.PLL.PLLFRACN = 0;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
    Error_Handler();
  }

  /* 3. Configure CPU, AHB, and APB buses */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                              | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2
                              | RCC_CLOCKTYPE_PCLK3;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;   /* 192 MHz */
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;    /* 96 MHz (TIMx = 192 MHz) */
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;    /* 96 MHz */
  RCC_ClkInitStruct.APB3CLKDivider = RCC_HCLK_DIV2;    /* 96 MHz */
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK) {
    Error_Handler();
  }

  /* 4. Configure Peripheral Clocks: USB (PLL1Q = 48 MHz) & ADC (HCLK/4 = 48 MHz) */
  PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_USB | RCC_PERIPHCLK_ADCDAC;
  PeriphClkInitStruct.UsbClockSelection = RCC_USBCLKSOURCE_PLL1Q;
  PeriphClkInitStruct.AdcDacClockSelection = RCC_ADCDACCLKSOURCE_HCLK;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK) {
    Error_Handler();
  }

  /* 5. Enable VDDUSB power supply isolation (mandatory on STM32H5 before USB init) */
  HAL_PWREx_EnableVddUSB();

  /* 6. Output PLL1R (128 MHz) on MCO1 (PA8) to feed TIM2_ETR (PA0) */
  HAL_RCC_MCOConfig(RCC_MCO1, RCC_MCO1SOURCE_PLL1R, RCC_MCODIV_1);
}
```

---

## 3. TIM2 Configuration (`8192.000 Hz` Exact Trigger)

With a jumper wire connecting **`PA8` (`MCO1` = 128 MHz)** to **`PA0` (`TIM2_ETR`)**, `TIM2` runs in **External Clock Mode 2** at exactly `128.000 MHz` (`<= 192 MHz` internal timer clock, satisfying Nyquist sampling rules for ETR) and divides by `15625` (`PSC = 0, ARR = 15624`) to generate a `TRGO` update event at **8192.000 Hz**.

```c
TIM_HandleTypeDef htim2;

void MX_TIM2_Init(void)
{
  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_TIM2_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /* PA0 -> TIM2_ETR (AF1) */
  GPIO_InitStruct.Pin = GPIO_PIN_0;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  GPIO_InitStruct.Alternate = GPIO_AF1_TIM2;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 0;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 15624; /* 128,000,000 / (15624 + 1) = 8192.000 Hz */
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK) {
    Error_Handler();
  }

  /* Clock TIM2 from External Trigger ETR (128 MHz from MCO1) */
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_ETRMODE2;
  sClockSourceConfig.ClockPolarity = TIM_CLOCKPOLARITY_NONINVERTED;
  sClockSourceConfig.ClockPrescaler = TIM_CLOCKPRESCALER_DIV1;
  sClockSourceConfig.ClockFilter = 0;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK) {
    Error_Handler();
  }

  /* Generate TRGO on every Update Event to trigger ADC1 */
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK) {
    Error_Handler();
  }
}
```

---

## 4. ADC1 + GPDMA1 Circular Ping-Pong Buffer (`4096` Samples Every `500 ms`)

To deliver a complete, uncorrupted **4096-sample block every 500.0 ms** (`4096 / 8192 Hz = 0.500 s`) while DMA continuously captures the next 4096 samples without race conditions, the circular DMA buffer is sized to **`8192` half-words** (`2 × 4096` samples = `16,384` bytes):

- **Buffer A (First Half, `adc_dma_buf[0 .. 4095]`):** `4096` samples (`8192` bytes) — fires `HAL_ADC_ConvHalfCpltCallback` every **500.0 ms**.
- **Buffer B (Second Half, `adc_dma_buf[4096 .. 8191]`):** `4096` samples (`8192` bytes) — fires `HAL_ADC_ConvCpltCallback` every **500.0 ms**.
- **USB HID Packetization:** Each **4096-sample** (`8192`-byte) block is transmitted over USB as **128 consecutive 64-byte Custom HID IN reports** (`128 packets × 32 samples/packet = 4096 samples`, taking `~128 ms` at `1 ms` polling interval—well within the `500 ms` window before the next block is ready).

```c
ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef handle_GPDMA1_Channel0;
DMA_NodeTypeDef Node_GPDMA1_Channel0;
DMA_QListTypeDef Queue_GPDMA1_Channel0;

#define ADC_BLOCK_SAMPLES  4096U                      /* 4096 samples = 8192 bytes every 500 ms */
#define ADC_DMA_BUF_LEN    (ADC_BLOCK_SAMPLES * 2U)   /* 8192 samples total (ping-pong) */

uint16_t adc_dma_buf[ADC_DMA_BUF_LEN];

void MX_GPDMA1_ADC1_Init(void)
{
  DMA_NodeConfTypeDef NodeConfig = {0};

  __HAL_RCC_GPDMA1_CLK_ENABLE();

  /* Configure GPDMA1 Channel 0 in Circular Linked-List mode for ADC1 */
  NodeConfig.NodeType = DMA_GPDMA_LINEAR_NODE;
  NodeConfig.Init.Request = GPDMA1_REQUEST_ADC1;
  NodeConfig.Init.BlkHWRequest = DMA_BREQ_SINGLE_BURST;
  NodeConfig.Init.Direction = DMA_PERIPH_TO_MEMORY;
  NodeConfig.Init.SrcInc = DMA_SINC_FIXED;
  NodeConfig.Init.DestInc = DMA_DINC_INCREMENTED;
  NodeConfig.Init.SrcDataWidth = DMA_SRC_DATAWIDTH_HALFWORD;
  NodeConfig.Init.DestDataWidth = DMA_DEST_DATAWIDTH_HALFWORD;
  NodeConfig.Init.SrcBurstLength = 1;
  NodeConfig.Init.DestBurstLength = 1;
  NodeConfig.Init.TransferAllocatedPort = DMA_SRC_ALLOCATED_PORT0 | DMA_DEST_ALLOCATED_PORT1;
  NodeConfig.Init.TransferEventMode = DMA_TCEM_BLOCK_TRANSFER;
  NodeConfig.Init.Mode = DMA_NORMAL;
  NodeConfig.TriggerConfig.TriggerPolarity = DMA_TRIG_POLARITY_MASKED;
  NodeConfig.DataHandlingConfig.DataExchange = DMA_EXCHANGE_NONE;
  NodeConfig.DataHandlingConfig.DataAlignment = DMA_DATA_RIGHTALIGN_ZEROPADDED;

  if (HAL_DMAEx_List_BuildNode(&NodeConfig, &Node_GPDMA1_Channel0) != HAL_OK) {
    Error_Handler();
  }
  if (HAL_DMAEx_List_InsertNode(&Queue_GPDMA1_Channel0, NULL, &Node_GPDMA1_Channel0) != HAL_OK) {
    Error_Handler();
  }
  if (HAL_DMAEx_List_SetCircularMode(&Queue_GPDMA1_Channel0) != HAL_OK) {
    Error_Handler();
  }

  handle_GPDMA1_Channel0.Instance = GPDMA1_Channel0;
  handle_GPDMA1_Channel0.InitLinkedList.Priority = DMA_LOW_PRIORITY_HIGH_WEIGHT;
  handle_GPDMA1_Channel0.InitLinkedList.LinkStepMode = DMA_LSM_FULL_EXECUTION;
  handle_GPDMA1_Channel0.InitLinkedList.LinkAllocatedPort = DMA_LINK_ALLOCATED_PORT1;
  handle_GPDMA1_Channel0.InitLinkedList.TransferEventMode = DMA_TCEM_BLOCK_TRANSFER;
  handle_GPDMA1_Channel0.InitLinkedList.LinkedListMode = DMA_LINKEDLIST_CIRCULAR;
  if (HAL_DMAEx_List_Init(&handle_GPDMA1_Channel0) != HAL_OK) {
    Error_Handler();
  }
  if (HAL_DMAEx_List_LinkQ(&handle_GPDMA1_Channel0, &Queue_GPDMA1_Channel0) != HAL_OK) {
    Error_Handler();
  }

  __HAL_LINKDMA(&hadc1, DMA_Handle, handle_GPDMA1_Channel0);

  HAL_NVIC_SetPriority(GPDMA1_Channel0_IRQn, 1, 0);
  HAL_NVIC_EnableIRQ(GPDMA1_Channel0_IRQn);
}

void MX_ADC1_Init(void)
{
  ADC_ChannelConfTypeDef sConfig = {0};
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_ADC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /* PA1 -> ADC1_INP1 (Analog Input) */
  GPIO_InitStruct.Pin = GPIO_PIN_1;
  GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_ASYNC_DIV4; /* 192 MHz / 4 = 48 MHz ADC clock */
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  hadc1.Init.LowPowerAutoWait = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE; /* Triggered externally by TIM2 */
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_EXTERNALTRIG_T2_TRGO;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_RISING;
  hadc1.Init.DMAContinuousRequests = ENABLE;
  hadc1.Init.Overrun = ADC_OVR_DATA_OVERWRITTEN;
  hadc1.Init.SamplingTimeCommon1 = ADC_SAMPLETIME_24CYCLES_5;
  if (HAL_ADC_Init(&hadc1) != HAL_OK) {
    Error_Handler();
  }

  /* Run internal ADC calibration before starting */
  if (HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED) != HAL_OK) {
    Error_Handler();
  }

  sConfig.Channel = ADC_CHANNEL_1;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_24CYCLES_5;
  sConfig.SingleDiff = ADC_SINGLE_ENDED;
  sConfig.OffsetNumber = ADC_OFFSET_NONE;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK) {
    Error_Handler();
  }
}

void GPDMA1_Channel0_IRQHandler(void)
{
  HAL_DMA_IRQHandler(&handle_GPDMA1_Channel0);
}
```

---

## 5. USB Full-Speed Custom HID Initialization (`HAL_PCD` + `USBX`)

STM32H5 uses the **USB Full-Speed Device peripheral (`USB_DRD_FS`)** on **`PA11` (`USB_DM`)** and **`PA12` (`USB_DP`)** paired with **Azure RTOS USBX** in Standalone (bare-metal) mode.

### 5.1 USB Hardware & PCD Initialization (`MX_USB_PCD_Init`)

```c
PCD_HandleTypeDef hpcd_USB_DRD_FS;

void MX_USB_PCD_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_USB_CLK_ENABLE();

  /* PA11 (DM) and PA12 (DP) -> AF10 USB */
  GPIO_InitStruct.Pin = GPIO_PIN_11 | GPIO_PIN_12;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  GPIO_InitStruct.Alternate = GPIO_AF10_USB;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  hpcd_USB_DRD_FS.Instance = USB_DRD_FS;
  hpcd_USB_DRD_FS.Init.dev_endpoints = 8;
  hpcd_USB_DRD_FS.Init.speed = USBD_FS_SPEED;
  hpcd_USB_DRD_FS.Init.phy_itface = PCD_PHY_EMBEDDED;
  hpcd_USB_DRD_FS.Init.Sof_enable = DISABLE;
  hpcd_USB_DRD_FS.Init.low_power_enable = DISABLE;
  hpcd_USB_DRD_FS.Init.lpm_enable = DISABLE;
  hpcd_USB_DRD_FS.Init.battery_charging_enable = DISABLE;
  if (HAL_PCD_Init(&hpcd_USB_DRD_FS) != HAL_OK) {
    Error_Handler();
  }

  /* Configure PMA (Packet Memory Area) buffers for EP0 and Custom HID EP1 IN/OUT */
  HAL_PCDEx_PMAConfig(&hpcd_USB_DRD_FS, 0x00, PCD_SNG_BUF, 0x18); /* EP0 OUT (64B) */
  HAL_PCDEx_PMAConfig(&hpcd_USB_DRD_FS, 0x80, PCD_SNG_BUF, 0x58); /* EP0 IN  (64B) */
  HAL_PCDEx_PMAConfig(&hpcd_USB_DRD_FS, 0x81, PCD_SNG_BUF, 0x98); /* EP1 IN  (64B) */
  HAL_PCDEx_PMAConfig(&hpcd_USB_DRD_FS, 0x01, PCD_SNG_BUF, 0xD8); /* EP1 OUT (64B) */

  HAL_NVIC_SetPriority(USB_DRD_FS_IRQn, 2, 0);
  HAL_NVIC_EnableIRQ(USB_DRD_FS_IRQn);
}

void USB_DRD_FS_IRQHandler(void)
{
  HAL_PCD_IRQHandler(&hpcd_USB_DRD_FS);
}
```

### 5.2 USBX Custom HID Descriptor & Standalone Initialization

Configures a vendor-defined **64-byte bidirectional Custom HID** report (`Usage Page 0xFF00`) with a `1 ms` polling interval (`bInterval = 1`), giving up to `64 KB/s` bandwidth (well above the `16.384 KB/s` needed for `8192 samples/sec × 2 bytes`).

```c
#include "ux_api.h"
#include "ux_device_class_hid.h"
#include "ux_dcd_stm32.h"

/* 64-byte Bidirectional Custom HID Report Descriptor */
__ALIGN_BEGIN uint8_t hid_report_descriptor[] __ALIGN_END = {
  0x06, 0x00, 0xFF,  /* Usage Page (Vendor Defined 0xFF00) */
  0x09, 0x01,        /* Usage (Vendor Usage 1) */
  0xA1, 0x01,        /* Collection (Application) */
  0x09, 0x02,        /*   Usage (Vendor Usage 2 - IN Report) */
  0x15, 0x00,        /*   Logical Minimum (0) */
  0x26, 0xFF, 0x00,  /*   Logical Maximum (255) */
  0x75, 0x08,        /*   Report Size (8 bits) */
  0x95, 0x40,        /*   Report Count (64 bytes) */
  0x81, 0x02,        /*   Input (Data, Var, Abs) */
  0x09, 0x03,        /*   Usage (Vendor Usage 3 - OUT Report) */
  0x15, 0x00,        /*   Logical Minimum (0) */
  0x26, 0xFF, 0x00,  /*   Logical Maximum (255) */
  0x75, 0x08,        /*   Report Size (8 bits) */
  0x95, 0x40,        /*   Report Count (64 bytes) */
  0x91, 0x02,        /*   Output (Data, Var, Abs) */
  0xC0               /* End Collection */
};

static uint8_t usbx_memory_pool[1024 * 16];
static UX_SLAVE_CLASS_HID_PARAMETER hid_parameter;
static UX_SLAVE_CLASS_HID *hid_instance = UX_NULL;

static VOID usbx_hid_instance_activate(VOID *hid_inst)
{
  hid_instance = (UX_SLAVE_CLASS_HID *)hid_inst;
}

static VOID usbx_hid_instance_deactivate(VOID *hid_inst)
{
  if (hid_instance == (UX_SLAVE_CLASS_HID *)hid_inst) {
    hid_instance = UX_NULL;
  }
}

static UINT usbx_hid_callback(UX_SLAVE_CLASS_HID *hid, UX_SLAVE_CLASS_HID_EVENT *event)
{
  /* Handle incoming 64-byte OUT report from USB host in event->ux_device_class_hid_event_buffer */
  (void)hid;
  (void)event;
  return UX_SUCCESS;
}

void MX_USBX_CustomHID_Init(void)
{
  ux_system_initialize(usbx_memory_pool, sizeof(usbx_memory_pool), UX_NULL, 0);

  /* Register Device Stack with Full-Speed Device & Configuration Descriptors */
  ux_device_stack_initialize(
      UX_NULL, 0,
      device_framework_full_speed, sizeof(device_framework_full_speed),
      string_framework, sizeof(string_framework),
      language_id_framework, sizeof(language_id_framework),
      UX_NULL);

  /* Configure Custom HID Class Parameters */
  ux_utility_memory_set(&hid_parameter, 0, sizeof(UX_SLAVE_CLASS_HID_PARAMETER));
  hid_parameter.ux_slave_class_hid_instance_activate   = usbx_hid_instance_activate;
  hid_parameter.ux_slave_class_hid_instance_deactivate = usbx_hid_instance_deactivate;
  hid_parameter.ux_device_class_hid_parameter_report_address = hid_report_descriptor;
  hid_parameter.ux_device_class_hid_parameter_report_length  = sizeof(hid_report_descriptor);
  hid_parameter.ux_device_class_hid_parameter_report_id      = UX_FALSE;
  hid_parameter.ux_device_class_hid_parameter_callback         = usbx_hid_callback;

  ux_device_stack_class_register(_ux_system_slave_class_hid_name,
                                 ux_device_class_hid_entry, 1, 0, &hid_parameter);

  /* Link USBX DCD to STM32 HAL PCD and start USB device */
  ux_dcd_stm32_initialize((ULONG)USB_DRD_FS, (ULONG)&hpcd_USB_DRD_FS);
  HAL_PCD_Start(&hpcd_USB_DRD_FS);
}
```

---

## 6. Putting It Together: Streaming `4096`-Sample Blocks Every `500 ms` over Custom HID

Every **500.0 ms**, `GPDMA1` completes filling one **4096-sample** (`8192`-byte) half of `adc_dma_buf[8192]` and fires `HAL_ADC_ConvHalfCpltCallback` (for `adc_dma_buf[0..4095]`) or `HAL_ADC_ConvCpltCallback` (for `adc_dma_buf[4096..8191]`). While DMA fills the opposite 4096-sample half over the next `500 ms`, the main loop transmits the completed **4096-sample** block as **128 sequential 64-byte Custom HID IN reports** (`32` samples per packet).

```c
#define HID_SAMPLES_PER_PACKET  32U  /* 32 uint16_t samples = 64 bytes */
#define HID_PACKETS_PER_BLOCK   (ADC_BLOCK_SAMPLES / HID_SAMPLES_PER_PACKET) /* 128 packets */

volatile uint8_t dma_block_ready = 0; /* 1 = Block A [0..4095], 2 = Block B [4096..8191] */

void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef *hadc)
{
  if (hadc->Instance == ADC1) {
    dma_block_ready = 1; /* 4096 samples ready at t = 0.5s, 1.5s, ... */
  }
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
  if (hadc->Instance == ADC1) {
    dma_block_ready = 2; /* 4096 samples ready at t = 1.0s, 2.0s, ... */
  }
}

void Send_HID_Block4096(const uint16_t *block_4096)
{
  UX_SLAVE_CLASS_HID_EVENT hid_event = {0};

  if (hid_instance == UX_NULL) {
    return;
  }

  hid_event.ux_device_class_hid_event_length = 64;

  for (uint32_t pkt = 0; pkt < HID_PACKETS_PER_BLOCK; pkt++) {
    const uint16_t *chunk = &block_4096[pkt * HID_SAMPLES_PER_PACKET];
    ux_utility_memory_copy(hid_event.ux_device_class_hid_event_buffer, chunk, 64);

    /* Queue packet; pump USBX standalone tasks if the HID event queue is temporarily full */
    while (ux_device_class_hid_event_set(hid_instance, &hid_event) != UX_SUCCESS) {
      ux_system_tasks_run();
      if (hid_instance == UX_NULL) {
        return;
      }
    }
    ux_system_tasks_run();
  }
}

int main(void)
{
  HAL_Init();
  SystemClock_Config();
  MX_GPDMA1_ADC1_Init();
  MX_ADC1_Init();
  MX_TIM2_Init();
  MX_USB_PCD_Init();
  MX_USBX_CustomHID_Init();

  /* Start ADC with 8192-sample Circular Ping-Pong GPDMA1 (4096 samples per half = 500 ms) */
  HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_dma_buf, ADC_DMA_BUF_LEN);
  HAL_TIM_Base_Start(&htim2);

  while (1) {
    /* Run USBX standalone state machine */
    ux_system_tasks_run();

    if (dma_block_ready == 1) {
      dma_block_ready = 0;
      Send_HID_Block4096(&adc_dma_buf[0]);
    } else if (dma_block_ready == 2) {
      dma_block_ready = 0;
      Send_HID_Block4096(&adc_dma_buf[ADC_BLOCK_SAMPLES]);
    }
  }
}
```
