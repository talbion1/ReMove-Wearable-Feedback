<div align="center">

<p>
  <a href="README.md">🇹🇷 Türkçe</a> &nbsp;|&nbsp; <strong>🇬🇧 English</strong>
</p>

# ReMove — Wearable Vibrotactile Posture Feedback System

**An ESP32-S3 and 3× BNO085 (9-DOF / 6-DOF) wearable biomechanical system for real-time spinal monitoring, multi-segment posture isolation, and silent vibrotactile correction of compensatory trunk movements in post-stroke rehabilitation.**

![Version](https://img.shields.io/badge/Firmware-v4.3-0284C7?style=for-the-badge)
![Platform](https://img.shields.io/badge/MCU-ESP32--S3%20N16R8-00979D?style=for-the-badge&logo=espressif&logoColor=white)
![Sensors](https://img.shields.io/badge/IMU-3x%20BNO085%20(6%2F9--DOF)-1E88E5?style=for-the-badge)
![Bus](https://img.shields.io/badge/Bus-Isolated%20SPI2%20%2B%20SPI3-43A047?style=for-the-badge)
![Haptics](https://img.shields.io/badge/Haptics-20%20kHz%20Silent%20PWM-FB8C00?style=for-the-badge)
![Logging](https://img.shields.io/badge/MicroSD-20%20Hz%20CSV%20%2F%20XLS%20%2F%20PDF-8E24AA?style=for-the-badge)
![UI](https://img.shields.io/badge/Web%20Panel-Wi--Fi%20AP%20(192.168.4.1)-3949AB?style=for-the-badge)

<br>

<img src="docs/images/01_sistem_genel.jpg" alt="Complete Assembled ReMove Wearable System Prototype" width="52%">
<br>
<em>Fully assembled ReMove prototype: 3× zero-metal PETG IMU enclosures (T1–T2, T12, S1), Main Controller Unit (Unit 4) with lid Tare button & RGB status LED, and 3× Ø 20 mm haptic disks.</em>

</div>

---

## Quick Documentation Links

| Document | Contents |
| :--- | :--- |
| 📘 **[Illustrated User & System Guide (PDF — TR)](docs/ReMove_Kullanim_ve_Tanitim_Kilavuzu.pdf)** | Step-by-step non-technical operating manual, LED color guide, safety rules, and troubleshooting |
| 🔌 **[Detailed Pinout & FR4 Wiring Map (TR)](docs/pin_haritasi.md)** | ESP32-S3 GPIO table, external port close-ups, 8-pin JST-XH cable standard, and FR4 hole coordinates |
| 🧾 **[Complete Bill of Materials — BOM (TR)](docs/malzeme_listesi.md)** | Full list of active modules, passive protection components, connectors, and mechanical parts |
| 🖨️ **[3D Printing & CAD Guide (`cad/` — TR)](cad/README.md)** | Anti-magnetic PETG housings, `.stl` / `.3mf` plates, and Bambu Studio (Bambu Lab P2S) slicer profiles |
| 📊 **[Sample Validation Data & Reports (`docs/sample_data/`)](docs/sample_data/)** | Developer self-test 5-page Visual Clinical Report Card (`.pdf`), color-coded Excel (`.xls`), and 20 Hz CSV (`.csv`) |

---

## 1. Project Overview & Clinical Motivation

During post-stroke neurological rehabilitation, patients performing unsupervised exercises or daily reaching tasks frequently develop **compensatory trunk strategies**—such as thoracic kyphosis (slouching), lateral leaning, axial rotation, or pelvic slumping in the chair. Repeating these maladaptive patterns degrades movement quality and hinders long-term motor relearning.

**ReMove** continuously tracks spinal kinematics across three anatomical landmarks—**1 · Upper Back (T1–T2)**, **2 · Mid-Back (T12)**, and **3 · Lower Back / Pelvis (S1)**—using three 9-DOF IMUs. By computing real-time inter-segment angular differences, it distinguishes compensatory patterns impossible to separate with a single sensor (**kyphosis**, **en-bloc hip flexion**, **pelvic slump**, and **pure axial trunk rotation**). When deviations exceed clinician-defined thresholds and pass smart anti-false-alarm filters, the corresponding haptic disk delivers localized **vibrotactile feedback**, while 20 Hz session data is recorded to an onboard 32 GB MicroSD card for automated visual and spreadsheet reporting.

---

## 2. Hardware & Prototype Gallery

| Main Controller (Unit 4) — Top Layer PCB & Lid Wiring | Main Controller (Unit 4) — Bottom Layer (MicroSD & Li-Po) |
| :---: | :---: |
| <img src="docs/images/04_unite4_ic_devre.jpg" alt="Unit 4 Top Layer ESP32-S3, FR4, MOSFETs, and Lid Wiring" width="100%"> | <img src="docs/images/05_unite4_alt_kat_sd_lipo.jpg" alt="Unit 4 Bottom Layer 32 GB MicroSD, TP4056, and 2500 mAh Li-Po" width="100%"> |
| **Lid Interface — White LED (0° Tare Confirmed)** | **Lid Interface — Yellow LED (Startup / Sensor Check)** |
| <img src="docs/images/02_unite4_on_yuz_beyaz_led.jpg" alt="Unit 4 Front Lid Blue Tare Button and White LED" width="100%"> | <img src="docs/images/03_unite4_on_yuz_sari_led.jpg" alt="Unit 4 Front Lid Blue Tare Button and Yellow LED" width="100%"> |
| **Open IMU Module (Box 1 · BNO085 & 8-Pin Socket)** | **Ø 20 mm Convex PETG Haptic Disk (1027 Motor)** |
| <img src="docs/images/09_imu_kutu1_ic.jpg" alt="Open IMU Box 1 Showing BNO085 9-DoF Breakout and Lid Marker" width="100%"> | <img src="docs/images/12_haptik_motor_disk.jpg" alt="Ø 20 mm Orange PETG Haptic Disk with 1027 Coin Motor" width="100%"> |

> For external port photos (3× 8-pin IMU, 3× 2-pin motor, recessed ON/OFF slide switch, USB Type-C) and the FR4 solder side, see [`docs/pin_haritasi.md`](docs/pin_haritasi.md). For horizontal strap slots and print profiles, see [`cad/README.md`](cad/README.md).

---

## 3. `ReMove v4.3` Wireless 3D Web Dashboard & Clinical Reports

No mobile app or internet connection is required. The device hosts its own **`ReMove_Panel`** Wi-Fi Access Point (`http://192.168.4.1`) accessible directly from any phone, tablet, or desktop browser.

<p align="center">
  <img src="docs/images/13_arayuz_v43_genel.png" alt="ReMove v4.3 Live 3D Spine Web Dashboard" width="96%">
  <br>
  <em><strong>ReMove v4.3 Main Dashboard:</strong> Interactive 3D spine visualization (4 camera presets + zoom), live per-region angles, real-time safety protection counters, and Cascaded/Pelvic isolation settings.</em>
</p>

| Technical Diagnostics Console, Live Tare & Event Log | Built-in Clinical Glossary & Operating Guide |
| :---: | :---: |
| <img src="docs/images/14_arayuz_teknik_tani.png" alt="ReMove v4.3 Technical Diagnostics and Live Tare Process" width="100%"> | <img src="docs/images/15_arayuz_kullanim_rehberi.png" alt="ReMove v4.3 Built-in Terms and Usage Guide Tab" width="100%"> |

<p align="center">
  <img src="docs/images/16_arayuz_kalibrasyon_uyarisi.png" alt="ReMove v4.3 Low Magnetometer Calibration Red Alert" width="92%">
  <br>
  <em><strong>Live Calibration Guard:</strong> Highlights magnetometer accuracy drops (<code>K &lt; 2</code>) in red and lets clinicians switch immediately to magnetically immune <strong>6-Axis</strong> mode when working near metal or large screens.</em>
</p>

### One-Click Downloadable Clinical Outputs

| Visual Clinical Session Report Card (Interactive HTML / PDF) | Color-Coded Clinical Excel Report (`.xls`) |
| :---: | :---: |
| <img src="docs/images/17_gorsel_klinik_karne.png" alt="ReMove Visual Clinical Session Report Card" width="100%"> | <img src="docs/images/18_rapor_excel_detay.png" alt="ReMove Color-Coded Clinical Excel Report Detail" width="100%"> |

---

## 4. Key Engineering & `v4.3` Capabilities

* **Library-Independent 3× BNO085 SPI SHTP Driver & 6/9-Axis Mode:** Manages all three BNO085 sensors through independent `BNO085_MultiSPI` instances on hardware **SPI2 (FSPI)** with instant web-UI switching between **9-Axis (Compass)** and magnetically shielded **6-Axis** fusion.
* **Three-Mode Automatic Region Isolation & Kyphosis Tracking:**
  * **Isolation Off:** Tracks each landmark's absolute angle relative to gravity.
  * **Pelvic Isolation (S1):** Subtracts lower-back (S1) tilt from T12 and T1–T2.
  * **Cascaded Isolation (`3→2→1`):** Triggers each region's motor only when it bends beyond the segment below it, while continuously monitoring thoracic **Kyphosis difference (`T1–T2` minus `T12`)**.
* **Smart Anti-False-Alarm & Safety Layer (`v4.3`):**
  * **Fast-Movement Protection (`>60°/s`):** Temporarily holds the alarm timer during sudden coughs, shifts, or fast reaching transitions.
  * **400 ms Motor Blanking:** Blocks secondary false triggers caused by mechanical vibration rebound right after a motor turns off.
  * **2-Stage Watchdog (`1.5 s` Soft → `4.0 s` Hard):** Individually revives a stalled sensor without disturbing the other two; escalates to a full hardware reset only if soft recovery fails.
  * **Personalized `0°` Tare (`2s / 5s / 10s`):** Captures each user's neutral upright posture via the lid button (`GPIO 16`) or web panel and verifies stability (`≤ 2.5° STABIL`).
* **Isolated SPI3 MicroSD Logging & Long-Session Protection:** A dedicated **SPI3 (HSPI)** bus logs continuous **20 Hz** data onto a 32 GB FAT32 card without stalling IMU reads. Fixed-buffer single-pass analysis and smart Excel summarization keep downloads responsive even on 30-minute (36,000-row) sessions (`WiFi.setSleep(false)`).
* **20 kHz Silent PWM & Pulsed Haptics:** Three 1027 coin motors are driven above human hearing via `IRLZ44NPBF` MOSFETs, `1N5819` flyback diodes, and a `10 µH + 470 µF` LC power filter, with **Intermittent Pulse** mode preventing sensory adaptation.
* **Modular, Zero-Metal & Load-Sharing Hardware:** `TP4056` + `NDP6020P` + `1N5819` load sharing and a `Pololu PL-2872` 3.3V buck-boost regulator provide **~11 hours** of untethered runtime on a 2500 mAh Li-Po. All boards and cables use plug-and-play JST-XH / female headers inside nylon-fastened PETG housings with a recessed side `ON/OFF` slide switch.

---

## 5. System Architecture

```text
                      ┌─────────────────────────────────────────┐
                      │      POWER & CHARGING STAGE (UNIT 4)    │
                      │  2500 mAh Li-Po (~11 h) ──► TP4056      │
                      │  NDP6020P + 1N5819 (Load Sharing)       │
                      │  Pololu PL-2872 (3.3V Buck-Boost)       │
                      │  Recessed Side ON/OFF Slide Switch      │
                      └───────────────────┬─────────────────────┘
                                          │ +3.3V (Clean Digital & LC-Filtered Haptic Rail)
                                          ▼
┌────────────────────────────────────────────────────────────────────────────────┐
│                      UNIT 4 — MAIN CONTROLLER BOARD (FR4)                      │
│                             ESP32-S3 (N16R8) MCU                               │
│         Lid Interface: Blue Tare Button (GPIO 16) + RGB LED (GPIO 18)          │
├──────────────────────┬──────────────────────────┬──────────────────────────────┤
│  SPI2 (FSPI) — IMUs  │  SPI3 (HSPI) — LOGGING   │  LEDC 20 kHz PWM — HAPTICS   │
│  33 Ω Series + 10 kΩ │  WeMos MicroSD Shield    │  3× IRLZ44NPBF + 1N5819      │
│  Pull-Up Distribution│  32 GB FAT32 · 20 Hz     │  10 µH + 470 µF LC Filter    │
└──────────┬───────────┴────────────┬─────────────┴──────────────┬───────────────┘
           │ 3× 8-Pin JST-XH        │ MicroSD                    │ 3× 2-Pin JST-XH
           ▼                        ▼                            ▼
┌─────────────────────┐  ┌─────────────────────┐      ┌──────────────────────────┐
│  3× BNO085 (6/9-DOF)│  │  Clinical Outputs   │      │  3× 1027 Coin Motors     │
│  • Box 1: T1–T2  1↑ │  │  • 20 Hz Raw CSV    │      │  • M1: T1–T2 (Upper)     │
│  • Box 2: T12    2↑ │  │  • Color Excel XLS  │      │  • M2: T12   (Mid-Back)  │
│  • Box 3: S1     3↑ │  │  • Visual Card PDF  │      │  • M3: S1    (Pelvis)    │
└─────────────────────┘  └─────────────────────┘      └──────────────────────────┘
                                    ▲
                                    │ Wi-Fi AP (ReMove_Panel · 192.168.4.1)
                         ┌──────────┴──────────┐
                         │  ReMove v4.3 Panel  │
                         │ (Phone / Tablet/PC) │
                         └─────────────────────┘
```

---

## 6. Hardware & Pinout Summary

> For full FR4 hole coordinates, external port photos, and wiring standards, see [`docs/pin_haritasi.md`](docs/pin_haritasi.md); for the full Bill of Materials, see [`docs/malzeme_listesi.md`](docs/malzeme_listesi.md).

| Unit / Region | Lid Marker | 8-Pin IMU Connector & Cable (Right / J Edge) | 2-Pin Motor Connector & Cable (Left Edge) |
| :--- | :---: | :--- | :--- |
| **Unit 1 — Upper Back (T1–T2)** | `1` & `↑` | **Black** (Longest) · Socket 1 (`J37–J44`) · `CS:10 / INT:6` | **Red** (Long) · `M1` (`Rows 36–37`) · `GPIO 1` |
| **Unit 2 — Mid-Back (T12)** | `2` & `↑` | **Blue** (Medium) · Socket 2 (`J46–J53`) · `CS:9 / INT:5` | **Blue** (Long) · `M2` (`Rows 41–42`) · `GPIO 2` |
| **Unit 3 — Pelvis / Lower Back (S1)** | `3` & `↑` | **Red** (Shortest) · Socket 3 (`J55–J62`) · `CS:14 / INT:7` | **Black** (Short) · `M3` (`Rows 46–47`) · `GPIO 42` |

* **Shared SPI2 (IMUs):** `SCK: GPIO 12` · `MISO: GPIO 13` · `MOSI: GPIO 11` · `RST: GPIO 15`
* **Isolated SPI3 (MicroSD):** `MOSI: GPIO 38` · `SCK: GPIO 39` · `MISO: GPIO 40` · `CS: GPIO 21`
* **Lid Interface:** Blue Tare Button `GPIO 16` (`INPUT_PULLUP`) · WS2812B RGB Status LED `GPIO 18` · Backup `BOOT: GPIO 0`

---

## 7. Repository Structure

```text
ReMove-Wearable-Feedback/
├── firmware/
│   └── remove_esp32s3/
│       └── remove_esp32s3.ino                  # Main ESP32-S3 Arduino firmware (ReMove v4.3)
├── cad/
│   ├── 3mf/                                    # Ready-to-slice Bambu Studio plates (PETG profiles)
│   ├── stl/                                    # Universal 3D models (GitHub 3D preview compatible)
│   └── README.md                               # 3D printing parameters and assembly guide
├── docs/
│   ├── images/                                 # Prototype, PCB, web UI, and report visuals (19 files)
│   ├── sample_data/                            # Developer self-test validation outputs (.csv, .xls, .pdf)
│   ├── ReMove_Kullanim_ve_Tanitim_Kilavuzu.pdf # Illustrated user and system guide (TR)
│   ├── pin_haritasi.md                         # Detailed GPIO, FR4 hole, and wiring map
│   └── malzeme_listesi.md                      # Complete Bill of Materials (BOM)
├── .gitignore                                  # OS and temporary file exclusions
├── README.md                                   # Turkish documentation
└── README_EN.md                                # English documentation (this file)
```

---

## 8. Setup & Compilation (Arduino IDE)

The firmware does not require external `Adafruit_BNO08x` libraries; it builds exclusively with standard ESP32 Arduino core libraries (`SPI`, `SD`, `WiFi`, `WebServer`, `Preferences`).

> **Hardware Safety:** Before flashing, set the side slide switch to **OFF** and **remove the ESP32-S3 from its Unit 4 female header** so it is programmed standalone over its UART USB-C port.

1. Install the **ESP32 by Espressif Systems** board package in Arduino IDE.
2. Open `firmware/remove_esp32s3/remove_esp32s3.ino`.
3. Select the following settings under **Tools**:
   * **Board:** `ESP32S3 Dev Module`
   * **Flash Size:** `16MB (128Mb)`
   * **PSRAM:** `OPI PSRAM`
   * **USB CDC On Boot:** `Enabled` *(for Serial Monitor diagnostics)*
4. Select the COM port and click **Upload**; disconnect USB-C before reseating the ESP32-S3 in Unit 4.

---

## 9. Quick Usage & Clinical Session Workflow

1. **Wear & Power On:** Place the three IMU boxes (`1` upper back, `2` mid-back, `3` lower back — all **`↑`** arrows pointing up) on elastic straps and position the three haptic disks 4–5 cm away from the sensors. Push the recessed side slide switch fully to **ON** and wait for **Solid Green** on the lid LED.
2. **Connect to Web Panel:** Join **`ReMove_Panel`** over Wi-Fi *(tap "Keep connection" if prompted about no internet)* and open **`http://192.168.4.1`** in any browser.
3. **Verify Calibration:** Confirm `K:2/3` or `K:3/3` in 9-Axis mode, or switch to **6-Axis (Magnetically Shielded)** mode if operating near metallic furniture or large displays.
4. **Reset Posture (`0°` Tare — Required on Every Boot):** Sit upright and hold the blue lid button for 1 s (or click **`0°` Reset Posture** with `2s / 5s / 10s` averaging in the web panel). A white LED flash and brief haptic pulse confirm baseline lock.
5. **Record & Export:** Click **Start Session** to log at 20 Hz to MicroSD; at session end, download the **Visual Clinical Report Card (PDF/Print)**, **Color-Coded Excel (`.xls`)**, and **Raw 20 Hz CSV (`.csv`)** with one click.

---

## 10. Verified System Performance & Sample Data

Validation outputs from developer self-test sessions on `v4.3` (containing no real patient data) are publicly available in [`docs/sample_data/`](docs/sample_data/):

* **20 Hz Raw Kinematic Log (2,870 rows):** [`docs/sample_data/hasta1_seans1_TR.csv`](docs/sample_data/hasta1_seans1_TR.csv)
* **Automated Color-Coded Excel Report:** [`docs/sample_data/hasta1_seans1_RAPOR.xls`](docs/sample_data/hasta1_seans1_RAPOR.xls)
* **5-Page Visual Clinical Report Card (PDF):** [`docs/sample_data/ReMove_Ornek_Klinik_Seans_Karnesi.pdf`](docs/sample_data/ReMove_Ornek_Klinik_Seans_Karnesi.pdf)

| Performance Metric | Measured Result (`v4.3`) | Notes |
| :--- | :---: | :--- |
| **Continuous Recording (CSV / XLS Run)** | `2,870 rows` (`145.85 s`) | 20 Hz target rate · 22 columns |
| **Mean Sampling Interval** | `50.82 ms` | Median: `50.00 ms` · Max: `68.00 ms` · SD: `2.10 ms` |
| **Visual Report Card Run (PDF)** | `2,924 samples` (`147.7 s`) | 35 posture events · 45 automated safety interventions |
| **Tare Stability** | `0.1° – 0.6°` (`STABIL`) | Threshold `≤ 2.5°` · 2s / 5s / 10s averaging |
| **2-Stage Watchdog (Soft / Hard)** | `0 / 0` | 3× BNO085 + 32 GB MicroSD + Wi-Fi concurrent |
| **Battery Runtime** | `~11 hours` | 3.7V 2500 mAh Li-Po (Pololu 3.3V buck-boost) |

---

## 11. Roadmap

- [x] Library-independent 3× BNO085 SPI2 SHTP driver, 6/9-Axis selection, and 2-Stage Watchdog
- [x] Isolated SPI3 WeMos 32 GB MicroSD 20 Hz logging with long-session memory protection
- [x] 3× 1027 coin motor 20 kHz silent PWM, pulsed feedback, and LC power filtering
- [x] Load-sharing TP4056 + NDP6020P + Pololu 3.3V power stage and recessed side ON/OFF switch
- [x] Lid-mounted blue Tare button (`GPIO 16`) and WS2812B RGB status LED (`GPIO 18`) integration
- [x] Zero-metal PETG 3D enclosures, `cad/` (`.stl` / `.3mf`) plates, and printing guide
- [x] `ReMove v4.3` live 3D web dashboard, region isolation, Visual Report Card, and color-coded Excel export
- [x] Illustrated user guide PDF, detailed pinout, BOM, and sample validation dataset
- [ ] Pilot feasibility evaluation and clinical threshold optimization with stroke rehabilitation patients

---

## 12. Developer & Notice

* **Burak Demirkol** — Hardware Architecture, Embedded Firmware (ESP32-S3) & 3D Enclosure Design · [@talbion1](https://github.com/talbion1)

> *All rights reserved. This repository documents an R&D and prototyping study for wearable vibrotactile posture feedback in stroke rehabilitation. It is not a certified medical device and is not intended for standalone clinical diagnosis or treatment.*