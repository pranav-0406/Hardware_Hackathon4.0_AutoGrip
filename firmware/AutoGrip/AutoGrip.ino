// PS01 FINAL_1 integration scaffold. Serial decisions only. No motor outputs.
// When the camera model is ready, pass its accepted label to selectTool().
// Unknown or ambiguous objects must stay on the pad.
#include <Arduino.h>
enum class Tool { Hold, VJaw, Flexible };
Tool selectTool(const String &label) {
  if (label=="rigid") return Tool::VJaw;
  if (label=="delicate") return Tool::Flexible;
  return Tool::Hold;
}
void setup() {
  Serial.begin(115200);
  pinMode(12,INPUT_PULLUP);
  Serial.println("Preview only. Enter rigid, delicate, empty or other");
}
void loop(){
  if (!Serial.available()) { delay(10); return; }
  String label=Serial.readStringUntil('\n');
  label.trim();
  const Tool target=selectTool(label);
  Serial.println(target==Tool::VJaw?"A: V-jaw":target==Tool::Flexible?"B: flexible":"HOLD");
  Serial.println(digitalRead(12)==LOW?"Switch closed":"Switch open");
}
