#pragma once
// Five-channel servo HAL. Portable C++11 (the probe debouncer is in Probe.h).
// Outputs are disabled by default and stay disabled until every safety gate
// is confirmed, every axis has a measured calibration, and the firmware was
// built with actuation compiled in. No limits, poses, timing, homing direction
// or switch polarity are assumed here: all of them must come from calibration.
#include <stdint.h>

namespace ps01 {

static const int kAxisCount = 5;
enum Axis { AX_BASE, AX_SHOULDER, AX_ELBOW, AX_WRIST, AX_TOOL };

// PCB v6 nets (hardware/pcb-v6 README and schematic labels). Not bench-verified.
// GPIO2, GPIO12 and GPIO15 are strapping pins; GPIO4 also drives the flash LED.
static const int kServoGpio[kAxisCount] = {13, 14, 15, 2, 4};
static const int kProbeGpio = 12;

inline const char *axisName(int a) {
  static const char *names[kAxisCount] = {"base", "shoulder", "elbow", "wrist", "tool"};
  return a >= 0 && a < kAxisCount ? names[a] : "?";
}

// Generic hobby-servo pulse window used only to reject nonsense values.
// It is NOT a mechanical limit. Real limits come from per-axis calibration.
static const uint16_t kPulseFloorUs = 500;
static const uint16_t kPulseCeilUs = 2500;
static const uint32_t kMaxStepDtMs = 50;  // loop-stall clamp, not a mechanical figure

struct AxisCal {
  bool valid;          // set only from a measured, reviewed calibration
  uint16_t minUs;      // mechanical/safe lower pulse bound for this axis
  uint16_t maxUs;      // mechanical/safe upper pulse bound
  uint16_t startUs;    // first pulse written at enable (servo will jump here)
  uint16_t maxUsPerS;  // slew limit
  AxisCal() : valid(false), minUs(0), maxUs(0), startUs(0), maxUsPerS(0) {}
};

struct PwmPort {
  virtual bool attach(int axis, int gpio) = 0;
  virtual void writeUs(int axis, uint16_t us) = 0;
  virtual void detach(int axis) = 0;
  virtual ~PwmPort() {}
};

enum GateBits {
  GATE_CALIBRATION = 1,  // limits, start poses and directions measured and reviewed
  GATE_POWER = 2,        // supply capacity and stall current measured
  GATE_STARTUP = 4,      // boot/strap behaviour of GPIO2/12/15 and first-pulse jump verified
  GATE_GPIO4 = 8,        // flash LED / S5 tool conflict resolved
  GATE_ALL = 15
};

enum HalStatus {
  HAL_OK, HAL_COMPILED_OUT, HAL_GATES_OPEN, HAL_UNCALIBRATED, HAL_ESTOP_LATCHED, HAL_NOT_ENABLED,
  HAL_BAD_AXIS, HAL_BAD_CAL, HAL_OUT_OF_RANGE, HAL_ATTACH_FAILED, HAL_BUSY
};

inline const char *halStatusName(HalStatus s) {
  switch (s) {
    case HAL_OK: return "OK";
    case HAL_COMPILED_OUT: return "COMPILED_OUT";
    case HAL_GATES_OPEN: return "GATES_OPEN";
    case HAL_UNCALIBRATED: return "UNCALIBRATED";
    case HAL_ESTOP_LATCHED: return "ESTOP_LATCHED";
    case HAL_NOT_ENABLED: return "NOT_ENABLED";
    case HAL_BAD_AXIS: return "BAD_AXIS";
    case HAL_BAD_CAL: return "BAD_CAL";
    case HAL_OUT_OF_RANGE: return "OUT_OF_RANGE";
    case HAL_ATTACH_FAILED: return "ATTACH_FAILED";
    default: return "BUSY";
  }
}

class ServoHal {
public:
  ServoHal(PwmPort *pwm, bool compiledIn)
    : pwm_(pwm), compiledIn_(compiledIn), gates_(0), enabled_(false), estop_(false), lastMs_(0) {
    for (int a = 0; a < kAxisCount; a++) { pos_[a] = 0; target_[a] = 0; }
  }

  // Calibration can only change while outputs are disabled.
  HalStatus setCalibration(int axis, const AxisCal &c) {
    if (axis < 0 || axis >= kAxisCount) return HAL_BAD_AXIS;
    if (enabled_) return HAL_BUSY;
    if (!c.valid || c.minUs < kPulseFloorUs || c.maxUs > kPulseCeilUs || c.minUs >= c.maxUs ||
        c.startUs < c.minUs || c.startUs > c.maxUs || c.maxUsPerS == 0)
      return HAL_BAD_CAL;
    cal_[axis] = c;
    return HAL_OK;
  }

  void confirmGate(unsigned bits) { gates_ |= bits & GATE_ALL; }
  unsigned gates() const { return gates_; }

  HalStatus enable(uint32_t nowMs) {
    if (!compiledIn_ || !pwm_) return HAL_COMPILED_OUT;
    if (estop_) return HAL_ESTOP_LATCHED;
    if (gates_ != GATE_ALL) return HAL_GATES_OPEN;
    for (int a = 0; a < kAxisCount; a++) if (!cal_[a].valid) return HAL_UNCALIBRATED;
    if (enabled_) return HAL_OK;
    for (int a = 0; a < kAxisCount; a++) {
      if (!pwm_->attach(a, kServoGpio[a])) { detachAll(); return HAL_ATTACH_FAILED; }
      pos_[a] = target_[a] = cal_[a].startUs;
      pwm_->writeUs(a, cal_[a].startUs);
    }
    enabled_ = true;
    lastMs_ = nowMs;
    return HAL_OK;
  }

  // Non-blocking: sets a target. update() moves toward it at the slew limit.
  HalStatus moveTo(int axis, uint16_t us) {
    if (axis < 0 || axis >= kAxisCount) return HAL_BAD_AXIS;
    if (estop_) return HAL_ESTOP_LATCHED;
    if (!enabled_) return HAL_NOT_ENABLED;
    if (us < cal_[axis].minUs || us > cal_[axis].maxUs) return HAL_OUT_OF_RANGE;
    target_[axis] = us;
    return HAL_OK;
  }

  void update(uint32_t nowMs) {
    if (!enabled_) { lastMs_ = nowMs; return; }
    uint32_t dt = nowMs - lastMs_;
    if (!dt) return;
    lastMs_ = nowMs;
    // A stalled loop (camera capture, inference) must not turn into a position
    // jump: commanded motion never outruns the slew limit in wall-clock terms.
    if (dt > kMaxStepDtMs) dt = kMaxStepDtMs;
    for (int a = 0; a < kAxisCount; a++) {
      float target = target_[a];
      if (pos_[a] == target) continue;
      float step = cal_[a].maxUsPerS * (float)dt / 1000.0f;
      if (pos_[a] < target) pos_[a] = pos_[a] + step > target ? target : pos_[a] + step;
      else pos_[a] = pos_[a] - step < target ? target : pos_[a] - step;
      pwm_->writeUs(a, (uint16_t)(pos_[a] + 0.5f));
    }
  }

  // Stop where we are (keeps pulses, so loaded joints keep holding).
  void cancelMotion() {
    for (int a = 0; a < kAxisCount; a++) target_[a] = (uint16_t)(pos_[a] + 0.5f);
  }

  // Emergency cancel: remove every pulse output and latch. A loaded joint may
  // drop when its pulses stop; a real e-stop must also cut servo power.
  void emergencyStop() {
    estop_ = true;
    detachAll();
  }

  HalStatus clearEstop() {
    if (enabled_) return HAL_BUSY;
    estop_ = false;
    return HAL_OK;
  }

  void disable() { detachAll(); }

  bool enabled() const { return enabled_; }
  bool estopLatched() const { return estop_; }
  bool anyMoving() const {
    for (int a = 0; a < kAxisCount; a++) if (moving(a)) return true;
    return false;
  }
  bool moving(int axis) const {
    return axis >= 0 && axis < kAxisCount && enabled_ && (uint16_t)(pos_[axis] + 0.5f) != target_[axis];
  }
  uint16_t positionUs(int axis) const {
    return axis >= 0 && axis < kAxisCount ? (uint16_t)(pos_[axis] + 0.5f) : 0;
  }

private:
  void detachAll() {
    if (pwm_ && compiledIn_)
      for (int a = 0; a < kAxisCount; a++) pwm_->detach(a);
    enabled_ = false;
  }

  PwmPort *pwm_;
  bool compiledIn_;
  unsigned gates_;
  bool enabled_;
  bool estop_;
  uint32_t lastMs_;
  AxisCal cal_[kAxisCount];
  float pos_[kAxisCount];
  uint16_t target_[kAxisCount];
};

}  // namespace ps01
