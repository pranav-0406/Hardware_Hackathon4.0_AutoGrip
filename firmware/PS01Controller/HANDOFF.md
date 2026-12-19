# PS01Controller | Three-class operation

The camera classifies `terminal_block`, `solder_spool` and `empty` by name. In a pick-and-place cycle either object identifies the expected release class. The gripper is the only tool requested. The board adapter returns ACT_DISABLED. Screwdriving and heating have no command path. See the [manual](../../docs/Manual.md).

The team trained the model in Edge Impulse Studio. The default build does not include its Arduino export. The updated host suite recorded 174 checks with zero failures and the controller and offline sketch agreed on 5,832 score vectors and 1,048,576 simulated sequences. Earlier build measurements below apply to the previous version.

## Files
| File | Role |
|---|---|
| `Vision.h` | Labels, classifier gate (>=0.85, lead >=0.20, three labels exactly once), 3-frame vote, crop map. Provisional thresholds. |
| `Controller.h` | Cycle state machine: s classify, t gripper ready (operator), p pickup (operator), b empty baseline, v release verify, r reset, e stop/latch. JSON `EVT` lines. |
| `Probe.h` | Probe (GPIO12) debouncer. Polarity UNKNOWN until measured. Reported in events only, never gates a decision. |
| `ServoHal.h` | Five-axis non-blocking servo HAL. Disabled by default, four gates, per-axis calibration, slew limit, e-stop latch. |
| `Calibration.h` | Empty calibration slots. No invented limits. |
| `LedcPwm.h` | Untested Arduino-ESP32 3.x LEDC adapter. Only reachable once the `#error` gate in the sketch is removed. |
| `ModelConfig.h` | Model switch: default no model. Set after `tools/CheckEdgeImpulseExport.py` passes on the real ZIP. |
| `PS01Controller.ino` | Sketch: camera, Edge Impulse adapter (compile-time no-model path reports MODEL_MISSING and HOLD), serial commands. |

PS01Offline uses the same three labels. Parity between its `Decision.h` and `Vision.h` is enforced by tests.

## Commands (from the repository root, PowerShell)
```powershell
python -m unittest discover -s tests
g++ -std=c++11 -Wall -Wextra tests/decision.cpp -o tests/decision.exe; .\tests\decision.exe
g++ -std=c++11 -Wall -Wextra tests/controller_test.cpp -o tests/controller_test.exe; .\tests\controller_test.exe
g++ -std=c++11 -O2 -Wall -Wextra tests/legacy_parity_test.cpp -o tests/legacy_parity_test.exe; .\tests\legacy_parity_test.exe
g++ -std=c++11 -Wall -Wextra tools/ps01_host_demo.cpp -o tools/ps01_host_demo.exe; .\tools\ps01_host_demo.exe
```

## Historical results (this machine, g++ from MSYS2 ucrt64, Python 3.13)
- unittest: 6 tests OK. decision.cpp: pass. controller_test: 172 checks, 0 failures.
- legacy parity: 104,976 score vectors, 9,216 crop samples and 3.2 million command sequences identical to the frozen build. A deliberate threshold change made it report 9,184 mismatches.
- host demo: 13 scenarios plus HAL gating and probe-bounce, 0 failing. All scores are synthetic and every event carries `"sim":1`.
- Sketch (stage 2): real compile, no-model config, `arduino-cli` 1.6.0 (from the portable Arduino IDE under Documents\Codex\...\ArduinoIDE), `--fqbn ps01:esp32:esp32cam:PartitionScheme=huge_app`, core 3.3.13, `--warnings all`: 0 warnings from project files. Flash 390,534 B of 3,145,728 (12%). Static RAM 34,788 B of 327,680 (10%), 292,892 B left. Compile only; nothing flashed. Real heap/PSRAM use is unmeasured.
- Compile found one real bug the stub check missed: `ActuatorPort::DISABLED` clashed with the Arduino `DISABLED` macro. Renamed to `ACT_ACCEPTED/ACT_DISABLED/ACT_FAULT`.

## Not tested / not done
- Any board run, camera frame, PSRAM size, real inference, accuracy, thresholds, timing.
- Real `PS01_HAVE_MODEL=1` build and the `readPixels` colour order (red-card check pending).
- Frame timestamps: `fb->timestamp` is assumed comparable with `millis()`. If the driver leaves it 0 every verdict is rejected as STALE (fails safe). Verify.
- The LEDC channel/timer allocation in `LedcPwm.h`.
- Arm poses, tool engagement, automatic pickup: no mechanical inputs. Pickup and engagement stay operator checkpoints (`t`, `p`).

## Hardware findings (from the v6 schematic and files; none measured)
- Schematic has no resistors: no pull-ups or pull-downs on any servo or probe line. J5 relies on the internal pull-up.
- GPIO4 is both servo S5 and the AI Thinker flash LED. A 50 Hz servo signal will flicker the LED and load the LED driver. S5 stays disconnected during camera work; gate `GATE_GPIO4` blocks actuation.
- Strap pins on the servo/probe nets: GPIO2 (S4), GPIO12 (J5), GPIO15 (S3). GPIO12 high at reset selects 1.8 V flash and can stop boot: do not add a pull-up to J5. GPIO0 is camera XCLK and the boot jumper.
- GPIO2, 4, 12, 13, 14, 15 are the SD-card bus pins on this module: do not initialise SD.
- Camera uses LEDC timer 0 / channel 0 (XCLK, 20 MHz). Servo PWM must avoid them.
- Supply: one +5 V rail for the ESP32-CAM and five servos with two 220 uF caps. Stall currents (MG995, MG90S) can exceed what a small supply or USB adapter gives; camera brown-outs are a risk. Measure.
- PSRAM: AI Thinker modules are commonly 4 MB usable, unverified. The boot event prints `psram_bytes`.

## Missing inputs
Servo travel limits, start poses, slew rates, rotation direction, gripper operation and release feedback, screwdriver and soldering-holder integration, probe polarity and what it touches, supply specification, destination layout relative to the camera, Edge Impulse Arduino library and its export header.

## One issue for FirmGen
With S5 on GPIO4, determine whether driving the flash-LED transistor with a 50 Hz servo pulse train is electrically acceptable for the servo input and the LED driver, and whether to move the tool servo to a free GPIO or buffer the LED.
