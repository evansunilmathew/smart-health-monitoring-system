#define BLYNK_PRINT Serial
#define BLYNK_TEMPLATE_ID "TMPL31-B0A1t4"
#define BLYNK_TEMPLATE_NAME "final wave"

#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>

#include <Wire.h>
#include <U8g2lib.h>
#include <DHT.h>

#include "MAX30105.h"
#include "heartRate.h"
#include "spo2_algorithm.h"

char auth[] = "UYo3S-naLKNiRn0UJwZKzsIqECv6PCKR";
char ssid[] = "Galaxy M33 5G 25EC";
char pass[] = "123456789";

U8G2_SH1106_128X64_NONAME_F_HW_I2C display(U8G2_R0);

#define DHTPIN 4
#define DHTTYPE DHT11

DHT dht(DHTPIN, DHTTYPE);

MAX30105 particleSensor;

uint32_t irBuffer[25];
uint32_t redBuffer[25];

int32_t spo2;
int8_t validSPO2;

int32_t heartRateValue;
int8_t validHeartRate;

int beatAvg = 0;

void setup() {

  Serial.begin(115200);

  // I2C pins
  Wire.begin(21, 22);
  display.begin();
  display.clearBuffer();
  display.setFont(u8g2_font_ncenB08_tr);
  display.drawStr(10, 30, "INITIALIZING...");
  display.sendBuffer();
  dht.begin();
  Blynk.begin(auth, ssid, pass);

  if (!particleSensor.begin(Wire, I2C_SPEED_STANDARD)) {
    display.clearBuffer();
    display.drawStr(5, 30, "MAX30102 ERROR");
    display.sendBuffer();
    while (1);
  }

  particleSensor.setup();
  particleSensor.setPulseAmplitudeRed(0x2F);
  particleSensor.setPulseAmplitudeGreen(0);
  delay(50);
}


void loop() {

  Blynk.run();

  // ================= TEMPERATURE =================
  float temperature = dht.readTemperature();

  // ================= SENSOR =================
  long irValue = particleSensor.getIR();

  // ================= NO FINGER =================
  if (irValue < 20000) {

    display.clearBuffer();

    display.setFont(u8g2_font_6x12_tr);

    display.drawStr(18, 25, "PLACE FINGER\nOn Sensor");

    char tempText[20];

/*    sprintf(tempText, "TEMP: %.1f C", temperature);

    display.drawStr(15, 45, tempText);*/

    display.sendBuffer();

    delay(50);

    return;
  }

  // ================= READ SAMPLES =================
  for (byte i = 0; i < 25; i++) {

    while (particleSensor.available() == false)
      particleSensor.check();

    redBuffer[i] = particleSensor.getRed();

    irBuffer[i] = particleSensor.getIR();

    particleSensor.nextSample();
  }

  // ================= CALCULATE =================
  maxim_heart_rate_and_oxygen_saturation(
    irBuffer,
    25,
    redBuffer,
    &spo2,
    &validSPO2,
    &heartRateValue,
    &validHeartRate
  );

  // ================= BPM =================
  if (validHeartRate &&
      heartRateValue > 40 &&
      heartRateValue < 180) {

    beatAvg = heartRateValue;
  }

  // ================= OLED =================
  display.clearBuffer();

  display.setFont(u8g2_font_ncenB08_tr);

  // -------- BPM --------
  char bpmText[20];

  sprintf(bpmText, "BPM: %d", beatAvg);

  display.drawStr(10, 18, bpmText);

  // -------- SpO2 --------
  char spo2Text[20];

  if (validSPO2 && spo2 > 0) {

    sprintf(spo2Text, "SpO2: %ld%%", spo2);

  } else {

    sprintf(spo2Text, "SpO2: --");
  }

  display.drawStr(10, 38, spo2Text);

  // -------- TEMP --------
  char tempText[20];

  if (!isnan(temperature)) {

    sprintf(tempText, "TEMP: %.1f C", temperature);

  } else {

    sprintf(tempText, "TEMP: --");
  }

  display.drawStr(10, 58, tempText);

  display.sendBuffer();

  // ================= BLYNK SEND =================

  // BPM
  Blynk.virtualWrite(V0, beatAvg);

  // SpO2
  Blynk.virtualWrite(V1, spo2);

  // Temperature
  Blynk.virtualWrite(V2, temperature);

  // ================= PULSE WAVE =================
  int wave = map(irValue, 20000, 100000, 0, 100);

  Blynk.virtualWrite(V3, wave);

  // ================= SERIAL =================
  Serial.print("BPM: ");
  Serial.print(beatAvg);

  Serial.print("  SpO2: ");
  Serial.print(spo2);

  Serial.print("  Temp: ");
  Serial.print(temperature);

  Serial.print("  Wave: ");
  Serial.println(wave);

  delay(50);
}