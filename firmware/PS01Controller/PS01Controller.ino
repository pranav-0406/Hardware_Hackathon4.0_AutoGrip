// PS01Controller: offline controller build. No networking and no motor output.
// Camera frames -> Edge Impulse classifier -> shared ps01::Controller.
// Without a real Edge Impulse export every vision step reports MODEL_MISSING
// and HOLD. Nothing here fabricates scores; synthetic scores exist only in
// host tests and the host demo.
#include <Arduino.h>
#include "esp_camera.h"
#include "img_converters.h"
#include "Vision.h"
#include "Controller.h"
#include "ServoHal.h"   // compiled for checking only; no outputs are driven here
#include "Probe.h"
#include "Calibration.h"

// ---- Model -------------------------------------------------------------
// Selected in ModelConfig.h. Default is the no-model path.
#include "ModelConfig.h"
#if PS01_HAVE_MODEL
#ifndef PS01_MODEL_HEADER
#error "PS01_HAVE_MODEL=1 needs PS01_MODEL_HEADER (see ModelConfig.h)"
#endif
#include PS01_MODEL_HEADER
#endif

#if PS01_HAVE_MODEL
static_assert(EI_CLASSIFIER_INPUT_WIDTH==96 && EI_CLASSIFIER_INPUT_HEIGHT==96 &&
              EI_CLASSIFIER_LABEL_COUNT==4 && EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE==9216,
              "Use a 96x96 RGB image classifier with four labels");
#endif

// ---- Actuation gate ----------------------------------------------------
#ifndef PS01_ENABLE_ACTUATION
#define PS01_ENABLE_ACTUATION 0
#endif
#if PS01_ENABLE_ACTUATION
#error "Actuation is gated: resolve calibration, power, startup/strap behaviour and GPIO4 sharing first (see HANDOFF.md). LedcPwm.h is the untested adapter to wire in."
#endif

static constexpr bool swapRedBlue=false;      // Verify with a red card on your camera driver.
static constexpr size_t bytesPerFrame=320*240*3;
static constexpr uint32_t kFrameGapMs=150;    // provisional spacing between the agreeing frames
static constexpr uint32_t kMaxFrameAgeMs=5000;// provisional freshness cap at decision time

static uint8_t *pixels;
static bool cameraReady;

struct SerialSink : ps01::EventSink {
  void emit(const char *line) override { Serial.println(line); }
};

// No motor control in this build. Tool requests are reported, never driven.
struct DisabledActuator : ps01::ActuatorPort {
  Result requestTool(ps01::Tool) override { return ACT_DISABLED; }
  void stopAll() override {}
};

static ps01::ProbeDebouncer probe(20, ps01::PROBE_POLARITY_UNKNOWN);  // 20 ms and polarity are unvalidated

static SerialSink sink;
static DisabledActuator actuator;
static ps01::ControllerConfig makeConfig() {
  ps01::ControllerConfig c;
  c.maxVerdictAgeMs = kMaxFrameAgeMs;
  return c;
}
static ps01::Controller controller(&sink, &actuator, makeConfig());

static bool initCamera() {
  if (!psramFound()) return false;
  camera_config_t c={};
  c.pin_pwdn=32; c.pin_reset=-1; c.pin_xclk=0;
  c.pin_sccb_sda=26; c.pin_sccb_scl=27;
  c.pin_d0=5; c.pin_d1=18; c.pin_d2=19; c.pin_d3=21;
  c.pin_d4=36; c.pin_d5=39; c.pin_d6=34; c.pin_d7=35;
  c.pin_vsync=25; c.pin_href=23; c.pin_pclk=22;
  c.ledc_timer=LEDC_TIMER_0; c.ledc_channel=LEDC_CHANNEL_0;
  c.xclk_freq_hz=20000000; c.pixel_format=PIXFORMAT_JPEG;
  c.frame_size=FRAMESIZE_QVGA; c.jpeg_quality=10;
  c.fb_location=CAMERA_FB_IN_PSRAM; c.fb_count=1;
  c.grab_mode=CAMERA_GRAB_WHEN_EMPTY;
  if (esp_camera_init(&c)!=ESP_OK) return false;
  sensor_t *s=esp_camera_sensor_get();
  if (!s || s->id.PID!=OV3660_PID || s->set_vflip(s,1) ||
      s->set_brightness(s,1) || s->set_saturation(s,-2)) return false;
  pixels=(uint8_t*)ps_malloc(bytesPerFrame);  // allocated once, never freed
  return pixels!=nullptr;
}

#if PS01_HAVE_MODEL
static uint32_t frameSeq;  // increases for every captured frame; never reused

static int readPixels(size_t offset, size_t length, float *out) {
  if (offset>9216 || length>9216-offset) return -1;
  while (length--) {
    const uint8_t *p=pixels+3*ps01::sourcePixel(offset++);
    *out++=(p[swapRedBlue ? 2 : 0]<<16)|(p[1]<<8)|p[swapRedBlue ? 0 : 2];
  }
  return 0;
}

// Driver timestamp on the esp_timer clock, comparable with millis().
// If the driver leaves it at 0 the controller rejects the verdict as STALE.
static uint32_t frameMs(const camera_fb_t *fb) {
  return (uint32_t)fb->timestamp.tv_sec*1000UL + (uint32_t)(fb->timestamp.tv_usec/1000);
}

static ps01::VisionStatus captureFrame(ps01::FrameResult &out) {
  camera_fb_t *fb=esp_camera_fb_get();
  if (!fb) return ps01::VISION_CAMERA_FAIL;
  out.seq=++frameSeq;
  out.capturedMs=frameMs(fb);
  bool ok=fb->width==320 && fb->height==240 && fb->format==PIXFORMAT_JPEG && fb->len>0 &&
          fmt2rgb888_bounded(fb->buf,fb->len,fb->format,pixels,bytesPerFrame);
  esp_camera_fb_return(fb);  // returned exactly once, before inference
  if (!ok) return ps01::VISION_DECODE_FAIL;

  signal_t signal={};
  signal.total_length=9216;
  signal.get_data=readPixels;
  ei_impulse_result_t result={};
  if (run_classifier(&signal,&result,false)!=EI_IMPULSE_OK) return ps01::VISION_INFERENCE_FAIL;
  const char *names[4];
  float scores[4];
  for (int i=0;i<4;i++) {
    names[i]=result.classification[i].label;
    scores[i]=result.classification[i].value;
  }
  out.status=ps01::classifyDetailed(names,scores,&out.label);
  float center;
  readPixels(48*96+48,1,&center);
  Serial.printf("DIAG {\"seq\":%lu,\"frame_ms\":%lu,\"%s\":%.3f,\"%s\":%.3f,\"%s\":%.3f,\"%s\":%.3f,"
                "\"class\":\"%s\",\"label\":\"%s\",\"rgb\":\"%06X\",\"dsp_ms\":%lu,\"nn_ms\":%lu,"
                "\"heap\":%u,\"psram\":%u,\"sim\":0}\n",
      (unsigned long)out.seq,(unsigned long)out.capturedMs,
      names[0],scores[0],names[1],scores[1],names[2],scores[2],names[3],scores[3],
      ps01::classStatusName(out.status),ps01::labelName(out.label),unsigned(center),
      (unsigned long)result.timing.dsp,(unsigned long)result.timing.classification,
      (unsigned)ESP.getFreeHeap(),(unsigned)ESP.getFreePsram());
  return ps01::VISION_OK;
}
#endif

static ps01::Verdict observe(uint32_t cmdMs) {
#if !PS01_HAVE_MODEL
  (void)cmdMs;
  return ps01::makeVerdict(ps01::VISION_MODEL_MISSING);
#else
  if (!cameraReady) return ps01::makeVerdict(ps01::VISION_CAMERA_FAIL);
  // Flush buffered frames taken before the operator moved the object.
  for (int i=0;i<2;i++) {
    camera_fb_t *old=esp_camera_fb_get();
    if (!old) return ps01::makeVerdict(ps01::VISION_CAMERA_FAIL);
    esp_camera_fb_return(old);
  }
  ps01::FrameResult frames[ps01::kAgreeFrames];
  for (int i=0;i<ps01::kAgreeFrames;i++) {
    if (i) delay(kFrameGapMs);
    ps01::VisionStatus s=captureFrame(frames[i]);
    if (s!=ps01::VISION_OK) return ps01::makeVerdict(s);
  }
  return ps01::vote(frames,ps01::kAgreeFrames,cmdMs,millis(),kMaxFrameAgeMs);
#endif
}

static int modelQuantized() {
#if PS01_HAVE_MODEL && defined(EI_CLASSIFIER_TFLITE_INPUT_QUANTIZED)
  return EI_CLASSIFIER_TFLITE_INPUT_QUANTIZED;
#else
  return -1;  // unknown / no model
#endif
}

void setup() {
  Serial.begin(115200);
  pinMode(12,INPUT_PULLUP);  // J5 probe to GND; read only. GPIO12 is a strap pin: never pull it high at boot.
  cameraReady=initCamera();
  Serial.printf("EVT {\"ms\":%lu,\"ev\":\"BOOT\",\"model\":%d,\"camera\":%d,\"psram\":%d,"
                "\"quantized\":%d,\"psram_bytes\":%u,\"heap\":%u,\"actuation\":\"COMPILED_OUT\",\"sim\":0}\n",
                (unsigned long)millis(),PS01_HAVE_MODEL,cameraReady?1:0,psramFound()?1:0,modelQuantized(),
                (unsigned)ESP.getPsramSize(),(unsigned)ESP.getFreeHeap());
  if (!PS01_HAVE_MODEL) Serial.println("INFO MODEL_MISSING: every s/b/v step will HOLD");
  if (!cameraReady) Serial.println("INFO camera/PSRAM error: every vision step will HOLD");
  Serial.println("INFO s select | t tool engaged | p pickup | b empty before drop | v verify | r reset | e stop");
}

void loop() {
  uint32_t now=millis();
  probe.update(digitalRead(12)==HIGH,now);
  controller.setProbe(probe.state());  // reported only; never gates a decision
  controller.tick(now);
  if (!Serial.available()) { delay(10); return; }
  char cmd=Serial.read();
  if (cmd=='\r' || cmd=='\n' || cmd==' ') return;
  uint32_t cmdMs=millis();
  ps01::Verdict v=ps01::makeVerdict(ps01::VISION_NOT_RUN);
  const ps01::Verdict *pv=nullptr;
  if (controller.wantsVision(cmd)) { v=observe(cmdMs); pv=&v; }
  controller.command(cmd,cmdMs,millis(),pv);
}
