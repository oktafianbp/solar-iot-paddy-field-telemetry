# ADR-0001: Post-Pivot Arduino UNO + PWM SCC + SLA Power & On-Device Naive Bayes (Retrospective ADR)

- **Status:** Accepted (Retrospective ADR, updated 2026-12-22)
- **Authors:** Muhammad Nur Salam & Oktafian Bayu Prakosa, S.T. (UII B.Eng. Thesis, defended 26 July 2025)
- **Reference:** [UII DSpace Thesis](https://dspace.uii.ac.id/handle/123456789/58423)

## Context & Decision

During field realization (Thesis Table 5.5 pp. 80-81, Table 5.8 p. 84, Appendix physical build photos p. 91), the prototype pivoted from the initial concept to an **Arduino UNO** field controller paired with **SIM7000E** cellular uplink, **PWM Solar Charge Controller**, **12 V 7 Ah SLA** battery, **XL4015** buck converter (replacing LM2596), and a **2.2 m** galvanized mounting pole (replacing 3.0 m). On-device Gaussian Naive Bayes classifies soil fertility locally from `TCS3200` optical RGB readings prior to Blynk/SMS uplink.

## Verified Evidence Boundaries

- **FC-28 Soil Moisture Accuracy:** `93.34%` (`n = 50` readings, mean error `6.66%` vs calibrated reference Soil Meter, Table 5.1 pp. 75-77). This metric strictly measures FC-28 moisture sensing accuracy, separate from RGB classifier testing.
- **TCS3200 Color Classification:** Verified on 6 field soil samples (Table 5.2 p. 78; Figs. 5.1-5.3 pp. 72-74).
- **Solar PV Voltage Measurements:** Open-loop `17.36-21.41 V` (Table 5.3 p. 79) and closed-loop loaded `11.56-12.60 V` (Table 5.4 p. 80).
- **Lab 03 ESP32 `emlearn` TinyML:** Benchmark/Simulation portability target separate from the deployed Arduino UNO hardware.

## Consequences

Provides predictable `5 V` ADC stability across `FC-28` and `TCS3200` without cloud inference round-trip latency, with honest documentation of the physical hardware realization.
