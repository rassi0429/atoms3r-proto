#include <Arduino.h>
#include <M5Unified.h>
#include <WiFi.h>
#include <WiFiUdp.h>

#if __has_include("config.h")
#include "config.h"
#endif

#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif

#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD ""
#endif

#ifndef UDP_HOST
#define UDP_HOST "255.255.255.255"
#endif

#ifndef UDP_PORT
#define UDP_PORT 4210
#endif

namespace {
constexpr uint32_t kSampleIntervalMs = 5;
constexpr uint32_t kTelemetryIntervalMs = 20;
constexpr uint32_t kDefaultEventCooldownMs = 320;
constexpr float kDefaultSwingGyroThresholdDps = 230.0f;
constexpr float kSwingReleaseRatio = 0.55f;

WiFiUDP udp;
M5Canvas canvas(&M5.Display);
m5::imu_data_t imu{};
uint32_t seq = 0;
uint32_t lastSampleMs = 0;
uint32_t lastTelemetryMs = 0;
uint32_t lastSwingMs = 0;
uint32_t lastHitMs = 0;
float lastAccelMag = 1.0f;
float gyroMag = 0.0f;
float accelMag = 1.0f;
float jerk = 0.0f;
float swingGyroThresholdDps = kDefaultSwingGyroThresholdDps;
uint32_t eventCooldownMs = kDefaultEventCooldownMs;
bool swingArmed = true;
String lastEvent = "boot";

float magnitude(float x, float y, float z) {
  return sqrtf(x * x + y * y + z * z);
}

float clamp01(float value) {
  if (value < 0.0f) return 0.0f;
  if (value > 1.0f) return 1.0f;
  return value;
}

void sendPacket(const char* type, float power) {
  char packet[320];
  snprintf(packet, sizeof(packet),
           "{\"type\":\"%s\",\"seq\":%lu,\"ms\":%lu,\"gyro\":%.2f,\"accel\":%.3f,\"jerk\":%.3f,\"power\":%.3f,"
           "\"ax\":%.3f,\"ay\":%.3f,\"az\":%.3f,\"gx\":%.2f,\"gy\":%.2f,\"gz\":%.2f}",
           type, static_cast<unsigned long>(seq++), static_cast<unsigned long>(millis()),
           gyroMag, accelMag, jerk, power,
           imu.accel.x, imu.accel.y, imu.accel.z,
           imu.gyro.x, imu.gyro.y, imu.gyro.z);

  udp.beginPacket(UDP_HOST, UDP_PORT);
  udp.write(reinterpret_cast<const uint8_t*>(packet), strlen(packet));
  udp.endPacket();
}

float readJsonNumber(const char* packet, const char* key, float fallback) {
  char pattern[24];
  snprintf(pattern, sizeof(pattern), "\"%s\":", key);
  const char* start = strstr(packet, pattern);
  if (!start) {
    return fallback;
  }

  start += strlen(pattern);
  return strtof(start, nullptr);
}

void handleIncomingUdp() {
  int packetSize = udp.parsePacket();
  if (packetSize <= 0) {
    return;
  }

  char packet[256];
  int len = udp.read(packet, sizeof(packet) - 1);
  if (len <= 0) {
    return;
  }
  packet[len] = '\0';

  if (!strstr(packet, "\"type\":\"config\"")) {
    return;
  }

  swingGyroThresholdDps = readJsonNumber(packet, "swing", swingGyroThresholdDps);
  eventCooldownMs = static_cast<uint32_t>(readJsonNumber(packet, "cooldown", eventCooldownMs));
  lastEvent = "config";
  sendPacket("config_ack", 0.0f);
}

void drawStatus() {
  auto& d = canvas.width() > 0 ? static_cast<m5gfx::LovyanGFX&>(canvas) : static_cast<m5gfx::LovyanGFX&>(M5.Display);
  d.fillScreen(0x0841);
  d.setFont(&fonts::Font2);
  d.setTextColor(0xFFFF, 0x0841);
  d.setTextDatum(top_left);
  d.drawString("Swing UDP", 4, 4);
  d.setTextColor(WiFi.isConnected() ? 0x07E0 : 0xF800, 0x0841);
  d.drawString(WiFi.isConnected() ? "WiFi OK" : "WiFi ...", 4, 24);
  d.setTextColor(0xC618, 0x0841);
  d.drawString(WiFi.localIP().toString(), 4, 44);

  char line[40];
  snprintf(line, sizeof(line), "gyr %5.0f", gyroMag);
  d.drawString(line, 4, 68);
  snprintf(line, sizeof(line), "thr %3.0f cd%lu", swingGyroThresholdDps, static_cast<unsigned long>(eventCooldownMs));
  d.drawString(line, 4, 88);
  d.setTextColor(0xFFE0, 0x0841);
  d.drawString(lastEvent, 4, 108);

  if (&d == &canvas) {
    canvas.pushSprite(0, 0);
  }
}

void connectWiFi() {
  if (strlen(WIFI_SSID) == 0) {
    lastEvent = "set config.h";
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  uint32_t start = millis();
  while (!WiFi.isConnected() && millis() - start < 10000) {
    drawStatus();
    delay(100);
  }
  udp.begin(UDP_PORT);
  lastEvent = WiFi.isConnected() ? "ready" : "wifi fail";
}

void sampleImu(float dt) {
  auto mask = M5.Imu.update();
  if (!(mask & m5::IMU_Class::sensor_mask_accel)) {
    return;
  }

  M5.Imu.getImuData(&imu);
  gyroMag = magnitude(imu.gyro.x, imu.gyro.y, imu.gyro.z);
  accelMag = magnitude(imu.accel.x, imu.accel.y, imu.accel.z);
  jerk = fabsf(accelMag - lastAccelMag) / dt;
  lastAccelMag = accelMag;

  uint32_t now = millis();
  if (!swingArmed && gyroMag < swingGyroThresholdDps * kSwingReleaseRatio) {
    swingArmed = true;
  }

  if (WiFi.isConnected() && swingArmed && gyroMag > swingGyroThresholdDps && now - lastSwingMs > eventCooldownMs) {
    float power = clamp01((gyroMag - swingGyroThresholdDps) / 500.0f);
    sendPacket("swing", power);
    lastSwingMs = now;
    swingArmed = false;
    lastEvent = "swing";
  }

  if (WiFi.isConnected() && now - lastTelemetryMs >= kTelemetryIntervalMs) {
    sendPacket("telemetry", clamp01(gyroMag / 700.0f));
    lastTelemetryMs = now;
  }
}
}  // namespace

void setup() {
  auto cfg = M5.config();
  cfg.fallback_board = m5::board_t::board_M5AtomS3R;
  cfg.internal_imu = true;
  M5.begin(cfg);
  M5.Display.setRotation(0);
  M5.Display.setBrightness(128);
  canvas.setColorDepth(16);
  canvas.createSprite(M5.Display.width(), M5.Display.height());

  M5.Imu.update();
  M5.Imu.getImuData(&imu);
  lastAccelMag = magnitude(imu.accel.x, imu.accel.y, imu.accel.z);

  connectWiFi();
  lastSampleMs = millis();
  drawStatus();
}

void loop() {
  M5.update();
  if (WiFi.isConnected()) {
    handleIncomingUdp();
  }

  uint32_t now = millis();
  if (now - lastSampleMs >= kSampleIntervalMs) {
    float dt = (now - lastSampleMs) / 1000.0f;
    lastSampleMs = now;
    sampleImu(dt > 0.0f ? dt : 0.001f);
  }

  static uint32_t lastDrawMs = 0;
  if (now - lastDrawMs >= 100) {
    lastDrawMs = now;
    drawStatus();
  }
}
