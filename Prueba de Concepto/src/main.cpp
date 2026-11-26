#include <Arduino.h>
#include <Wire.h>
#include <math.h>

// GY-521: SDA=PB9 (D14), SCL=PB8 (D15), VCC=3V3, GND=GND.
// NUCLEO ST-LINK Virtual COM: MCU TX=PA2, RX=PA3.
HardwareSerial telemetry(PA3, PA2); // HardwareSerial(RX, TX)
TwoWire imuBus(PB9, PB8);           // TwoWire(SDA, SCL)

constexpr uint8_t MPU_ADDR = 0x68; // AD0 conectado a GND en GY-521
constexpr float RAD_TO_DEG_F = 57.2957795131f;
constexpr float FILTER_ALPHA = 0.98f;
constexpr uint32_t SAMPLE_MS = 20; // 50 Hz

float bx = 0, by = 0, bz = 0;
float roll = 0, pitch = 0, yaw = 0;
uint32_t lastSample = 0;
bool firstSample = true;

bool writeRegister(uint8_t reg, uint8_t val) {
  imuBus.beginTransmission(MPU_ADDR);
  imuBus.write(reg);
  imuBus.write(val);
  return imuBus.endTransmission() == 0;
}

bool readMPU(float &ax, float &ay, float &az, float &gx, float &gy, float &gz) {
  imuBus.beginTransmission(MPU_ADDR);
  imuBus.write(0x3B);
  if (imuBus.endTransmission(false) != 0) return false;
  if (imuBus.requestFrom(MPU_ADDR, (uint8_t)14) != 14) return false;
  int16_t raw[7];
  for (auto &v : raw) {
    uint16_t hi = imuBus.read();
    uint16_t lo = imuBus.read();
    v = (int16_t)((hi << 8) | lo);
  }
  ax = raw[0] / 16384.0f;
  ay = raw[1] / 16384.0f;
  az = raw[2] / 16384.0f;
  gx = raw[4] / 131.0f;
  gy = raw[5] / 131.0f;
  gz = raw[6] / 131.0f;
  return true;
}

void reportScaled(float value) {
  telemetry.print(',');
  telemetry.print((long)lroundf(value * 1000.0f));
}

void setup() {
  telemetry.begin(115200);
  imuBus.begin();
  imuBus.setClock(100000);
  delay(300);
  imuBus.beginTransmission(MPU_ADDR);
  if (imuBus.endTransmission() != 0) {
    telemetry.println("ERROR: MPU6050 no responde (0x68). Revisar SDA/SCL/VCC/GND/AD0.");
    while (true) delay(1000);
  }
  uint8_t who = 0;
  imuBus.beginTransmission(MPU_ADDR);
  imuBus.write(0x75);
  if (imuBus.endTransmission(false) != 0 || imuBus.requestFrom(MPU_ADDR, (uint8_t)1) != 1) {
    telemetry.println("ERROR: no se pudo leer WHO_AM_I");
    while (true) delay(1000);
  }
  who = imuBus.read();
  if (who != 0x68) {
    telemetry.print("ERROR: WHO_AM_I inesperado: 0x");
    telemetry.println(who, HEX);
    while (true) delay(1000);
  }
  if (!writeRegister(0x6B, 0x01) ||  // Wake up + PLL X gyro
      !writeRegister(0x1B, 0x00) ||  // gyro +/- 250 deg/s
      !writeRegister(0x1C, 0x00) ||  // accel +/- 2 g
      !writeRegister(0x1A, 0x03)) { // DLPF
    telemetry.println("ERROR: no se pudo configurar MPU6050");
    while (true) delay(1000);
  }
  telemetry.println("MPU6050 OK. No mover durante calibracion de 2 segundos...");
  delay(100);
  constexpr int N = 200;
  int valid = 0;
  for (int i = 0; i < N; i++) {
    float ax,ay,az,gx,gy,gz;
    if (readMPU(ax,ay,az,gx,gy,gz)) {
      bx += gx; by += gy; bz += gz;
      ++valid;
    }
    delay(10);
  }
  if (valid < N / 2) {
    telemetry.println("ERROR: lecturas insuficientes para calibrar");
    while (true) delay(1000);
  }
  bx /= valid; by /= valid; bz /= valid;
  telemetry.println("CALIBRACION OK. Formato: IMU,ms,roll,pitch,yaw,ax,ay,az,gx,gy,gz (x1000)");
  lastSample = millis();
}

void loop() {
  uint32_t now = millis();
  if (now - lastSample < SAMPLE_MS) return;
  float dt = (now - lastSample) / 1000.0f;
  lastSample = now;
  float ax, ay, az, gx, gy, gz;
  if (!readMPU(ax,ay,az,gx,gy,gz)) {
    telemetry.println("ERROR: fallo I2C");
    return;
  }
  gx -= bx; gy -= by; gz -= bz;
  const float rollAcc = atan2f(ay, az) * RAD_TO_DEG_F;
  const float pitchAcc = atan2f(-ax, sqrtf(ay*ay + az*az)) * RAD_TO_DEG_F;
  if (firstSample) {
    roll = rollAcc; pitch = pitchAcc; yaw = 0;
    firstSample = false;
  } else {
    roll = FILTER_ALPHA * (roll + gx * dt) + (1-FILTER_ALPHA) * rollAcc;
    pitch = FILTER_ALPHA * (pitch + gy * dt) + (1-FILTER_ALPHA) * pitchAcc;
    yaw += gz * dt; // Yaw relativo: deriva sin magnetometro
  }
  // Valores enteros en milesimas para visor_imu.py original.
  telemetry.print("IMU,");
  telemetry.print(now);
  reportScaled(roll); reportScaled(pitch); reportScaled(yaw);
  reportScaled(ax); reportScaled(ay); reportScaled(az);
  reportScaled(gx); reportScaled(gy); reportScaled(gz);
  telemetry.println();
}
