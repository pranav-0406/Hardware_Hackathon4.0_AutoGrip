# Edge Impulse training record

[AutoGrip-PS01 v1 C++ library](../exports/autogrip-ps01-cpp-mcu-v1-impulse-%231.zip) · [Arduino export instructions](EDGE_IMPULSE_GUIDE.md) · [Model configuration](../../firmware/PS01Controller/ModelConfig.h)

## Recorded run

The 19 December 2026 [Studio screenshot](../../evidence/edge-impulse/validation.png) shows the quantized int8 classifier with 94.7% validation accuracy and 0.32 loss. The settings show MobileNetV1 96×96 0.25, 40 cycles, a learning rate of 0.0005, batch size 32, a 20% validation split, augmentation and class weighting.

| Actual class | Predicted empty | Predicted solder spool | Predicted terminal block |
|---|---:|---:|---:|
| Empty | 83.3% | 16.7% | 0% |
| Solder spool | 0% | 100% | 0% |
| Terminal block | 0% | 0% | 100% |

| Studio snapshot, 19 Dec 2026 | Automatic class weights | Validation accuracy | Loss | Empty recall |
|---|---|---:|---:|---:|
| [13:15](../../evidence/edge-impulse/baseline.png) | Off | 66.7% | 0.47 | 0% |
| [13:27](../../evidence/edge-impulse/validation.png) | On | 94.7% | 0.32 | 83.3% |

An [earlier upload](../../evidence/edge-impulse/dataset.png) mixed train and test images and was discarded. The prepared dataset contains 103 training images and 43 test images, including 13 cross-split near-duplicate warnings. The final Studio split and the exact run used for the exported binary are unconfirmed. No independent test-set score or timed ESP32-CAM inference is recorded.

![Model settings and validation confusion matrix](../../evidence/edge-impulse/validation.png)

## Capture sessions

Use one row per capture session and class. Reserve entire sessions for testing.

| Session | Split | Label | Part IDs | Tool verified by | Pad and light | Count | Notes |
|---|---|---|---|---|---|---|---|

For each training run record the session IDs, Studio version ID, model, image settings, augmentation, cycles, learning rate, validation metrics, threshold choice and reason for the next change. Keep final test results separate.
