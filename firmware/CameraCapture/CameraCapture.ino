#include <Arduino.h>
#include "esp_camera.h"
#include "img_converters.h"

// PS01 FINAL_1. Assumes the common AI Thinker camera wiring.
// No Wi-Fi, SD, motor outputs or native sensor JPEG required.
bool ready = false;
void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.printf("Chip %s, flash %u, PSRAM %u bytes\n",
                ESP.getChipModel(), ESP.getFlashChipSize(), ESP.getPsramSize());
  if (!psramFound()) {
    Serial.println("PSRAM unavailable. Check board profile and module.");
    return;
  }
  camera_config_t c = {};
  c.pin_pwdn=32; c.pin_reset=-1; c.pin_xclk=0;
  c.pin_sccb_sda=26; c.pin_sccb_scl=27;
  c.pin_d0=5; c.pin_d1=18; c.pin_d2=19; c.pin_d3=21;
  c.pin_d4=36; c.pin_d5=39; c.pin_d6=34; c.pin_d7=35;
  c.pin_vsync=25; c.pin_href=23; c.pin_pclk=22;
  c.xclk_freq_hz=20000000;
  c.ledc_timer=LEDC_TIMER_0; c.ledc_channel=LEDC_CHANNEL_0;
  c.pixel_format=PIXFORMAT_RGB565; c.frame_size=FRAMESIZE_QVGA;
  c.fb_location=CAMERA_FB_IN_PSRAM; c.fb_count=1;
  c.grab_mode=CAMERA_GRAB_WHEN_EMPTY;
  esp_err_t err=esp_camera_init(&c);
  if (err!=ESP_OK) {
    Serial.printf("Camera init error: 0x%x\n", unsigned(err));
    return;
  }
  Serial.printf("Sensor ID: 0x%04x. Ready for SNAP.\n", esp_camera_sensor_get()->id.PID);
  ready=true;
}

void loop() {
  if (!Serial.available()) { delay(10); return; }
  String cmd=Serial.readStringUntil('\n');
  cmd.trim();
  if (cmd!="SNAP") return;
  if (!ready) { Serial.println("ERR check startup log"); return; }
  // Discard the previous buffer before photographing the current part.
  for (int i=0;i<2;i++) {
    camera_fb_t *old=esp_camera_fb_get();
    if (old) esp_camera_fb_return(old);
  }
  camera_fb_t *frame=esp_camera_fb_get();
  if (!frame) { Serial.println("ERR capture"); return; }
  uint8_t *jpeg=nullptr;
  size_t bytes=0;
  bool ok=frame2jpg(frame,85,&jpeg,&bytes);
  esp_camera_fb_return(frame);
  if (ok && bytes) {
    Serial.printf("JPEG %u\n", unsigned(bytes));
    Serial.write(jpeg,bytes);
  } else Serial.println("ERR JPEG conversion");
  free(jpeg);
}
