# STM32F407G-DISC1 USB OTG FS Custom Raw HID Firmware & Linux Host Guide

This guide covers configuring the on-board **USB OTG FS (`CN5` Micro-AB port)** on the **STM32F407G-DISC1** (`VDD = 3.0 V`) as a **Custom Raw HID USB Device** (`VID = 0x0483`, `PID = 0x5750`) for bidirectional **64-byte binary packet transfers** with a Linux host (`libusb-1.0` or `hidapi`).

---

## 1. Discovery Board USB Hardware & `VBUS` Sensing Theory

### 1.1 Pinout on STM32F407G-DISC1 (`CN5` User USB Port)

| STM32F407 Pin | Peripheral Signal | Discovery Board Connection | Configuration Requirement |
| :--- | :--- | :--- | :--- |
| **`PA11`** | `USB_OTG_FS_DM` (`AF10`) | `CN5` Pin 2 (`D-`) | `GPIO_MODE_AF_PP`, `GPIO_AF10_OTG_FS` |
| **`PA12`** | `USB_OTG_FS_DP` (`AF10`) | `CN5` Pin 3 (`D+`) | `GPIO_MODE_AF_PP`, `GPIO_AF10_OTG_FS` |
| **`PA9`** | `USB_OTG_FS_VBUS` | `CN5` Pin 1 (`5 V` VBUS + `LD7`) | Bypassed when `vbus_sensing_enable = DISABLE` |
| **`PC0`** | `OTG_FS_PowerSwitchOn` | `STMPS2141STR` VBUS switch (`/EN`) | Drive **HIGH (`1`)** in Device mode so `CN5` never outputs `5 V` |

### 1.2 How Enumeration Starts (`DP` 1.5 kΩ Pull-Up) & Why `vbus_sensing_enable = DISABLE`

1. **The `DP` 1.5 kΩ Pull-Up Resistor:**
   * A Linux host detects a Full-Speed (`12 Mbps`) USB device when the device engages its internal **1.5 kΩ pull-up resistor** on **`PA12` (`DP`)**, pulling `DP` from `0 V` up to `~3.0 V–3.3 V` (`J`-state).
   * If that pull-up remains disconnected, `dmesg` on Linux registers nothing and `lsusb` will not list `0483:5750`.
2. **Role of `vbus_sensing_enable` (`OTG_FS_GCCFG`):**
   * When **`vbus_sensing_enable = ENABLE`**, the `USB_OTG_FS` hardware comparator (`VBUSBSEN`) monitors **`PA9`** and blocks the `1.5 kΩ` `DP` pull-up until `PA9` exceeds **`~4.0 V – 4.4 V`**. Weak USB hubs, diode drops, or reusing `PA9` will prevent enumeration silently.
   * Setting **`vbus_sensing_enable = DISABLE`** sets the **`NOVBUSSENS`** bit in `OTG_FS_GCCFG`, bypassing the `PA9` comparator so `USBD_Start()` immediately engages the `1.5 kΩ` `DP` pull-up and enumerates reliably every time.

---

## 2. Exact `48.000 MHz` Clock Tree Verification

`USB_OTG_FS` requires a **48.000 MHz ± 0.25%** clock. Your existing **144 MHz** system clock configuration (`8 MHz` HSE crystal, `PLLM = 8`, `PLLN = 288`, `PLLP = 2`, `PLLQ = 6`) already produces this exact frequency:

$$f_{\text{VCO}} = f_{\text{HSE}} \times \frac{\text{PLLN}}{\text{PLLM}} = 8\text{ MHz} \times \frac{288}{8} = 288\text{ MHz}$$

$$f_{\text{USB}} = \frac{f_{\text{VCO}}}{\text{PLLQ}} = \frac{288\text{ MHz}}{6} = \mathbf{48.000\text{ MHz}}$$

---

## 3. Custom Raw HID Descriptors (`VID = 0x0483`, `PID = 0x5750`)

Using a **Vendor-Defined (`0xFF00`) Custom HID** interface gives you fixed **64-byte Interrupt IN (`0x81`)** and **64-byte Interrupt OUT (`0x01`)** pipes while letting Linux automatically attach its built-in `hidraw` driver (`/dev/hidrawX`)—compatible with both **`libusb-1.0`** and **`hidapi`**.

### `usbd_desc.h` / `usbd_customhid.h` Defines

```c
#define USBD_VID                      0x0483U   /* STMicroelectronics Vendor ID */
#define USBD_PID                      0x5750U   /* Auxiliary Custom HID Product ID */
#define USBD_LANGID_STRING            0x0409U   /* English (US) */
#define USBD_MANUFACTURER_STRING      "STMicroelectronics"
#define USBD_PRODUCT_FS_STRING        "STM32F407 Power Analyzer RawHID"
#define USBD_CONFIGURATION_FS_STRING  "Custom HID Config"
#define USBD_INTERFACE_FS_STRING      "Custom HID Interface"

#define CUSTOM_HID_EPIN_ADDR          0x81U     /* Endpoint 1 IN  (STM32 -> Linux) */
#define CUSTOM_HID_EPIN_SIZE          0x40U     /* 64 bytes */
#define CUSTOM_HID_EPOUT_ADDR         0x01U     /* Endpoint 1 OUT (Linux -> STM32) */
#define CUSTOM_HID_EPOUT_SIZE         0x40U     /* 64 bytes */
#define USB_CUSTOM_HID_REPORT_DESC_SIZE 27U
```

### Minimal 27-Byte Raw HID Report Descriptor (`usbd_custom_hid_if.c`)

```c
__ALIGN_BEGIN static uint8_t CUSTOM_HID_ReportDesc_FS[USB_CUSTOM_HID_REPORT_DESC_SIZE] __ALIGN_END = {
    0x06, 0x00, 0xFF,       /* Usage Page (Vendor Defined 0xFF00) */
    0x09, 0x01,             /* Usage (Vendor Usage 1) */
    0xA1, 0x01,             /* Collection (Application) */

    /* 64-byte Input Report: Endpoint 0x81 IN (STM32 -> Linux Host) */
    0x09, 0x01,             /*   Usage (Vendor Usage 1) */
    0x15, 0x00,             /*   Logical Minimum (0) */
    0x26, 0xFF, 0x00,       /*   Logical Maximum (255) */
    0x75, 0x08,             /*   Report Size (8 bits) */
    0x95, 0x40,             /*   Report Count (64 bytes) */
    0x81, 0x02,             /*   Input (Data, Var, Abs) */

    /* 64-byte Output Report: Endpoint 0x01 OUT (Linux Host -> STM32) */
    0x09, 0x01,             /*   Usage (Vendor Usage 1) */
    0x91, 0x02,             /*   Output (Data, Var, Abs) */

    0xC0                    /* End Collection */
};
```

---

## 4. Low-Level PCD Initialization & FIFO Allocation (`usbd_conf.c`)

`USB_OTG_FS` on STM32F407 has **1.25 KB (320 × 32-bit words)** of dedicated packet FIFO RAM. Allocate RX, EP0 TX, and EP1 IN TX FIFOs cleanly inside `USBD_LL_Init()`:

```c
#include "stm32f4xx_hal.h"
#include "usbd_core.h"
#include "usbd_customhid.h"

PCD_HandleTypeDef hpcd_USB_OTG_FS;

void HAL_PCD_MspInit(PCD_HandleTypeDef *hpcd) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    if (hpcd->Instance == USB_OTG_FS) {
        __HAL_RCC_GPIOA_CLK_ENABLE();
        __HAL_RCC_GPIOC_CLK_ENABLE();
        __HAL_RCC_USB_OTG_FS_CLK_ENABLE();

        /* Keep Discovery Host VBUS Power Switch OFF (PC0 = HIGH) */
        HAL_GPIO_WritePin(GPIOC, GPIO_PIN_0, GPIO_PIN_SET);
        GPIO_InitStruct.Pin = GPIO_PIN_0;
        GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
        GPIO_InitStruct.Pull = GPIO_NOPULL;
        GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
        HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

        /* Configure PA11 (DM) and PA12 (DP) as AF10_OTG_FS */
        GPIO_InitStruct.Pin = GPIO_PIN_11 | GPIO_PIN_12;
        GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
        GPIO_InitStruct.Pull = GPIO_NOPULL;
        GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
        GPIO_InitStruct.Alternate = GPIO_AF10_OTG_FS;
        HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

        /* Lower priority than ADC1 DMA (priority 1) so USB never delays sampling */
        HAL_NVIC_SetPriority(OTG_FS_IRQn, 3, 0);
        HAL_NVIC_EnableIRQ(OTG_FS_IRQn);
    }
}

USBD_StatusTypeDef USBD_LL_Init(USBD_HandleTypeDef *pdev) {
    hpcd_USB_OTG_FS.Instance = USB_OTG_FS;
    hpcd_USB_OTG_FS.Init.dev_endpoints = 4;
    hpcd_USB_OTG_FS.Init.speed = PCD_SPEED_FULL;
    hpcd_USB_OTG_FS.Init.dma_enable = DISABLE;
    hpcd_USB_OTG_FS.Init.phy_itface = PCD_PHY_EMBEDDED;
    hpcd_USB_OTG_FS.Init.Sof_enable = DISABLE;
    hpcd_USB_OTG_FS.Init.low_power_enable = DISABLE;
    hpcd_USB_OTG_FS.Init.lpm_enable = DISABLE;
    hpcd_USB_OTG_FS.Init.vbus_sensing_enable = DISABLE; /* Engage DP 1.5k pull-up immediately */
    hpcd_USB_OTG_FS.Init.use_dedicated_ep1 = DISABLE;

    if (HAL_PCD_Init(&hpcd_USB_OTG_FS) != HAL_OK) {
        return USBD_FAIL;
    }

    hpcd_USB_OTG_FS.pData = pdev;
    pdev->pData = &hpcd_USB_OTG_FS;

    /* Partition 320-word (1280-byte) OTG_FS FIFO RAM: 128 + 64 + 128 = 320 words */
    HAL_PCDEx_SetRxFiFo(&hpcd_USB_OTG_FS, 0x80);        /* 128 words = 512 bytes RX FIFO */
    HAL_PCDEx_SetTxFiFo(&hpcd_USB_OTG_FS, 0, 0x40);     /*  64 words = 256 bytes EP0 TX */
    HAL_PCDEx_SetTxFiFo(&hpcd_USB_OTG_FS, 1, 0x80);     /* 128 words = 512 bytes EP1 IN TX */

    return USBD_OK;
}
```

---

## 5. Clean Send / Receive API & Telemetry Packet (`usb_raw_hid.h` / `.c`)

### `usb_raw_hid.h`

```c
#ifndef USB_RAW_HID_H
#define USB_RAW_HID_H

#include "stm32f4xx_hal.h"
#include <stdint.h>

#define USB_RAWHID_PACKET_SIZE  64U

/* Example 64-byte binary telemetry frame (STM32 -> Linux) */
typedef struct __attribute__((packed)) {
    uint8_t  report_type;       /* 0x81 = Power & FFT Telemetry */
    uint8_t  slave_id;          /* Current Modbus Slave ID */
    uint8_t  dma_overrun;       /* 0 = OK, 1 = Overrun */
    uint8_t  reserved;
    float    i_rms_total_a;     /* Total True RMS Current (Amps) */
    float    i_50hz_rms_a;      /* 50 Hz Fundamental RMS Current (Amps) */
    float    harmonics_rms[12]; /* Harmonics H2..H13 (100 Hz .. 650 Hz) in Amps */
    uint32_t frame_counter;     /* Increments every 0.500 s FFT block */
} UsbTelemetryPacket_t;         /* Total = 4 + 4 + 4 + 48 + 4 = 64 bytes */

void MX_USB_RawHID_Init(void);
HAL_StatusTypeDef USB_RawHID_Send(const uint8_t *data, uint16_t len);
uint8_t USB_RawHID_Receive(uint8_t out_buf[USB_RAWHID_PACKET_SIZE]);

#endif
```

### `usb_raw_hid.c`

```c
#include "usb_raw_hid.h"
#include "usbd_core.h"
#include "usbd_desc.h"
#include "usbd_customhid.h"
#include <string.h>

USBD_HandleTypeDef hUsbDeviceFS;
extern PCD_HandleTypeDef hpcd_USB_OTG_FS;

static uint8_t usb_rx_buf[USB_RAWHID_PACKET_SIZE];
static volatile uint8_t usb_rx_ready = 0;

static int8_t CUSTOM_HID_Init_FS(void) {
    return USBD_OK;
}

static int8_t CUSTOM_HID_DeInit_FS(void) {
    return USBD_OK;
}

/* Invoked from OTG_FS_IRQHandler when Linux sends a 64-byte OUT report */
static int8_t CUSTOM_HID_OutEvent_FS(uint8_t event_idx, uint8_t state) {
    (void)event_idx;
    (void)state;
    USBD_CUSTOM_HID_HandleTypeDef *hhid =
        (USBD_CUSTOM_HID_HandleTypeDef *)hUsbDeviceFS.pClassData;

    if (hhid != NULL && !usb_rx_ready) {
        memcpy(usb_rx_buf, hhid->Report_buf, USB_RAWHID_PACKET_SIZE);
        usb_rx_ready = 1;
    }
    /* Re-arm Endpoint 0x01 OUT to accept the next 64-byte packet */
    USBD_CUSTOM_HID_ReceivePacket(&hUsbDeviceFS);
    return USBD_OK;
}

USBD_CUSTOM_HID_ItfTypeDef USBD_CustomHID_fops_FS = {
    CUSTOM_HID_ReportDesc_FS,
    CUSTOM_HID_Init_FS,
    CUSTOM_HID_DeInit_FS,
    CUSTOM_HID_OutEvent_FS
};

void MX_USB_RawHID_Init(void) {
    USBD_Init(&hUsbDeviceFS, &FS_Desc, DEVICE_FS);
    USBD_RegisterClass(&hUsbDeviceFS, &USBD_CUSTOM_HID);
    USBD_CUSTOM_HID_RegisterInterface(&hUsbDeviceFS, &USBD_CustomHID_fops_FS);
    USBD_Start(&hUsbDeviceFS);
}

/* Non-blocking 64-byte transmit to Linux Host (Endpoint 0x81 IN) */
HAL_StatusTypeDef USB_RawHID_Send(const uint8_t *data, uint16_t len) {
    uint8_t tx_pkt[USB_RAWHID_PACKET_SIZE] = {0};

    if (hUsbDeviceFS.dev_state != USBD_STATE_CONFIGURED) {
        return HAL_ERROR;
    }

    uint16_t copy_len = (len > USB_RAWHID_PACKET_SIZE) ? USB_RAWHID_PACKET_SIZE : len;
    memcpy(tx_pkt, data, copy_len);

    if (USBD_CUSTOM_HID_SendReport(&hUsbDeviceFS, tx_pkt, USB_RAWHID_PACKET_SIZE) != USBD_OK) {
        return HAL_BUSY;
    }
    return HAL_OK;
}

/* Poll received 64-byte command packet inside main() loop */
uint8_t USB_RawHID_Receive(uint8_t out_buf[USB_RAWHID_PACKET_SIZE]) {
    if (!usb_rx_ready) {
        return 0;
    }
    memcpy(out_buf, usb_rx_buf, USB_RAWHID_PACKET_SIZE);
    usb_rx_ready = 0;
    return 1;
}

/* Place in stm32f4xx_it.c */
void OTG_FS_IRQHandler(void) {
    HAL_PCD_IRQHandler(&hpcd_USB_OTG_FS);
}
```

---

## 6. Linux Host Setup (`udev` Rule + `libusb-1.0` & `hidapi` Examples)

### 6.1 `udev` Permissions Rule (`/etc/udev/rules.d/99-stm32-rawhid.rules`)

Create `/etc/udev/rules.d/99-stm32-rawhid.rules` so non-root users can open `0483:5750`:

```udev
SUBSYSTEM=="usb", ATTRS{idVendor}=="0483", ATTRS{idProduct}=="5750", MODE="0666"
SUBSYSTEM=="hidraw", ATTRS{idVendor}=="0483", ATTRS{idProduct}=="5750", MODE="0666"
```

Reload rules with:

```bash
sudo udevadm control --reload-rules && sudo udevadm trigger
```

### 6.2 Linux Host Client Using `libusb-1.0` (`host_libusb.c`)

```c
#include <libusb-1.0/libusb.h>
#include <stdint.h>
#include <stdio.h>

#define STM_VID     0x0483
#define STM_PID     0x5750
#define EP_OUT      0x01
#define EP_IN       0x81
#define PKT_SIZE    64

int main(void) {
    libusb_init(NULL);
    libusb_device_handle *dev = libusb_open_device_with_vid_pid(NULL, STM_VID, STM_PID);
    if (!dev) {
        fprintf(stderr, "Device 0483:5750 not found.\n");
        return 1;
    }

    /* Automatically detach Linux kernel hidraw driver while claimed */
    libusb_set_auto_detach_kernel_driver(dev, 1);
    if (libusb_claim_interface(dev, 0) < 0) {
        fprintf(stderr, "Failed to claim USB interface 0.\n");
        libusb_close(dev);
        return 1;
    }

    uint8_t tx[PKT_SIZE] = { 0x01, 0x00 }; /* Command 0x01: Poll telemetry */
    uint8_t rx[PKT_SIZE] = { 0 };
    int transferred = 0;

    /* Last parameter (100 / 500) is transfer timeout in milliseconds */
    int rc = libusb_interrupt_transfer(dev, EP_OUT, tx, PKT_SIZE, &transferred, 100);
    if (rc == 0) {
        rc = libusb_interrupt_transfer(dev, EP_IN, rx, PKT_SIZE, &transferred, 500);
        if (rc == 0 && transferred == PKT_SIZE) {
            const float *fvals = (const float *)(rx + 4);
            printf("I_RMS_Total = %.3f A | I_50Hz_RMS = %.3f A\n", fvals[0], fvals[1]);
        }
    }

    libusb_release_interface(dev, 0);
    libusb_close(dev);
    libusb_exit(NULL);
    return 0;
}
```

Compile on Linux:

```bash
gcc host_libusb.c -o host_libusb -lusb-1.0
```

### 6.3 Linux Host Client Using `hidapi` (`host_hidapi.c`)

*(Note: `hid_write()` requires a leading `0x00` Report ID byte as byte `0` when using single-report descriptors, followed by the 64 payload bytes.)*

```c
#include <hidapi/hidapi.h>
#include <stdint.h>
#include <stdio.h>

int main(void) {
    hid_init();
    hid_device *dev = hid_open(0x0483, 0x5750, NULL);
    if (!dev) {
        fprintf(stderr, "Unable to open HID device 0483:5750.\n");
        return 1;
    }

    uint8_t tx[65] = { 0x00, 0x01 }; /* Byte 0 = Report ID (0x00), Byte 1 = Cmd 0x01 */
    uint8_t rx[64] = { 0 };

    hid_write(dev, tx, sizeof(tx));
    int n = hid_read_timeout(dev, rx, sizeof(rx), 500); /* 500 ms timeout */
    if (n == 64) {
        const float *fvals = (const float *)(rx + 4);
        printf("I_RMS_Total = %.3f A | I_50Hz_RMS = %.3f A\n", fvals[0], fvals[1]);
    }

    hid_close(dev);
    hid_exit();
    return 0;
}
```

Compile on Linux:

```bash
gcc host_hidapi.c -o host_hidapi -lhidapi-hidraw
```
