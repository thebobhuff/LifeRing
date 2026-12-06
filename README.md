# LifeRing

LifeRing is a Magic: The Gathering life tracker for a 480×480 round knob display, and the same interface running on your computer. Spin the knob to change the focused player's life. Tap a player for poison, counters, monarch, and partner commanders. Drag from one player to another to log an attack.

The table UI is LVGL 9.2.2. The desktop emulator, the browser build, and the ESP32 firmware all compile that same code. What you see in the emulator is what the device draws.

![Two-player standard](docs/screenshots/standard_2p.png)

![Four-player Commander](docs/screenshots/commander_4p.png)

![Six-player Commander](docs/screenshots/commander_6p.png)

![Color picker](docs/screenshots/color_picker.png)

## What it tracks

- 1 to 6 players around the dial. Each seat's text is rotated to face that player.
- Animated **LifeRing** boot-up sequence with sculpted logo, counter-rotating swirls, and 4-point sparkles (tap or press knob to skip).
- Colorful animated arcane background patterns (mana-aurora glow, rotating sacred-geometry sigil rings, and drifting sparkles) behind the table and menus.
- Life, with an animated count and a running delta (`-7`) that fades after you stop spinning.
- Faster spins step by 2, then 5, then 10. A direction change starts over at 1.
- Dedicated interactive **Commander Damage (`Cmdr`)** screen right from the table hub, Player Sheet, or Menu — with per-opponent `−`/`+` controls, partner commander support, optional auto-life deduction, and 21+ lethal warnings.
- Poison (10+ flagged), infect (with optional commander-damage tracking), monarch, initiative, and day/night.
- Generic counters (Energy, Experience, Ticket, and Rad in Commander; swappable sets for D&D HP mode).
- Colorful icon-badged menus with a pinned **`< Back`** header button on every screen for effortless touch navigation.
- Turn timer, undo, action log, dice/coin roller, starting life, player count, seat colors, and player names.

ESP-NOW sync between dials (no router) and a haptic hook are in the firmware. Neither supported board has a vibration motor, so the hook is a no-op until you wire one. Sync is off until you turn it on in the menu.

## Hardware & Where to Buy

LifeRing runs on **2.1" 480×480 round IPS capacitive touch + rotary knob** ESP32-S3R8 boards (16 MB flash, 8 MB octal PSRAM, ST7701S RGB panel).

| Board | PlatformIO Env | Notes | Where to Buy |
| --- | --- | --- | --- |
| **Elecrow CrowPanel 2.1" HMI ESP32 Rotary Display** *(Recommended)* | `crowpanel21` *(default)* | Full rotary encoder + push button + CST816 touch | [Elecrow Official Store](https://www.elecrow.com/crowpanel-2-1inch-hmi-esp32-rotary-display-480-480-ips-round-touch-knob-screen.html) · [Search Amazon](https://www.amazon.com/s?k=Elecrow+CrowPanel+2.1+HMI+ESP32+Rotary+Display) · [Vendor Repo](https://github.com/Elecrow-RD/CrowPanel-2.1inch-HMI-ESP32-Rotary-Display-480-480-IPS-Round-Touch-Knob-Screen) |
| **VIEWE UEDX48480021-MD80ET (2.1" Touch Knob)** | `viewe21` | Same 480×480 ST7701S panel + CST826 touch + encoder (make sure to pick the `-MD80ET` touch variant) | [VIEWE Official Store](https://viewedisplay.com/product/esp32-2-1-inch-480x480-round-tft-knob-touch-display-rotary-encoder-arduino-lgvl/) · [Search AliExpress](https://www.aliexpress.com/w/wholesale-UEDX48480021-MD80ET.html) · [Vendor Repo](https://github.com/viewesmart/uedx48480021-md80esp32-2.1inch-touch-knob-display) |

> **Buying note:** Avoid the Waveshare `ESP32-S3-Touch-LCD-2.1` (no rotary knob) and `ESP32-S3-Knob-Touch-LCD-1.8` (smaller 360×360 QSPI display). Full pinouts, panel timing details, and troubleshooting are in [docs/HARDWARE.md](docs/HARDWARE.md).

## ESP32 board emulator

On Windows, double-click `emulator-web\run-emulator.bat`. It starts a local PowerShell server and opens the prebuilt board emulator. Leave the console window open while you play. Ctrl+C stops it.

Mac and Linux, from that same folder:

```bash
./run-emulator.sh
```

Choose **CrowPanel** or **VIEWE**, touch the display, and rotate the outer bezel. The browser runs the firmware's startup, main loop, and board driver compiled to WebAssembly, with simulated peripherals. Enable **ESP-NOW sync** in LifeRing's menu on both browser instances to test synchronization. The serial console shows the actual firmware boot log. The **Classic emulator** link opens the SDL browser build.

See [the emulator guide](emulator-web/README.md) for controls, scope, and build instructions.

## Desktop emulator

The desktop build is the same UI in an SDL window. LVGL's build also probes for a C++ compiler.

Linux:

```bash
sudo apt install build-essential cmake ninja-build pkg-config libsdl2-dev
cmake -S . -B build -G Ninja
cmake --build build
./build/lifering
```

macOS (Homebrew):

```bash
brew install cmake ninja pkg-config sdl2
cmake -S . -B build -G Ninja
cmake --build build
./build/lifering
```

Windows (MSYS2 UCRT64 shell):

```bash
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-SDL2
cmake -S . -B build -G Ninja
cmake --build build
./build/lifering.exe
```

Headless shots, useful while iterating on a layout:

```bash
./build/lifering --demo standard2 --shot /tmp/standard.png
./build/lifering --demo commander4 --shot /tmp/commander.png
./build/lifering --demo damage --shot /tmp/attack.png
./build/lifering --demo menu --shot /tmp/menu.png
```

`./build/lifering_tests` checks the life, undo, commander-damage, and knob-acceleration rules without opening a window.

### Controls

The round mask is the real 480×480 panel. Clicks outside the circle are ignored.

| Input | Device | Emulator |
| --- | --- | --- |
| Change the focused value | Turn the knob | Mouse wheel, or Left/Right and Up/Down |
| Press | Knob click | Enter or Space |
| Back, or open the menu from the table | Hold the knob | Hold Enter, or Esc |
| Touch | Tap and drag | Mouse click and drag |
| Undo | Undo chip, or the log | U, Z, or Backspace |
| Pass the turn | NEXT | N |
| Menu, dice, log | Those buttons | M, D, L |
| Focus a seat | Tap the seat, or a short press to move on | 1 through 6 |

On the table, the knob changes the focused player's life and a short press moves to the next seat. On the attack screen it changes the amount and a press applies it. On a player sheet it changes the selected row. In the menu it moves the highlight and a press activates the row. The full map is in [docs/LAYOUTS.md](docs/LAYOUTS.md).

Dragging from one player's card to another opens the attack screen. Dragging to the center hits everyone else.

### Browser

The browser build is the SDL port compiled with Emscripten. Same screens, same input mapping. Click the round canvas so the page receives the wheel.

```bash
# https://emscripten.org/docs/getting_started/downloads.html
source emsdk_env.sh
emcmake cmake -S . -B build/wasm -G Ninja
cmake --build build/wasm --target lifering
python3 -m http.server -d build/wasm 8080
```

Open `http://127.0.0.1:8080/lifering.html`. The page title is LifeRing.

## Flashing the ESP32 Device

LifeRing firmware uses **PlatformIO**, Arduino-ESP32, and LVGL 9.2.2. The shared UI sources under `src/` are compiled directly into the firmware (`main_sdl.c` is excluded).

### 1. Install PlatformIO
- **Option A (VS Code — easiest):** Install [VS Code](https://code.visualstudio.com/) and the **PlatformIO IDE** extension, then open the `firmware/` folder.
- **Option B (CLI):** Install [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html) (`pip install platformio`).

### 2. Connect your board over USB-C
Plug the CrowPanel or VIEWE board into your computer with a **data-capable USB-C cable** (some charge-only cables won't enumerate a serial port).
- **Windows:** Check **Device Manager → Ports (COM & LPT)** for `USB Serial Device (COMx)`.
- **macOS:** Look for `/dev/cu.usbmodem*`.
- **Linux:** Look for `/dev/ttyACM0` (you may need `sudo usermod -aG dialout $USER`).

### 3. Build & Flash

```bash
cd firmware

# Build for Elecrow CrowPanel 2.1" Rotary (default)
pio run -e crowpanel21

# Or build for VIEWE UEDX48480021-MD80ET
pio run -e viewe21

# Flash to the connected board (auto-detects port, or pass --upload-port COM3 / /dev/ttyACM0)
pio run -e crowpanel21 -t upload

# Open the serial monitor to verify boot
pio device monitor -e crowpanel21
```

> **If flashing does not start automatically:** Hold the **BOOT** button on the back of the board, tap **RESET** (or plug in USB while holding BOOT), release BOOT, and run `pio run -e crowpanel21 -t upload` again. After flashing completes, tap **RESET** to boot into LifeRing.

### 4. Verify Boot
The serial monitor (`115200` baud) should print:

```text
LifeRing
Elecrow CrowPanel 2.1 rotary
display ok
i2c: 0x15 0x21
ui ready
```

Flash image is about 1.6 MB. The partition table reserves 4 MB of the 16 MB flash for the app. PSRAM is the octal `qio_opi` mode used by the ESP32-S3R8 module.

### 5. Multi-Dial Wireless Sync (ESP-NOW)
If you flash two or more dials, open **Menu → ESP-NOW sync** on each dial and make sure they share the same **Sync group** number. They sync life totals, poison, counters, and commander damage directly over ESP-NOW with no Wi-Fi router required.

## Layout of the code

| Path | Role |
| --- | --- |
| `src/model.c` | Rules, life, attacks, undo, the ESP-NOW packet |
| `src/ui.c` | Theme, navigation, splash, confirm dialog |
| `src/ui_arena.c` | The round table |
| `src/ui_flow.c` | Attack, player sheet, menu, log, dice, names |
| `src/port.h` | Display-agnostic hooks: knob queue, storage, sync, haptics |
| `src/main_sdl.c` | Desktop and browser window |
| `firmware/` | Panel, touch, encoder, and the same UI |
| `emulator/` | Virtual peripherals for running both firmware profiles in the browser |
| `lv_conf.h` | Shared LVGL configuration |

To change a screen or add one, start with [docs/LAYOUTS.md](docs/LAYOUTS.md).

## Screens

Two seats at 20 life. The far player is rotated to face their chair. The delta under the total fades after the knob stops.

![Standard](docs/screenshots/standard_2p.png)

Four seats at 40. Poison, monarch, and commander damage show on the cards. The colored arcs are each player's life.

![Commander](docs/screenshots/commander_4p.png)

An attack in progress. Partner commanders are chosen here, and the line under the amount warns when the hit reaches 21.

![Commander damage](docs/screenshots/commander_damage.png)

Format, player count, starting life, brightness, day/night, the turn clock, knob direction, and ESP-NOW. The list scrolls.

![Menu](docs/screenshots/menu.png)

A spin on the four-player table, including the accelerating step and the fading delta:

![Spin](docs/screenshots/life_spin.gif)

## License

LifeRing is open-source software. See [LICENSE](LICENSE) for details.
