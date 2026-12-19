# FirmGen prompt and controller compatibility notes

Paste the block below into FirmGen yourself and keep the real conversation and screenshots as evidence. Nothing in this file is FirmGen output.

## Copy this into FirmGen

```text
Project: AutoGrip PS01, ESP32 (AI Thinker ESP32-CAM, OV3660, PSRAM). One fixed end effector with three permanently mounted tools: a parallel rack-and-pinion gripper, an electric screwdriver and a soldering iron. There is no tool exchange.

Task: implement AND review the offline classification decision state machine in C++ (Arduino/ESP32, no heap allocation in the loop, host-testable core separate from hardware code).

Inputs per frame: three class scores from an INT8 Edge Impulse 96x96 RGB classifier, matched by label NAME (not index): terminal_block, solder_spool, empty. Also a monotonic millisecond clock and a camera-frame status (ok / timeout / corrupt).

Outputs: a decision event only. The state machine must NOT drive any actuator.
Decision states: IDLE_EMPTY, CANDIDATE, CONFIRMED_TERMINAL_BLOCK, CONFIRMED_SOLDER_SPOOL, HOLD_REJECT, FAULT.

Requirements:
1. Confidence validation: top score >= 0.85 and lead over second >= 0.20 (provisional, make them named constants), scores finite, in [0,1], sum within tolerance, label set exactly the three names; otherwise HOLD_REJECT.
2. Confirmation: the same class must win N=3 consecutive valid frames before CONFIRMED_*; any disagreement resets the counter.
3. There is NO `other` class, so rejection relies on confidence: low confidence, small lead or an unknown label always give HOLD_REJECT. `empty` gives IDLE_EMPTY. A change of class after confirmation returns to CANDIDATE and revokes the confirmation.
4. Failure handling: frame timeout, corrupt frame, NaN/inf scores, unknown label, or inference error enter FAULT after M consecutive failures; FAULT clears only via an explicit reset call plus K clean frames.
5. A confirmation expires after a configurable maximum age (default 2 s) and must be re-earned.
6. SAFETY RULE: a classification result alone never authorizes heated soldering or screwdriver operation, and the state machine must never emit such an authorization. It outputs only "class confirmed". Separate, independent inputs (product position verified, calibration valid, fixture ready, operation interlocks closed, soldering thermal limits OK, operator enable) are the controller's responsibility; document them as required preconditions in a header comment and in a test that proves classification alone yields no operation request.
7. Release verification: for the pick-and-drop sequence, after the gripper opens expect IDLE_EMPTY (destination clear) within a timeout; otherwise report RELEASE_NOT_VERIFIED. Do not claim grip force or solder quality are verified.

Deliver: Decision.h/.cpp, a host test (g++ only, no hardware) with cases for: each class confirmation, flicker between classes, low confidence, tie/lead failures, NaN scores, label mismatch, timeouts, FAULT entry and recovery, confirmation expiry, and the safety rule. Then do a written review of your own code listing defects found, fixes made and what remains unverified, and give a release checklist (what was tested on host, what is still untested on the board).
```

## After FirmGen replies
- Save a genuine export of the chat and screenshots of the task list and iteration history. Do not edit them.
- Run FirmGen's host tests yourself and record real results. Do not copy code into `firmware\PS01Controller` until Codex/you decide to; the main firmware is unchanged in this stage.

## Controller compatibility

PS01Controller and PS01Offline now match the capture labels by name. The prompt above describes additional proposed logic. The current operator-led cycle is documented in [the manual](../../docs/Manual.md). The model switch stays off until a real export is available.
