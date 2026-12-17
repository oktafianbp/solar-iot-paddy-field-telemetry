<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/header-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="assets/header-light.svg">
  <img alt="Solar-Powered 4G LTE Field Telemetry & On-Device Naive Bayes Classifier" src="assets/header-light.svg" width="880">
</picture>

# Solar-Powered 4G LTE/NB-IoT Paddy Field Telemetry & Edge Naive Bayes

[![Solar IoT Thesis & Naive Bayes CI](https://github.com/oktafianbp/solar-iot-paddy-field-telemetry/actions/workflows/ci.yml/badge.svg)](https://github.com/oktafianbp/solar-iot-paddy-field-telemetry/actions/workflows/ci.yml)
[![Interactive NB Explorer](https://img.shields.io/badge/Live_Classifier_Lab-oktafianbp.github.io-047857)](https://oktafianbp.github.io/labs/03-edge-tinyml-emlearn-quantization/)

Undergraduate Thesis (Bachelor of Electrical Engineering, Universitas Islam Indonesia, defended **July 2025**, [UII DSpace Open Access](https://dspace.uii.ac.id/handle/123456789/58423)). Combines off-grid Solar PV power (`21.41 V` solar peak, `~2.8-day` battery autonomy), **SIM7000E 4G LTE / NB-IoT cellular uplink**, multi-sensor moisture/RGB acquisition (`FC-28`, `TCS3200`), and **on-device Gaussian Naive Bayes inference** validated in live paddy-field trials at **93.34% soil moisture accuracy** (`6.66%` mean error vs calibrated meter, `n = 50`).

* **Try the Exact Firmware Classifier Online:** [Interactive Gaussian Naive Bayes Soil Fertility Lab](https://oktafianbp.github.io/labs/03-edge-tinyml-emlearn-quantization/) · [Zero-Login Colab Lab 03 Report](https://oktafianbp.github.io/labs/03-edge-tinyml-emlearn-quantization/)

---

## 1. Hardware Schematic, 3D Enclosure CAD & Field Deployment

| Full Circuit Diagram | 3D Structural Enclosure (2.2 m Pole) | Live Blynk Cloud Telemetry | SIM7000E SMS Alert Push |
| :---: | :---: | :---: | :---: |
| ![Circuit Diagram](docs/images/fig01_circuit_diagram.jpg) | ![3D CAD Enclosure](docs/images/fig02_enclosure_3d_design.jpg) | ![Blynk Dashboard Test](docs/images/fig04_blynk_live_test_1.jpg) | ![SMS Alert Push](docs/images/fig06_sms_alert_screenshot.jpg) |

---

## 2. System Specifications & Calibrated Gaussian Model

| Subsystem | Specification | Verified Field Result |
| :--- | :--- | :--- |
| **Off-Grid Power** | 20 Wp Solar PV + PWM SCC + SLA Battery + Dual Buck (`5 V / 3.7 V`) | `21.41 V` solar peak, `~2.8-day` autonomy without grid mains (`Rp 2,302,000` on-budget) |
| **Cellular Telemetry** | SIMCom `SIM7000E` (`4G LTE Cat-M1 / NB-IoT`) | Live Blynk dashboard + threshold-change SMS push alerts |
| **Soil Sensing** | `FC-28` probe + `TCS3200` RGB color sensor (`20%` scaling) | **93.34% field accuracy** (`n = 50` vs calibrated reference meter) |
| **Edge Classifier** | Gaussian Naive Bayes (`subur` vs `kurangSubur` RGB Gaussians) | Test 1 (`RGB 224.1, 234.6, 240.0`, `47%`) -> `Tanah Sangat Subur`; Test 2 (`RGB 28.3, 42.1, 41.1`, `46%`) -> `Tanah Kurang Subur` |

---

## 3. Repository Layout & Verification

```text
solar-iot-paddy-field-telemetry/
├── .github/workflows/ci.yml
├── analysis/gaussian_naive_bayes_verifier.py # Python mirror of firmware Naive Bayes model
├── data/sample_data.txt                      # Field calibration & classification log excerpt
├── docs/images/                              # Circuit, 3D CAD, field test & SMS proofs
├── firmware/paddy_field_monitor.ino          # Arduino acquisition, Naive Bayes & SIM7000E uplink
├── tests/test_naive_bayes.py                 # CI classification verification suite
└── README.md
```

Run classifier verification locally:

```bash
python -m unittest discover -s tests -v
```

## Author & Citations

* **Oktafian Bayu Prakosa, S.T.** ([Live Portfolio](https://oktafianbp.github.io/labs/03-edge-tinyml-emlearn-quantization/) · [UII DSpace Thesis](https://dspace.uii.ac.id/handle/123456789/58423) · [LinkedIn](https://www.linkedin.com/in/oktafianbp/))

---

## Architecture Overview

```mermaid
flowchart LR
  PV["20 Wp Solar PV<br/>(21.41V Peak) + SLA"] --> MCU["Arduino MCU<br/>FC-28 + TCS3200"]
  MCU --> ML["On-Device Gaussian<br/>Naive Bayes (6 Classes)"]
  ML --> SIM["SIM7000E 4G LTE/NB-IoT<br/>Blynk + SMS Alerts"]
```

## Governance, Decisions & Dual-Forge Mirror

* **Architecture Decision Record:** [ADR 0001](docs/adr/0001-architecture.md)
* **Security & Changelog:** [SECURITY.md](SECURITY.md) | [CHANGELOG.md](CHANGELOG.md)
* **GitLab Dual-Forge Profile:** [gitlab.com/oktafianbp](https://gitlab.com/oktafianbp) (automated push sync via `.github/workflows/mirror-gitlab.yml`)


## Interactive Google Colab Computational Lab

[![Open In Colab](https://colab.research.google.com/assets/colab-badge.svg)](https://colab.research.google.com/github/oktafianbp/solar-iot-paddy-field-telemetry/blob/main/notebooks/03_edge_ml_naive_bayes_vs_emlearn_tinyml.ipynb)

* **Notebook:** [`notebooks/03_edge_ml_naive_bayes_vs_emlearn_tinyml.ipynb`](notebooks/03_edge_ml_naive_bayes_vs_emlearn_tinyml.ipynb) (`GaussianNB` `93.34%` field benchmark across `n=50` samples, 10-fold CV vs Random Forest/MLP, and zero-dependency ESP32 C99 header compilation via `emlearn`).
* **Exported 300 DPI Vector Plot:** [`docs/colab_03_edge_ml_tinyml_benchmark.svg`](docs/colab_03_edge_ml_tinyml_benchmark.svg)

<!-- DIATAXIS_V7_START -->
---

## 1. Tutorial (Quickstart)

1. Run `python -m unittest discover -s tests -v` (`test_naive_bayes.py`) across 50 calibrated samples (`93.34%`).
2. Launch [Colab 03](https://colab.research.google.com/github/oktafianbp/solar-iot-paddy-field-telemetry/blob/main/notebooks/03_edge_ml_naive_bayes_vs_emlearn_tinyml.ipynb) comparing Gaussian Bayes vs C99 `emlearn`.
[![Open In Colab](https://colab.research.google.com/assets/colab-badge.svg)](https://colab.research.google.com/github/oktafianbp/solar-iot-paddy-field-telemetry/blob/main/notebooks/03_edge_ml_naive_bayes_vs_emlearn_tinyml.ipynb)

## 2. How-To Guides

- Include `firmware/naive_bayes_weights.h` in Arduino/ESP32 builds and copy `firmware/secrets.h.example`.
- Calibrate TCS3200/TCS34725 white balance before sampling paddy field moisture.

## 3. Reference

- [C4 Model Architecture Diagram](docs/c4_architecture.svg)
- `firmware/naive_bayes_weights.h` & UII DSpace Thesis Handle `123456789/58423`
![C4 Model Architecture](docs/c4_architecture.svg)

## 4. Explanation

Running zero-heap static Gaussian Naive Bayes inference directly on the ESP32 cuts cellular MQTT payload frequency and sustains `~2.8-day` off-grid solar autonomy.
<!-- DIATAXIS_V7_END -->
