#include <Arduino.h>
#include <M5Unified.h>

namespace {
constexpr float kGravityScale = 680.0f;
constexpr float kFriction = 0.985f;
constexpr float kBounce = 0.72f;
constexpr float kMaxDt = 0.04f;
constexpr int kBallRadius = 7;
constexpr uint16_t kBackground = 0x0841;
constexpr uint16_t kTrail = 0x18E3;
constexpr uint16_t kBall = 0x2D7F;
constexpr uint16_t kHighlight = 0xFFFF;
constexpr uint16_t kWall = 0x7BEF;

float ballX = 64.0f;
float ballY = 64.0f;
float velX = 0.0f;
float velY = 0.0f;
uint32_t lastMicros = 0;
m5::imu_data_t lastImu{};
bool imuEnabled = false;
bool imuUpdated = false;
M5Canvas canvas(&M5.Display);

void drawScene(m5gfx::LovyanGFX& target) {
  target.fillScreen(kBackground);

  target.drawRect(0, 0, target.width(), target.height(), kWall);
  target.drawFastHLine(8, 118, 112, 0x39E7);

  target.fillCircle(static_cast<int>(ballX), static_cast<int>(ballY), kBallRadius + 2, kTrail);
  target.fillCircle(static_cast<int>(ballX), static_cast<int>(ballY), kBallRadius, kBall);
  target.fillCircle(static_cast<int>(ballX - 3), static_cast<int>(ballY - 3), 2, kHighlight);

  target.setTextDatum(middle_center);
  target.setTextColor(0xC618, kBackground);
  target.setTextSize(1);
  char status[32];
  snprintf(status, sizeof(status), "%s %.2f %.2f", imuUpdated ? "IMU" : (imuEnabled ? "WAIT" : "NOIMU"), lastImu.accel.x, lastImu.accel.y);
  target.drawString(status, target.width() / 2, 122);
}

void drawFrame() {
  if (canvas.width() > 0) {
    drawScene(canvas);
    canvas.pushSprite(0, 0);
  } else {
    drawScene(M5.Display);
  }
}

void integrate(float dt) {
  auto mask = M5.Imu.update();
  imuUpdated = mask & m5::IMU_Class::sensor_mask_accel;
  if (imuUpdated) {
    M5.Imu.getImuData(&lastImu);
  }

  // M5Unified already remaps AtomS3R's BMI270 axes to the AtomS3 body axes.
  // The accelerometer reports proper acceleration, so horizontal screen motion
  // uses the opposite of X while screen Y follows the device Y axis.
  float accelX = -lastImu.accel.x * kGravityScale;
  float accelY = lastImu.accel.y * kGravityScale;

  velX = (velX + accelX * dt) * kFriction;
  velY = (velY + accelY * dt) * kFriction;
  ballX += velX * dt;
  ballY += velY * dt;

  const int minX = kBallRadius + 2;
  const int minY = kBallRadius + 2;
  const int maxX = M5.Display.width() - kBallRadius - 3;
  const int maxY = M5.Display.height() - kBallRadius - 11;

  if (ballX < minX) {
    ballX = minX;
    velX = -velX * kBounce;
  } else if (ballX > maxX) {
    ballX = maxX;
    velX = -velX * kBounce;
  }

  if (ballY < minY) {
    ballY = minY;
    velY = -velY * kBounce;
  } else if (ballY > maxY) {
    ballY = maxY;
    velY = -velY * kBounce;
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
  M5.Display.setFont(&fonts::Font2);
  canvas.setColorDepth(16);
  canvas.createSprite(M5.Display.width(), M5.Display.height());
  canvas.setFont(&fonts::Font2);
  imuEnabled = M5.Imu.isEnabled();
  M5.Imu.update();
  M5.Imu.getImuData(&lastImu);

  lastMicros = micros();
  drawFrame();
}

void loop() {
  M5.update();

  if (M5.BtnA.wasPressed()) {
    ballX = M5.Display.width() * 0.5f;
    ballY = M5.Display.height() * 0.5f;
    velX = 0.0f;
    velY = 0.0f;
  }

  uint32_t now = micros();
  float dt = (now - lastMicros) / 1000000.0f;
  lastMicros = now;
  if (dt > kMaxDt) {
    dt = kMaxDt;
  }

  integrate(dt);
  drawFrame();
  delay(16);
}
