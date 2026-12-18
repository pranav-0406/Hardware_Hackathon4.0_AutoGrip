#pragma once
// Arduino-ESP32 3.x LEDC adapter for ps01::PwmPort. NOT COMPILED OR BENCH-TESTED.
// Only included when PS01_ENABLE_ACTUATION is defined (currently an #error in the sketch).
//
// Resource notes to verify on the board before trusting this:
//  * The camera driver owns LEDC timer 0 / channel 0 for the 20 MHz XCLK on GPIO0
//    (see initCamera). Servo channels start at 2 so they do not reuse channel 0,
//    and the Arduino core is believed to pair channels onto timers as (ch/2)%4,
//    which would put channels 2..6 on timers 1..3 (not timer 0). Confirm.
//  * 50 Hz at 14-bit resolution; duty = us * 2^14 / 20000.
//  * GPIO4 is also the flash LED: the tool servo shares it (PCB S5).
#include <Arduino.h>
#include "ServoHal.h"

namespace ps01 {

class LedcPwm : public PwmPort {
public:
  bool attach(int axis, int gpio) override {
    if (axis < 0 || axis >= kAxisCount) return false;
    return ledcAttachChannel(gpio, kFreqHz, kBits, kFirstChannel + axis) && (gpio_[axis] = gpio, true);
  }
  void writeUs(int axis, uint16_t us) override {
    if (axis < 0 || axis >= kAxisCount || gpio_[axis] < 0) return;
    ledcWrite(gpio_[axis], (uint32_t)us * (1u << kBits) / 20000u);
  }
  void detach(int axis) override {
    if (axis < 0 || axis >= kAxisCount || gpio_[axis] < 0) return;
    ledcDetach(gpio_[axis]);
    gpio_[axis] = -1;
  }
  LedcPwm() { for (int a = 0; a < kAxisCount; a++) gpio_[a] = -1; }

private:
  static const uint32_t kFreqHz = 50;
  static const uint8_t kBits = 14;
  static const int kFirstChannel = 2;
  int gpio_[kAxisCount];
};

}  // namespace ps01
