const int SERVO_PIN = 13;     // S1; change to 14, 15, 2 or 4 for the others
const int FREQ = 50;          // servo signal is 50 Hz
const int BITS = 16;          // PWM resolution

// convert pulse width (microseconds) to a PWM duty value
uint32_t us2duty(int us) {
  return (uint32_t)((us / 20000.0) * 65535);
}

void setup() {
  Serial.begin(115200);
  ledcAttach(SERVO_PIN, FREQ, BITS);
  Serial.println("Simple servo test");
}

void loop() {
  Serial.println("Centre (1500 us)");
  ledcWrite(SERVO_PIN, us2duty(1500));
  delay(1500);

  Serial.println("One side (1000 us)");
  ledcWrite(SERVO_PIN, us2duty(1000));
  delay(1500);

  Serial.println("Other side (2000 us)");
  ledcWrite(SERVO_PIN, us2duty(2000));
  delay(1500);
}