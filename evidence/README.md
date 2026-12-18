# Evidence and demo

## Setup record

| Check | Observation | What remains |
|---|---|---|
| ESP-IDF | v5.5.2 activated and the compiler reported GCC 14.2.0 | Compile the integrated application |
| Board identification | The initial scan was inconclusive. A later FirmGen check matched the ESP32 chip. | Verify memory, camera and actual I/O separately |
| FirmGen workspace | AutoGrip_PS01 opened with the PS01 controller schematic. The first screen showed no active plan. | Capture the generated task list and a real iteration |
| Final mechanical files | The team reports the gripper and soldering-iron holder files were given for 3D printing. | Record printed parts, assembly, fit and function. |

Setup screenshots are retained locally for review. The submission still needs the generated plan, iteration history, exported chat and demonstration video.

## What to record next

1. Save the initial task list with task names and dependencies visible.
2. For the proposed probe test, record simulated input edges, expected stable transitions and actual output. Label simulation footage explicitly.
3. Capture a real issue and the resulting FirmGen revision. Repeat the same test after the change.
4. Record the final board run separately. Show the part, destination and serial decision in the same shot.

## Judging checklist

| Judging area | Evidence to capture |
|---|---|
| Effective use of FirmGen | Generated tasks, actual revision after a failure, exported project chat |
| Technical quality and engineering | Matched crop, independent test set, quantized confusion matrix, memory and timing |
| Innovation and product thinking | The fixed gripper, screwdriver and soldering iron, connector handling and an intentionally missed drop |
| Scalability and robustness | New objects, lighting variation, occupied pad, uncertain predictions and recovery |
| Demonstration and documentation | Continuous board view with visible serial results, BOM, wiring, source and reproduction steps |

## Suggested 100-second video

- 0–12 s — Show the real FirmGen task list and one change prompted by a test.
- 12–25 s — Show the camera, marked destination and fixed gripper, screwdriver and soldering iron.
- 25–55 s — Show actual offline classification and connector handling. Identify any manual steps.
- 55–75 s — Film the empty baseline and the correct object appearing after withdrawal.
- 75–90 s — Deliberately withhold the object. Show HOLD. Show a distractor too.
- 90–100 s — Show measured results, limitation and repository link.

## Iteration log

| Date | FirmGen task | Observed failure | Proposed change | Accepted or rejected and why | Retest evidence |
|---|---|---|---|---|---|

Save screenshots of task history, failures and deployment as they occur. Review for personal data and secrets before adding public copies. Keep the original private export outside Git. Link the reviewed files from the main README.
