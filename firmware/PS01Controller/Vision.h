#pragma once
// Portable PS01 vision-decision logic (labels, classifier gates, frame voting, crop map).
// Mirrors firmware/PS01Offline/Decision.h (frozen operator build); tests/test_shared_constants.py and
// tests/legacy_parity_test.cpp fail if the two ever disagree. No Arduino or ESP-IDF dependency.
#include <string.h>
#include <math.h>
#include <stdint.h>

namespace ps01 {

enum Label { Reject, Rigid, Delicate, Empty, Other };

// Provisional gates from the project plan. Validate on held-out data.
static const float kMinConfidence = 0.85f;
static const float kMinLead = 0.20f;
static const int kLabelCount = 4;
static const int kAgreeFrames = 3;

// Centre crop x=40..279, y=0..239 of QVGA, nearest-neighbour to 96x96 RGB.
// Must match BOX and crop96() in tools/PrepareImages.py
// (tests/test_shared_constants.py checks this).
static const int kSrcWidth = 320;
static const int kSrcHeight = 240;
static const int kCropX0 = 40;
static const int kCropY0 = 0;
static const int kCropSize = 240;
static const int kModelSide = 96;
static_assert(kCropSize * 2 == kModelSide * 5, "sourcePixel assumes a 2.5x downscale");
static_assert(kCropX0 + kCropSize <= kSrcWidth && kCropY0 + kCropSize <= kSrcHeight, "crop outside frame");

inline Label parseLabel(const char *s) {
  if (!s) return Reject;
  if (!strcmp(s,"rigid")) return Rigid;
  if (!strcmp(s,"delicate")) return Delicate;
  if (!strcmp(s,"empty")) return Empty;
  if (!strcmp(s,"other")) return Other;
  return Reject;
}

inline const char *labelName(Label l) {
  switch (l) {
    case Rigid: return "rigid";
    case Delicate: return "delicate";
    case Empty: return "empty";
    case Other: return "other";
    default: return "reject";
  }
}

enum ClassStatus { CLASS_OK, CLASS_MALFORMED, CLASS_INVALID_SCORE, CLASS_LOW_CONFIDENCE, CLASS_AMBIGUOUS };

inline const char *classStatusName(ClassStatus c) {
  switch (c) {
    case CLASS_OK: return "OK";
    case CLASS_MALFORMED: return "MALFORMED";
    case CLASS_INVALID_SCORE: return "INVALID_SCORE";
    case CLASS_LOW_CONFIDENCE: return "LOW_CONFIDENCE";
    default: return "AMBIGUOUS";
  }
}

// One classifier output. Requires each of the four labels exactly once,
// every score finite and in [0,1], top score >= kMinConfidence and a lead of
// at least kMinLead over the runner-up. Anything else is not a decision.
inline ClassStatus classifyDetailed(const char *const names[], const float scores[], Label *out) {
  if (out) *out = Reject;
  if (!names || !scores) return CLASS_MALFORMED;
  unsigned mask = 0;
  float best = -1, second = -1;
  Label winner = Reject;
  bool badScore = false;
  for (int i = 0; i < kLabelCount; i++) {
    Label label = parseLabel(names[i]);
    if (label == Reject || (mask & (1u << label))) return CLASS_MALFORMED;
    mask |= 1u << label;
    float p = scores[i];
    if (!isfinite(p) || p < 0 || p > 1) { badScore = true; continue; }
    if (p > best) { second = best; best = p; winner = label; }
    else if (p > second) second = p;
  }
  if (mask != 30u) return CLASS_MALFORMED;
  if (badScore) return CLASS_INVALID_SCORE;
  if (best < kMinConfidence) return CLASS_LOW_CONFIDENCE;
  if (best - second < kMinLead) return CLASS_AMBIGUOUS;
  if (out) *out = winner;
  return CLASS_OK;
}

// Original API, kept for compatibility. Reject means "no decision".
inline Label classify(const char *names[], const float scores[]) {
  Label l = Reject;
  return classifyDetailed(names, scores, &l) == CLASS_OK ? l : Reject;
}

// Index into the 320x240 source for model pixel i (0..9215).
// Same pixel centres as PIL NEAREST in tools/PrepareImages.py.
inline int sourcePixel(int i) {
  return ((i/96*5+2)/2)*320+40+(i%96*5+2)/2;
}

enum VisionStatus {
  VISION_OK, VISION_NOT_RUN, VISION_MODEL_MISSING, VISION_CAMERA_FAIL, VISION_DECODE_FAIL,
  VISION_INFERENCE_FAIL, VISION_TOO_FEW_FRAMES, VISION_STALE, VISION_DUPLICATE_FRAME,
  VISION_MALFORMED, VISION_INVALID_SCORE, VISION_LOW_CONFIDENCE, VISION_AMBIGUOUS,
  VISION_DISAGREE, VISION_REJECTED
};

inline const char *visionStatusName(VisionStatus s) {
  switch (s) {
    case VISION_OK: return "OK";
    case VISION_NOT_RUN: return "NOT_RUN";
    case VISION_MODEL_MISSING: return "MODEL_MISSING";
    case VISION_CAMERA_FAIL: return "CAMERA_FAIL";
    case VISION_DECODE_FAIL: return "DECODE_FAIL";
    case VISION_INFERENCE_FAIL: return "INFERENCE_FAIL";
    case VISION_TOO_FEW_FRAMES: return "TOO_FEW_FRAMES";
    case VISION_STALE: return "STALE";
    case VISION_DUPLICATE_FRAME: return "DUPLICATE_FRAME";
    case VISION_MALFORMED: return "MALFORMED";
    case VISION_INVALID_SCORE: return "INVALID_SCORE";
    case VISION_LOW_CONFIDENCE: return "LOW_CONFIDENCE";
    case VISION_AMBIGUOUS: return "AMBIGUOUS";
    case VISION_DISAGREE: return "DISAGREE";
    default: return "REJECTED";
  }
}

inline VisionStatus fromClassStatus(ClassStatus c) {
  switch (c) {
    case CLASS_OK: return VISION_OK;
    case CLASS_MALFORMED: return VISION_MALFORMED;
    case CLASS_INVALID_SCORE: return VISION_INVALID_SCORE;
    case CLASS_LOW_CONFIDENCE: return VISION_LOW_CONFIDENCE;
    default: return VISION_AMBIGUOUS;
  }
}

// One classified camera frame. seq is assigned by the capture code and must
// increase for every frame taken; capturedMs is the driver timestamp on the
// same clock as the controller (millis() on the board).
struct FrameResult {
  uint32_t seq;
  uint32_t capturedMs;
  ClassStatus status;
  Label label;
};

struct Verdict {
  VisionStatus status;
  Label label;
  uint8_t frames;
  uint32_t firstSeq, lastSeq;
  uint32_t firstMs, lastMs;
};

inline Verdict makeVerdict(VisionStatus s) {
  Verdict v;
  v.status = s; v.label = Reject; v.frames = 0;
  v.firstSeq = v.lastSeq = 0; v.firstMs = v.lastMs = 0;
  return v;
}

// Wrap-safe "t is at or after ref" for a 32-bit millisecond clock.
inline bool notBefore(uint32_t t, uint32_t ref) { return (int32_t)(t - ref) >= 0; }

// Combine frames into one verdict. Every frame must be newer than the request,
// distinct (increasing seq and timestamp), younger than maxAgeMs, individually
// confident, and all must agree on the same label.
inline Verdict vote(const FrameResult *f, int n, uint32_t requestMs, uint32_t nowMs, uint32_t maxAgeMs) {
  if (!f || n < kAgreeFrames) return makeVerdict(VISION_TOO_FEW_FRAMES);
  Verdict v = makeVerdict(VISION_OK);
  v.frames = (uint8_t)(n > 255 ? 255 : n);
  v.firstSeq = f[0].seq; v.lastSeq = f[n-1].seq;
  v.firstMs = f[0].capturedMs; v.lastMs = f[n-1].capturedMs;
  for (int i = 1; i < n; i++)
    if ((int32_t)(f[i].seq - f[i-1].seq) <= 0 || (int32_t)(f[i].capturedMs - f[i-1].capturedMs) <= 0) {
      v.status = VISION_DUPLICATE_FRAME; return v;
    }
  for (int i = 0; i < n; i++)
    if (!notBefore(f[i].capturedMs, requestMs) || !notBefore(nowMs, f[i].capturedMs) ||
        nowMs - f[i].capturedMs > maxAgeMs) {
      v.status = VISION_STALE; return v;
    }
  for (int i = 0; i < n; i++)
    if (f[i].status != CLASS_OK || f[i].label == Reject) {
      v.status = f[i].status != CLASS_OK ? fromClassStatus(f[i].status) : VISION_REJECTED; return v;
    }
  for (int i = 1; i < n; i++)
    if (f[i].label != f[0].label) { v.status = VISION_DISAGREE; return v; }
  v.label = f[0].label;
  return v;
}

}  // namespace ps01
