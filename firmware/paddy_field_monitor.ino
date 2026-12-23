/*
 * ============================================================================
 *  Integrated Paddy Field Condition Monitoring System
 *  Bachelor Thesis / Final Project - 2024-2025
 * ----------------------------------------------------------------------------
 *  Signal flow:
 *    Soil moisture (FC-28) + TCS3200 color sensor -> Arduino Uno (ATmega328P)
 *      -> on-device Gaussian Naive Bayes soil classifier (O(1) RAM streaming)
 *      -> SIM7000E (4G LTE/NB-IoT) uplink
 *      -> Blynk dashboard (V0..V4) + SMS alert + MicroSD SPI backup (D10-D13)
 *
 *  Hardware (Post-Pivot Deployed Configuration):
 *    - Arduino Uno (ATmega328P, 32 KB Flash / 2 KB SRAM)
 *    - TCS3200 color sensor        (soil nutrient / fertility classification)
 *    - FC-28 soil moisture sensor  (analog A0)
 *    - SIM7000E 4G LTE/NB-IoT      (SoftwareSerial D3/D4, PWRKEY D5, RESET A5)
 *    - MicroSD SPI logger          (CS D10, MOSI D11, MISO D12, SCK D13)
 *    - Off-grid Solar PV + PWM SCC + 12 V 7 Ah SLA + XL4015 buck (power)
 *
 *  Pinned Stable Libraries:
 *    - TinyGSM 0.12.0   (Volodymyr Shymanskyy)
 *    - Blynk   1.3.2    (BlynkSimpleTinyGSM.h, trimmed via BLYNK_NO_* macros)
 *    - SD      1.3.0    (Arduino standard SPI MicroSD library)
 * ============================================================================
 */

// ---- Trim TinyGSM & Blynk footprint for ATmega328P (32 KB Flash / 2 KB SRAM) ----
#define TINY_GSM_RX_BUFFER   64
#define TINY_GSM_MODEM_SIM7000
#define TINY_GSM_USE_GPRS    true
#define TINY_GSM_USE_WIFI    false

#define BLYNK_NO_BUILTIN
#define BLYNK_NO_FANCY_LOGO
#define BLYNK_NO_INFO
#define BLYNK_NO_FLOAT
#define BLYNK_MAX_SENDBYTES  64
#define BLYNK_MAX_READBYTES  64

// ---- Blynk template info (replace locally via secrets.h; never commit tokens) ----
#define BLYNK_TEMPLATE_ID    "YOUR_TEMPLATE_ID"
#define BLYNK_TEMPLATE_NAME  "Paddy Field Monitor"
#define BLYNK_AUTH_TOKEN     "YOUR_BLYNK_AUTH_TOKEN"

#include <Arduino.h>
#include <avr/pgmspace.h>
#include <stdio.h>
#include <SPI.h>
#include <SD.h>
#include <SoftwareSerial.h>
#include <TinyGsmClient.h>
#include <BlynkSimpleTinyGSM.h>

// =====================================================================
// ==============================  PINS  ==============================
// =====================================================================
// TCS3200 color sensor
#define S0      6
#define S1      7
#define S2      A3
#define S3      A4
#define TCS_OUT 2

// Soil moisture (FC-28 analog)
#define SOIL_PIN A0

// MicroSD SPI chip-select (Uno hardware SPI: D11 MOSI, D12 MISO, D13 SCK)
#define SD_CS_PIN 10

// SIM7000E (SoftwareSerial): Arduino RX <- Modem TX, Arduino TX -> Modem RX
#define SIM7000_RX     3
#define SIM7000_TX     4
#define SIM7000_PWRKEY 5
#define SIM7000_RESET  A5

// =====================================================================
// =========================  GSM / SMS CONFIG  ========================
// =====================================================================
static const char APN[]              = "internet";
static const char GPRS_USER[]        = "";
static const char GPRS_PASS[]        = "";
static const char ALERT_PHONE[]      = "+62xxxxxxxxxx";

static const unsigned long REPORT_INTERVAL_MS = 30000UL;
static const uint8_t COLOR_SAMPLES = 100;

// =====================================================================
// ==============  GAUSSIAN NAIVE BAYES (PRECOMPUTED)  =================
// =====================================================================
// Trained offline from calibration dataset:
//   Subur:        mean={230.02, 288.70, 257.12}, std={2.61, 3.11, 5.10}, prior=0.5
//   Kurang Subur: mean={156.28, 183.36, 162.68}, std={4.94, 5.66, 4.94}, prior=0.5
// Precomputed log-normalizer = ln(prior) - sum(ln(sqrt(2*pi) * std_i))
// Precomputed inv2Var_i      = 1.0 / (2.0 * std_i^2)
struct NBClassConst {
  float meanR, inv2VarR;
  float meanG, inv2VarG;
  float meanB, inv2VarB;
  float logNorm;
};

static const NBClassConst MODEL_SUBUR = {
  230.02f, 0.0733988f,
  288.70f, 0.0516951f,
  257.12f, 0.0192234f,
  -7.175341f
};

static const NBClassConst MODEL_KURANG = {
  156.28f, 0.0204888f,
  183.36f, 0.0156076f,
  162.68f, 0.0204888f,
  -8.377211f
};

enum SoilClass : uint8_t {
  SOIL_INVALID = 0,
  SOIL_AMBIGUOUS = 1,
  SOIL_FERTILE = 2,
  SOIL_POOR = 3
};

static const char LBL_INVALID[]   PROGMEM = "Data tidak valid";
static const char LBL_AMBIGUOUS[] PROGMEM = "Sulit diklasifikasikan";
static const char LBL_FERTILE[]   PROGMEM = "Tanah Sangat Subur";
static const char LBL_POOR[]      PROGMEM = "Tanah Kurang Subur";

static void copySoilLabel(SoilClass cls, char* dst, size_t dstSize) {
  const char* src = LBL_INVALID;
  if (cls == SOIL_AMBIGUOUS) src = LBL_AMBIGUOUS;
  else if (cls == SOIL_FERTILE) src = LBL_FERTILE;
  else if (cls == SOIL_POOR) src = LBL_POOR;
  strncpy_P(dst, src, dstSize - 1);
  dst[dstSize - 1] = '\0';
}

// =====================================================================
// ============================  GLOBALS  ==============================
// =====================================================================
SoftwareSerial SerialSIM7000(SIM7000_RX, SIM7000_TX);
TinyGsm        modem(SerialSIM7000);

static bool          sdReady      = false;
static SoilClass     lastClass    = SOIL_INVALID;
static unsigned long lastReportMs = 0;

// =====================================================================
// ===========================  TCS3200  ===============================
// =====================================================================
static void setupTCS3200() {
  pinMode(S0, OUTPUT);
  pinMode(S1, OUTPUT);
  pinMode(S2, OUTPUT);
  pinMode(S3, OUTPUT);
  pinMode(TCS_OUT, INPUT);
  digitalWrite(S0, HIGH);
  digitalWrite(S1, LOW); // 20% frequency scaling
}

static uint16_t readChannelPulse(uint8_t s2State, uint8_t s3State) {
  digitalWrite(S2, s2State);
  digitalWrite(S3, s3State);
  unsigned long pw = pulseIn(TCS_OUT, LOW, 30000UL);
  return (pw == 0UL) ? 30000U : (uint16_t)pw;
}

static float classLogLikelihood(const NBClassConst& m, float r, float g, float b) {
  float dr = r - m.meanR;
  float dg = g - m.meanG;
  float db = b - m.meanB;
  return m.logNorm - (dr * dr * m.inv2VarR + dg * dg * m.inv2VarG + db * db * m.inv2VarB);
}

static SoilClass classifySoil(int r, int g, int b) {
  float logPSubur  = classLogLikelihood(MODEL_SUBUR, (float)r, (float)g, (float)b);
  float logPKurang = classLogLikelihood(MODEL_KURANG, (float)r, (float)g, (float)b);

  if (isnan(logPSubur) || isnan(logPKurang)) {
    return SOIL_INVALID;
  }
  float diff = logPSubur - logPKurang;
  if (diff < 0.0f) diff = -diff;
  if (diff < 2.0f) {
    return SOIL_AMBIGUOUS;
  }
  return (logPSubur > logPKurang) ? SOIL_FERTILE : SOIL_POOR;
}

// =====================================================================
// ========================  SIM7000E POWER-ON  ========================
// =====================================================================
static void powerOnModem() {
  pinMode(SIM7000_PWRKEY, OUTPUT);
  pinMode(SIM7000_RESET, OUTPUT);
  digitalWrite(SIM7000_RESET, HIGH);

  digitalWrite(SIM7000_PWRKEY, HIGH);
  delay(100);
  digitalWrite(SIM7000_PWRKEY, LOW);
  delay(1200);
  digitalWrite(SIM7000_PWRKEY, HIGH);
  delay(3000);
}

// =====================================================================
// ============================  SD LOGGING  ===========================
// =====================================================================
static void logToSD(int meanR, int meanG, int meanB, const char* label, int moisturePercent) {
  if (!sdReady) return;
  File dataFile = SD.open("data.txt", FILE_WRITE);
  if (dataFile) {
    dataFile.print(F("R:")); dataFile.print(meanR);
    dataFile.print(F(",G:")); dataFile.print(meanG);
    dataFile.print(F(",B:")); dataFile.print(meanB);
    dataFile.print(F(",K:")); dataFile.print(label);
    dataFile.print(F(",M:")); dataFile.print(moisturePercent);
    dataFile.println(F("%"));
    dataFile.close();
  } else {
    Serial.println(F("SD write err"));
  }
}

// =====================================================================
// ==========================  SMS ALERTING  ===========================
// =====================================================================
static void maybeSendAlert(SoilClass cls, const char* label, int moisturePercent) {
  bool isAlert = (cls == SOIL_POOR) || (cls == SOIL_INVALID) || (moisturePercent < 20);
  if (isAlert && cls != lastClass) {
    char smsBuf[84];
    snprintf_P(smsBuf, sizeof(smsBuf),
               PSTR("PERINGATAN SAWAH\nTanah: %s\nKelembaban: %d%%"),
               label, moisturePercent);
    bool ok = modem.sendSMS(ALERT_PHONE, smsBuf);
    Serial.println(ok ? F("SMS OK") : F("SMS ERR"));
  }
  lastClass = cls;
}

// =====================================================================
// =======================  SENSOR + REPORT CYCLE  =====================
// =====================================================================
static void sensorReportCycle() {
  // O(1) RAM streaming accumulation over 100 TCS3200 samples
  uint32_t sumR = 0, sumG = 0, sumB = 0;
  for (uint8_t i = 0; i < COLOR_SAMPLES; i++) {
    sumR += readChannelPulse(LOW, LOW);
    sumG += readChannelPulse(HIGH, HIGH);
    sumB += readChannelPulse(LOW, HIGH);
    delay(10);
  }

  int meanR = (int)(sumR / COLOR_SAMPLES);
  int meanG = (int)(sumG / COLOR_SAMPLES);
  int meanB = (int)(sumB / COLOR_SAMPLES);

  SoilClass cls = classifySoil(meanR, meanG, meanB);
  char label[28];
  copySoilLabel(cls, label, sizeof(label));

  int sensorValue = analogRead(SOIL_PIN);
  const int dryValue = 800;
  const int wetValue = 300;
  int moisturePercent = constrain(map(sensorValue, dryValue, wetValue, 0, 100), 0, 100);

  Serial.print(F("RGB:")); Serial.print(meanR); Serial.print(',');
  Serial.print(meanG); Serial.print(','); Serial.print(meanB);
  Serial.print(F(" M:")); Serial.print(moisturePercent);
  Serial.print(F("% ")); Serial.println(label);

  logToSD(meanR, meanG, meanB, label, moisturePercent);

  if (Blynk.connected()) {
    Blynk.virtualWrite(V0, moisturePercent);
    Blynk.virtualWrite(V1, label);
    Blynk.virtualWrite(V2, meanR);
    Blynk.virtualWrite(V3, meanG);
    Blynk.virtualWrite(V4, meanB);
  }

  maybeSendAlert(cls, label, moisturePercent);
}

// =====================================================================
// ==============================  SETUP  ==============================
// =====================================================================
void setup() {
  Serial.begin(9600);
  delay(500);
  Serial.println(F("Paddy Monitor boot"));

  setupTCS3200();

  sdReady = SD.begin(SD_CS_PIN);
  Serial.println(sdReady ? F("SD OK") : F("SD skip"));

  SerialSIM7000.begin(9600);
  powerOnModem();
  modem.restart();
  modem.waitForNetwork(60000L);
  modem.gprsConnect(APN, GPRS_USER, GPRS_PASS);

  Blynk.begin(BLYNK_AUTH_TOKEN, modem, APN, GPRS_USER, GPRS_PASS);
  lastReportMs = millis();
}

// =====================================================================
// ===============================  LOOP  ==============================
// =====================================================================
void loop() {
  Blynk.run();
  unsigned long now = millis();
  if (now - lastReportMs >= REPORT_INTERVAL_MS) {
    lastReportMs = now;
    sensorReportCycle();
  }
}
