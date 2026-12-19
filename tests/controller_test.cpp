// Host regression tests for the shared PS01 controller, vision gates and HAL.
// All scores and frames here are SYNTHETIC host-test inputs, not camera data.
// Build: g++ -std=c++11 -Wall -Wextra tests/controller_test.cpp -o tests/controller_test.exe
#include "../firmware/PS01Controller/Vision.h"
#include "../firmware/PS01Controller/Controller.h"
#include "../firmware/PS01Controller/Probe.h"
#include "../firmware/PS01Controller/ServoHal.h"
#include <stdio.h>
#include <string>
#include <vector>

using namespace ps01;

static int failures = 0, checks = 0;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define CHECK_STR(a, b) do { ++checks; std::string _a = (a), _b = (b); \
  if (_a != _b) { ++failures; printf("FAIL %s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, _a.c_str(), _b.c_str()); } } while (0)

struct RecSink : EventSink {
  std::vector<std::string> lines;
  void emit(const char *l) { lines.push_back(l); }
};

struct RecAct : ActuatorPort {
  Result next; int requests, stops; Tool lastTool;
  RecAct() : next(ACT_DISABLED), requests(0), stops(0), lastTool(TOOL_NONE) {}
  Result requestTool(Tool t) { ++requests; lastTool = t; return next; }
  void stopAll() { ++stops; }
};

static const char *kNames[3] = {"terminal_block", "solder_spool", "empty"};

// Synthetic softmax-like scores with a clear winner (host tests only).
static void scoresFor(Label l, float s[3]) {
  for (int i = 0; i < 3; i++) s[i] = 0.02f;
  if (l != Reject) s[l - 1] = 0.96f;
}

struct SimCam {
  uint32_t seq;
  SimCam() : seq(0) {}
  Verdict see(Label l, uint32_t cmdMs, uint32_t nowMs) {
    FrameResult f[3];
    float s[3];
    scoresFor(l, s);
    for (int i = 0; i < 3; i++) {
      f[i].seq = ++seq;
      f[i].capturedMs = cmdMs + 10 + 50 * i;
      f[i].status = classifyDetailed(kNames, s, &f[i].label);
    }
    return vote(f, 3, cmdMs, nowMs, 5000);
  }
};

static ControllerConfig simConfig() { ControllerConfig c; c.simulated = true; return c; }

struct Rig {
  RecSink sink; RecAct act; SimCam cam; Controller ctl; uint32_t t;
  Rig() : ctl(&sink, &act, simConfig()), t(1000) {}
  const char *run(char c, Label l = Reject) {
    uint32_t cmdMs = t; t += 500;
    if (ctl.wantsVision(c)) { Verdict v = cam.see(l, cmdMs, t); return ctl.command(c, cmdMs, t, &v); }
    return ctl.command(c, cmdMs, t, 0);
  }
  bool lastHas(const char *s) const { return !sink.lines.empty() && sink.lines.back().find(s) != std::string::npos; }
  void toBaseline(Label sel) { run('s', sel); run('t'); run('p'); }
  void toRelease(Label sel) { toBaseline(sel); run('b', Empty); }
};

static void testBothObjects() {
  Rig r;
  CHECK_STR(r.run('s', TerminalBlock), "CONFIRMED_TERMINAL_BLOCK");
  CHECK(r.ctl.requestedTool() == TOOL_PARALLEL_GRIPPER);
  CHECK(!r.ctl.engagementConfirmed());  // a request is not engagement
  CHECK(r.act.requests == 1 && r.act.lastTool == TOOL_PARALLEL_GRIPPER);
  CHECK(r.lastHas("\"act\":\"ACTUATION_DISABLED\""));
  CHECK(r.ctl.state() == ST_TOOL_REQUESTED);
  CHECK_STR(r.run('t'), "TOOL_ENGAGED_OPERATOR");
  CHECK(r.ctl.engagementConfirmed());
  CHECK_STR(r.run('p'), "PICKUP_CONFIRMED_OPERATOR");
  CHECK_STR(r.run('b', Empty), "BASELINE_EMPTY");
  CHECK_STR(r.run('v', TerminalBlock), "RELEASE_OBSERVED");
  CHECK(r.ctl.state() == ST_IDLE && r.ctl.cycle() == 1 && r.ctl.requestedTool() == TOOL_NONE);

  CHECK_STR(r.run('s', SolderSpool), "CONFIRMED_SOLDER_SPOOL");
  CHECK(r.act.lastTool == TOOL_PARALLEL_GRIPPER);
  CHECK_STR(r.run('t'), "TOOL_ENGAGED_OPERATOR");
  CHECK_STR(r.run('p'), "PICKUP_CONFIRMED_OPERATOR");
  CHECK_STR(r.run('b', Empty), "BASELINE_EMPTY");
  CHECK_STR(r.run('v', SolderSpool), "RELEASE_OBSERVED");
  CHECK(r.ctl.cycle() == 2);
}

static void testMissingModelAndCamera() {
  Rig r;
  CHECK(r.ctl.wantsVision('s'));
  Verdict m = makeVerdict(VISION_MODEL_MISSING);
  CHECK_STR(r.ctl.command('s', 10, 20, &m), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "MODEL_MISSING");
  CHECK(r.lastHas("\"vision\":\"MODEL_MISSING\"") && r.lastHas("\"out\":\"HOLD\""));
  CHECK(r.ctl.state() == ST_IDLE && r.act.requests == 0);
  CHECK_STR(r.ctl.command('s', 30, 40, 0), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "NO_VISION");
  Verdict c = makeVerdict(VISION_CAMERA_FAIL);
  CHECK_STR(r.ctl.command('s', 50, 60, &c), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "CAMERA_FAIL");
}

static void testInvalidScores() {
  float s[3]; Label l;
  scoresFor(TerminalBlock, s);
  CHECK(classifyDetailed(kNames, s, &l) == CLASS_OK && l == TerminalBlock);
  const char *alphabetical[] = {"empty", "solder_spool", "terminal_block"};
  CHECK(classifyDetailed(alphabetical, s, &l) == CLASS_OK && l == Empty);
  const char *old[] = {"rigid", "delicate", "empty"};
  CHECK(classifyDetailed(old, s, &l) == CLASS_MALFORMED && l == Reject);
  s[1] = NAN;      CHECK(classifyDetailed(kNames, s, &l) == CLASS_INVALID_SCORE && l == Reject);
  s[1] = INFINITY; CHECK(classifyDetailed(kNames, s, &l) == CLASS_INVALID_SCORE);
  s[1] = -0.01f;   CHECK(classifyDetailed(kNames, s, &l) == CLASS_INVALID_SCORE);
  s[1] = 1.5f;     CHECK(classifyDetailed(kNames, s, &l) == CLASS_INVALID_SCORE);
  scoresFor(TerminalBlock, s);
  const char *dup[3] = {"terminal_block", "terminal_block", "empty"};
  CHECK(classifyDetailed(dup, s, &l) == CLASS_MALFORMED);
  const char *unk[3] = {"terminal_block", "bolt", "empty"};
  CHECK(classifyDetailed(unk, s, &l) == CLASS_MALFORMED);
  const char *nul[3] = {"terminal_block", 0, "empty"};
  CHECK(classifyDetailed(nul, s, &l) == CLASS_MALFORMED);
  CHECK(classifyDetailed(0, s, &l) == CLASS_MALFORMED);
  CHECK(classifyDetailed(kNames, 0, &l) == CLASS_MALFORMED);
  float low[3] = {0.80f, 0.10f, 0.10f};
  CHECK(classifyDetailed(kNames, low, &l) == CLASS_LOW_CONFIDENCE);
  float close[3] = {0.90f, 0.75f, 0.0f};  // not softmax, but must still be rejected
  CHECK(classifyDetailed(kNames, close, &l) == CLASS_AMBIGUOUS);
  float tie[3] = {0.90f, 0.90f, 0.0f};
  CHECK(classifyDetailed(kNames, tie, &l) == CLASS_AMBIGUOUS);

  // One bad frame poisons the whole verdict and the controller holds.
  Rig r;
  FrameResult f[3];
  scoresFor(TerminalBlock, s);
  for (int i = 0; i < 3; i++) { f[i].seq = 100 + i; f[i].capturedMs = 2000 + 10 * i; f[i].status = classifyDetailed(kNames, s, &f[i].label); }
  float bad[3] = {0.96f, NAN, 0.02f};
  f[1].status = classifyDetailed(kNames, bad, &f[1].label);
  Verdict v = vote(f, 3, 1990, 2100, 5000);
  CHECK(v.status == VISION_INVALID_SCORE);
  CHECK_STR(r.ctl.command('s', 1990, 2100, &v), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "INVALID_SCORE");
}

static void makeFrames(FrameResult f[3], Label l, uint32_t seq0, uint32_t t0) {
  float s[3];
  scoresFor(l, s);
  for (int i = 0; i < 3; i++) { f[i].seq = seq0 + i; f[i].capturedMs = t0 + 50 * i; f[i].status = classifyDetailed(kNames, s, &f[i].label); }
}

static void testStaleAndConflictingFrames() {
  FrameResult f[3];
  makeFrames(f, TerminalBlock, 1, 1000);
  CHECK(vote(f, 3, 1000, 1200, 5000).status == VISION_OK);
  CHECK(vote(f, 3, 1001, 1200, 5000).status == VISION_STALE);     // first frame predates the command
  CHECK(vote(f, 3, 1000, 7000, 5000).status == VISION_STALE);     // too old at decision time
  CHECK(vote(f, 3, 1000, 1050, 5000).status == VISION_STALE);     // frame from the "future"
  CHECK(vote(f, 2, 1000, 1200, 5000).status == VISION_TOO_FEW_FRAMES);
  CHECK(vote(0, 3, 1000, 1200, 5000).status == VISION_TOO_FEW_FRAMES);
  makeFrames(f, TerminalBlock, 1, 1000); f[2].seq = f[1].seq;
  CHECK(vote(f, 3, 1000, 1200, 5000).status == VISION_DUPLICATE_FRAME);
  makeFrames(f, TerminalBlock, 1, 1000); f[2].capturedMs = f[1].capturedMs;  // same buffer, new seq
  CHECK(vote(f, 3, 1000, 1200, 5000).status == VISION_DUPLICATE_FRAME);
  makeFrames(f, TerminalBlock, 1, 1000);
  float s[3]; scoresFor(SolderSpool, s);
  f[1].status = classifyDetailed(kNames, s, &f[1].label);
  CHECK(vote(f, 3, 1000, 1200, 5000).status == VISION_DISAGREE);
  // 32-bit millisecond wraparound.
  makeFrames(f, Empty, 7, 0xFFFFFFF0u);
  CHECK(vote(f, 3, 0xFFFFFFE0u, 0x00000100u, 5000).status == VISION_OK);

  // A verdict claiming OK but built from frames older than the command.
  Rig r;
  Verdict v = makeVerdict(VISION_OK);
  v.label = TerminalBlock; v.frames = 3; v.firstSeq = 1; v.lastSeq = 3; v.firstMs = 900; v.lastMs = 1000;
  CHECK_STR(r.ctl.command('s', 950, 1100, &v), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "STALE");
  Verdict d = makeVerdict(VISION_DISAGREE);
  CHECK_STR(r.ctl.command('s', 2000, 2100, &d), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "DISAGREE");
}

static void testNoPickupConfirmation() {
  Rig r;
  r.run('s', TerminalBlock); r.run('t');
  CHECK(!r.ctl.wantsVision('b'));  // camera is not even run for an out-of-order step
  int stops = r.act.stops;
  CHECK_STR(r.run('b', Empty), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "WRONG_SEQUENCE");
  CHECK(r.ctl.state() == ST_IDLE && r.act.stops == stops + 1);
  r.run('s', TerminalBlock);
  CHECK_STR(r.run('p'), "HOLD");  // pickup before tool engagement
  CHECK_STR(r.ctl.lastReason(), "WRONG_SEQUENCE");
}

static void testOccupiedBaseline() {
  Rig r;
  r.toBaseline(TerminalBlock);
  CHECK_STR(r.run('b', TerminalBlock), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "DEST_OCCUPIED");
  r.toBaseline(SolderSpool);
  CHECK_STR(r.run('b', SolderSpool), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "DEST_OCCUPIED");
}

static void testMissedDropAndWrongClass() {
  Rig r;
  r.toRelease(TerminalBlock);
  CHECK_STR(r.run('v', Empty), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "MISSED_DROP");
  r.toRelease(TerminalBlock);
  CHECK_STR(r.run('v', SolderSpool), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "WRONG_CLASS");
  r.toRelease(SolderSpool);
  CHECK_STR(r.run('v', TerminalBlock), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "WRONG_CLASS");
}

static void testRepeatedVerification() {
  Rig r;
  r.toRelease(TerminalBlock);
  CHECK_STR(r.run('v', TerminalBlock), "RELEASE_OBSERVED");
  CHECK(!r.ctl.wantsVision('v'));
  CHECK_STR(r.run('v', TerminalBlock), "HOLD");  // earlier success is never reused
  CHECK_STR(r.ctl.lastReason(), "WRONG_SEQUENCE");

  // Replaying already-consumed frames with fresh timestamps is rejected.
  Rig q;
  q.toBaseline(TerminalBlock);
  uint32_t cmdMs = q.t; q.t += 500;
  Verdict vb = q.cam.see(Empty, cmdMs, q.t);
  CHECK_STR(q.ctl.command('b', cmdMs, q.t, &vb), "BASELINE_EMPTY");
  Verdict replay = vb;
  replay.label = TerminalBlock; replay.firstMs = q.t + 10; replay.lastMs = q.t + 110;
  CHECK_STR(q.ctl.command('v', q.t, q.t + 200, &replay), "HOLD");
  CHECK_STR(q.ctl.lastReason(), "REUSED_FRAMES");
}

static void testTimeout() {
  Rig r;
  r.run('s', TerminalBlock);                 // decision at t=1500
  r.ctl.tick(1500 + 60000);
  CHECK(r.ctl.state() == ST_TOOL_REQUESTED);
  size_t n = r.sink.lines.size();
  r.ctl.tick(1500 + 60001);
  CHECK(r.ctl.state() == ST_IDLE);
  CHECK_STR(r.ctl.lastReason(), "TIMEOUT");
  CHECK(r.sink.lines.size() == n + 1 && r.lastHas("\"ev\":\"TIMER\""));
  r.ctl.tick(1500 + 90000);          // fires once only
  CHECK(r.sink.lines.size() == n + 1);

  Rig q;
  q.run('s', TerminalBlock);                 // decision at 1500
  q.t = 1500 + 60000;
  CHECK_STR(q.run('t'), "TOOL_ENGAGED_OPERATOR");  // exactly at the limit is allowed
  q.t += 60001;
  CHECK_STR(q.run('p'), "HOLD");
  CHECK_STR(q.ctl.lastReason(), "TIMEOUT");
}

static void testResetAndEstop() {
  Rig r;
  r.run('s', TerminalBlock); r.run('t');
  CHECK_STR(r.run('r'), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "RESET");
  CHECK(r.ctl.state() == ST_IDLE && !r.ctl.engagementConfirmed() && r.ctl.requestedTool() == TOOL_NONE);
  r.run('s', SolderSpool);
  int stops = r.act.stops;
  CHECK_STR(r.run('e'), "HOLD");
  CHECK(r.ctl.state() == ST_FAULT && r.act.stops == stops + 1);
  CHECK(!r.ctl.wantsVision('s'));
  CHECK_STR(r.run('s', TerminalBlock), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "FAULT_LATCHED");
  CHECK_STR(r.run('r'), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "FAULT_CLEARED");
  CHECK(r.ctl.state() == ST_IDLE);
  CHECK_STR(r.run('s', TerminalBlock), "CONFIRMED_TERMINAL_BLOCK");
  CHECK_STR(r.run('x'), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "UNKNOWN_COMMAND");
}

static void testActuatorResults() {
  Rig r;
  r.act.next = ActuatorPort::ACT_FAULT;
  CHECK_STR(r.run('s', TerminalBlock), "HOLD");
  CHECK_STR(r.ctl.lastReason(), "ACTUATOR_FAULT");
  r.act.next = ActuatorPort::ACT_ACCEPTED;
  CHECK_STR(r.run('s', TerminalBlock), "CONFIRMED_TERMINAL_BLOCK");
  CHECK(r.lastHas("\"act\":\"TOOL_REQUEST_SENT\"") && !r.ctl.engagementConfirmed());
  CHECK(r.ctl.state() == ST_TOOL_REQUESTED);
}

static void testEventFormat() {
  Rig r;
  r.toRelease(TerminalBlock);
  r.run('v', TerminalBlock);
  for (size_t i = 0; i < r.sink.lines.size(); i++) {
    const std::string &l = r.sink.lines[i];
    CHECK(l.compare(0, 5, "EVT {") == 0 && l[l.size() - 1] == '}');
    CHECK(l.find("\"sim\":1") != std::string::npos);
    CHECK(l.find("\"ms\":") != std::string::npos && l.find("\"step_ms\":") != std::string::npos);
  }
}

struct SimPwm : PwmPort {
  int attaches, detaches, writes; int gpio[kAxisCount]; uint16_t lastUs[kAxisCount];
  SimPwm() : attaches(0), detaches(0), writes(0) { for (int a = 0; a < kAxisCount; a++) { gpio[a] = -1; lastUs[a] = 0; } }
  bool attach(int axis, int g) { ++attaches; gpio[axis] = g; return true; }
  void writeUs(int axis, uint16_t us) { ++writes; lastUs[axis] = us; }
  void detach(int) { ++detaches; }
};

// Placeholder numbers for host simulation ONLY. Not a calibration.
static AxisCal simOnlyCal() {
  AxisCal c; c.valid = true; c.minUs = 1000; c.maxUs = 2000; c.startUs = 1500; c.maxUsPerS = 1000;
  return c;
}

static void testServoHal() {
  SimPwm pwm;
  ServoHal off(&pwm, false);
  off.confirmGate(GATE_ALL);
  for (int a = 0; a < kAxisCount; a++) off.setCalibration(a, simOnlyCal());
  CHECK(off.enable(0) == HAL_COMPILED_OUT && pwm.attaches == 0 && pwm.writes == 0);

  ServoHal hal(&pwm, true);
  CHECK(!hal.enabled());
  CHECK(hal.moveTo(AX_BASE, 1500) == HAL_NOT_ENABLED);
  CHECK(hal.enable(0) == HAL_GATES_OPEN);
  hal.confirmGate(GATE_CALIBRATION | GATE_POWER | GATE_STARTUP);
  CHECK(hal.enable(0) == HAL_GATES_OPEN);  // GPIO4 conflict still open
  hal.confirmGate(GATE_GPIO4);
  CHECK(hal.enable(0) == HAL_UNCALIBRATED);
  AxisCal bad = simOnlyCal(); bad.valid = false;      CHECK(hal.setCalibration(0, bad) == HAL_BAD_CAL);
  bad = simOnlyCal(); bad.minUs = 2000;               CHECK(hal.setCalibration(0, bad) == HAL_BAD_CAL);
  bad = simOnlyCal(); bad.startUs = 2100;             CHECK(hal.setCalibration(0, bad) == HAL_BAD_CAL);
  bad = simOnlyCal(); bad.maxUsPerS = 0;              CHECK(hal.setCalibration(0, bad) == HAL_BAD_CAL);
  bad = simOnlyCal(); bad.minUs = 400;                CHECK(hal.setCalibration(0, bad) == HAL_BAD_CAL);
  CHECK(hal.setCalibration(7, simOnlyCal()) == HAL_BAD_AXIS);
  for (int a = 0; a < kAxisCount - 1; a++) CHECK(hal.setCalibration(a, simOnlyCal()) == HAL_OK);
  CHECK(hal.enable(0) == HAL_UNCALIBRATED);  // tool axis still missing
  CHECK(pwm.attaches == 0 && pwm.writes == 0);
  CHECK(hal.setCalibration(AX_TOOL, simOnlyCal()) == HAL_OK);
  CHECK(hal.enable(1000) == HAL_OK && hal.enabled());
  CHECK(pwm.attaches == 5 && pwm.gpio[AX_BASE] == 13 && pwm.gpio[AX_SHOULDER] == 14 &&
        pwm.gpio[AX_ELBOW] == 15 && pwm.gpio[AX_WRIST] == 2 && pwm.gpio[AX_TOOL] == 4);
  CHECK(pwm.lastUs[AX_TOOL] == 1500);
  CHECK(hal.setCalibration(0, simOnlyCal()) == HAL_BUSY);
  CHECK(hal.moveTo(AX_BASE, 2100) == HAL_OUT_OF_RANGE);
  CHECK(hal.moveTo(AX_BASE, 999) == HAL_OUT_OF_RANGE);
  int w = pwm.writes;
  CHECK(hal.moveTo(AX_BASE, 1600) == HAL_OK);
  CHECK(pwm.writes == w && hal.moving(AX_BASE));      // non-blocking: no output yet
  hal.update(1050);
  CHECK(hal.positionUs(AX_BASE) == 1550 && hal.moving(AX_BASE));
  hal.update(1200);
  CHECK(hal.positionUs(AX_BASE) == 1600 && !hal.moving(AX_BASE));
  CHECK(hal.moveTo(AX_BASE, 1000) == HAL_OK);
  hal.update(1300);
  hal.cancelMotion();
  uint16_t held = hal.positionUs(AX_BASE);
  hal.update(1500);
  CHECK(hal.positionUs(AX_BASE) == held && held == 1550);  // 100 ms gap clamped to 50 ms of slew

  hal.emergencyStop();
  CHECK(!hal.enabled() && hal.estopLatched() && pwm.detaches >= 5);
  CHECK(hal.moveTo(AX_BASE, 1500) == HAL_ESTOP_LATCHED);
  CHECK(hal.enable(2000) == HAL_ESTOP_LATCHED);
  CHECK(hal.clearEstop() == HAL_OK);
  CHECK(!hal.enabled());  // clearing the latch never re-enables by itself
  CHECK(hal.enable(2000) == HAL_OK);
  hal.disable();
  CHECK(!hal.enabled());
}

static void testProbeBounce() {
  ProbeDebouncer d(20, PROBE_ACTIVE_LOW);
  int changes = 0;
  CHECK(d.state() == PROBE_UNKNOWN);
  // Released (high) and stable.
  for (uint32_t t = 0; t <= 30; t += 5) changes += d.update(true, t);
  CHECK(changes == 1 && d.state() == PROBE_RELEASED);
  // Contact bounce shorter than the debounce window.
  const bool bounce[] = {false, true, false, true, false, true, false};
  uint32_t t = 31;
  for (size_t i = 0; i < sizeof bounce / sizeof bounce[0]; i++, t += 2) changes += d.update(bounce[i], t);
  CHECK(changes == 1 && d.state() == PROBE_RELEASED);
  // Settles low.
  for (; t <= 80; t += 5) changes += d.update(false, t);
  CHECK(changes == 2 && d.state() == PROBE_PRESSED);

  ProbeDebouncer u(20, PROBE_POLARITY_UNKNOWN);
  for (uint32_t k = 0; k <= 40; k += 5) u.update(false, k);
  CHECK(u.levelKnown() && !u.levelHigh() && u.state() == PROBE_UNKNOWN);
}

static void testHalStallClampAndProbeReport() {
  SimPwm pwm;
  ServoHal hal(&pwm, true);
  hal.confirmGate(GATE_ALL);
  for (int a = 0; a < kAxisCount; a++) hal.setCalibration(a, simOnlyCal());
  CHECK(hal.enable(0) == HAL_OK && !hal.anyMoving());
  hal.moveTo(AX_ELBOW, 2000);
  CHECK(hal.anyMoving());
  hal.update(5000);  // 5 s loop stall: commanded motion is clamped to kMaxStepDtMs of slew
  CHECK(hal.positionUs(AX_ELBOW) == 1500 + (uint16_t)(1000 * kMaxStepDtMs / 1000));

  Rig r;
  r.ctl.setProbe(PROBE_PRESSED);
  r.run('s', TerminalBlock);
  CHECK(r.lastHas("\"probe\":\"PRESSED\""));
  Rig q;
  q.run('s', TerminalBlock);
  CHECK(q.lastHas("\"probe\":\"UNKNOWN\""));  // default: nothing assumed about the switch
}

static void testCropMatchesNearest() {
  // PIL NEAREST picks floor((x + 0.5) * 2.5) for a 240 -> 96 resize.
  for (int i = 0; i < 9216; i++) {
    int x = i % 96, y = i / 96;
    int sx = (int)floor((x + 0.5) * 2.5), sy = (int)floor((y + 0.5) * 2.5);
    int idx = sourcePixel(i);
    if (idx != (kCropY0 + sy) * kSrcWidth + kCropX0 + sx) { CHECK(false); return; }
    if (idx % kSrcWidth < kCropX0 || idx % kSrcWidth >= kCropX0 + kCropSize) { CHECK(false); return; }
  }
  CHECK(true);
}

int main() {
  printf("SIMULATED host tests: synthetic scores, no camera, no servos.\n");
  testBothObjects();
  testMissingModelAndCamera();
  testInvalidScores();
  testStaleAndConflictingFrames();
  testNoPickupConfirmation();
  testOccupiedBaseline();
  testMissedDropAndWrongClass();
  testRepeatedVerification();
  testTimeout();
  testResetAndEstop();
  testActuatorResults();
  testEventFormat();
  testServoHal();
  testProbeBounce();
  testHalStallClampAndProbeReport();
  testCropMatchesNearest();
  printf("%d checks, %d failures\n", checks, failures);
  return failures ? 1 : 0;
}
