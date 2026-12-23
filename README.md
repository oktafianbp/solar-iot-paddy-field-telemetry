<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/header-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="assets/header-light.svg">
  <img alt="Solar-Powered 4G LTE Field Telemetry and On-Device Naive Bayes Classifier" src="assets/header-light.svg" width="880">
</picture>

# Solar-Powered 4G LTE/NB-IoT Paddy Field Telemetry & Soil Sensing Node

[![Solar IoT Thesis & Naive Bayes CI](https://github.com/oktafianbp/solar-iot-paddy-field-telemetry/actions/workflows/ci.yml/badge.svg)](https://github.com/oktafianbp/solar-iot-paddy-field-telemetry/actions/workflows/ci.yml)
[![Interactive NB Explorer](https://img.shields.io/badge/Live_Classifier_Lab-oktafianbp.github.io-0B5D4E)](https://oktafianbp.github.io/labs/03-edge-tinyml-emlearn-quantization/)

**UII B.Eng. Electrical Engineering Thesis (2-Person Team: Muhammad Nur Salam & Oktafian Bayu Prakosa, defended 26 July 2025)**
Links: [Case Study (/projects/solar-paddy-telemetry/)](https://oktafianbp.github.io/projects/solar-paddy-telemetry/) · [UII DSpace Open Access](https://dspace.uii.ac.id/handle/123456789/58423) · [Lab 03 Report](https://oktafianbp.github.io/labs/03-edge-tinyml-emlearn-quantization/) · [Retrospective ADR](docs/adr/0001-architecture.md) · [LinkedIn](https://linkedin.com/in/oktafianbp)

---

## 1. Executive Overview

Developed jointly by **Muhammad Nur Salam** and **Oktafian Bayu Prakosa** as an undergraduate Electrical Engineering thesis at Universitas Islam Indonesia, this off-grid agricultural monitoring node measures paddy-field soil moisture (`FC-28`) and optical RGB soil color (`TCS3200`), executes on-device Gaussian Naive Bayes soil fertility classification, logs readings to an SD card, and transmits telemetry plus threshold SMS alerts via a **SIM7000E 4G LTE/NB-IoT** modem.

Following physical bench integration, the deployed hardware standardized on an **Arduino UNO** microcontroller (post-pivot from initial NodeMCU ESP32 concept), **PWM Solar Charge Controller**, **12 V 7 Ah SLA** battery, **XL4015** buck converter (replacing LM2596), and a **2.2 m** mounting pole (replacing 3.0 m). Companion Lab 03 separately benchmarks an **ESP32 C99 `emlearn`** portability target in **Simulation**.

---

## 2. Evidence-Tier Verification Matrix

| Measurement / Claim | Evidence Tier | Verified Value & Thesis Citation |
| :--- | :---: | :--- |
| **FC-28 Soil Moisture Accuracy** | **Field** | **`93.34%`** (`n = 50` readings, mean error **`6.66%`** vs calibrated reference Soil Meter; Thesis Table 5.1, pp. 75-77). Strictly measures FC-28 moisture sensing, not ML CV accuracy |
| **TCS3200 Optical RGB Soil Classification** | **Field** | Verified across **6 field soil samples** (Thesis Table 5.2, p. 78; Figs. 5.1-5.3, pp. 72-74) |
| **Solar PV Open-Loop Voltage** | **Field** | **`17.36-21.41 V`** across daytime irradiance sweep (Thesis Table 5.3, p. 79) |
| **Solar PV Closed-Loop Loaded Voltage** | **Field** | **`11.56-12.60 V`** under charge-controller and node load (Thesis Table 5.4, p. 80) |
| **Post-Pivot Physical Hardware Realization** | **Field / Bench** | Arduino UNO + SIM7000E + PWM SCC + `12 V 7 Ah` SLA battery + XL4015 buck + `2.2 m` pole (Thesis Table 5.5 pp. 80-81, Table 5.8 p. 84, Appendix p. 91) |
| **Firmware Build & Naive Bayes Unit Tests** | **Automated CI** | `unittest` verifies Python mirror of Gaussian Naive Bayes; `arduino-cli` compiles `firmware/paddy_field_monitor.ino` for `arduino:avr:uno` |
| **ESP32 `emlearn` TinyML Comparison (Lab 03)** | **Simulation** | Synthetic / comparative benchmark of C99 `emlearn` vs GaussianNB for future ESP32 migration |

---

## 3. Arc42 / C4 Architecture, Pinout & Field Hardware

```mermaid
flowchart LR
  PV["Solar PV (17.36-21.41 V Open-Loop)<br/>PWM SCC + 12 V 7 Ah SLA + XL4015"] --> MCU["Arduino UNO Field MCU<br/>FC-28 + TCS3200 + SD Log"]
  MCU --> ML["On-Device Gaussian<br/>Naive Bayes Classifier"]
  ML --> SIM["SIM7000E 4G LTE/NB-IoT<br/>Blynk + SMS Alerts"]
```

![C4 Model Architecture](docs/c4_architecture.svg)

| Full Circuit Diagram | 3D Structural Enclosure (2.2 m Pole) | Live Blynk Cloud Telemetry | SIM7000E SMS Alert Push |
| :---: | :---: | :---: | :---: |
| ![Circuit Diagram](docs/images/fig01_circuit_diagram.jpg) | ![3D CAD Enclosure](docs/images/fig02_enclosure_3d_design.jpg) | ![Blynk Dashboard Test](docs/images/fig04_blynk_live_test_1.jpg) | ![SMS Alert Push](docs/images/fig06_sms_alert_screenshot.jpg) |

### Post-Pivot Pinout & Hardware Summary

Annotated pinout diagram (`pinout_06_solar_paddy_telemetry.svg`, also archived at `docs/pinout_06_solar_paddy_telemetry.svg`) is published on the [Solar Paddy Telemetry Case Study page](https://oktafianbp.github.io/projects/solar-paddy-telemetry/?view=pinout).

| Subsystem | Actual Deployed Hardware | Arduino UNO Pins | Notes |
| :--- | :--- | :--- | :--- |
| **Microcontroller** | Arduino UNO (`ATmega328P`, 5 V logic) | `D2-D7`, `D10-D13`, `A0`, `A3-A5` | Post-pivot from NodeMCU ESP32 for predictable `5 V` sensor interfacing |
| **Soil Moisture Sensor** | `FC-28` analog probe | `A0` | `93.34%` field accuracy (`n = 50`, `6.66%` mean error) |
| **Optical Color Sensor** | `TCS3200` RGB sensor (`20%` scaling) | `S0=D6`, `S1=D7`, `S2=A3`, `S3=A4`, `OUT=D2` | Drives on-device `subur` vs `kurangSubur` Gaussian Naive Bayes |
| **Cellular Uplink** | SIMCom `SIM7000E` (`4G LTE / NB-IoT`) | SoftwareSerial `RX=D3`, `TX=D4`, `PWRKEY=D5`, `RST=A5` | Blynk dashboard uplink + SMS alerts |
| **Local Storage & Power** | SPI SD Card + PWM SCC + `12 V 7 Ah` SLA + `XL4015` | `SD_CS=D10` (`MOSI=11`, `MISO=12`, `SCK=13`) | `17.36-21.41 V` PV open-loop; `11.56-12.60 V` closed-loop |

---

## 4. Retrospective Architecture Decision Record (MADR v4.0)

* [ADR-0001 (Retrospective)](docs/adr/0001-architecture.md): Documents the post-pivot Arduino UNO + PWM SCC + `12 V 7 Ah` SLA + `XL4015` + `2.2 m` pole realization and strict separation of FC-28 moisture accuracy (`93.34%`, `n = 50`) from TCS3200 6-sample classification.

---

## 5. Known Limitations & Rev B Roadmap

1. **ATmega328P SRAM Constraint (2 KB):** Combining `TinyGSM` + `Blynk` + `SD` operates near Arduino UNO's 2 KB SRAM limit (mitigated via `TINY_GSM_RX_BUFFER 256`). **Rev B** migrates to an ESP32/STM32 MCU with `3.3 V` sensor level conditioning and deep-sleep power gating.
2. **Resistive Probe Corrosion (`FC-28`):** Standard `FC-28` probes oxidize under continuous paddy submersion. **Rev B** switches to an insulated capacitive moisture sensor and upgrades the charge controller for higher overcast harvest efficiency.
3. **Budget Ledger Transparency:** Printed thesis budget tables contain an arithmetic line-item discrepancy between Table 3.8 and Table 5.8, so fixed total BOM figures are intentionally omitted from public claims in favor of verified hardware and electrical test results.

---

## 6. Documentation Map (Diataxis) & Local Verification

### Tutorial (Quickstart)

1. Run the deterministic Gaussian Naive Bayes verifier locally:
   ```bash
   python -m unittest discover -s tests -v
   ```
2. Open [Colab Lab 03](https://colab.research.google.com/github/oktafianbp/solar-iot-paddy-field-telemetry/blob/main/notebooks/03_edge_ml_naive_bayes_vs_emlearn_tinyml.ipynb) to inspect the comparative ESP32 `emlearn` TinyML **Simulation**.

### How-To Guides

* Copy `firmware/secrets.h.example` locally before configuring APN, Blynk auth token, and farmer alert SMS numbers.
* CI compiles `firmware/paddy_field_monitor.ino` using `arduino-cli` (`arduino:avr:uno`, `TinyGSM`, `Blynk`, `SD`).

### Reference

* [`analysis/gaussian_naive_bayes_verifier.py`](analysis/gaussian_naive_bayes_verifier.py) · [`firmware/naive_bayes_weights.h`](firmware/naive_bayes_weights.h) · [`docs/colab_03_edge_ml_tinyml_benchmark.svg`](docs/colab_03_edge_ml_tinyml_benchmark.svg)
* [UII DSpace Thesis (123456789/58423)](https://dspace.uii.ac.id/handle/123456789/58423) · [SECURITY.md](SECURITY.md) · [CHANGELOG.md](CHANGELOG.md) · [GitLab Mirror](https://gitlab.com/oktafianbp)

### Explanation

Documenting the exact post-pivot field hardware (`Arduino UNO`, `PWM SCC`, `12 V 7 Ah SLA`, `XL4015`) alongside thesis table citations keeps every accuracy and voltage figure verifiable against the public UII DSpace manuscript.

## License

Released under the [MIT License](LICENSE). Copyright (c) 2026 Muhammad Nur Salam & Oktafian Bayu Prakosa, S.T.
