// PS01 ESP32-CAM, Arduino-ESP32 3.x. Test with horns unloaded.
const uint8_t pins[] = {13, 14, 15, 2, 4};  // S1 to S5

bool moveServo(uint8_t pin, int degrees) {
  // Nominal 500-2500 us range. Calibrate for each servo if needed.
  long pulseUs = map(degrees, 0, 180, 500, 2500);
  return ledcWrite(pin, (pulseUs * 65535UL + 10000) / 20000);
}

void setup() {
  delay(2000);
  // Establish starting positions one at a time.
  for (uint8_t pin : pins) {
    if (!ledcAttach(pin, 50, 16)) return;
    if (!moveServo(pin, 45)) return;
    delay(1200);
  }

  // Each servo turns 90 degrees and holds its final position.
  for (uint8_t pin : pins) {
    for (int angle = 46; angle <= 135; ++angle) {
      if (!moveServo(pin, angle)) return;
      delay(20);
    }
    delay(500);
  }
}

void loop() {}
