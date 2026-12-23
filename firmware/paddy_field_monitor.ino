/*
 * ============================================================================
 *  Integrated Paddy Field Condition Monitoring System
 *  Bachelor Thesis / Final Project - 2024-2025
 * ----------------------------------------------------------------------------
 *  Signal flow:
 *    Soil moisture (FC-28) + TCS3200 color sensor -> Arduino Uno (ATmega328P)
 *      -> on-device Gaussian Naive Bayes soil classifier (O(1) RAM, int32 Q10)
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
#include <stdlib.h>
#include <string.h>
#include <SPI.h>
#include <SD.h>
#include <SoftwareSerial.h>
#include <TinyGsmClient.h>
#include <BlynkSimpleTinyGSM.h>

// =====================================================================
// ==============================  PINS  ==============================
// =====================================================================
#define S0      6
#define S1      7
#define S2      A3
#define S3      A4
#define TCS_OUT 2

#define SOIL_PIN  A0
#define SD_CS_PIN 10

#define SIM7000_RX     3
#define SIM7000_TX     4
#define SIM7000_PWRKEY 5
#define SIM7000_RESET  A5

// =====================================================================
// =========================  GSM / SMS CONFIG  ========================
// =====================================================================
static const char APN[]         = "internet";
static const char GPRS_USER[]   = "";
static const char GPRS_PASS[]   = "";
static const char ALERT_PHONE[] = "+62xxxxxxxxxx";

static const unsigned long REPORT_INTERVAL_MS = 30000UL;
static const uint8_t COLOR_SAMPLES = 100;

// =====================================================================
// =========  GAUSSIAN NAIVE BAYES (EXACT FIXED-POINT INT32)  ==========
// =====================================================================
// Offline calibration parameters:
//   Subur:        mean={230.02, 288.70, 257.12}, std={2.61, 3.11, 5.10}, prior=0.5
//   Kurang Subur: mean={156.28, 183.36, 162.68}, std={4.94, 5.66, 4.94}, prior=0.5
// Scaled to milli-log-probability (x1000) to avoid AVR soft-float Flash overhead:
//   mean_x10       = round(mean * 10)
//   inv2Var_x10000 = round(10000 / (2 * std^2))
//   logNorm_x1000  = round(1000 * (ln(prior) - sum(ln(sqrt(2*pi) * std_i))))
struct NBModelInt {
  int16_t meanR10, meanG10, meanB10;
  int16_t invR, invG, invB;
  int32_t logNorm1000;
};

static const NBModelInt MODEL_SUBUR  = {2300, 2887, 2571, 734, 517, 192, -7173L};
static const NBModelInt MODEL_KURANG = {1563, 1834, 1627, 205, 156, 205, -8378L};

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

static int32_t quadPenalty1000(int16_t x, int16_t mean10, int16_t inv10000) {
  if (x < 0) x = 0;
  if (x > 2000) x = 2000;
  int32_t d10 = (int32_t)x * 10L - (int32_t)mean10;
  int32_t sq = (d10 * d10) / 100L; // (x - mean)^2 in integer units
  return (sq * (int32_t)inv10000) / 10L;
}

static int32_t classLogLikelihood1000(const NBModelInt& m, int16_t r, int16_t g, int16_t b) {
  return m.logNorm1000
         - quadPenalty1000(r, m.meanR10, m.invR)
         - quadPenalty1000(g, m.meanG10, m.invG)
         - quadPenalty1000(b, m.meanB10, m.invB);
}

static SoilClass classifySoil(int16_t r, int16_t g, int16_t b) {
  if (r <= 0 || g <= 0 || b <= 0) {
    return SOIL_INVALID;
  }
  int32_t logPSubur  = classLogLikelihood1000(MODEL_SUBUR, r, g, b);
  int32_t logPKurang = classLogLikelihood1000(MODEL_KURANG, r, g, b);
  int32_t diff = logPSubur - logPKurang;
  if (diff < 0) diff = -diff;
  if (diff < 2000L) {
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
static void logToSD(int16_t meanR, int16_t meanG, int16_t meanB,
                    const char* label, int moisturePercent) {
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
  }
}

// =====================================================================
// ==========================  SMS ALERTING  ===========================
// =====================================================================
static void maybeSendAlert(SoilClass cls, const char* label, int moisturePercent) {
  bool isAlert = (cls == SOIL_POOR) || (cls == SOIL_INVALID) || (moisturePercent < 20);
  if (isAlert && cls != lastClass) {
    char smsBuf[84];
    char numBuf[8];
    itoa(moisturePercent, numBuf, 10);
    strcpy_P(smsBuf, PSTR("PERINGATAN SAWAH\nTanah: "));
    strcat(smsBuf, label);
    strcat_P(smsBuf, PSTR("\nKelembaban: "));
    strcat(smsBuf, numBuf);
    strcat_P(smsBuf, PSTR("%"));
    modem.sendSMS(ALERT_PHONE, smsBuf);
  }
  lastClass = cls;
}

// =====================================================================
// =======================  SENSOR + REPORT CYCLE  =====================
// =====================================================================
static void sensorReportCycle() {
  uint32_t sumR = 0, sumG = 0, sumB = 0;
  for (uint8_t i = 0; i < COLOR_SAMPLES; i++) {
    sumR += readChannelPulse(LOW, LOW);
    sumG += readChannelPulse(HIGH, HIGH);
    sumB += readChannelPulse(LOW, HIGH);
    delay(10);
  }

  int16_t meanR = (int16_t)(sumR / COLOR_SAMPLES);
  int16_t meanG = (int16_t)(sumG / COLOR_SAMPLES);
  int16_t meanB = (int16_t)(sumB / COLOR_SAMPLES);

  SoilClass cls = classifySoil(meanR, meanG, meanB);
  char label[28];
  copySoilLabel(cls, label, sizeof(label));

  int raw = analogRead(SOIL_PIN);
  int moisturePercent = (800 - raw) / 5;
  if (moisturePercent < 0) moisturePercent = 0;
  if (moisturePercent > 100) moisturePercent = 100;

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
  setupTCS3200();

  sdReady = SD.begin(SD_CS_PIN);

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
