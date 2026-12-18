// Parity between the frozen operator build (firmware/PS01Offline/Decision.h) and the
// PS01Controller core. The controller, configured without the extra t/p checkpoints
// and timeout, must answer exactly like the legacy Cycle for every short command
// sequence, and the classifier gate must agree on a dense grid of score vectors.
// Synthetic inputs only. Build: g++ -std=c++11 -Wall -Wextra tests/legacy_parity_test.cpp
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
namespace legacy {
#include "../firmware/PS01Offline/Decision.h"
}
#include "../firmware/PS01Controller/Vision.h"
#include "../firmware/PS01Controller/Controller.h"

static int fails = 0;
static const char *kNames[4] = {"rigid", "delicate", "empty", "other"};

static void checkClassifier() {
  const float v[] = {-0.1f, 0.0f, 0.05f, 0.1f, 0.5f, 0.64f, 0.65f, 0.66f, 0.8f, 0.84f, 0.85f, 0.86f, 0.9f, 0.96f, 1.0f, 1.1f, NAN, INFINITY};
  const int n = sizeof v / sizeof v[0];
  long cases = 0;
  for (int a = 0; a < n; a++) for (int b = 0; b < n; b++) for (int c = 0; c < n; c++) for (int d = 0; d < n; d++) {
    float s[4] = {v[a], v[b], v[c], v[d]};
    int oldL = (int)legacy::ps01::classify(kNames, s);
    int newL = (int)ps01::classify(kNames, s);
    ++cases;
    if (oldL != newL) { if (fails++ < 5) printf("classifier mismatch %g %g %g %g old=%d new=%d\n", v[a], v[b], v[c], v[d], oldL, newL); }
  }
  printf("classifier parity: %ld score vectors\n", cases);
}

static void checkPixels() {
  for (int i = 0; i < 9216; i++)
    if (legacy::ps01::sourcePixel(i) != ps01::sourcePixel(i)) { ++fails; printf("pixel mismatch %d\n", i); return; }
  printf("crop map parity: 9216 samples\n");
}

static const char kCmds[4] = {'s', 'b', 'v', 'r'};

static void checkSequences() {
  const int L = 5, per = 4 * 5;  // 4 commands x 5 label observations
  long total = 1;
  for (int i = 0; i < L; i++) total *= per;
  long checked = 0;
  for (long code = 0; code < total; code++) {
    legacy::ps01::Cycle old;
    ps01::ControllerConfig cfg;
    cfg.requireEngagement = false; cfg.requirePickup = false; cfg.stepTimeoutMs = 0;
    ps01::Controller ctl(0, 0, cfg);
    uint32_t t = 1000, seq = 0;
    long x = code;
    for (int step = 0; step < L; step++, x /= per) {
      char cmd = kCmds[(x % per) / 5];
      int lab = (int)(x % 5);
      const char *oldOut = old.step(cmd, (legacy::ps01::Label)lab);
      uint32_t cmdMs = t; t += 100;
      const char *newOut;
      if (ctl.wantsVision(cmd)) {
        ps01::Verdict v = ps01::makeVerdict(lab == 0 ? ps01::VISION_REJECTED : ps01::VISION_OK);
        v.label = (ps01::Label)lab; v.frames = 3; v.firstSeq = seq + 1; v.lastSeq = seq + 3; seq += 3;
        v.firstMs = cmdMs + 10; v.lastMs = cmdMs + 60;
        newOut = ctl.command(cmd, cmdMs, t, &v);
      } else {
        newOut = ctl.command(cmd, cmdMs, t, 0);
      }
      ++checked;
      if (strcmp(oldOut, newOut)) {
        if (fails++ < 5) printf("sequence mismatch code=%ld step=%d cmd=%c label=%d old=%s new=%s\n", code, step, cmd, lab, oldOut, newOut);
        break;
      }
    }
  }
  printf("controller parity: %ld sequences x up to %d steps, %ld steps compared\n", total, L, checked);
}

int main() {
  checkClassifier();
  checkPixels();
  checkSequences();
  printf("%d mismatches\n", fails);
  return fails ? 1 : 0;
}
