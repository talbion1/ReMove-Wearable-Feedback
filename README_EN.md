<div align="center">

<p>
  <a href="README.md">🇹🇷 Türkçe</a> &nbsp;|&nbsp; <strong>🇬🇧 English</strong>
</p>

# ReMove — Wearable Vibrotactile Posture Feedback System

**An ESP32-S3 and 3× BNO085 (9-DOF) wearable biomechanical system for real-time detection and vibrotactile correction of compensatory trunk movements in post-stroke rehabilitation.**

![Platform](https://img.shields.io/badge/MCU-ESP32--S3%20N16R8-00979D?style=for-the-badge&logo=espressif&logoColor=white)
![Sensors](https://img.shields.io/badge/IMU-3x%20BNO085%20(9--DOF)-1E88E5?style=for-the-badge)
![Bus](https://img.shields.io/badge/Bus-Isolated%20SPI2%20%2B%20SPI3-43A047?style=for-the-badge)
![Haptics](https://img.shields.io/badge/Haptics-20%20kHz%20Silent%20PWM-FB8C00?style=for-the-badge)
![Logging](https://img.shields.io/badge/MicroSD-20%20Hz%20CSV%20%2F%20XLS-8E24AA?style=for-the-badge)
![UI](https://img.shields.io/badge/Web%20Panel-Wi--Fi%20AP%20(192.168.4.1)-3949AB?style=for-the-badge)

</div>

---

## 1. Project Overview & Clinical Motivation

During post-stroke neurological rehabilitation, patients performing unsupervised exercises or daily functional tasks frequently rely on **compensatory movement strategies**—such as excessive trunk flexion, lateral leaning, axial rotation, or pelvic drop. While these compensations help complete a task in the short term, repeating maladaptive patterns impairs long-term motor relearning and movement quality.

**ReMove** continuously monitors spinal kinematics across three anatomical landmarks—**T1–T2 (Upper Back)**, **T12 (Mid-Back)**, and **S1 (Pelvis)**—using three 9-DOF IMU sensors. Whenever posture deviations exceed clinician-defined angular thresholds and persist beyond a configurable duration filter, the system delivers localized **vibrotactile feedback** via the corresponding haptic actuator without disrupting visual focus, while simultaneously logging 20 Hz kinematic data to an onboard MicroSD card for objective clinical analysis.

---

## 2. Prototype, Web Interface & Clinical Report Gallery

### Hardware & Full Prototype

| Complete Wearable System (Unit 4, 3× IMU & Harness) | Unit 4 FR4 Main Controller Board (Internal View) |
| :---: | :---: |
| <img src="docs/images/Son%20Hali.jpg" alt="ReMove Complete Prototype" width="100%"> | <img src="docs/images/Ana%20Ünite.jpg" alt="Unit 4 FR4 Main Controller Circuit" width="100%"> |

### `ReMove_Panel` Wireless Web Interface & Real-Time Detection

| Main Dashboard & 3D Spine Visualization | Live Angles, Calibration & Threshold Controls |
| :---: | :---: |
| <img src="docs/images/Arayüz.jpeg" alt="ReMove Panel Main Interface" width="100%"> | <img src="docs/images/Ölçümler.png" alt="Live Measurements and Threshold Settings" width="100%"> |
| **Single-Region Fault Detection & Haptic Trigger** | **Multi-Region Simultaneous Fault Detection** |
| <img src="docs/images/Hatalı%20hareket.png" alt="Single Fault Movement Detection" width="100%"> | <img src="docs/images/Birden%20çok%20hatalı%20hareket.png" alt="Multi-Region Fault Movement Detection" width="100%"> |

### Automated Clinical Session Report

<p align="center">
  <img src="docs/images/Rapor%20örneği.png" alt="Automated XLS Clinical Summary Report Sample" width="85%">
  <br>
  <em>One-click downloadable <code>.xls</code> clinical summary report and synchronized 20 Hz kinematic log generated directly from the MicroSD card.</em>
</p>

---

## 3. Key Engineering Highlights

* **Library-Independent Multi-BNO085 SPI SHTP Driver:** Overcomes single-instance library limitations by managing all three BNO085 IMUs through independent `BNO085_MultiSPI` instances with SHTP packet header verification, quaternion norm validation, and automatic **Watchdog** recovery.
* **Electrically Isolated Dual-SPI Architecture:** The three IMUs operate on hardware **SPI2 (FSPI)** while the MicroSD logger runs on a dedicated **SPI3 (HSPI)** bus, preventing SD card write latency from stalling sensor acquisition.
* **Gimbal-Lock-Free Quaternion Kinematics & Personalized Tare:** Locks each user's neutral baseline posture (accounting for individual kyphosis or asymmetry) to `0.0°` with a single click or hardware button, independently tracking sagittal pitch, coronal roll, and axial yaw.
* **20 kHz Silent PWM Haptic Driver Stage:** Three 1027 coin vibration motors are driven above human audible range (20 kHz) using `IRLZ44NPBF` logic-level N-MOSFETs, `1N5819` Schottky flyback diodes, and an isolated `10 µH + 470 µF` LC power filter to prevent noise coupling into the IMU rail.
* **Zero-App Wireless Clinical Panel & Reporting:** An onboard `ReMove_Panel` Wi-Fi Access Point (`http://192.168.4.1`) enables live angle and calibration monitoring, threshold/duration-filter tuning, motor testing, and one-click `.csv` / `.xls` report downloads from any phone, tablet, or PC browser.
* **Load-Sharing Power Stage:** Combines a `TP4056` USB-C charger, `NDP6020P` P-MOSFET + `1N5819` load-sharing circuit, and a `Pololu PL-2872 (S9V11F3S5)` 3.3V buck-boost regulator for stable untethered operation on a 2500 mAh Li-Po battery.
* **Zero-Metal 3D-Printed PETG Enclosures:** Anti-magnetic snap/nylon-fastened PETG housings eliminate ferrous interference near the magnetometers and feature horizontal strap geometry with recessed tactile placement markers (`↑`, `○`, `↓`).

---

## 4. System Architecture

```text
                      ┌─────────────────────────────────────────┐
                      │         POWER & CHARGING STAGE          │
                      │  2500 mAh Li-Po ──► TP4056 (USB-C)      │
                      │  NDP6020P + 1N5819 (Load Sharing)       │
                      │  Pololu PL-2872 (3.3V Buck-Boost)       │
                      └───────────────────┬─────────────────────┘
                                          │ +3.3V (Clean Digital & LC-Filtered Haptic Rail)
                                          ▼
┌────────────────────────────────────────────────────────────────────────────────┐
│                      UNIT 4 — MAIN CONTROLLER BOARD (FR4)                      │
│                             ESP32-S3 (N16R8) MCU                               │
├──────────────────────┬──────────────────────────┬──────────────────────────────┤
│  SPI2 (FSPI) — IMUs  │  SPI3 (HSPI) — LOGGING   │  LEDC 20 kHz PWM — HAPTICS   │
│  33 Ω Series + 10 kΩ │  WeMos MicroSD Shield    │  3× IRLZ44NPBF + 1N5819      │
│  Pull-Up Distribution│  FAT32 · 20 Hz Logging   │  10 µH + 470 µF LC Filter    │
└──────────┬───────────┴────────────┬─────────────┴──────────────┬───────────────┘
           │ 3× 8-Pin JST-XH        │ MicroSD                    │ 3× 2-Pin JST-XH
           ▼                        ▼                            ▼
┌─────────────────────┐  ┌─────────────────────┐      ┌──────────────────────────┐
│  3× BNO085 (9-DOF)  │  │  Session Recordings │      │  3× 1027 Coin Motors     │
│  • Unit 1: T1–T2 ↑  │  │  • 20 Hz Raw CSV    │      │  • M1: T1–T2 (Upper)     │
│  • Unit 2: T12   ○  │  │  • Summary .xls     │      │  • M2: T12   (Mid-Back)  │
│  • Unit 3: S1    ↓  │  │  • Fault Episodes   │      │  • M3: S1    (Pelvis)    │
└─────────────────────┘  └─────────────────────┘      └──────────────────────────┘
                                    ▲
                                    │ Wi-Fi AP (ReMove_Panel · 192.168.4.1)
                         ┌──────────┴──────────┐
                         │  Clinical Web UI    │
                         │ (Phone / Tablet/PC) │
                         └─────────────────────┘
```

---

## 5. Hardware & Pinout Summary

> For full FR4 hole coordinates, 8-pin JST-XH wire color standards, and complete component quantities, see the detailed documentation:
> * **Detailed Pinout & Wiring Map (TR):** [`docs/pin_haritasi.md`](docs/pin_haritasi.md)
> * **Complete Bill of Materials — BOM (TR):** [`docs/malzeme_listesi.md`](docs/malzeme_listesi.md)

### 5.1. Anatomical Placement & Unit 4 FR4 Connector Mapping

On the `5.2 × 17.2 cm` (63-row) FR4 main board, **Row 1** is located at the ESP32-S3 USB-C edge and **Row 63** is at the Li-Po battery input edge.

#### 8-Pin IMU Connectors (Right / J Edge — SPI2)

| Unit | Anatomical Landmark | Lid Marker | FR4 Rows | Cable Sleeve Color | Approx. Length | CS Pin | INT Pin |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **Unit 1** | **T1–T2** (Upper Back) | `↑` | `J37 – J44` | Black | ~60 cm | `GPIO 10` | `GPIO 6` |
| **Unit 2** | **T12** (Mid-Back) | `○` | `J46 – J53` | Blue | ~45 cm | `GPIO 9` | `GPIO 5` |
| **Unit 3** | **S1** (Pelvis / Lower Back) | `↓` | `J55 – J62` | Red | ~35 cm | `GPIO 14` | `GPIO 7` |

> **8-Pin JST-XH Cable Standard:** `Pin 1: +3.3V` · `Pin 2–3: GND + SCK (Twisted Pair)` · `Pin 4–8: MISO, MOSI, CS, INT, RST`. On each BNO085 breakout, `P0` and `P1` are tied to `+3.3V` (SPI mode) with local `100 nF + 10 µF` decoupling capacitors.

#### 2-Pin Haptic Motor & Battery Connectors (Left / A Edge)

| Channel | Anatomical Landmark | FR4 Rows | Cable Sleeve Color | Approx. Length | ESP32-S3 Pin |
| :--- | :--- | :---: | :---: | :---: | :---: |
| **Motor M1** | **T1–T2** (Upper Back) | `36 – 37` | Red | ~65 cm | `GPIO 1` |
| **Motor M2** | **T12** (Mid-Back) | `41 – 42` | Blue | ~50 cm | `GPIO 2` |
| **Motor M3** | **S1** (Pelvis / Lower Back) | `46 – 47` | Black | ~45 cm | `GPIO 42` |
| **Battery** | 3.7V Li-Po Input | `62 – 63` | White 2-Pin JST | — | TP4056 / Load Sharing |

### 5.2. Shared Bus & Auxiliary Pins

| Subsystem | Signal | ESP32-S3 GPIO | Hardware Protection / Notes |
| :--- | :--- | :---: | :--- |
| **SPI2 (Shared IMU)** | `SCK` (BNO `SCL`) | `GPIO 12` | Individual `33 Ω` series resistor per branch |
| **SPI2 (Shared IMU)** | `MISO` (BNO `SDA`) | `GPIO 13` | `33 Ω` series resistor |
| **SPI2 (Shared IMU)** | `MOSI` (BNO `DI`) | `GPIO 11` | `33 Ω` series resistor |
| **SPI2 (Shared IMU)** | `RST` (Shared Reset) | `GPIO 15` | `10 kΩ` pull-up (`+3.3V`) |
| **SPI3 (MicroSD)** | `MOSI` / `SCK` / `MISO` / `CS` | `38` / `39` / `40` / `21` | `10 kΩ` pull-up on `CS`, `100 nF + 10 µF` filter |
| **User Input** | External Tare / Onboard BOOT | `GPIO 16` / `GPIO 0` | `INPUT_PULLUP` (1 s hold protection) |

---

## 6. Mechanical Design & 3D Printing Standards

> For print plates, Bambu Studio (Bambu Lab P2S / PETG) slicer profiles, and assembly instructions, see [`cad/README.md`](cad/README.md).

* **Zero-Metal PETG Housings:** All enclosures are printed in chemical-resistant PETG (`0.20 mm` layer height) and assembled strictly with M3 nylon screws and DIN 934 plastic nuts to prevent magnetometer distortion.
* **Horizontal Strap Orientation:** The three IMU housings mount horizontally onto elastic chest/waist straps, with the 8-pin cable exits oriented downward and the flat top edge facing upward.
* **Tactile Orientation Markers:** Recessed `0.40 mm` (2-layer) cut symbols (**`↑`** for T1–T2, **`○`** for T12, **`↓`** for S1) are engraved into the outer lid faces for rapid placement without pressure points when leaning back.
* **Haptic Amplifier Disks:** Each 1027 coin motor is housed inside a `100%` infill `Ø 20 mm` convex PETG disk backed with `2 mm` EVA foam to direct mechanical energy toward the skin.

---

## 7. Repository Structure

```text
ReMove-Wearable-Feedback/
├── firmware/
│   └── remove_esp32s3/         # Main ESP32-S3 Arduino firmware (.ino)
├── cad/
│   ├── 3mf/                    # Ready-to-slice Bambu Studio plates (PETG profiles)
│   ├── stl/                    # Universal 3D models (GitHub 3D preview compatible)
│   └── README.md               # 3D printing parameters and assembly guide
├── docs/
│   ├── images/                 # Prototype, PCB, web UI, and report screenshots
│   ├── sample_data/            # Developer self-test 20 Hz CSV & XLS validation outputs
│   ├── pin_haritasi.md         # Detailed GPIO, FR4 hole, and wiring map
│   └── malzeme_listesi.md      # Complete Bill of Materials (BOM)
├── .gitignore                  # OS and temporary file exclusions
├── README.md                   # Turkish documentation
└── README_EN.md                # English documentation (this file)
```

---

## 8. Setup & Compilation (Arduino IDE)

The firmware does not require external `Adafruit_BNO08x` libraries; it relies solely on the built-in ESP32 Arduino core libraries (`SPI`, `SD`, `WiFi`, `WebServer`, `Preferences`).

1. Install the **ESP32 by Espressif Systems** board package in Arduino IDE.
2. Open the `.ino` sketch inside `firmware/remove_esp32s3/`.
3. Select the following configuration under **Tools**:
   * **Board:** `ESP32S3 Dev Module`
   * **Flash Size:** `16MB (128Mb)`
   * **PSRAM:** `OPI PSRAM`
   * **USB CDC On Boot:** `Enabled` *(for Serial Monitor diagnostics)*
4. Connect the board over USB-C, select the corresponding COM port, and click **Upload**.

---

## 9. Usage & Clinical Session Workflow

1. **Power-On Self-Check:** Toggle the main power switch on Unit 4 to **ON**. Sequential haptic pulses and MicroSD initialization confirm hardware readiness.
2. **Magnetometer Calibration (`K:3/3`):** Standing at least `50 cm` away from metallic objects and laptops, rotate the IMU modules in a figure-eight pattern for 10–15 seconds until all three sensors report `K:3/3` in the web panel.
3. **Connect to Web Panel:** Join the **`ReMove_Panel`** Wi-Fi network from any smartphone, tablet, or computer and open **`http://192.168.4.1`**.
4. **Configure Clinical Parameters:**
   * Set the **Duration Filter to `300 – 500 ms`** for body-worn sessions to suppress false triggers from brief coughs or sudden shifts, then apply thresholds.
   * Adjust per-region angular thresholds according to the target exercise protocol.
5. **Baseline Tare & Recording:** While the user holds a neutral upright posture, trigger **Tare (`0.0°`)** via the web dashboard (or the external `GPIO 16` button) and start session logging.
6. **Export Clinical Reports:** Stop recording at the end of the session to download both the formatted **`.xls` summary report** and the raw **20 Hz `.csv` dataset**.

---

## 10. Verified System Performance & Sample Data

Validation metrics from an 87.19-second full-system self-test performed on the developer (no real patient data) are publicly available in [`docs/sample_data/`](docs/sample_data/):

* **20 Hz Raw Kinematic Log:** [`docs/sample_data/hasta1_seans1_TR.csv`](docs/sample_data/hasta1_seans1_TR.csv)
* **Automated Clinical Summary Report:** [`docs/sample_data/hasta1_seans1_RAPOR.xls`](docs/sample_data/hasta1_seans1_RAPOR.xls)

| Performance Metric | Measured Result | Notes |
| :--- | :---: | :--- |
| **Total Logged Samples (20 Hz)** | `1,732 rows` | 87.19 s continuous recording |
| **Mean Sampling Interval** | `50.34 ms` | Median: `50.00 ms` · Max: `63.00 ms` |
| **Timing Standard Deviation** | `1.24 ms` | Intervals > 75 ms: `0` |
| **SPI Packet Errors / Watchdog Resets** | `0` / `0` | 3× BNO085 + MicroSD concurrent operation |
| **Multi-Direction & Motor Verification** | `17 episodes` | Single (`100/010/001`) and simultaneous (`111/101/011`) |
| **Report–to–Raw Data Alignment** | `0 row drift` | Exact index match between episode log and 20 Hz CSV |

---

## 11. Roadmap

- [x] Library-independent 3× BNO085 SPI2 SHTP driver with Watchdog recovery
- [x] Isolated SPI3 WeMos MicroSD 20 Hz logging pipeline
- [x] 3× 1027 coin motor 20 kHz silent PWM driver stage with LC power filtering
- [x] Load-sharing TP4056 + NDP6020P + Pololu 3.3V buck-boost power architecture
- [x] Zero-metal PETG 3D enclosures, horizontal strap ergonomics, and `cad/` (`.stl` / `.3mf`) documentation
- [x] Wireless `ReMove_Panel` web dashboard with automated `.csv` / `.xls` reporting
- [x] Detailed pinout (`docs/pin_haritasi.md`), BOM (`docs/malzeme_listesi.md`), and self-test sample dataset (`docs/sample_data/`)
- [ ] External `GPIO 16` Tare button and optional WS2812B status LED lid integration
- [ ] Pilot feasibility evaluation in a clinical rehabilitation setting

---

## 12. Developer & Notice

* **Burak Demirkol** — Hardware Architecture, Embedded Firmware (ESP32-S3) & 3D Enclosure Design · [@talbion1](https://github.com/talbion1)

> *All rights reserved. This repository documents an R&D and prototyping study for wearable vibrotactile posture feedback in stroke rehabilitation. It is not a certified medical device and is not intended for standalone clinical diagnosis or treatment.*