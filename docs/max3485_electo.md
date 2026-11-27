# MAX3485 Electrical Interface & RS-485 Bus Design Guide for STM32F407G-DISC1

This hardware reference explains the electrical connection, power decoupling, fail-safe idle biasing, impedance termination, and surge protection required to interface a **MAX3485** (or **SP3485**) 3.3 V RS-485 transceiver with the **STM32F407G-DISC1** (`VDD = 3.0 V`).

---

## 1. Schematic Diagram

Place `stm32f407_max3485_schematic.svg` in the same directory as this Markdown file so it renders inline below:

![STM32F407G-DISC1 to MAX3485 Electrical Schematic](./stm32f407_max3485_schematic.svg)

---

## 2. Pin-by-Pin Electrical Interface (`STM32F407` ↔ `MAX3485`)

| `MAX3485` Pin | Pin Name | STM32F407 Connection | Electrical Specification & Role |
| :--- | :--- | :--- | :--- |
| **Pin 1** | **`RO`** (Receiver Output) | **`PA3` (`USART2_RX`, `AF7`)** | Push-pull CMOS output (`0 V` to `VDD`). Series **`R1` (`100 Ω`)** damps fast edge ringing and limits current during startup. |
| **Pin 2** | **`/RE`** (Receiver Enable) | **`PA1` (`USART2_DE`, `AF7`)** | Active-LOW (`0 V` = Receiver enabled). Tied directly to Pin 3 (`DE`) so the receiver turns off automatically while transmitting. |
| **Pin 3** | **`DE`** (Driver Enable) | **`PA1` (`USART2_DE`, `AF7`)** | Active-HIGH (`3.0 V` = Driver enabled). Driven automatically by `USART2` hardware RS-485 mode (`HAL_RS485Ex_Init()`). |
| **Pin 4** | **`DI`** (Driver Input) | **`PA2` (`USART2_TX`, `AF7`)** | High-impedance CMOS input ($V_{\text{IH}} \ge 2.0\text{ V}$, $V_{\text{IL}} \le 0.8\text{ V}$). Fully compatible with `3.0 V` STM32 logic. |
| **Pin 5** | **`GND`** | **`GND`** | Common digital ground reference between the STM32, transceiver, and RS-485 cable common/shield. |
| **Pin 6** | **`A`** (Non-Inverting I/O) | **RS-485 Line `A` (`D+`)** | Positive differential terminal ($V_A > V_B$ by $\ge +200\text{ mV}$ during logic `1` / Mark / Idle). |
| **Pin 7** | **`B`** (Inverting I/O) | **RS-485 Line `B` (`D-`)** | Negative differential terminal ($V_B > V_A$ by $\ge +200\text{ mV}$ during logic `0` / Space). |
| **Pin 8** | **`VCC`** | **`+3.0 V` (`VDD` Rail)** | Supply range **`3.0 V – 3.6 V`**. Do **not** use a 5 V `MAX485` chip here—it will fail to meet $V_{\text{OH}}$ at `3.0 V` and drive `5 V` into `PA3`. |

### Why `PA1` Hardware `DE` Is Preferred Over Software GPIO Toggling
* **Zero Turnaround Delay:** `USART2` asserts **`PA1` HIGH** 0.5 bit-times before the start bit (`AssertionTime = 8`) and drops **`PA1` LOW** 0.5 bit-times after the final stop bit (`DeassertionTime = 8`).
* **Collision Prevention:** Because `/RE` is tied to `DE`, the transceiver receiver is disabled during transmission (preventing self-echo bytes in `USART2_RX`) and re-enabled within nanoseconds of the final stop bit so fast Modbus RTU masters never miss the slave's reply.

---

## 3. Bill of Materials (BOM)

| RefDes | Value / Part Number | Rating / Tolerance | Function |
| :--- | :--- | :--- | :--- |
| **`U1`** | **`MAX3485ESA+`** (or `SP3485EN`) | `3.0 V – 3.6 V`, SOIC-8 | Half-duplex 3.3 V RS-485 transceiver (up to 10 Mbps) |
| **`C1`** | **`100 nF`** | `16 V`+, X7R ceramic, 0603/0805 | High-frequency power decoupling (place $\le 3\text{ mm}$ from Pins 8 & 5) |
| **`C2`** | **`10 µF`** | `10 V`+, X5R/X7R or tantalum | Bulk charge reservoir for driver switching transients |
| **`R1`** | **`100 Ω`** | `0.1 W`, ±5% | Series damping resistor on `RO` → `PA3` |
| **`R2`** | **`680 Ω`** | `0.25 W`, ±1% | Fail-safe pull-up from Line `A` to `+3.0 V` *(1 node per bus)* |
| **`R3`** | **`680 Ω`** | `0.25 W`, ±1% | Fail-safe pull-down from Line `B` to `GND` *(1 node per bus)* |
| **`R4`** | **`120 Ω`** | `0.25 W`, ±1% | Characteristic impedance line termination *(2 bus ends only)* |
| **`R5, R6`** | **`10 Ω`** | `0.5 W` flameproof or PTC | Series current-limiting fault resistors on `A` and `B` |
| **`D1`** | **`SM712-02HTG`** | `400 W` peak pulse, SOT-23 | Asymmetric RS-485 TVS diode (`+12 V` / `-7 V` clamping) |

---

## 4. Bus Conditioning & Protection Theory

### 4.1 Power Supply Decoupling (`C1` + `C2`)
When `DE` switches HIGH to drive a terminated `120 Ω` twisted pair (or `60 Ω` double-terminated bus), the `MAX3485` output stage draws fast current pulses of **30 mA to 60 mA**.
* Place **`C1` (`100 nF`)** directly across **Pin 8 (`VCC`)** and **Pin 5 (`GND`)** with short, wide traces to prevent supply droop and ground bounce during bit transitions.
* Place **`C2` (`10 µF`)** beside `C1` to supply sustained frame bursts at lower baud rates (`9600 baud`).

### 4.2 End-of-Line Impedance Termination (`R4 = 120 Ω`)
Standard twisted-pair RS-485 cable (such as Belden 9841 or CAT5e single pair) has a characteristic impedance of **$Z_0 \approx 100\ \Omega\text{–}120\ \Omega$**.
* **Where to populate `R4`:** Install `120 Ω` across **`A` and `B`** *only* at the **two physical ends** of the RS-485 daisy-chain trunk.
* **Multi-drop rule:** Leave `R4` **unpopulated** on all intermediate ("drop") nodes. Installing more than two `120 Ω` resistors drops the parallel bus resistance below `40 Ω`, overloading the `MAX3485` driver and reducing differential voltage swing below the Modbus noise margin.

### 4.3 Fail-Safe Idle Biasing (`R2 = 680 Ω`, `R3 = 680 Ω`)
When all nodes on the RS-485 bus are in receive mode (`DE = LOW`), every driver output is in high-impedance (`Hi-Z`). Without biasing resistors, `R4` (`120 Ω`) pulls `A` and `B` together so $V_{AB} = V_A - V_B = 0\text{ V}$.
* The `MAX3485` receiver has an input threshold window of **$-200\text{ mV}$ to $+200\text{ mV}$**. At $V_{AB} = 0\text{ V}$, common-mode noise on the cable can cross $-200\text{ mV}$ and cause false start bits (`RO` glitches) on `PA3`.
* With **`R2 = 680 Ω`** to `+3.0 V` and **`R3 = 680 Ω`** to `GND` across a **`120 Ω`** termination resistor (or **`60 Ω`** equivalent when both bus ends are terminated):

$$V_{AB(\text{idle, single term})} = 3.0\text{ V} \times \frac{120\ \Omega}{680\ \Omega + 120\ \Omega + 680\ \Omega} = 3.0\text{ V} \times \frac{120}{1480} = \mathbf{+243\text{ mV}}$$

* $+243\text{ mV}$ sits safely above the $+200\text{ mV}$ upper threshold, locking `RO` at a clean **logic `1` (Idle / Mark)** whenever the bus is silent.
* *(Note: Populate `R2` and `R3` at **only one location** on the bus—typically the Modbus Master or a single designated bias node. If both ends are terminated with `120 Ω` ($R_{\text{term,eq}} = 60\ \Omega$), lower `R2` and `R3` to **`390 Ω`** to maintain $V_{AB} = 3.0\text{ V} \times \frac{60}{390 + 60 + 390} = +214\text{ mV}$.)*

### 4.4 Surge, ESD & Miswiring Protection (`D1 = SM712` + `R5/R6 = 10 Ω`)
* **Why `SM712` instead of a standard bidirectional TVS:** The `MAX3485` allows a common-mode bus voltage range of **`-7 V` to `+12 V`**. A standard `±15 V` TVS clamps too late and risks damaging the transceiver, while a `±5 V` TVS clips valid RS-485 common-mode offsets. The **`SM712`** is an asymmetric dual-TVS built specifically for RS-485, clamping at **`+12 V`** and **`-7 V`**.
* **Why `R5` and `R6` (`10 Ω`):** Placed on the line side ahead of `D1`, these resistors limit peak surge current into the `SM712` and protect the transceiver if `A` or `B` is accidentally shorted to a `24 V DC` industrial control rail.

---

## 5. PCB Layout & Wiring Checklist

1. **Differential Routing:** Route **`A`** and **`B`** as a tightly coupled differential pair of equal length from the screw terminal through `R5`/`R6` and `D1` directly to Pins 6 & 7 of `U1`.
2. **Ground Reference (`GND`):** Always run a **3rd conductor (signal common / shield drain)** alongside the `A`/`B` twisted pair between nodes so ground potential differences between boards stay well within the `-7 V` to `+12 V` common-mode limit.
3. **Polarity Check:** Keep **`A` → `A`** and **`B` → `B`** consistent across every device on the bus. Swapping `A` and `B` inverts all UART bits (`0` ↔ `1`), resulting in framing errors (`FE`) and silent packet drops.
4. **Off-the-Shelf Module Check:** If prototyping with a pre-built `MAX3485` breakout board, inspect its onboard resistors—many come with a pre-soldered `120 Ω` terminator (`R7`) and weak `10 kΩ` bias resistors (`R5`/`R6`). Remove the onboard `120 Ω` resistor if the module is placed in the middle of a multi-drop bus.
