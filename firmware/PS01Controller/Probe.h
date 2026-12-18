#pragma once
#include <stdint.h>

namespace ps01 {

// Probe switch (J5, GPIO12 to GND). Polarity is not known until measured on
// the assembled board, so the debounced level is reported as UNKNOWN until a
// polarity is configured. Debounce time is a firmware choice to be validated.
enum ProbePolarity { PROBE_POLARITY_UNKNOWN, PROBE_ACTIVE_LOW, PROBE_ACTIVE_HIGH };
enum ProbeState { PROBE_UNKNOWN, PROBE_RELEASED, PROBE_PRESSED };

inline const char *probeStateName(ProbeState s) {
  return s == PROBE_PRESSED ? "PRESSED" : s == PROBE_RELEASED ? "RELEASED" : "UNKNOWN";
}

class ProbeDebouncer {
public:
  ProbeDebouncer(uint32_t stableMs, ProbePolarity polarity)
    : stableMs_(stableMs), polarity_(polarity), started_(false), known_(false),
      candidate_(false), stable_(false), sinceMs_(0) {}

  // Feed raw pin samples. Returns true when the debounced level changes.
  bool update(bool rawHigh, uint32_t nowMs) {
    if (!started_ || rawHigh != candidate_) {
      started_ = true; candidate_ = rawHigh; sinceMs_ = nowMs;
      return false;
    }
    if ((uint32_t)(nowMs - sinceMs_) >= stableMs_ && (!known_ || stable_ != candidate_)) {
      stable_ = candidate_; known_ = true;
      return true;
    }
    return false;
  }

  bool levelKnown() const { return known_; }
  bool levelHigh() const { return stable_; }

  ProbeState state() const {
    if (!known_ || polarity_ == PROBE_POLARITY_UNKNOWN) return PROBE_UNKNOWN;
    bool pressed = polarity_ == PROBE_ACTIVE_LOW ? !stable_ : stable_;
    return pressed ? PROBE_PRESSED : PROBE_RELEASED;
  }

private:
  uint32_t stableMs_;
  ProbePolarity polarity_;
  bool started_, known_, candidate_, stable_;
  uint32_t sinceMs_;
};

}  // namespace ps01
