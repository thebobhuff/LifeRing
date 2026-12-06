# LifeRing ESP32 emulator

The browser runs LifeRing's firmware startup, board driver, and main loop compiled to WebAssembly. It models the round RGB565 display, touch-controller registers, encoder counter, CrowPanel push switch, backlight duty, and Preferences storage. The serial console shows the output from the firmware's I²C scan.

## Windows

Double-click this file from the project folder.

```
emulator-web\run-emulator.bat
```

The script starts a PowerShell web server on 127.0.0.1, sends `.wasm` as `application/wasm`, and opens your browser. Python is not required. Leave the console window open, and press Ctrl+C there when you are done.

If PowerShell cannot listen, the script tries `py -3 serve.py` and then `python serve.py`.

## macOS and Linux

From this folder:

```
./run-emulator.sh
```

That is `python3 serve.py`, which uses the same wasm MIME type and opens a browser.

## Controls

- Click or drag on the round display to use touch.
- Drag the outer bezel, scroll over the display, or use the arrow keys to turn the encoder. The two rotation buttons each send one count.
- On CrowPanel, click **Press knob** or tap Enter to press. Hold either for about half a second to go back or open the menu. VIEWE's default board profile has no configured switch.
- In numeric settings, tap **−** or **+** to adjust the value and **Apply** to save it. Both profiles support these touch controls.
- Change the board profile to boot that firmware variant. Toggle **Touch controller connected** to reboot with the touch controller attached or disconnected. The serial log shows whether address `0x15` responds.
- **Reboot** restarts the firmware and restores saved settings and game state. The firmware saves changes after about 600 ms. Storage is scoped to the local server address, board, and virtual unit.
- For sync, open a second virtual device with **Open sync peer**, then turn on **ESP-NOW sync** on both dials and use the same **Sync group**. Changes propagate through the firmware's normal packets using a browser channel. Keep both devices on the same local server and in the same browser profile.

The launcher opens `board.html`. The **Classic emulator** link opens the older SDL browser build at `lifering.html`. Both pages load their WebAssembly assets over the local HTTP server.

## Rebuild the virtual firmware

From the project root, with Emscripten 4.0.20, CMake, and Ninja available:

```sh
emcmake cmake -S emulator -B build/board-web -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/board-web
cmake -E make_directory emulator-web/boards
cmake -E copy build/board-web/crowpanel21.mjs build/board-web/crowpanel21.wasm build/board-web/viewe21.mjs build/board-web/viewe21.wasm emulator-web/boards
```

This simulator recompiles the firmware source for the browser. The ESP32-S3 instruction set, electrical timings, physical memory constraints, and over-the-air radio behavior require separate validation.
