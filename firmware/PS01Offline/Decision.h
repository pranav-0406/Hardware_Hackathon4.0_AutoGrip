#pragma once
#include <string.h>
#include <math.h>
namespace ps01 {
enum Label { Reject, Rigid, Delicate, Empty, Other };
inline Label parseLabel(const char *s) {
  if (!s) return Reject;
  if (!strcmp(s,"rigid")) return Rigid;
  if (!strcmp(s,"delicate")) return Delicate;
  if (!strcmp(s,"empty")) return Empty;
  if (!strcmp(s,"other")) return Other;
  return Reject;
}
inline Label classify(const char *names[], const float scores[]) {
  unsigned mask=0;
  float best=-1, second=-1;
  Label winner=Reject;
  for (int i=0;i<4;i++) {
    Label label=parseLabel(names[i]);
    float p=scores[i];
    if (!label || !isfinite(p) || p<0 || p>1) return Reject;
    mask |= 1u << label;
    if (p>best) { second=best; best=p; winner=label; }
    else if (p>second) second=p;
  }
  return mask==30 && best>=0.85f && best-second>=0.20f ? winner : Reject;
}
struct Cycle {
  Label expected=Reject;
  bool cleared=false;
  void reset() { expected=Reject; cleared=false; }
  const char *step(char cmd, Label seen) {
    if (cmd=='s' && expected==Reject && (seen==Rigid || seen==Delicate)) {
      expected=seen;
      return seen==Rigid ? "SELECT_A_V_JAW" : "SELECT_B_FLEXIBLE";
    }
    if (cmd=='b' && expected!=Reject && !cleared && seen==Empty) {
      cleared=true;
      return "BASELINE_EMPTY";
    }
    bool match=cmd=='v' && cleared && seen==expected;
    reset();
    return match ? "RELEASE_OBSERVED" : "HOLD";
  }
};
inline int sourcePixel(int i) {
  return ((i/96*5+2)/2)*320+40+(i%96*5+2)/2;
}
}
