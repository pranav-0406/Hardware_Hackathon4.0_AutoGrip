#include <ESP32Servo.h>

const int N = 5;
const char* NAME[N] = {"BASE", "SHOULDER", "ELBOW", "WRIST", "TOOL"};
const int PIN[N]  = {13, 14, 15, 2, 4};          // S1..S5 (S2 SHOULDER = MG995)
const int HOME[N] = {90, 90, 90, 90, 90};
const int MINA[N] = {0, 0, 0, 0, 0};        // safe angle limits
const int MAXA[N] = {160, 150, 160, 160, 160};

const int MAX_ACTIVE    = 2;     // servos allowed to move at the same time
const int STEP_DEG      = 3;     // degrees per tick (smaller = slower, gentler)
const int TICK_MS       = 15;    // time per tick
const int ATTACH_GAP_MS = 400;   // stagger at start-up to avoid inrush

Servo sv[N];
int  cur[N], tgt[N];
bool active[N];

void requestMove(int i, int angle) {
  tgt[i] = constrain(angle, MINA[i], MAXA[i]);
}

bool allIdle() {
  for (int i = 0; i < N; i++)
    if (active[i] || cur[i] != tgt[i]) return false;
  return true;
}

void updateMotion() {
  int running = 0;
  for (int i = 0; i < N; i++) if (active[i]) running++;

  // start waiting servos only while a power slot is free
  for (int i = 0; i < N; i++) {
    if (!active[i] && cur[i] != tgt[i] && running < MAX_ACTIVE) {
      active[i] = true;
      running++;
    }
  }
  // move the active ones one small step
  for (int i = 0; i < N; i++) {
    if (!active[i]) continue;
    int d = tgt[i] - cur[i];
    if (abs(d) <= STEP_DEG) cur[i] = tgt[i];
    else cur[i] += (d > 0) ? STEP_DEG : -STEP_DEG;
    sv[i].write(cur[i]);
    if (cur[i] == tgt[i]) active[i] = false;
  }
}

// Demo poses: BASE, SHOULDER, ELBOW, WRIST, TOOL
const int POSES = 4;
const int POSE[POSES][N] = {
  {90,  90,  90,  90,  90},
  {0,    0,   0,   0,   0},
  {180, 180, 180, 180, 180},
  {90,  90,  90,  90,  90}
};

void setup() {
  Serial.begin(115200);
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);

  for (int i = 0; i < N; i++) {          // power up one servo at a time
    sv[i].setPeriodHertz(50);
    sv[i].attach(PIN[i], 500, 2400);
    cur[i] = tgt[i] = HOME[i];
    active[i] = false;
    sv[i].write(HOME[i]);
    Serial.printf("%s homed\n", NAME[i]);
    delay(ATTACH_GAP_MS);
  }
  Serial.println("Ready");
}

void loop() {
  static int pose = 0;
  static unsigned long lastTick = 0, idleSince = 0;
  static bool waiting = false;

  if (millis() - lastTick >= TICK_MS) {
    lastTick = millis();
    updateMotion();
  }

  if (allIdle()) {
    if (!waiting) { waiting = true; idleSince = millis(); }
    if (millis() - idleSince > 1000) {          // pause between poses
      pose = (pose + 1) % POSES;
      Serial.printf("Pose %d\n", pose);
      for (int i = 0; i < N; i++) requestMove(i, POSE[pose][i]);   // asks for all 5...
      waiting = false;                                              // ...but only 2 move at a time
    }
  }
}