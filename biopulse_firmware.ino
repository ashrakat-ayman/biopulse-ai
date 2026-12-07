#include <WiFi.h>
#include <HTTPClient.h>
#include <Wire.h>
#include "MAX30105.h"
#include "heartRate.h"

// 1. بيانات الواي فاي وقاعدة البيانات
const char* ssid = "TP-Link_5B62";
const char* password = "94220902";
// رابط مشروعك في Firebase (ينتهي بـ .json)
const char* firebaseUrl = "https://heart-monitor-1fc71-default-rtdb.europe-west1.firebasedatabase.app/sensor_data.json";

MAX30105 particleSensor;

const byte RATE_SIZE = 5; // متوسط آخر 5 نبضات لتثبيت القراءة
byte rates[RATE_SIZE];
byte rateSpot = 0;
long lastBeat = 0;
float beatsPerMinute = 0;
int beatAvg = 0;
long currentIBI = 800;

unsigned long lastSendTime = 0;

void setup() {
  Serial.begin(115200);
  
  // توصيل الواي فاي
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nConnected!");

  // تشغيل الحساس
  if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) {
    Serial.println("MAX30102 not found! Check wiring.");
    while (1);
  }
  particleSensor.setup();
  particleSensor.setPulseAmplitudeRed(0x0A);
}

void loop() {
  long irValue = particleSensor.getIR();

  // التأكد إن الصباع موضوع على الحساس
  if (irValue > 50000) {
    if (checkForBeat(irValue) == true) {
      long delta = millis() - lastBeat;
      lastBeat = millis();

      if (delta > 300 && delta < 2000) {
        currentIBI = delta;
        beatsPerMinute = 60000.0 / delta;

        rates[rateSpot++] = (byte)beatsPerMinute;
        rateSpot %= RATE_SIZE;

        beatAvg = 0;
        for (byte x = 0; x < RATE_SIZE; x++) beatAvg += rates[x];
        beatAvg /= RATE_SIZE;
      }
    }
  } else {
    beatAvg = 0;
    currentIBI = 0;
  }

  // إرسال البيانات للموقع كل ثانيتين
  if (millis() - lastSendTime > 2000) {
    lastSendTime = millis();
    sendToFirebase(beatAvg, currentIBI, (irValue > 50000));
  }
}

void sendToFirebase(int bpm, long ibi, bool fingerDetected) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin(firebaseUrl);
    http.addHeader("Content-Type", "application/json");

    String jsonPayload = "{";
    jsonPayload += "\"bpm\":" + String(bpm) + ",";
    jsonPayload += "\"ibi\":" + String(ibi) + ",";
    jsonPayload += "\"connected\":" + String(fingerDetected ? "true" : "false");
    jsonPayload += "}";

    int httpResponseCode = http.PUT(jsonPayload);
    Serial.println("Sent: " + jsonPayload + " | Status: " + String(httpResponseCode));
    http.end();
  }
}
