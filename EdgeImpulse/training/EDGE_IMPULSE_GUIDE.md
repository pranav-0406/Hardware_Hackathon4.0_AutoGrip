# Edge Impulse guide: AutoGrip-PS01

The project model has been trained in Edge Impulse Studio. For deployment of the existing model, start at section 10. Earlier sections describe a repeatable workflow with suggested settings. The counts and hyperparameters are examples. See the [training record](README.md) for the two Studio validation snapshots. The supplied C++ MCU ZIP differs from the Arduino export used below. Run commands from the project root.

## 0. Collect and prepare
1. Close every browser tab streaming from the camera.
2. Double-click `Capture WiFi.cmd`.
3. Collect the **trial** set first (5 per class) and review framing in the live 96×96 preview and in `data\trial\`. Trial photos are never exported.
4. Collect train (80/class) and test (20/class). Collect test in a **separate session** (another day or lighting setup, parts repositioned, ideally a different physical spool/terminal block).
5. Double-click `Prepare Photos.cmd`. It writes contact sheets to `data\review\` (review them before uploading) and prints the upload folders:
   - `data\edge-impulse\train`
   - `data\edge-impulse\test`
   - zips: `...\data\train-96.zip`, `...\data\test-96.zip`

It stops if a crop appears in both train and test, if sizes are wrong, or if a class is empty.

## 1. Create the project
Studio → Create new project → name `AutoGrip-PS01` → Developer/free tier is fine → choose **Images** when asked for the data type.

## 2. Upload training and testing separately
Data acquisition → **Add data → Upload data**.
- Upload the PNG files from the `train` folder. Category: **Training**. Label: **Infer from filename**. Do not use "automatically split".
- Repeat with the `test` folder. Category: **Testing**. Label: **Infer from filename**.
- Edge Impulse reads the label from the filename text before the first dot, e.g. `terminal_block.20261218-101500-123456.png` → `terminal_block`.

## 3. Verify labels
Data acquisition → Training and Testing tabs. Check: exactly three labels (`terminal_block`, `solder_spool`, `empty`), 80 and 20 per class, and no stray labels such as `terminal` or `png`. Open a few samples per class. Fix a wrong label by editing it in Studio, not in the filename.

## 4. Create the impulse
Impulse design → Create impulse:
- Image data: width 96, height 96, resize mode **Squash** (images are already square).
- Add **Image** processing block. Add **Transfer Learning (Images)** learning block. Output features: the three labels. Save impulse.

## 5. Generate features
Image tab → colour depth **RGB** → Save parameters → Generate features. Look at the feature explorer: classes that sit on top of each other predict confusion later.

## 6. Train (starting settings, to be evaluated)
Transfer learning tab:
- Training cycles 20, learning rate 0.0005, validation set 20%.
- Data augmentation: on (it applies mild flips/crops/brightness; if it flips a rotated part into a pose you will never present, turn it off and note why).
- Model: **MobileNetV1 96x96 0.25** if offered (otherwise the smallest 96×96 MobileNet listed).
- Final layer options (neurons/dropout): keep defaults first.
- Start training. When it finishes, view the quantized (int8) and unoptimized results; the deployment uses **int8**.

## 7. Read the confusion matrix
Rows are the true class, columns the prediction. Read each row: the diagonal is correct. For this project the costly errors are:
- an unsupported object, hand or two products (not in training) being called a product with high confidence. There is no `other` class, so test this by hand and rely on the confidence thresholds,
- `empty` predicted as a product,
- `terminal_block` ↔ `solder_spool` swaps.

Treat validation figures as a development hint only; validation comes from the same sessions as training.

## 8. Independent test
Model testing → **Classify all** (the test set you uploaded as Testing). Record accuracy per class and the misclassified images. Do not retrain to fit the test set; if you change data or settings after seeing it, collect a fresh test session before quoting a result.

## 9. RAM, flash and latency
After training, the on-device performance panel shows estimated peak RAM, flash and latency for the selected target. Set the target to ESP32 (240 MHz) in the dashboard or the deployment profile if it is not already; Studio's numbers are estimates. Your own measurement on the board is the real figure; record both. The ESP32-CAM has PSRAM, but model arena placement in PSRAM is slower, so measure.

## 10. Export
Deployment → **Arduino library** → enable the quantized **int8** model (EON Compiler on by default is fine) → Build. Save the ZIP, e.g. to `EdgeImpulse\exports\`.

## 11. Validate the ZIP locally (read-only; nothing is extracted or run)
```powershell
python -I "tools\CheckEdgeImpulseExport.py" "EdgeImpulse\exports\<your-library>.zip"
```
It checks: 96×96 input, 9216 DSP input size, exactly the three labels and the reported input quantization. A non-int8 input produces a note. It prints the SHA-256 (record it in `EdgeImpulse\deployment\`) and the label order. Edge Impulse orders labels alphabetically: `empty, solder_spool, terminal_block`. The controller must map by label **name**, not by index. A pass says the export metadata matches; it says nothing about accuracy.

## Record
Log session IDs, Studio version, model and settings, validation figures and the independent test result in `EdgeImpulse\training\README.md`. Only report numbers you read from Studio or measured on the board.
