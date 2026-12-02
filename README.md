# Solar-Powered Industrial IoT Field Telemetry Pole with Edge ML

Off-grid solar-powered remote sensing station combining **4G LTE / NB-IoT cellular telemetry (`SIM7000E`)**, multi-sensor soil and atmospheric acquisition, and **on-device Gaussian Naive Bayes inference** for automated field-condition classification. Verified in live agricultural field trials with **93.34% classification accuracy** and published in a peer-reviewed engineering journal (*JUPAMU*, 2025).

## Problem Statement

Remote agricultural and environmental monitoring sites lack reliable utility power and local Wi-Fi infrastructure. Transmitting raw continuous sensor streams over cellular networks drains off-grid batteries and increases data costs. Executing lightweight statistical classification directly on the microcontroller reduces transmission overhead while preserving actionable field alerts.

## System Architecture

```text
[20 Wp Solar PV] -> [MPPT/PWM Charger] -> [12 V LiFePO4 Battery] -> [Buck Regulators]
                                                                            |
[Soil Moisture (FC-28)] --->                                                v
[RGB Soil Color (TCS3200)] -> [Arduino Controller + On-Device Gaussian Naive Bayes]
[Temp/Humidity/Ambient] --->                                                |
                                                                [SIM7000E 4G LTE / NB-IoT]
                                                                            |
                                                                [Cloud Telemetry & Field Log]
```

## Hardware & Engineering Specifications

| Subsystem | Specification | Engineering Role |
| :--- | :--- | :--- |
| **Power Architecture** | Off-grid Solar PV + LiFePO4 battery sizing | Continuous autonomous operation without grid mains |
| **Cellular Telemetry** | SIMCom `SIM7000E` (4G LTE Cat-M1 / NB-IoT / GNSS) | Long-range low-power telemetry uplink |
| **Soil Sensing** | `FC-28` capacitive/resistive probe + `TCS3200` RGB color sensor | Moisture grading and surface soil condition profiling |
| **Edge Intelligence** | On-device Gaussian Naive Bayes classifier | Local multi-class field state inference prior to uplink |
| **Field Validation** | Live paddy-field benchmark dataset | **93.34%** field classification accuracy |

## Repository Layout

```text
solar-iot-paddy-field-telemetry/
├── firmware/
│   └── paddy_field_monitor.ino    # Microcontroller acquisition, edge Naive Bayes & SIM7000E uplink
├── data/
│   └── sample_data.txt            # Calibration and field validation log excerpt
├── docs/                          # Field hardware & architecture documentation
├── .gitignore
├── LICENSE
└── README.md
```

## Quick Start

1. Open `firmware/paddy_field_monitor.ino` in Arduino IDE or PlatformIO.
2. Configure your APN and target telemetry endpoint credentials inside the firmware configuration block (never commit live SIM/API keys).
3. Calibrate the `TCS3200` frequency scaling and `FC-28` dry/wet reference bounds before field deployment.
4. Flash to the target controller and verify AT command handshakes (`AT+CSQ`, `AT+CNACT`) over the serial monitor.

## Author & Portfolio

- **Author:** Oktafian Bayu Prakosa, S.T. (Electrical & Industrial Automation Engineer)
- **Interactive Portfolio:** https://bit.ly/oktafianbp-portfolio
- **LinkedIn:** https://www.linkedin.com/in/oktafianbp/
- **GitHub:** https://github.com/oktafianbp
