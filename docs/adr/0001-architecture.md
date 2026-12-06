# ADR 0001: On-Device Gaussian Naive Bayes Inference Over Cellular Uplink

* **Status:** Accepted (2026-12-06)
* **Owner:** Oktafian Bayu Prakosa, S.T.

## Context & Decision

Execute Gaussian Naive Bayes likelihood classification directly on the microcontroller prior to cellular transmission.

## Consequences

Reduces 4G/NB-IoT payload overhead and guarantees immediate SMS fertility/moisture alerts even during intermittent data links.
