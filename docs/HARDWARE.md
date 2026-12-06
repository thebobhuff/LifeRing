# Hardware

LifeRing targets a round 480×480 IPS panel with capacitive touch and a knob around the screen, on an ESP32-S3 with 8 MB of octal PSRAM and 16 MB of flash. Two boards match that description. A third name that sounds like it does not.

## What to buy

**Primary target: Elecrow CrowPanel 2.1" HMI ESP32 Rotary Display.**

- **Where to buy:** [Elecrow Official Store](https://www.elecrow.com/crowpanel-2-1inch-hmi-esp32-rotary-display-480-480-ips-round-touch-knob-screen.html) · [Search on Amazon](https://www.amazon.com/s?k=Elecrow+CrowPanel+2.1+HMI+ESP32+Rotary+Display)

This is the board `pio run -e crowpanel21` builds. Official demo and pin list: [Elecrow-RD/CrowPanel-2.1inch-HMI-ESP32-Rotary-Display-480-480-IPS-Round-Touch-Knob-Screen](https://github.com/Elecrow-RD/CrowPanel-2.1inch-HMI-ESP32-Rotary-Display-480-480-IPS-Round-Touch-Knob-Screen). Their Arduino demo is LVGL 8.3.11. LifeRing uses LVGL 9.2.2 with its own init, because the UI is shared with the desktop SDL port and LVGL 9 is the version that port is written against. The panel init sequence is the ST7701 "type 5" table used by Elecrow's board and by the ESPHome configs for it.

| | |
| --- | --- |
| Module | ESP32-S3R8, dual-core LX7 up to 240 MHz |
| SRAM | 512 KB |
| PSRAM | 8 MB octal (OPI) |
| Flash | 16 MB |
| Panel | 2.1" IPS, 480×480, 16-bit RGB, driver ST7701S |
| Touch | CST816, I2C address 0x15, single point |
| Encoder | Quadrature on GPIO42 (A) and GPIO4 (B), pull-ups |
| Knob press | PCF8574 at 0x21, pin P5, active low |
| Backlight | GPIO6, LEDC PWM |
| USB | Native USB on GPIO19 / GPIO20, CDC for flash and logs |

Display bus:

| Signal | GPIO |
| --- | --- |
| CS, SCK, SDA (3-wire init) | 16, 2, 1 |
| DE, VSYNC, HSYNC, PCLK | 40, 7, 15, 41 |
| Blue B0–B4 | 5, 45, 48, 47, 21 |
| Green G0–G5 | 14, 13, 12, 11, 10, 9 |
| Red R0–R4 | 46, 3, 8, 18, 17 |

I2C is GPIO38 SDA and GPIO39 SCL. It is shared by the CST816 and the PCF8574. The expander also owns touch reset (P0), touch interrupt (P2, polled rather than used as an interrupt), LCD power (P3), and LCD reset (P4).

RGB timing in the firmware: 16 MHz pixel clock, data sampled on the falling edge, horizontal porch 20/10/10, vertical porch 8/10/10. The ST7701 command `0x3A = 0x60` selects RGB565 to match the 16 data lines. If a panel lights up with black rendered as green, that batch wants `0x3A = 0x66` instead; it is the one byte to change in `st7701_init_sequence()` in `firmware/src/board.cpp`. If red and blue are swapped, exchange the R and B groups in `rgb_start()`.

If the knob feels backwards, use **Knob direction** in the menu. That invert is stored with the game and does not need a rebuild.

Touch coordinates are used as the controller reports them. If a tap lands mirrored, swap or invert `x` and `y` at the bottom of `board_touch_read()`.

**Alternate: VIEWE UEDX48480021-MD80ET** (`pio run -e viewe21`).

- **Where to buy:** [VIEWE Official Store](https://viewedisplay.com/product/esp32-2-1-inch-480x480-round-tft-knob-touch-display-rotary-encoder-arduino-lgvl/) · [Search on AliExpress](https://www.aliexpress.com/w/wholesale-UEDX48480021-MD80ET.html) *(ensure you order the `-MD80ET` capacitive touch version, not `-MD80E` non-touch)*

Same class of module: ESP32-S3R8, 16 MB flash, 8 MB octal PSRAM, ST7701S, 480×480. Touch is a CST826 on a different I2C pair. The encoder is on different GPIOs. The public pin table does not name the encoder's push switch, so knob-press is compiled out unless you set `-DLR_VIEWE_BTN_GPIO=<n>` after you have confirmed the pin. Touch reset is not broken out separately; the firmware pulses the LCD reset and then polls the touch controller at 0x15.

| Signal | GPIO |
| --- | --- |
| DE, VSYNC, HSYNC, PCLK | 17, 3, 46, 9 |
| SPI CS, SCK, SDA | 18, 13, 12 |
| LCD reset, backlight | 8, 7 |
| Blue D0–D4 | 10, 11, 12, 13, 14 |
| Green | 21, 47, 48, 45, 38, 39 |
| Red | 40, 41, 42, 2, 1 |
| Touch SCL, SDA | 15, 16 |
| Encoder A, B | 6, 5 |

SCK and SDA are also RGB data lines. The 3-wire init runs first, then the RGB peripheral takes those pins over. That is normal for this module and is why the init must finish before `esp_lcd_new_rgb_panel`.

Vendor repo: [VIEWESMART/UEDX48480021-MD80ESP32-2.1inch-Touch-Knob-Display](https://github.com/viewesmart/uedx48480021-md80esp32-2.1inch-touch-knob-display).

## What the Waveshare name actually is

There is no Waveshare board called ESP32-S3-Knob-Touch-LCD-2.1.

- **ESP32-S3-Touch-LCD-2.1** (and the 2.1B curved-glass variant) is a 480×480 round ST7701 panel with a CST820 touch controller, a TCA9554 expander, QMI8658 IMU, and PCF85063 RTC. ESP32-S3R8, 8 MB PSRAM, 16 MB flash. It has **no rotary encoder**. Buying it for LifeRing means the knob will not exist.
- **ESP32-S3-Knob-Touch-LCD-1.8** is the Waveshare knob product. It is 360×360, QSPI, driver ST77916, touch CST816. The resolution and the bus are different, so this firmware will not drive it without a new board file and a layout pass. LifeRing's UI is authored at 480×480.

If a later board uses the same ST7701 + CST816 + encoder shape, add a section to `firmware/src/board.h` and a PlatformIO env that defines it. The UI does not include `board.h`.

## What the firmware turns on

`firmware/src/board.cpp` brings the panel up, then LVGL draws into a partial RGB565 buffer allocated from PSRAM. The RGB driver's frame buffer is also in PSRAM. The encoder is a PCNT quadrature unit. Touch is polled over I2C. Brightness is an 8-bit LEDC duty on the backlight pin.

Settings and the in-progress game are stored in NVS under the namespace `lifering`. The desktop emulator writes the same struct to `lifering-state.bin` in the working directory.

ESP-NOW is implemented and left off. Turning **ESP-NOW sync** on in the menu starts Wi-Fi station mode with no access point, sets channel 1, and broadcasts a packet smaller than 250 bytes. A **Sync group** number (default 1) keeps two nearby tables from adopting each other's life totals. Names are not in the packet. A dial ignores its own device id. There is no router and no pairing step beyond matching the group.

`lr_port_haptic()` is called on ticks, confirms, warnings, and undo. CrowPanel and the VIEWE module do not have a vibration motor. CrowPanel's ambient LED is not on a documented GPIO here, so the function is intentionally empty. A buzzer or an LED pulse belongs in that one function in `firmware/src/main.cpp`.

## Bring-up log

On a good boot the serial monitor shows:

```text
LifeRing
Elecrow CrowPanel 2.1 rotary
display ok
i2c: 0x15 0x21
ui ready
```

`0x15` is the touch controller and `0x21` is the expander. A missing address is a cabling or power-sequence problem, not a UI problem. `display init failed` means the RGB panel driver returned an error; the UI still starts so the log is readable.
