/*
 * ============================================================================
 *  Integrated Paddy Field Condition Monitoring System
 *  Bachelor Thesis / Final Project - 2024-2025
 * ----------------------------------------------------------------------------
 *  Signal flow:
 *    Soil moisture + TCS3200 color sensor -> Arduino Uno
 *      -> on-device Gaussian Naive Bayes soil classifier
 *      -> SIM7000E (GSM/LTE) uplink
 *      -> Blynk dashboard (Android app) + SMS alert
 *
 *  Hardware:
 *    - Arduino Uno
 *    - TCS3200 color sensor        (soil nutrient / fertility classification)
 *    - Capacitive/resistive soil moisture sensor (analog)
 *    - SIM7000E GSM/LTE module     (Blynk uplink + SMS alert)
 *    - SD card module              (local data logging, offline backup)
 *    - Off-grid solar PV + SCC + battery (power, handled in hardware design)
 *
 *  NOTE ON LIBRARIES (install via Arduino Library Manager):
 *    - TinyGSM            by Volodymyr Shymanskyy
 *    - Blynk              by Volodymyr Shymanskyy / Blynk (BlynkSimpleTinyGSM.h)
 *    - SD                 (bundled with Arduino IDE)
 *
 *  NOTE ON MEMORY:
 *    TinyGSM + Blynk together are close to the limit of the ATmega328's 2KB
 *    RAM. If you see random resets/lockups, reduce TINY_GSM_RX_BUFFER below,
 *    or move to a board with more RAM (e.g. Arduino Mega / ESP32).
 * ============================================================================
 */

// ---- Reduce TinyGSM's internal RX buffer to help fit Arduino Uno's RAM ----
#define TINY_GSM_RX_BUFFER 256

// ---- Select the correct TinyGSM modem BEFORE including TinyGsmClient.h ----
#define TINY_GSM_MODEM_SIM7000

// ---- Blynk template info (from your Blynk.Console device) ----
#define BLYNK_TEMPLATE_ID   "YOUR_TEMPLATE_ID"
#define BLYNK_TEMPLATE_NAME "Paddy Field Monitor"
#define BLYNK_AUTH_TOKEN    "YOUR_BLYNK_AUTH_TOKEN"
// #define BLYNK_PRINT Serial   // uncomment for verbose Blynk debug over Serial

#include <Arduino.h>
#include <math.h>
#include <SPI.h>
#include <SD.h>
#include <SoftwareSerial.h>
#include <TinyGsmClient.h>
#include <BlynkSimpleTinyGSM.h>

// =====================================================================
// ==============================  PINS  ==============================
// =====================================================================
// TCS3200 color sensor
#define S0 6
#define S1 7
#define S2 A3
#define S3 A4
#define TCS_OUT 2

// Soil moisture (analog)
#define SOIL_PIN A0

// SD card (SPI chip-select). Uno hardware SPI = pins 11(MOSI)/12(MISO)/13(SCK).
#define SD_CS_PIN 10

// SIM7000E (SoftwareSerial) - Arduino RX <- Modem TX, Arduino TX -> Modem RX
#define SIM7000_RX 3   // to module TX
#define SIM7000_TX 4   // to module RX
#define SIM7000_PWRKEY 5
#define SIM7000_RESET  A5  // optional, tie HIGH if module has no RESET pin wired

// =====================================================================
// =========================  GSM / SMS CONFIG  ========================
// =====================================================================
const char apn[]      = "internet";           // TODO: set your SIM card's APN
const char gprsUser[]  = "";
const char gprsPass[]  = "";
const char alertPhoneNumber[] = "+62xxxxxxxxxx"; // TODO: farmer/owner phone number

#define PI 3.14159265358979323846

// =====================================================================
// ======================  GAUSSIAN NAIVE BAYES  =======================
// =====================================================================
struct RGBModel {
  float meanR, stdR;
  float meanG, stdG;
  float meanB, stdB;
  float prior;
};

// Trained offline from calibration dataset (see /docs for methodology)
RGBModel subur       = {230.02f, 2.61f, 288.70f, 3.11f, 257.12f, 5.10f, 0.5f};
RGBModel kurangSubur  = {156.28f, 4.94f, 183.36f, 5.66f, 162.68f, 4.94f, 0.5f};

// =====================================================================
// ============================  GLOBALS  ==============================
// =====================================================================
SoftwareSerial SerialSIM7000(SIM7000_RX, SIM7000_TX);
TinyGsm        modem(SerialSIM7000);
TinyGsmClient  gsmClient(modem);

BlynkTimer timer;

bool sdReady = false;
String lastKlasifikasi = "";   // used to avoid spamming duplicate SMS alerts

// =====================================================================
// ===========================  TCS3200  ===============================
// =====================================================================
void setupTCS3200() {
  pinMode(S0, OUTPUT); pinMode(S1, OUTPUT);
  pinMode(S2, OUTPUT); pinMode(S3, OUTPUT);
  pinMode(TCS_OUT, INPUT);
  digitalWrite(S0, HIGH); digitalWrite(S1, LOW); // 20% frequency scaling
}

void readColorSensor(int* R, int* G, int* B) {
  digitalWrite(S2, LOW);  digitalWrite(S3, LOW);
  *R = pulseIn(TCS_OUT, LOW, 30000); if (*R == 0) *R = 30000;

  digitalWrite(S2, HIGH); digitalWrite(S3, HIGH);
  *G = pulseIn(TCS_OUT, LOW, 30000); if (*G == 0) *G = 30000;

  digitalWrite(S2, LOW);  digitalWrite(S3, HIGH);
  *B = pulseIn(TCS_OUT, LOW, 30000); if (*B == 0) *B = 30000;
}

void computeMeanStd(int arr[], int n, float* mean, float* stddev) {
  float sum = 0, sum_sq = 0;
  for (int i = 0; i < n; i++) {
    sum += arr[i];
    sum_sq += (float)arr[i] * arr[i];
  }
  *mean = sum / n;
  float variance = (sum_sq / n) - (*mean) * (*mean);
  if (variance < 0) variance = 0;
  *stddev = sqrt(variance);
}

float gaussianLogProbability(float x, float mean, float stddev) {
  if (stddev < 1.0f) stddev = 1.0f;  // guard against near-zero variance
  float variance = stddev * stddev;
  float exponent = -((x - mean) * (x - mean)) / (2.0f * variance);
  return exponent - log(sqrt(2.0f * PI * variance));
}

String classifySoil(int R, int G, int B) {
  float logPSubur = log(subur.prior) +
    gaussianLogProbability(R, subur.meanR, subur.stdR) +
    gaussianLogProbability(G, subur.meanG, subur.stdG) +
    gaussianLogProbability(B, subur.meanB, subur.stdB);

  float logPKurang = log(kurangSubur.prior) +
    gaussianLogProbability(R, kurangSubur.meanR, kurangSubur.stdR) +
    gaussianLogProbability(G, kurangSubur.meanG, kurangSubur.stdG) +
    gaussianLogProbability(B, kurangSubur.meanB, kurangSubur.stdB);

  Serial.print(F("logPSubur  : ")); Serial.println(logPSubur, 6);
  Serial.print(F("logPKurang : ")); Serial.println(logPKurang, 6);

  if (isnan(logPSubur) || isnan(logPKurang)) {
    return "Data tidak valid";
  }
  if (fabs(logPSubur - logPKurang) < 2.0f) {
    return "Sulit diklasifikasikan";
  }
  return (logPSubur > logPKurang) ? "Tanah Sangat Subur" : "Tanah Kurang Subur";
}

// =====================================================================
// ========================  SIM7000E POWER-ON  =========================
// =====================================================================
void powerOnModem() {
  pinMode(SIM7000_PWRKEY, OUTPUT);
  pinMode(SIM7000_RESET, OUTPUT);
  digitalWrite(SIM7000_RESET, HIGH);

  // Standard SIM7000 power-on pulse: PWRKEY LOW for ~1.2s
  digitalWrite(SIM7000_PWRKEY, HIGH);
  delay(100);
  digitalWrite(SIM7000_PWRKEY, LOW);
  delay(1200);
  digitalWrite(SIM7000_PWRKEY, HIGH);
  delay(3000); // give the module time to boot
}

// =====================================================================
// ============================  SD LOGGING  ============================
// =====================================================================
void logToSD(float meanR, float meanG, float meanB,
             const String &klasifikasi, int moisturePercent) {
  if (!sdReady) return;
  File dataFile = SD.open("data.txt", FILE_WRITE);
  if (dataFile) {
    dataFile.print("Rata2 R: "); dataFile.print(meanR);
    dataFile.print(", G: ");     dataFile.print(meanG);
    dataFile.print(", B: ");     dataFile.print(meanB);
    dataFile.print(", Klasifikasi: "); dataFile.print(klasifikasi);
    dataFile.print(", Moisture: ");    dataFile.print(moisturePercent);
    dataFile.println("%");
    dataFile.close();
  } else {
    Serial.println(F("Gagal menulis ke data.txt"));
  }
}

// =====================================================================
// ==========================  SMS ALERTING  =============================
// =====================================================================
void sendSmsAlert(const String &klasifikasi, int moisturePercent) {
  String msg = "PERINGATAN SAWAH\n";
  msg += "Kondisi tanah: " + klasifikasi + "\n";
  msg += "Kelembaban: " + String(moisturePercent) + "%";

  bool ok = modem.sendSMS(alertPhoneNumber, msg);
  Serial.print(F("Kirim SMS alert: "));
  Serial.println(ok ? F("berhasil") : F("gagal"));
}

// Only alert when the classification actually changes to an unfavorable
// state, to avoid spamming SMS every reporting cycle.
void maybeSendAlert(const String &klasifikasi, int moisturePercent) {
  bool isAlertCondition = (klasifikasi == "Tanah Kurang Subur") ||
                          (klasifikasi == "Data tidak valid") ||
                          (moisturePercent < 20);

  if (isAlertCondition && klasifikasi != lastKlasifikasi) {
    sendSmsAlert(klasifikasi, moisturePercent);
  }
  lastKlasifikasi = klasifikasi;
}

// =====================================================================
// =======================  SENSOR + REPORT CYCLE  ======================
// =====================================================================
void sensorReportCycle() {
  const int N = 100;
  static int R_vals[N], G_vals[N], B_vals[N];
  int R, G, B;

  for (int i = 0; i < N; i++) {
    readColorSensor(&R, &G, &B);
    R_vals[i] = R;
    G_vals[i] = G;
    B_vals[i] = B;
    delay(10);
  }

  float meanR, meanG, meanB;
  float stdR, stdG, stdB;
  computeMeanStd(R_vals, N, &meanR, &stdR);
  computeMeanStd(G_vals, N, &meanG, &stdG);
  computeMeanStd(B_vals, N, &meanB, &stdB);

  Serial.println(F("=== Sensor Warna ==="));
  Serial.print(F("Mean R: ")); Serial.println(meanR);
  Serial.print(F("Mean G: ")); Serial.println(meanG);
  Serial.print(F("Mean B: ")); Serial.println(meanB);

  String klasifikasi = classifySoil((int)meanR, (int)meanG, (int)meanB);
  Serial.print(F("Klasifikasi Warna: "));
  Serial.println(klasifikasi);

  int sensorValue = analogRead(SOIL_PIN);
  const int dryValue = 800;  // TODO: calibrate against your soil/sensor
  const int wetValue = 300;  // TODO: calibrate against your soil/sensor
  int moisturePercent = map(sensorValue, dryValue, wetValue, 0, 100);
  moisturePercent = constrain(moisturePercent, 0, 100);

  Serial.print(F("Soil Moisture: "));
  Serial.print(moisturePercent);
  Serial.println(F("%"));
  Serial.println(F("-----------------------------"));

  // ---- Local backup log ----
  logToSD(meanR, meanG, meanB, klasifikasi, moisturePercent);

  // ---- Push to Blynk dashboard ----
  if (Blynk.connected()) {
    Blynk.virtualWrite(V0, moisturePercent);   // Gauge/label: moisture %
    Blynk.virtualWrite(V1, klasifikasi);        // Label: fertility class
    Blynk.virtualWrite(V2, (int)meanR);         // R
    Blynk.virtualWrite(V3, (int)meanG);         // G
    Blynk.virtualWrite(V4, (int)meanB);         // B
  }

  // ---- SMS alert on unfavorable/invalid condition ----
  maybeSendAlert(klasifikasi, moisturePercent);
}

// =====================================================================
// ==============================  SETUP  ===============================
// =====================================================================
void setup() {
  Serial.begin(9600);
  delay(500);
  Serial.println(F("=== Mulai Sistem Monitoring Kondisi Sawah ==="));

  setupTCS3200();

  // ---- SD card ----
  if (!SD.begin(SD_CS_PIN)) {
    Serial.println(F("Gagal inisialisasi SD card! Melanjutkan tanpa logging lokal."));
    sdReady = false;
  } else {
    Serial.println(F("SD card siap."));
    sdReady = true;
  }

  // ---- SIM7000E modem ----
  SerialSIM7000.begin(9600);
  powerOnModem();

  Serial.println(F("Inisialisasi modem SIM7000E..."));
  modem.restart();

  Serial.print(F("Menghubungkan ke jaringan..."));
  if (!modem.waitForNetwork(60000L)) {
    Serial.println(F(" gagal. Cek SIM card / sinyal."));
  } else {
    Serial.println(F(" terhubung."));
  }

  Serial.print(F("Menghubungkan GPRS/LTE APN: ")); Serial.println(apn);
  modem.gprsConnect(apn, gprsUser, gprsPass);

  // ---- Blynk over GSM/LTE ----
  Blynk.begin(BLYNK_AUTH_TOKEN, modem, gsmClient, apn, gprsUser, gprsPass);

  // ---- Periodic sensor read + report (every 30s) ----
  timer.setInterval(30000L, sensorReportCycle);
}

// =====================================================================
// ===============================  LOOP  ================================
// =====================================================================
void loop() {
  Blynk.run();
  timer.run();
}
