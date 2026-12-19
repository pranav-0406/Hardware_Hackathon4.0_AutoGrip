# Photo collection quick start

1. Power the ESP32-CAM, wait for Wi-Fi, find its IP (Serial Monitor, or your router). Close browser tabs that show the camera stream.
2. Double-click `Capture WiFi.cmd` (first run installs Pillow if missing).
3. Enter the camera IP (no `http://`). Press **Connect / check camera**. You should see live video, a yellow box on the 320×240 image, and the exact 96×96 model input.
4. Pick **Class** `terminal_block`, **Set** `trial`. Press **Capture one photo** (or Space). After a countdown it saves one photo. Reposition the part between photos.
5. Or press **Start auto capture** (interval 1–30 s, default 3). Move the object during the countdown. **Pause/Resume**, **Stop collection** and **Undo last photo** (moves it to `data\_rejected`) are always available. Changing class or set pauses auto mode.
6. Take 5 trial photos for each class: terminal_block, solder_spool, empty. Check each live 96×96 view and open a few trial JPEGs in `data\trial\<class>\`; make sure the part sits inside the yellow box and is large enough in the 96×96 view. Adjust the camera/fixture if not. Trial photos live in `data\trial\<class>\` and are never exported.
7. Collect Set `train` (80 per class) and later Set `test` (20 per class) in a separate session. Auto mode stops at the target.
8. Run `Prepare Photos.cmd`.

Messages to expect: **DUPLICATE** (identical model crop, not saved), **WARNING looks almost the same** (saved; move the object or change the light), **Camera lost** (auto capture waits and resumes when the camera answers).

Per class: `terminal_block` one green 2-position block alone; `solder_spool` one spool alone; `empty` bare platform, with only lighting and shadow changes.

Serial fallback: `Serial Capture.cmd` (needs the CameraCapture sketch, not the working CameraWebServer).
