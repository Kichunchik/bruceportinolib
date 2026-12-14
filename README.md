# BruceESP32 — Bruce firmware for a DIY ESP32 handheld

> **Forked from [pr3y/Bruce](https://github.com/pr3y/Bruce).** This is a
> hardware-specific port, not an official Bruce build.

**English** | [Русский](README.ru.md)

Bruce is a multi-tool firmware for ESP32 devices. This repository adapts it to a cheap,
easy-to-source handheld: a generic **ESP32 DevKit** with a **2.8" ST7789** screen, **six tactile
buttons** and an **nRF24L01+PA+LNA** radio. It is built as a plain **Arduino sketch**, so you do
not need PlatformIO or a custom board definition.

The board has **4 MB flash and no PSRAM**. That is enough for the full menu, Wi-Fi, BLE, IR, the
JavaScript interpreter and the nRF24 tools. Features that need missing hardware are compiled out
or left as harmless stubs.

---

## Table of contents

1. [What you get](#what-you-get)
2. [Hardware and wiring](#hardware-and-wiring)
3. [What works and what does not](#what-works-and-what-does-not)
4. [Install from zero](#install-from-zero)
5. [Build and flash](#build-and-flash)
6. [First boot and controls](#first-boot-and-controls)
7. [Using the firmware](#using-the-firmware)
8. [Flash, RAM and IRAM budget](#flash-ram-and-iram-budget)
9. [Troubleshooting](#troubleshooting)
10. [Repository layout](#repository-layout)
11. [Credits and license](#credits-and-license)

---

## What you get

- Full Bruce menu UI, themes, brightness, screensaver, LittleFS browser and WebUI.
- **Wi-Fi:** scan/connect, AP/STA WebUI, beacon spam, deauth/disassoc, TCP client/server,
  SOCKS4, MAC changer and the other network tools that do not need external hardware.
- **Bluetooth LE:** scanner, BLE HID keyboard (BadUSB over BLE), spam, sniffers and the BLE suite.
- **nRF24L01+PA+LNA:** Information, 2.4 GHz Spectrum, MouseJack, NRF Jammer and a raw SPI test.
- **IR transmit:** TV-B-Gone and Custom IR (`.ir` files in Flipper Zero format).
- **JS Runner** on the main menu: choose LittleFS or SD, then pick a `.js`/`.bjs` script.
- **Files**, **Clock**, **Timer**, **QR codes**, **RAM readout** in the status bar.

---

## Hardware and wiring

### Bill of materials

| Part | Recommendation | Notes |
|---|---|---|
| MCU board | ESP32 DevKit, 30 pins, ESP32-D0WD-V3, CP2102 | 4 MB flash, **no PSRAM** required |
| Display | ST7789V2, 240×280, 2.8" | 3.3 V logic, no touch needed |
| Buttons | 6 tactile switches | wired to GND, internal pull-ups |
| Radio | nRF24L01+PA+LNA with SMA antenna | **3.3 V only** |
| Capacitor | 220 µF / 16 V electrolytic | across the nRF24 VCC/GND, as close as possible |
| IR LED | 940 nm LED + resistor | transmitter only |
| Power | USB or 3.7 V Li-ion + boost | do not feed 5 V into the 3.3 V rail |

### Pin map

| Function | GPIO | Notes |
|---|---:|---|
| ST7789 CS | 5 | TFT_eSPI |
| ST7789 DC | 16 | |
| ST7789 RST | 4 | |
| ST7789 backlight | 17 | PWM brightness |
| Display SPI SCK | 18 | shared with nRF24 SCK |
| Display SPI MOSI | 23 | shared with nRF24 MOSI |
| Display SPI MISO | — | not connected; ST7789 only needs to receive |
| Button LEFT | 13 | to GND, `INPUT_PULLUP`, active LOW |
| Button UP | 14 | to GND |
| Button RIGHT | 27 | to GND |
| Button DOWN | 32 | to GND |
| Button OK | 25 | to GND |
| Button BACK | 33 | to GND |
| BOOT | 0 | short = OK, hold ≥650 ms = Back/Esc |
| IR transmitter | 26 | IR LED |
| nRF24 SCK | 22 | HSPI |
| nRF24 MISO | 34 | HSPI, input-only pin is fine for MISO |
| nRF24 MOSI | 21 | HSPI |
| nRF24 CSN | 15 | |
| nRF24 CE | 2 | |
| nRF24 IRQ | — | not used; status is polled over SPI |

> **GPIO21/22 are used by the nRF24.** The I²C bus is therefore disabled on this port. Do not
> connect I²C devices to 21/22 while the radio is installed.

### nRF24 module pinout

Looking at the module from the component side, with the antenna away from you, the 2×4 header is:

| Pin | Signal | Connect to |
|---:|---|---|
| 1 | GND | GND |
| 2 | VCC | **3.3 V**, never 5 V |
| 3 | CE | GPIO2 |
| 4 | CSN | GPIO15 |
| 5 | SCK | GPIO22 |
| 6 | MOSI | GPIO21 |
| 7 | MISO | GPIO34 |
| 8 | IRQ | not connected |

Solder the **220 µF capacitor directly across VCC and GND on the module**. The PA+LNA version
draws current spikes; without the capacitor it resets or returns `STATUS 0x00`.

### Wiring rules that save hours

- Use **one common GND**: all buttons and the nRF24 go to the same GND rail, then one wire to the
  ESP32 GND pin. Do not use different ground points around the board.
- Keep button wires short (5–15 cm). Long loose wires pick up noise and produce phantom presses.
- Solder a **100 nF** capacitor from each button GPIO to GND, right at the board. It is optional
  but makes the input much quieter.
- Keep the nRF24 antenna away from the display ribbon, the USB cable and the button wires.
- Do not hot-plug the nRF24 while the board is powered.
- The PA+LNA module gets warm in `NRF Jammer`; that mode transmits continuously. The firmware
  stops it automatically after 30 seconds.

---

## What works and what does not

### Works

- Menu, themes, display rotation/brightness, LittleFS, WebUI.
- Wi-Fi tools that only need the ESP32 radio.
- BLE scanner, BLE HID keyboard, spam and the BLE suite.
- IR **transmit** (`.ir` files in the filesystem root or any folder).
- Files: browse, open, rename, copy, delete, QR, hashes.
- JavaScript interpreter (mquickjs): `.js`/`.bjs` scripts, up to ~100 KB of engine memory.
- nRF24: raw SPI test, Spectrum, MouseJack, NRF Jammer.
- `JS Runner` main-menu app with LittleFS/SD selection and `.js` filtering.

### Does not work (hardware absent or deliberately removed)

- SD card — no socket on the board. The `JS Runner` still shows the SD option only if a card is
  detected.
- IR receive / IR recording — there is no receiver.
- RFID/NFC, PN532, ST25R3916.
- Sub-GHz / CC1101.
- GPS, microphone, Ethernet/W5500, LoRa.
- **BadUSB over USB** — the USB HID path is removed. BLE HID is kept.
- App Store menu entry — removed to save flash.

---

## Install from zero

This section assumes a blank ESP32 board, a fresh Windows PC and no previous Arduino setup.

### 1. Install Arduino IDE and the ESP32 core

1. Download and install **Arduino IDE 2.x** from <https://www.arduino.cc/en/software>.
2. Open **File → Preferences → Additional boards manager URLs** and add:
   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
3. Open **Tools → Board → Boards Manager**, search for **esp32** by Espressif and install
   **3.1.3** (or a later 3.x version).
4. In **Tools → Board** select **ESP32 Dev Module**.
5. Set:
   - **Flash size:** 4 MB
   - **Partition Scheme:** Huge APP (3 MB No OTA / 1 MB SPIFFS)
   - **Upload speed:** 921600 (or 115200 if uploads fail)
   - **Port:** the COM port that appears when the board is plugged in.

If no COM port appears, install the **CP210x USB to UART bridge** driver from Silicon Labs.

### 2. Install the libraries

Use **Tools → Manage Libraries** and install these (the versions are known-good, newer usually
works):

| Library | Version |
|---|---|
| ArduinoJson | 7.4.3 |
| ESP32Time | 2.0.6 |
| NTPClient | 3.2.1 |
| NimBLE-Arduino | 2.6.0 |
| Async TCP | 3.6.1 |
| ESP Async WebServer | 3.12.1 |
| IRremoteESP8266 | 2.9.0 |
| RF24 | 1.4.11 |
| LibSSH-ESP32 | 5.10.0 |
| Time | 1.6.1 |

**mquickjs** is not in Library Manager. Download it from
<https://github.com/BruceDevices/mquickjs> and install it as a ZIP library
(**Sketch → Include Library → Add .ZIP Library**), or copy it into
`Documents\Arduino\libraries\mquickjs`.

The sketch also uses the libraries bundled in [`libraries/`](libraries) — do not delete that
folder.

### 3. Get the source

Either clone the repository:

```powershell
git clone https://github.com/Kichunchik/bruceportinolib.git
cd bruceportinolib
```

or download the ZIP from GitHub and unpack it. The folder must contain `BruceESP32.ino`,
`build_opt.h`, `src/` and `libraries/`.

### 4. Build and flash with the script (recommended)

Open PowerShell in the repository folder:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build_flash.ps1
```

The script finds the `arduino-cli` bundled with Arduino IDE and your
`Documents\Arduino\libraries` automatically. If it cannot, pass them explicitly:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build_flash.ps1 `
  -Cli "C:\Path\To\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe" `
  -Libs "C:\Users\you\Documents\Arduino\libraries"
```

Common options:

```powershell
# another serial port
... -Port COM5

# flash the existing .build binary, do not recompile
... -SkipBuild

# wipe the build folder (needed after editing build_opt.h)
... -Clean
```

Artifacts and logs:

- firmware: `.build\BruceESP32.ino.bin`
- status: `.build-logs\status.log`
- compiler output: `.build-logs\out.log`, `.build-logs\err.log`
- linker map: `.build\firmware.map`

### 5. Manual `arduino-cli` build

```powershell
arduino-cli compile `
  --fqbn esp32:esp32:esp32:PartitionScheme=huge_app `
  --libraries "C:\Users\<you>\Documents\Arduino\libraries" `
  --build-path .build `
  --build-property "compiler.c.elf.extra_flags=-Wl,--allow-multiple-definition -Wl,--gc-sections -Wl,-Map=.build/firmware.map" `
  .
```

Run it **from the repository root** so the linker finds the patched `sections.ld`.

### Why a plain Arduino IDE build can fail

1. The project intentionally overrides `ieee80211_raw_frame_sanity_check`; the link needs
   `-Wl,--allow-multiple-definition`.
2. The stock ESP32 linker script puts `strftime`/`strptime` in IRAM, which overflows by a few
   hundred bytes. This repository ships a patched `sections.ld` that moves them to flash.

The IDE will compile the sources but may not link them without those two changes. Use
`build_flash.ps1` or the manual command above.

### `build_opt.h` changes require a clean build

`arduino-cli` does not track `build_opt.h` as a dependency. After changing any `-D` flag there,
run the script with `-Clean`, otherwise old objects are linked with the new flags and the build can
fail with undefined references.

---

## First boot and controls

- **LEFT / UP / RIGHT / DOWN** move the selection.
- **OK** (GPIO25) confirms.
- **BACK** (GPIO33) goes back.
- **BOOT** short press = OK; hold ≥650 ms = Back/Esc.
- The screen is used in landscape, rotation 1.

Good first checks:

1. **Other → NRF24 Test** — should show:
   ```
   SCK 22  MISO 34  MOSI 21
   CSN 15  CE 2
   begin: OK
   chip:  FOUND
   STATUS 0x0E
   write test 0x0C (want 0x0C)
   ```
2. **NRF24 → Spectrum** — draws a live 2.4 GHz band. This is receive-only and safe.
3. **JS Runner → LittleFS** — pick a `.js` file and run it.

If the NRF test shows `STATUS 0x00`, the MISO line is being held low: check MISO/CSN wiring, the
3.3 V supply and the 220 µF capacitor. `0xFF` means the module is not powered or MISO is floating.

---

## Using the firmware

### Uploading files to LittleFS

1. On the device: **Files → WebUI → AP mode**.
2. Connect a phone/PC to Wi-Fi **`BruceNet`**, password **`brucenet`**.
3. Open **<http://172.0.0.1>**.
4. Log in with **`admin` / `bruce`** if asked.
5. Choose **LittleFS** and upload `.js`, `.ir`, images and other files.

**Files → LittleFS** also lets you browse, rename, copy and delete files on the device.

### Running JavaScript

Main menu → **JS Runner**:

- **LittleFS** — file picker filtered to `.js` / `.bjs`.
- **SD Card** — shown only if a card is detected.
- **Scripts** — browse the usual script folders (`/scripts`, `/BruceScripts`, `/BruceJS`).

Memory tips for a 4 MB / no-PSRAM board:

- Start heavy scripts right after a reboot; the WebUI and BLE fragment the heap.
- The engine gets up to ~100 KB. `SyntaxError: not enough memory` means the script is too heavy
  or the heap is fragmented.
- Screen flicker in games is usually the script redrawing the whole screen every frame; there is
  no full framebuffer without PSRAM.

### IR files

**IR → Custom IR → LittleFS** opens the filesystem root, so `.ir` files uploaded there are
visible. Select a file, then **Choose cmd** to send one command or **Spam all** to send every
command. Files use the Flipper Zero `.ir` text format. Recording is not supported.

### nRF24 tools

| Menu item | What it does |
|---|---|
| Information | Disclaimer and module notes |
| Spectrum | Sweeps 2.4 GHz and draws channel load / waterfall |
| MouseJack | Scans for vulnerable wireless mice/keyboards and can inject HID |
| NRF Jammer | Transmits on selected 2.4 GHz channel sets; auto-stops after 30 s |
| Test (in Other) | Raw SPI read/write check, `STATUS`, `CONFIG`, pin dump |

`NRF Jammer` modes include `WiFi`, `BLEch`, `BLE Adv Pri`, `Bluetooth`, `USB`, `Video Stream`,
`RC`, `Zigbee` and `Full`. Use it only on your own equipment: jamming other people's radio is
illegal in most countries and can disrupt emergency services.

### RAM indicator

The status bar shows `RAM:xxxK` on the right — free internal heap in kilobytes. Below ~40 KB many
radio features will refuse to start. A reboot restores the largest contiguous block.

---

## Flash, RAM and IRAM budget

Partition scheme: **Huge APP (3 MB No OTA / 1 MB SPIFFS)**.

```
nvs        20 KB
otadata     8 KB
app0     3072 KB   (0x300000)  firmware
spiffs    896 KB   (0x0E0000)  LittleFS
coredump   64 KB
```

Current build: about **3.07 MB** of the 3 MB application partition, leaving roughly **75–80 KB**
free. Static RAM is about **25%**. Adding a large feature usually means removing another one.

IRAM is the tight resource. The patched `sections.ld` keeps newlib's `strftime`/`strptime` in
flash instead of IRAM. If you see an IRAM overflow, make sure the build was started from the
repository root and that `.build/firmware.map` shows `libc_a-strftime.o` in `.flash.text`.

JavaScript engine sizing (no PSRAM):

| Largest free block | Engine allocation |
|---|---|
| ≥ 112 KB | 100 KB |
| 80–112 KB | largest − 12 KB |
| 16–80 KB | largest / 2 |

A fresh boot on a 4 MB board gives roughly 140 KB free heap and a ~110 KB largest contiguous
block. After the WebUI the largest block can drop to ~69 KB, so run memory-hungry scripts early.

---

## Troubleshooting

**`STATUS 0x00` in NRF24 Test.**
MISO is held low. Check MISO (GPIO34) and CSN (GPIO15) wiring, make sure the module has 3.3 V,
and that the 220 µF capacitor is across VCC/GND at the module. A dead module usually gives
`0xFF`, not `0x00`.

**`STATUS 0xFF`.**
No power or MISO floating. Check VCC/GND and the MISO wire.

**Phantom button presses.**
Use one common GND, shorten the wires, add 100 nF from each GPIO to GND, and resolder weak Dupont
joints. The firmware only debounces for 25 ms; it no longer tries to mask bad wiring.

**Upload stops with `The chip stopped responding`.**
Retry `build_flash.ps1 -SkipBuild`. If it repeats, use another USB cable/port, lower the upload
speed to 115200, or hold BOOT while plugging the board in.

**`Low RAM: free BLE/SD first` when starting Wi-Fi or BLE.**
The radio needs a large contiguous DMA block. Exit the WebUI/BLE screens or reboot.

**`undefined reference to ramProfileLog` after enabling `ENABLE_RAM_LOGGING`.**
Incremental build; run with `-Clean`.

**Link error about `.flash.appdesc` or IRAM overflow.**
The patched `sections.ld` was not picked up or a second linker script was added. Build from the
repository root with the script.

**Build hangs or stops with `exit status 0xffffffff`.**
Windows sometimes leaves compiler children suspended. `build_flash.ps1` resumes them and logs
`REVIVED suspended ...` in `status.log`.

---

## Repository layout

```
BruceESP32.ino            sketch entry point
build_opt.h               board/pins/feature flags (changing it needs -Clean)
build_flash.ps1           build + flash driver (arduino-cli)
sections.ld               patched linker script (strftime/strptime → flash)
src/                      firmware sources
include/                  headers, including the generated include/webFiles.h
libraries/                bundled libraries used by the sketch
original_modules/         original Bruce module sources, kept for reference (not compiled)
pin_probe/                standalone wiring/button/SPI diagnostic sketch
hw_test/                  standalone hardware test sketch (Adafruit ST7789 + RF24)
```

`.build/`, `.build-logs/` and the temporary `.build-test`/`.build-probe` folders are ignored.
`original_modules/` is tracked: it archives upstream modules that this port does not compile, so
no source is lost. It lives outside `src/`, so Arduino never builds it.

---

## Credits and license

- Based on **Bruce** by pr3y and contributors — <https://github.com/pr3y/Bruce>.
- JavaScript engine: **mquickjs** — <https://github.com/BruceDevices/mquickjs>.
- Porting, tuning and debugging were assisted by AI tools: **OpenCode** (agent harness),
  **DeepSeek** (model) and **Codex**.
- The project is distributed under the **GNU AGPL-3.0** (see `LICENSE`), inherited from Bruce.
  Private backups are fine; if you distribute binaries based on this code, the AGPL requires
  making the corresponding source available.
