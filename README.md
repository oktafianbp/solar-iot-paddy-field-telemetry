# Solar-Powered 4G LTE Paddy Field Telemetry & Soil Sensing Node

[![Solar IoT Thesis & Naive Bayes CI](https://github.com/oktafianbp/solar-iot-paddy-field-telemetry/actions/workflows/ci.yml/badge.svg)](https://github.com/oktafianbp/solar-iot-paddy-field-telemetry/actions/workflows/ci.yml)

Undergraduate Electrical Engineering thesis project at Universitas Islam Indonesia (2-person team: **Muhammad Nur Salam** and **Oktafian Bayu Prakosa**, defended 26 July 2025).

* **Thesis Archive:** [UII DSpace (123456789/58423)](https://dspace.uii.ac.id/handle/123456789/58423)
* **Case Study & Pinout:** [oktafianbp.github.io/projects/solar-paddy-telemetry/](https://oktafianbp.github.io/projects/solar-paddy-telemetry/)
* **Companion TinyML Lab (Simulation):** [Lab 03 Report](https://oktafianbp.github.io/labs/03-edge-tinyml-emlearn-quantization/)

## What It Does

This off-grid field node monitors paddy-field soil moisture (`FC-28`) and RGB soil color (`TCS3200`), runs an on-device Gaussian Naive Bayes classifier (`subur` vs `kurangSubur`) in fixed-point `int32` math to fit inside Arduino UNO's 2 KB SRAM, logs readings to a MicroSD card, and sends telemetry plus threshold SMS alerts over a **SIM7000E 4G LTE/NB-IoT** modem.

During bench integration, we pivoted from the initial NodeMCU ESP32 + LM2596 + 3.0 m pole concept to **Arduino UNO + PWM Solar Charge Controller + 12 V 7 Ah SLA battery + XL4015 buck converter + 2.2 m pole** to stabilize SIM7000E cellular transmit bursts and simplify 5 V sensor wiring.

## Field Measurements (UII Thesis)

| Measurement | Scope | Result |
| :--- | :--- | :--- |
| **FC-28 Soil Moisture Accuracy** | Field (`n = 50`, Table 5.1) | **93.34%** (mean error **6.66%** vs calibrated reference soil meter; moisture sensing only, not ML CV accuracy) |
| **TCS3200 Soil Color Classification** | Field (Table 5.2) | Verified on **6 field soil samples** |
| **Solar PV Open-Loop Voltage** | Field (Table 5.3) | **17.36-21.41 V** across daytime irradiance |
| **Solar PV Closed-Loop Voltage** | Field (Table 5.4) | **11.56-12.60 V** under charge-controller and node load |
| **ESP32 `emlearn` Comparison** | Simulation (Lab 03) | Synthetic benchmark evaluating future ESP32 C99 `emlearn` migration |

## Hardware & Wiring

| Subsystem | Deployed Hardware | Arduino UNO Pins |
| :--- | :--- | :--- |
| **Controller** | Arduino UNO (`ATmega328P`, 5 V) | `D2-D7`, `D10-D13`, `A0`, `A3-A5` |
| **Soil Moisture** | `FC-28` analog probe | `A0` |
| **Soil Color (RGB)** | `TCS3200` (`20%` frequency scaling) | `S0=D6`, `S1=D7`, `S2=A3`, `S3=A4`, `OUT=D2` |
| **Cellular Uplink** | SIMCom `SIM7000E` (`4G LTE / NB-IoT`) | `RX=D3`, `TX=D4`, `PWRKEY=D5`, `RST=A5` |
| **Storage & Power** | MicroSD SPI + PWM SCC + `12 V 7 Ah` SLA + `XL4015` | `SD_CS=D10`, `MOSI=11`, `MISO=12`, `SCK=13` |

| Circuit Diagram | 3D Enclosure (2.2 m Pole) | Blynk Live Test | SIM7000E SMS Alert |
| :---: | :---: | :---: | :---: |
| ![Circuit Diagram](docs/images/fig01_circuit_diagram.jpg) | ![3D Enclosure](docs/images/fig02_enclosure_3d_design.jpg) | ![Blynk Live Test](docs/images/fig04_blynk_live_test_1.jpg) | ![SMS Alert](docs/images/fig06_sms_alert_screenshot.jpg) |

Annotated wiring diagram: [`docs/pinout_06_solar_paddy_telemetry.svg`](docs/pinout_06_solar_paddy_telemetry.svg).

## Building & Running Tests

```bash
python -m unittest discover -s tests -v
```

1. Copy `firmware/secrets.h.example` to `firmware/secrets.h` locally before configuring APN, Blynk token, and SMS alert numbers.
2. GitHub Actions compiles `firmware/paddy_field_monitor.ino` with `arduino-cli` (`arduino:avr:uno`, `TinyGSM`, `Blynk`, `SD`) and runs the Python Gaussian Naive Bayes unit tests (`analysis/gaussian_naive_bayes_verifier.py` vs `firmware/naive_bayes_weights.h`).

## Known Limitations & Next Revision

1. **ATmega328P 2 KB SRAM headroom:** Running `TinyGSM`, `Blynk`, and `SD` together stays tight on RAM (mitigated with `TINY_GSM_RX_BUFFER 256` and fixed-point `int32` Naive Bayes math). Moving to an ESP32/STM32 with proper 3.3 V conditioning and deep-sleep gating is the clean next step.
2. **FC-28 electrode corrosion:** Resistive probes oxidize during continuous paddy immersion; an insulated capacitive probe would last much longer in field deployment.
3. **Printed thesis budget discrepancy:** Because Table 3.8 and Table 5.8 in the printed thesis contain a line-item sum mismatch, fixed total BOM cost figures are omitted here.

## License

Released under the [MIT License](LICENSE).
