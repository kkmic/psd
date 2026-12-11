# Bipolar Piezo Buzzer Driver (9 Vpp Output from 3.3V STM32 DAC)

You can use an **isolated DC-DC converter** wired as a `-5 V` negative rail (alongside `+5 V`) to power a bipolar op-amp amplifier that boosts your STM32 DAC signal from `0–3.3 V` into a centered, high-volume **`±4.45 V` (`~9 Vpp`)** sine wave across the piezo.

> **Important Caveat on the DC-DC Converter:** Connecting a DC-DC converter's `+5 V` output to system `GND` to create `-5 V` **only works if the DC-DC converter has a galvanically isolated output** (e.g., an isolated SIP module like a `B0505S-1W` or `ROE-0505S`). If you do this with a non-isolated buck/boost converter that shares a common ground with the STM32, you will dead-short its output to ground. *(Alternatively, if your converter is non-isolated, a switched-capacitor charge pump IC like an **ICL7660** or **LM2662** can generate `-5 V` from `+5 V` without isolation).*

---

## Complete Schematic Diagram

![Bipolar Piezo Driver Schematic](bipolar_piezo_driver.svg)

*(Note: The standalone SVG diagram is saved alongside this file as `bipolar_piezo_driver.svg`.)*

---

## How the Math & Components Work

### 1. Level-Shifting & Gain (`R1`, `R2`, `Rf`)
* The two `10 kΩ` resistors (`R1` to `GND` and `R2` to `+3.3 V`) create a Thévenin equivalent reference of **`1.65 V`** with an equivalent resistance of $R_{\text{th}} = R_1 \parallel R_2 = 5\text{ k}\Omega$.
* The output voltage of the op-amp follows:
  $$V_{\text{out}} = \left(1 + \frac{R_f}{R_1 \parallel R_2}\right) V_{\text{DAC}} - \left(\frac{R_f}{R_2}\right) 3.3\text{ V}$$
* Plugging in `Rf = 27 kΩ`, `R1 = 10 kΩ`, `R2 = 10 kΩ` gives $V_{\text{out}} = 6.4 \cdot V_{\text{DAC}} - 8.91\text{ V}$:
  * **Idle / Mid-scale ($V_{\text{DAC}} = 1.65\text{ V}$):** $V_{\text{out}} = \mathbf{0.0\text{ V}}$ (zero DC offset across the piezo).
  * **Positive Peak ($V_{\text{DAC}} = 3.30\text{ V}$):** $V_{\text{out}} = \mathbf{+4.45\text{ V}}$.
  * **Negative Trough ($V_{\text{DAC}} = 0.00\text{ V}$):** $V_{\text{out}} = \mathbf{-4.45\text{ V}}$ (total swing $\approx \mathbf{8.9\text{ V}_{\text{pp}}}$).

### 2. Op-Amp Selection (`U1`)
* Use a rail-to-rail op-amp rated for at least `10 V` total supply (`±5 V`), such as **OPA2171**, **TLV9102**, or **TSV911** (which will swing cleanly to `±4.45 V`), or a classic **NE5532** / **LM358** (which swings to roughly `±3.5 V` / `7 Vpp` on `±5 V` rails).

### 3. Output Protection & Stability (`R_iso`, `R_bleed`)
* **`R_iso` (`100 Ω`):** Isolates the op-amp output from the pure capacitive load of the piezo (`~20–50 nF`) so the op-amp remains stable and does not oscillate.
* **`R_bleed` (`10 kΩ`):** Safely discharges any reverse piezoelectric voltage spike generated if the piezo buzzer is physically bumped or dropped.

### 4. Power Supply Decoupling & Filtering
* Place **`100 nF` ceramic** + **`10 µF` electrolytic/ceramic** decoupling capacitors right at the op-amp's `V+` (`+5 V`) and `V-` (`-5 V`) pins to filter out switching ripple from your impulse DC-DC converter.

---

## Bill of Materials (BOM)

| Reference | Component | Value / Part | Purpose |
| :--- | :--- | :--- | :--- |
| **U1** | Bipolar Rail-to-Rail Op-Amp | `OPA2171` / `TLV9102` | Level-shifts & amplifies `0–3.3V` to `±4.45V` |
| **DC-DC** | Isolated 5V-to-5V Converter | `B0505S-1W` (or similar) | Generates `-5V` rail when `+Vout` is tied to `GND` |
| **R1, R2** | Resistors | `10 kΩ` (1%) | Sets `1.65 V` midpoint reference |
| **Rf** | Feedback Resistor | `27 kΩ` (1%) | Sets gain (`~2.7×` relative to `3.3V` span) |
| **R_iso** | Isolation Resistor | `100 Ω` | Prevents op-amp oscillation into capacitive piezo |
| **R_bleed** | Bleed Resistor | `10 kΩ` | Discharges mechanical shock voltage spikes |
| **C1, C3** | Bulk Decoupling Capacitors | `10 µF` (16V+) | Filters DC-DC converter switching ripple |
| **C2, C4** | High-Freq Bypass Capacitors | `100 nF` ceramic | Local high-frequency decoupling at `U1` supply pins |
