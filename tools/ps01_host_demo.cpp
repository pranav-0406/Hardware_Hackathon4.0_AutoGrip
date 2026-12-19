// Deterministic end-to-end PS01 demo on the host. NO camera, NO servos,
// NO Arduino SDK, NO trained model. Classifier scores below are SYNTHETIC and
// every event line carries "sim":1. This is a dry run of the decision logic,
// not physical inference.
//
// Build: g++ -std=c++11 -Wall -Wextra tools/ps01_host_demo.cpp -o tools/ps01_host_demo.exe
// Run:   tools\ps01_host_demo.exe          (exit code 0 when every scenario matches)
#include "../firmware/PS01Controller/Vision.h"
#include "../firmware/PS01Controller/Controller.h"
#include "../firmware/PS01Controller/ServoHal.h"
#include "../firmware/PS01Controller/Probe.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace ps01;

struct StdoutSink : EventSink {
  void emit(const char *line) { printf("  %s\n", line); }
};

// Simulated gripper: accepts requests, never claims engagement.
struct SimActuator : ActuatorPort {
  Result requestTool(Tool t) { printf("  SIM actuator: tool request %s (engagement NOT confirmed)\n", toolName(t)); return ACT_ACCEPTED; }
  void stopAll() { printf("  SIM actuator: stopAll\n"); }
};

static const char *kNames[3] = {"terminal_block", "solder_spool", "empty"};

// Synthetic classifier: fixed scores per scene label.
struct SimCamera {
  uint32_t seq;
  SimCamera() : seq(0) {}
  Verdict look(const char *scene, uint32_t cmdMs, uint32_t nowMs) {
    if (!strcmp(scene, "nomodel")) return makeVerdict(VISION_MODEL_MISSING);
    bool stale = !strcmp(scene, "stale");
    bool mixed = !strcmp(scene, "mixed");
    Label l = stale ? TerminalBlock : mixed ? TerminalBlock : parseLabel(scene);
    FrameResult f[3];
    for (int i = 0; i < 3; i++) {
      Label li = (mixed && i == 1) ? SolderSpool : l;
      float s[3] = {0.02f, 0.02f, 0.02f};
      if (li != Reject) s[li - 1] = 0.96f;
      f[i].seq = ++seq;
      f[i].capturedMs = stale ? cmdMs - 400 + 50 * i : cmdMs + 40 + 160 * i;
      f[i].status = classifyDetailed(kNames, s, &f[i].label);
      printf("  SIM frame seq=%lu ms=%lu %s=%.2f %s=%.2f %s=%.2f -> %s/%s\n",
             (unsigned long)f[i].seq, (unsigned long)f[i].capturedMs, kNames[0], s[0], kNames[1], s[1],
             kNames[2], s[2], classStatusName(f[i].status), labelName(f[i].label));
    }
    return vote(f, 3, cmdMs, nowMs, 5000);
  }
};

struct Scenario { const char *name; const char *script; const char *expectLast; };

// Script tokens: "s:terminal_block" command with a camera scene, "t" plain command,
// "wait:61000" advance the clock (ms) and run the timer.
static const Scenario kScenarios[] = {
  {"terminal_block_cycle", "s:terminal_block t p b:empty v:terminal_block", "RELEASE_OBSERVED"},
  {"solder_spool_cycle", "s:solder_spool t p b:empty v:solder_spool", "RELEASE_OBSERVED"},
  {"model_missing", "s:nomodel", "HOLD"},
  {"source_not_a_tool_class", "s:other", "HOLD"},
  {"stale_frames", "s:stale", "HOLD"},
  {"conflicting_frames", "s:mixed", "HOLD"},
  {"no_pickup_confirmation", "s:terminal_block t b:empty", "HOLD"},
  {"occupied_baseline", "s:terminal_block t p b:terminal_block", "HOLD"},
  {"missed_drop", "s:terminal_block t p b:empty v:empty", "HOLD"},
  {"wrong_class", "s:solder_spool t p b:empty v:terminal_block", "HOLD"},
  {"repeated_verification", "s:terminal_block t p b:empty v:terminal_block v:terminal_block", "HOLD"},
  {"timeout", "s:terminal_block t wait:60001 p", "HOLD"},
  {"estop_then_reset", "s:terminal_block e s:terminal_block r s:terminal_block", "CONFIRMED_TERMINAL_BLOCK"},
};

static bool runScenario(const Scenario &sc) {
  printf("SCENARIO %s  script=\"%s\"  expect_last=%s\n", sc.name, sc.script, sc.expectLast);
  StdoutSink sink;
  SimActuator act;
  SimCamera cam;
  ControllerConfig cfg;
  cfg.simulated = true;
  Controller ctl(&sink, &act, cfg);
  uint32_t t = 10000;
  const char *last = "NONE";
  char buf[160];
  strncpy(buf, sc.script, sizeof buf - 1);
  buf[sizeof buf - 1] = 0;
  for (char *tok = strtok(buf, " "); tok; tok = strtok(0, " ")) {
    if (!strncmp(tok, "wait:", 5)) {
      t += (uint32_t)atol(tok + 5);
      printf("  SIM clock +%s ms\n", tok + 5);
      ctl.tick(t);
      continue;
    }
    char cmd = tok[0];
    const char *scene = tok[1] == ':' ? tok + 2 : 0;
    uint32_t cmdMs = t;
    t += 700;  // simulated capture + inference latency
    if (ctl.wantsVision(cmd)) {
      Verdict v = cam.look(scene ? scene : "other", cmdMs, t);
      last = ctl.command(cmd, cmdMs, t, &v);
    } else {
      last = ctl.command(cmd, cmdMs, t, 0);
    }
  }
  bool ok = !strcmp(last, sc.expectLast);
  printf("RESULT %s %s (last=%s reason=%s)\n\n", sc.name, ok ? "PASS" : "FAIL", last, ctl.lastReason());
  return ok;
}

struct SimPwm : PwmPort {
  bool attach(int axis, int gpio) { printf("  SIM pwm attach axis=%s gpio=%d\n", axisName(axis), gpio); return true; }
  void writeUs(int, uint16_t) {}
  void detach(int) {}
};

static bool runHalDemo() {
  printf("SCENARIO servo_hal_gating (simulated PWM, placeholder numbers, NOT a calibration)\n");
  SimPwm pwm;
  ServoHal hal(&pwm, true);
  HalStatus s1 = hal.enable(0);
  printf("  enable with no gates -> %s\n", halStatusName(s1));
  hal.confirmGate(GATE_CALIBRATION | GATE_POWER | GATE_STARTUP);
  HalStatus s2 = hal.enable(0);
  printf("  enable with GPIO4 conflict unresolved -> %s\n", halStatusName(s2));
  hal.confirmGate(GATE_GPIO4);
  HalStatus s3 = hal.enable(0);
  printf("  enable without calibration -> %s\n", halStatusName(s3));
  bool ok = s1 == HAL_GATES_OPEN && s2 == HAL_GATES_OPEN && s3 == HAL_UNCALIBRATED && !hal.enabled();
  printf("RESULT servo_hal_gating %s\n\n", ok ? "PASS" : "FAIL");

  printf("SCENARIO probe_bounce (simulated GPIO12 samples, polarity unknown)\n");
  ProbeDebouncer d(20, PROBE_POLARITY_UNKNOWN);
  const bool raw[] = {true, true, true, true, true, false, true, false, true, false, false, false, false, false, false};
  int changes = 0;
  for (size_t i = 0; i < sizeof raw / sizeof raw[0]; i++) {
    bool ch = d.update(raw[i], (uint32_t)(i * 5));
    changes += ch;
    if (ch) printf("  t=%lums debounced level=%s state=%s\n", (unsigned long)(i * 5), d.levelHigh() ? "HIGH" : "LOW",
                   probeStateName(d.state()));
  }
  bool pok = changes == 2 && d.state() == PROBE_UNKNOWN;
  printf("RESULT probe_bounce %s (changes=%d, state stays UNKNOWN until polarity is measured)\n\n", pok ? "PASS" : "FAIL", changes);
  return ok && pok;
}

int main() {
  printf("PS01 HOST DEMO: SIMULATED. Synthetic scores, no camera, no servos, no model.\n");
  printf("This is a dry run of the shared decision logic, not physical inference.\n\n");
  int fails = 0;
  for (size_t i = 0; i < sizeof kScenarios / sizeof kScenarios[0]; i++) fails += !runScenario(kScenarios[i]);
  fails += !runHalDemo();
  printf("SUMMARY %d failing scenario(s)\n", fails);
  return fails ? 1 : 0;
}
