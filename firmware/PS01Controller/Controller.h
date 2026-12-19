#pragma once
// PS01 cycle controller. Portable C++11, no Arduino dependency.
// The board sketch and the host tests/demo drive this same class with
// injected time, vision verdicts, an event sink and an actuator port.
//
// Cycle (operator checkpoints, one character each):
//   s  select    vision: confirm terminal_block or solder_spool for operator-led pick and place
//   t  engaged   operator confirms the requested tool is actually engaged
//   p  pickup    operator confirms the part is held and lifted
//   b  baseline  vision: destination must be empty before the drop
//   v  verify    vision: the selected class is now seen at the destination
//   r  reset     abort to IDLE (also clears a latched fault)
//   e  e-stop    stop all actuators and latch FAULT until 'r'
// Every failure is HOLD and aborts the cycle. A finished cycle is never reused.
#include "Vision.h"
#include "Probe.h"
#include <stdio.h>

namespace ps01 {

enum Tool { TOOL_NONE, TOOL_PARALLEL_GRIPPER };

inline const char *toolName(Tool t) {
  return t == TOOL_PARALLEL_GRIPPER ? "PARALLEL_GRIPPER" : "NONE";
}

// Both objects use the parallel gripper for placement. No heat or drive command.
inline Tool toolFor(Label l) {
  return (l == TerminalBlock || l == SolderSpool) ? TOOL_PARALLEL_GRIPPER : TOOL_NONE;
}

enum State { ST_IDLE, ST_TOOL_REQUESTED, ST_AWAIT_PICKUP, ST_AWAIT_BASELINE, ST_AWAIT_RELEASE, ST_FAULT };

inline const char *stateName(State s) {
  switch (s) {
    case ST_IDLE: return "IDLE";
    case ST_TOOL_REQUESTED: return "TOOL_REQUESTED";
    case ST_AWAIT_PICKUP: return "AWAIT_PICKUP";
    case ST_AWAIT_BASELINE: return "AWAIT_BASELINE";
    case ST_AWAIT_RELEASE: return "AWAIT_RELEASE";
    default: return "FAULT";
  }
}

struct EventSink {
  virtual void emit(const char *line) = 0;
  virtual ~EventSink() {}
};

struct ActuatorPort {
  enum Result { ACT_ACCEPTED, ACT_DISABLED, ACT_FAULT };  // ACT_ prefix: Arduino defines a DISABLED macro
  // A request only. ACT_ACCEPTED never counts as confirmed engagement.
  virtual Result requestTool(Tool tool) = 0;
  virtual void stopAll() = 0;
  virtual ~ActuatorPort() {}
};

struct ControllerConfig {
  uint32_t stepTimeoutMs;    // 0 disables (legacy Cycle only)
  uint32_t maxVerdictAgeMs;  // newest frame must be at most this old at decision time
  bool requireEngagement;    // operator 't' checkpoint
  bool requirePickup;        // operator 'p' checkpoint
  bool simulated;            // marks every event "sim":1
  ControllerConfig()
    : stepTimeoutMs(60000), maxVerdictAgeMs(5000), requireEngagement(true),
      requirePickup(true), simulated(false) {}
};

class Controller {
public:
  Controller(EventSink *sink, ActuatorPort *act, const ControllerConfig &cfg = ControllerConfig())
    : sink_(sink), act_(act), cfg_(cfg), state_(ST_IDLE), expected_(Reject), requested_(TOOL_NONE),
      engaged_(false), cycle_(0), lastStepMs_(0), lastSeq_(0), haveSeq_(false), actNote_("-"),
      lastReason_("-"), probe_(PROBE_UNKNOWN) {}

  // True only when the command is valid now and needs fresh camera frames.
  bool wantsVision(char cmd) const {
    return (cmd == 's' && state_ == ST_IDLE) || (cmd == 'b' && state_ == ST_AWAIT_BASELINE) ||
           (cmd == 'v' && state_ == ST_AWAIT_RELEASE);
  }

  // cmdMs: when the command arrived. nowMs: when the decision is made.
  // v: verdict from frames captured after cmdMs, or null if none was taken.
  const char *command(char cmd, uint32_t cmdMs, uint32_t nowMs, const Verdict *v) {
    if (state_ == ST_FAULT) {
      if (cmd == 'r') { clearCycle(); state_ = ST_IDLE; return finish("STEP", cmd, "HOLD", "FAULT_CLEARED", cmdMs, nowMs, v); }
      stopAll();
      return finish("STEP", cmd, "HOLD", "FAULT_LATCHED", cmdMs, nowMs, v);
    }
    if (cmd == 'e') {
      stopAll(); state_ = ST_FAULT;
      const char *r = finish("STEP", cmd, "HOLD", "ESTOP", cmdMs, nowMs, v);
      clearCycle();
      return r;
    }
    if (cmd == 'r') return hold("STEP", cmd, "RESET", cmdMs, nowMs, v);
    if (state_ != ST_IDLE && cfg_.stepTimeoutMs && (uint32_t)(cmdMs - lastStepMs_) > cfg_.stepTimeoutMs)
      return hold("STEP", cmd, "TIMEOUT", cmdMs, nowMs, v);

    switch (cmd) {
      case 's': {
        if (state_ != ST_IDLE) return hold("STEP", cmd, "WRONG_SEQUENCE", cmdMs, nowMs, v);
        const char *bad = visionProblem(v, cmdMs, nowMs);
        consume(v);
        if (bad) return hold("STEP", cmd, bad, cmdMs, nowMs, v);
        Tool t = toolFor(v->label);
        if (t == TOOL_NONE) return hold("STEP", cmd, "NOT_A_TOOL_CLASS", cmdMs, nowMs, v);
        ++cycle_;
        expected_ = v->label; requested_ = t; engaged_ = false;
        actNote_ = "NO_ACTUATOR";
        if (act_) {
          ActuatorPort::Result r = act_->requestTool(t);
          if (r == ActuatorPort::ACT_FAULT) return hold("STEP", cmd, "ACTUATOR_FAULT", cmdMs, nowMs, v);
          actNote_ = r == ActuatorPort::ACT_DISABLED ? "ACTUATION_DISABLED" : "TOOL_REQUEST_SENT";
        }
        state_ = cfg_.requireEngagement ? ST_TOOL_REQUESTED : cfg_.requirePickup ? ST_AWAIT_PICKUP : ST_AWAIT_BASELINE;
        lastStepMs_ = nowMs;
        return finish("STEP", cmd, expected_ == TerminalBlock ? "CONFIRMED_TERMINAL_BLOCK" : "CONFIRMED_SOLDER_SPOOL", "OK", cmdMs, nowMs, v);
      }
      case 't':
        if (state_ != ST_TOOL_REQUESTED) return hold("STEP", cmd, "WRONG_SEQUENCE", cmdMs, nowMs, v);
        engaged_ = true;
        state_ = cfg_.requirePickup ? ST_AWAIT_PICKUP : ST_AWAIT_BASELINE;
        lastStepMs_ = nowMs;
        return finish("STEP", cmd, "TOOL_ENGAGED_OPERATOR", "OK", cmdMs, nowMs, v);
      case 'p':
        if (state_ != ST_AWAIT_PICKUP) return hold("STEP", cmd, "WRONG_SEQUENCE", cmdMs, nowMs, v);
        state_ = ST_AWAIT_BASELINE;
        lastStepMs_ = nowMs;
        return finish("STEP", cmd, "PICKUP_CONFIRMED_OPERATOR", "OK", cmdMs, nowMs, v);
      case 'b': {
        if (state_ != ST_AWAIT_BASELINE) return hold("STEP", cmd, "WRONG_SEQUENCE", cmdMs, nowMs, v);
        const char *bad = visionProblem(v, cmdMs, nowMs);
        consume(v);
        if (bad) return hold("STEP", cmd, bad, cmdMs, nowMs, v);
        if (v->label != Empty) return hold("STEP", cmd, "DEST_OCCUPIED", cmdMs, nowMs, v);
        state_ = ST_AWAIT_RELEASE;
        lastStepMs_ = nowMs;
        return finish("STEP", cmd, "BASELINE_EMPTY", "OK", cmdMs, nowMs, v);
      }
      case 'v': {
        if (state_ != ST_AWAIT_RELEASE) return hold("STEP", cmd, "WRONG_SEQUENCE", cmdMs, nowMs, v);
        const char *bad = visionProblem(v, cmdMs, nowMs);
        consume(v);
        if (bad) return hold("STEP", cmd, bad, cmdMs, nowMs, v);
        if (v->label == Empty) return hold("STEP", cmd, "MISSED_DROP", cmdMs, nowMs, v);
        if (v->label != expected_) return hold("STEP", cmd, "WRONG_CLASS", cmdMs, nowMs, v);
        state_ = ST_IDLE;
        const char *r = finish("STEP", cmd, "RELEASE_OBSERVED", "OK", cmdMs, nowMs, v);
        clearCycle();
        return r;
      }
      default:
        return hold("STEP", cmd, "UNKNOWN_COMMAND", cmdMs, nowMs, v);
    }
  }

  // Call regularly. Aborts an open cycle when the inter-step timeout expires.
  void tick(uint32_t nowMs) {
    if (state_ != ST_IDLE && state_ != ST_FAULT && cfg_.stepTimeoutMs &&
        (uint32_t)(nowMs - lastStepMs_) > cfg_.stepTimeoutMs)
      hold("TIMER", '-', "TIMEOUT", nowMs, nowMs, 0);
  }

  State state() const { return state_; }
  Tool requestedTool() const { return requested_; }
  bool engagementConfirmed() const { return engaged_; }
  Label expected() const { return expected_; }
  uint32_t cycle() const { return cycle_; }
  const char *lastReason() const { return lastReason_; }
  bool simulated() const { return cfg_.simulated; }
  // Debounced probe (J5/GPIO12) state, reported in events only. Its meaning is
  // not defined until the mechanism and polarity are measured, so it never
  // gates a decision.
  void setProbe(ProbeState p) { probe_ = p; }

private:
  void stopAll() { if (act_) act_->stopAll(); }

  void clearCycle() { expected_ = Reject; requested_ = TOOL_NONE; engaged_ = false; actNote_ = "-"; }

  const char *visionProblem(const Verdict *v, uint32_t cmdMs, uint32_t nowMs) const {
    if (!v) return "NO_VISION";
    if (v->status != VISION_OK) return visionStatusName(v->status);
    if (v->frames < kAgreeFrames) return "TOO_FEW_FRAMES";
    if (!notBefore(v->firstMs, cmdMs)) return "STALE";
    if (!notBefore(nowMs, v->lastMs) || nowMs - v->lastMs > cfg_.maxVerdictAgeMs) return "STALE";
    if (haveSeq_ && (int32_t)(v->firstSeq - lastSeq_) <= 0) return "REUSED_FRAMES";
    if (v->label == Reject) return "REJECTED";
    return 0;
  }

  void consume(const Verdict *v) {
    if (v && v->frames && (!haveSeq_ || (int32_t)(v->lastSeq - lastSeq_) > 0)) {
      lastSeq_ = v->lastSeq; haveSeq_ = true;
    }
  }

  const char *hold(const char *ev, char cmd, const char *reason, uint32_t cmdMs, uint32_t nowMs, const Verdict *v) {
    stopAll();
    state_ = ST_IDLE;
    const char *r = finish(ev, cmd, "HOLD", reason, cmdMs, nowMs, v);
    clearCycle();
    return r;
  }

  const char *finish(const char *ev, char cmd, const char *out, const char *reason,
                     uint32_t cmdMs, uint32_t nowMs, const Verdict *v) {
    lastReason_ = reason;
    if (sink_) {
      char c = ((cmd >= 'a' && cmd <= 'z') || (cmd >= 'A' && cmd <= 'Z')) ? cmd : '-';
      char line[448];
      snprintf(line, sizeof line,
               "EVT {\"ms\":%lu,\"ev\":\"%s\",\"cyc\":%lu,\"cmd\":\"%c\",\"out\":\"%s\",\"reason\":\"%s\","
               "\"state\":\"%s\",\"tool_req\":\"%s\",\"tool_eng\":%d,\"expect\":\"%s\",\"vision\":\"%s\","
               "\"label\":\"%s\",\"frames\":%u,\"step_ms\":%lu,\"act\":\"%s\",\"probe\":\"%s\",\"sim\":%d}",
               (unsigned long)nowMs, ev, (unsigned long)cycle_, c, out, reason, stateName(state_),
               toolName(requested_), engaged_ ? 1 : 0, labelName(expected_),
               v ? visionStatusName(v->status) : "NONE", v ? labelName(v->label) : "-",
               v ? (unsigned)v->frames : 0u, (unsigned long)(uint32_t)(nowMs - cmdMs), actNote_,
               probeStateName(probe_), cfg_.simulated ? 1 : 0);
      sink_->emit(line);
    }
    return out;
  }

  EventSink *sink_;
  ActuatorPort *act_;
  ControllerConfig cfg_;
  State state_;
  Label expected_;
  Tool requested_;
  bool engaged_;
  uint32_t cycle_;
  uint32_t lastStepMs_;
  uint32_t lastSeq_;
  bool haveSeq_;
  const char *actNote_;
  const char *lastReason_;
  ProbeState probe_;
};

}  // namespace ps01
