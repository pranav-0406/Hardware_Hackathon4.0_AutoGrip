#include <Arduino.h>
// Arduino-ESP32 3.x, PS01 FINAL_1. Standalone bench sketch, camera off.
// Connect ONE unloaded servo, with horn removed. No automatic motion.
const uint8_t pins[]={13,14,15,2,4};
int active=-1;
int pulse=1500;
void setup(){
  Serial.begin(115200);
  pinMode(12,INPUT_PULLUP);
  Serial.println("1 base 2 shoulder 3 elbow 4 wrist 5 aux | +/- 20us | s switch | x detach");
}
void loop(){
  if(!Serial.available()){delay(10);return;}
  String line=Serial.readStringUntil('\n');
  line.trim();
  if(line=="s"){Serial.println(digitalRead(12)==LOW?"closed":"open");return;}
  if(line=="x"){
    if(active>=0) ledcDetach(pins[active]);
    active=-1;
    Serial.println("Detached");
    return;
  }
  if(line.length()!=1) return;
  char c=line[0];
  if(active<0 && c>='1' && c<='5'){
    int index=c-'1';
    if(!ledcAttach(pins[index],50,16)){Serial.println("PWM unavailable");return;}
    active=index;
    pulse=1500;
  }else if(active>=0 && (c=='+' || c=='-')){
    pulse=constrain(pulse+(c=='+'?20:-20),1300,1700);
  }else return;
  ledcWrite(pins[active],(uint32_t(pulse)*65535UL+10000)/20000);
  Serial.printf("GPIO %d = %d us\n",pins[active],pulse);
}
