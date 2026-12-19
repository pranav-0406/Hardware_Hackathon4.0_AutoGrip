// Separate offline build. No networking, switch inputs or motor commands.
#include <Arduino.h>
#include "esp_camera.h"
#include "img_converters.h"
#include "Decision.h"
#include <PS01_inferencing.h>  // Replace with the actual Arduino export header.

static_assert(EI_CLASSIFIER_INPUT_WIDTH==96 && EI_CLASSIFIER_INPUT_HEIGHT==96 &&
              EI_CLASSIFIER_LABEL_COUNT==3 && EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE==9216,
              "Use a 96x96 image classifier with three labels");
static constexpr bool swapRedBlue=false; // Verify with a red card on your camera driver.
static uint8_t *pixels;
static bool ready;
static ps01::Cycle cycle;
static uint32_t lastStep;
static constexpr size_t bytesPerFrame=320*240*3;

static int readPixels(size_t offset, size_t length, float *out) {
  if (offset>9216 || length>9216-offset) return -1;
  while (length--) {
    const uint8_t *p=pixels+3*ps01::sourcePixel(offset++);
    *out++=(p[swapRedBlue ? 2 : 0]<<16)|(p[1]<<8)|p[swapRedBlue ? 0 : 2];
  }
  return 0;
}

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
  pixels=(uint8_t*)ps_malloc(bytesPerFrame);
  return pixels!=nullptr;
}

static ps01::Label observe() {
  camera_fb_t *fb=esp_camera_fb_get();
  if (!fb) return ps01::Reject;
  bool ok=fb->width==320 && fb->height==240 && fb->format==PIXFORMAT_JPEG &&
          fmt2rgb888_bounded(fb->buf,fb->len,fb->format,pixels,bytesPerFrame);
  esp_camera_fb_return(fb);
  if (!ok) return ps01::Reject;
  signal_t signal={};
  signal.total_length=9216;
  signal.get_data=readPixels;
  ei_impulse_result_t result={};
  if (run_classifier(&signal,&result,false)!=EI_IMPULSE_OK) return ps01::Reject;
  const char *names[3];
  float scores[3];
  for (int i=0;i<3;i++) {
    names[i]=result.classification[i].label;
    scores[i]=result.classification[i].value;
    Serial.printf("%s=%.3f ",names[i],scores[i]);
  }
  float center;
  readPixels(48*96+48,1,&center);
  Serial.printf("rgb=%06X dsp_ms=%lu nn_ms=%lu heap=%u psram=%u\n",
      unsigned(center),(unsigned long)result.timing.dsp,(unsigned long)result.timing.classification,
      ESP.getFreeHeap(),ESP.getFreePsram());
  return ps01::classify(names,scores);
}

static ps01::Label stableView() {
  // Flush buffered frames after the operator moves the object.
  for (int i=0;i<2;i++) {
    camera_fb_t *old=esp_camera_fb_get();
    if (!old) return ps01::Reject;
    esp_camera_fb_return(old);
  }
  ps01::Label first=observe();
  for (int i=0;i<2 && first!=ps01::Reject;i++) {
    delay(150);
    if (observe()!=first) return ps01::Reject;
  }
  return first;
}

void setup() {
  Serial.begin(115200);
  ready=initCamera();
  Serial.println(ready ? "s classify | b before drop | v verify | r reset" : "HOLD camera/PSRAM error");
}
void loop() {
  if (cycle.expected!=ps01::Reject && millis()-lastStep>60000UL) {
    cycle.reset();
    Serial.println("HOLD timeout");
  }
  if (!Serial.available()) { delay(10); return; }
  char cmd=Serial.read();
  if (cmd=='\r' || cmd=='\n') return;
  uint32_t start=millis();
  ps01::Label seen=ready && (cmd=='s'||cmd=='b'||cmd=='v') ? stableView() : ps01::Reject;
  if (cycle.expected!=ps01::Reject && millis()-lastStep>60000UL) cycle.reset();
  const char *decision=cycle.step(cmd,seen);
  lastStep=millis();
  Serial.printf("%c %s total_ms=%lu\n",cmd,decision,(unsigned long)(lastStep-start));
}
