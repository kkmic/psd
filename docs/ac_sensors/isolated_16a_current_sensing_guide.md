# Galvanically Isolated 16 A / 230 V AC Current Sensing Front-Ends

This document covers both galvanically isolated analog front-end designs for measuring up to **$16\text{ A}_{\text{RMS}}$ ($22.63\text{ A}_{\text{peak}}$)** on **$230\text{ V AC}$ (50/60 Hz)**, conditioned to a single-ended **$0\text{ V}\text{ to }3.30\text{ V}$** analog output centered at **$1.65\text{ V}$**.

---

## Approach 1: Solid-Core Current Transformer (CT)

### 1. Electrical Specifications & Component Calculations

* **Target Load:** 230 V AC (50/60 Hz), Maximum Continuous Current $I_{\text{RMS(max)}} = 16\text{ A}$
* **Peak Current ($I_{\text{peak}}$):**
  $$I_{\text{peak}} = 16\text{ A} \times \sqrt{2} = 22.63\text{ A}$$
* **Design Headroom:** +20% margin ($I_{\text{design(peak)}} \approx 27.2\text{ A}$ peak, or $19.2\text{ A}_{\text{RMS}}$) to prevent core saturation or output clipping on transient surges.
* **Analog Output Span:** $0\text{ V}\text{ to }3.30\text{ V}$ single-ended output centered at $V_{\text{BIAS}} = 1.65\text{ V}$.
* **Selected Sensor:** **DL-CT08CL2** or **ZMCT118A** (Solid-core current transformer, `1000:1` turns ratio, rated up to 20 A–30 A, 3 kV dielectric isolation).

#### Burden Resistor ($R_B$) Calculation
With a `1000:1` turns ratio ($N_s = 1000$):
$$I_{\text{sec(peak)}} = \frac{22.63\text{ A}}{1000} = 22.63\text{ mA}$$
With 20% headroom:
$$I_{\text{sec(design)}} = \frac{27.2\text{ A}}{1000} = 27.2\text{ mA}$$

To fit cleanly within the $\pm 1.65\text{ V}$ swing around $V_{\text{BIAS}} = 1.65\text{ V}$, choosing a target peak voltage of $\approx 1.39\text{ V}$ at $27.2\text{ mA}$:
$$R_B = \frac{1.39\text{ V}}{0.0272\text{ A}} = 51.1\text{ }\Omega$$

* **Standard Component Selected:** **$R_B = 51\text{ }\Omega$** (0.1% metal film, 0.25 W).
* **Resulting Output Signal at 16 A RMS ($22.63\text{ A}_{\text{peak}}$):**
  * $V_{\text{peak}} = 22.63\text{ mA} \times 51\text{ }\Omega = 1.154\text{ V}$
  * $V_{\text{RMS}} = 0.816\text{ V}_{\text{RMS}}$
  * Output Voltage Swing: $1.65\text{ V} \pm 1.154\text{ V} \rightarrow \mathbf{0.496\text{ V}\text{ to }2.804\text{ V}}$
  * Overall Transfer Sensitivity: **$51.0\text{ mV}_{\text{RMS}}/\text{A}_{\text{RMS}}$** ($51.0\text{ mV}_{\text{peak}}/\text{A}_{\text{peak}}$).
* **Power Dissipation in $R_B$ at 16 A RMS:**
  $$P_{R_B} = I_{\text{sec(RMS)}}^2 \times R_B = (0.016\text{ A})^2 \times 51\text{ }\Omega = 13.06\text{ mW}$$

#### Bias Network & Anti-Aliasing Low-Pass Filter
* **DC Bias Divider ($R_1, R_2$):** Two matched **$10\text{ k}\Omega$ (0.1%)** resistors set $V_{\text{BIAS}} = \frac{3.3\text{ V}}{2} = 1.65\text{ V}$, bypassed with **$C_1 = 10\text{ }\mu\text{F}$** (X7R) and **$C_2 = 100\text{ nF}$** to maintain a low-impedance AC return path.
* **Anti-Aliasing Filter ($R_3, C_3$):**
  * $R_3 = 1.0\text{ k}\Omega$, $C_3 = 47\text{ nF}$ (C0G/NP0)
  * Cutoff frequency ($-3\text{ dB}$):
    $$f_c = \frac{1}{2\pi \cdot 1000\text{ }\Omega \cdot 47\times 10^{-9}\text{ F}} \approx 3.39\text{ kHz}$$
  * Passes 50/60 Hz fundamental and harmonics up to the 50th order while suppressing high-frequency switching noise.
* **Overvoltage Protection ($D_1$):** **BAT54S** dual Schottky barrier diode clamps `ADC_OUT` between $-0.3\text{ V}$ and $+3.6\text{ V}$ during mains fault transients.

### 2. Circuit Schematic (Approach 1)

![Approach 1 Solid-Core CT Schematic](approach1_solid_core_ct_schematic.svg)

### 3. Bill of Materials (Approach 1)

| Ref | Component | Value / Part Number | Specifications | Purpose |
| :--- | :--- | :--- | :--- | :--- |
| **CT1** | Solid-Core Current Transformer | **DL-CT08CL2** or **ZMCT118A** | `1000:1` ratio, 20–30 A max, 3 kV isolation | Galvanically isolated AC current sensing |
| **RB** | Burden Resistor | **51 Ω** | 0.1% tolerance, 0.25 W, metal film | Converts secondary current to AC voltage |
| **R1, R2** | Bias Voltage Divider | **10 kΩ** (qty 2) | 0.1% tolerance, 0.1 W | Centers AC waveform at `VDDA / 2` (1.65 V) |
| **R3** | Filter Series Resistor | **1.0 kΩ** | 1% tolerance, 0.1 W | Anti-aliasing filter & output current limiter |
| **C1** | Bulk Bias Capacitor | **10 µF** | 10 V, X7R, 0805 | Low-impedance AC ground for `V_BIAS` |
| **C2** | High-Freq Bypass Cap | **100 nF** | 16 V, X7R, 0603 | Decouples high-frequency noise on `V_BIAS` |
| **C3** | Anti-Aliasing Capacitor | **47 nF** | 16 V, C0G/NP0, 0603 | Low-pass filter ($f_c \approx 3.39\text{ kHz}$) |
| **D1** | Clamping Diode Array | **BAT54S** | Dual series Schottky, SOT-23 | Protects analog output from surge overvoltage |

---

## Approach 3: Isolated Shunt Resistor + Isolation Amplifier

### 1. Electrical Specifications & Component Calculations

* **Target Load:** 230 V AC (50/60 Hz), Maximum Continuous Current $I_{\text{RMS(max)}} = 16\text{ A}$ (also supports DC down to $0\text{ Hz}$).
* **Peak Current ($I_{\text{peak}}$):**
  $$I_{\text{peak}} = 16\text{ A} \times \sqrt{2} = 22.63\text{ A}$$
* **Analog Output Span:** $0\text{ V}\text{ to }3.30\text{ V}$ single-ended output centered at $V_{\text{BIAS}} = 1.65\text{ V}$.
* **Selected Isolation Amplifier:** **TI AMC1301** (Reinforced galvanic isolation up to $7\text{ kV}_{\text{peak}}$, $\pm 250\text{ mV}$ linear differential input range, fixed gain $G = 8.2\text{ V/V}$, differential output centered at $V_{\text{CMout}} = 1.44\text{ V}$).

#### Shunt Resistor ($R_{\text{SHUNT}}$) Calculation
The **AMC1301** accepts a linear differential input voltage of **$\pm 250\text{ mV}$** before clipping. To measure $I_{\text{peak}} = 22.63\text{ A}$ with margin up to $25\text{ A}_{\text{peak}}$:
$$R_{\text{SHUNT(max)}} = \frac{250\text{ mV}}{25\text{ A}} = 10.0\text{ m}\Omega$$

* **Standard Component Selected:** **$R_{\text{SHUNT}} = 8.0\text{ m}\Omega$** (4-terminal Kelvin sense manganin shunt, 1% or 0.5%, 5 W, e.g., Vishay `WSLP27268L000FEA`).
* **Shunt Voltage at 16 A RMS ($22.63\text{ A}_{\text{peak}}$):**
  * $V_{\text{shunt(peak)}} = 22.63\text{ A} \times 8.0\text{ m}\Omega = \pm 181.0\text{ mV}$ (clips only above $31.25\text{ A}_{\text{peak}}$).
  * $V_{\text{shunt(RMS)}} = 16\text{ A} \times 8.0\text{ m}\Omega = 128.0\text{ mV}_{\text{RMS}}$
* **Shunt Power Dissipation at 16 A RMS:**
  $$P_{\text{shunt}} = I_{\text{RMS}}^2 \times R_{\text{SHUNT}} = (16\text{ A})^2 \times 0.008\text{ }\Omega = \mathbf{2.05\text{ W}}$$
  *(Using a **5 W** rated metal-strip shunt keeps self-heating low and minimizes resistance drift.)*

#### AMC1301 Gain & Differential-to-Single-Ended Stage
With fixed internal gain **$G = 8.2$**, the AMC1301 outputs a differential signal ($V_{\text{OUTP}} - V_{\text{OUTN}}$) centered around $1.44\text{ V}$:
$$V_{\text{diff(peak)}} = \pm 181.0\text{ mV} \times 8.2 = \pm 1.484\text{ V}$$
* Individual output pins swing symmetrically:
  * $V_{\text{OUTP}} = 1.44\text{ V} \pm 0.742\text{ V} \rightarrow 0.698\text{ V}\text{ to }2.182\text{ V}$
  * $V_{\text{OUTN}} = 1.44\text{ V} \mp 0.742\text{ V} \rightarrow 2.182\text{ V}\text{ to }0.698\text{ V}$

A rail-to-rail op-amp (**TI TLV9001**) configured as a **unity-gain differential-to-single-ended amplifier** with four matched **$10\text{ k}\Omega$ (0.1%)** resistors ($R_4 = R_5 = R_6 = R_7$) converts the differential output into a single-ended signal biased at $V_{\text{BIAS}} = 1.65\text{ V}$:
$$V_{\text{OUT}} = 1.65\text{ V} + (V_{\text{OUTP}} - V_{\text{OUTN}})$$
* **Resulting Output Voltage at 16 A RMS:**
  $$V_{\text{OUT}} = 1.65\text{ V} \pm 1.484\text{ V} \rightarrow \mathbf{0.166\text{ V}\text{ to }3.134\text{ V}}$$
* **Overall Transfer Sensitivity:** **$65.6\text{ mV}_{\text{RMS}}/\text{A}_{\text{RMS}}$** ($65.6\text{ mV}_{\text{peak}}/\text{A}_{\text{peak}}$).

#### Isolated Supply & Filtering
* **High-Side Isolated Supply (`VDD1`):** A reinforced-isolation DC-DC converter (**TI UCC12050** or **Mornsun B0505S-1WR3**) supplies isolated $+5\text{ V}$ referenced to `GND1` (`SHUNT-`).
* **Input Differential Filter ($R_1, R_2, C_1$):** $R_1 = R_2 = 10\text{ }\Omega$, $C_1 = 100\text{ nF}$ (C0G) sets $f_c = \frac{1}{2\pi (20\text{ }\Omega)(100\text{ nF})} \approx 79.6\text{ kHz}$ to suppress switching transients across `VINP`/`VINN`.
* **Output Anti-Aliasing Filter ($R_8, C_6$):** $R_8 = 1.0\text{ k}\Omega$, $C_6 = 47\text{ nF}$ (C0G) sets $f_c \approx 3.39\text{ kHz}$.

### 2. Circuit Schematic (Approach 3)

![Approach 3 Isolated Shunt Schematic](approach3_isolated_shunt_schematic.svg)

### 3. Bill of Materials (Approach 3)

| Ref | Component | Value / Part Number | Specifications | Purpose |
| :--- | :--- | :--- | :--- | :--- |
| **R_SHUNT** | 4-Wire Kelvin Shunt | **8.0 mΩ** (**WSLP27268L000FEA**) | 5 W, 1%, 75 ppm/°C, manganin | Converts 16 A AC to $\pm 181\text{ mV}_{\text{peak}}$ |
| **U1** | Isolation Amplifier | **TI AMC1301DWVR** | SOIC-8 Wide-Body, 7 kV peak isolation, $G=8.2$ | Amplifies shunt voltage across galvanic barrier |
| **U2** | Isolated DC-DC Converter | **TI UCC12050** or **Mornsun B0505S-1WR3** | 5 V to 5 V isolated, 3–5 kV isolation | Powers high-side `VDD1` of AMC1301 |
| **U3** | Rail-to-Rail Op-Amp | **TI TLV9001IDBVR** | SOT-23-5, 3.3 V supply, 1 MHz GBW | Differential-to-single-ended level shifter |
| **R1, R2** | Input Filter Resistors | **10 Ω** (qty 2) | 1%, 0.1 W, 0603 | Input anti-aliasing filter for AMC1301 |
| **R4–R7** | Diff-Amp Matched Resistors | **10 kΩ** (qty 4) | **0.1% tolerance**, 0.1 W, 0603 | High-CMRR differential-to-single-ended conversion |
| **RB1, RB2** | Bias Divider Resistors | **10 kΩ** (qty 2) | 0.1% tolerance, 0.1 W, 0603 | Generates $1.65\text{ V}$ reference (`VDDA / 2`) |
| **R8** | Output Filter Resistor | **1.0 kΩ** | 1%, 0.1 W, 0603 | Low-pass filter & output impedance isolation |
| **C1** | Shunt Diff Capacitor | **100 nF** | 16 V, C0G/NP0, 0603 | Differential RF/switching noise filter |
| **C2, C3** | Supply Decoupling Caps | **100 nF** (qty 2) | 16 V, X7R, 0603 | Local bypassing on `VDD1` and `VDD2` |
| **C5** | Bias Bypass Capacitor | **1 µF** | 16 V, X7R, 0603 | Stabilizes $1.65\text{ V}$ reference node |
| **C6** | Output Anti-Aliasing Cap | **47 nF** | 16 V, C0G/NP0, 0603 | Low-pass filter ($f_c \approx 3.39\text{ kHz}$) |

### 4. PCB Safety & Isolation Rules (230 V AC Mains)
* **Creepage & Clearance:** Maintain a minimum **$8.0\text{ mm}$** physical air gap and PCB surface distance between all high-voltage traces (`230 V AC`, `R_SHUNT`, `VDD1`, `GND1`) and low-voltage traces (`VDD2`, `GND2`, `ADC_OUT`).
* **PCB Cutout Slot:** Mill a **$2.0\text{ mm}$ wide** air slot directly beneath `U1` (AMC1301) and `U2` (isolated DC-DC) to prevent surface tracking across the solder mask.
* **High-Current Copper Pour:** Use **2 oz (70 µm) copper** on the shunt traces with at least **$6\text{ mm}$** trace width to carry $16\text{ A}_{\text{RMS}}$ with minimal temperature rise.
