# BruceESP32 — Bruce firmware as an Arduino sketch

> **Forked from [pr3y/Bruce](https://github.com/pr3y/Bruce)** — this repository is a
> hardware-specific port of Bruce (ESP32 DevKit + ST7789), not a standalone project.

**English** | [Русский](README.ru.md)

A personal port of the [Bruce](https://github.com/pr3y/Bruce) multi-tool firmware that builds as a
plain **Arduino sketch** for a generic **ESP32 Dev Module**:
ESP32-D0WD-V3, CP2102 USB-UART, 4 MB flash, **no PSRAM**, a 2.8" **ST7789** display and a 4-pad
capacitive touch panel.

This is **not** an official Bruce build. The board has no SD card, RFID/NFC, Sub-GHz, NRF24, GPS,
microphone or Ethernet hardware, so those features are either compiled out or left as harmless
no-op stubs (the stubs are required because the pre-generated JavaScript stdlib references them).

---

## Table of contents

1. [Hardware](#hardware)
2. [What works / what does not](#what-works--what-does-not)
3. [Flash and RAM budget](#flash-and-ram-budget)
4. [Building](#building)
5. [Flashing and serial console](#flashing-and-serial-console)
6. [Using the firmware](#using-the-firmware)
7. [Troubleshooting](#troubleshooting)
8. [Repository layout](#repository-layout)
9. [Credits and license](#credits-and-license)

---

## Hardware

| Function | GPIO | Notes |
|---|---:|---|
| ST7789: CS / DC / RST / backlight | 5 / 16 / 4 / 17 | TFT_eSPI, SPI 40 MHz |
| SPI bus: MOSI / SCLK / MISO | 23 / 18 / 19 | |
| Capacitive pads: left / up / right / down | 13 / 14 / 27 / 32 | `touchRead()` |
| BOOT button | 0 | select; long press ≈ back/Esc |
| IR transmitter | 26 | IR LED (TX only) |
| IR receiver | — | not connected / not supported |
| SD card | — | not present |
| I²C (SDA / SCL) | 21 / 22 | free for external modules |

**Display.** The panel is 240×280 (portrait). After rotation 1 the UI works in **270×230 px** with a
5 px margin. Some ST7789 panels need an offset; if the image is shifted, adjust it in
`Config → Display & UI → Menu Layout`. Boot log prints the resolved geometry:
`[DISPLAY] rotation=1 driver=270x230 ui=270x230 margin=5`.

**Input.** Four capacitive pads move the selection in the direction they are mounted
(left / up / right / down). A short **BOOT** press is *select/OK*, holding it for ≥650 ms is
*back/Esc*.

## What works / what does not

Working:

- Full menu UI, themes, display settings, brightness, power saving, LittleFS browser.
- **Wi-Fi**: scan and connect, **WebUI** (AP and STA), beacon spam, deauth/disassoc, TCP
  client/server, SOCKS4, MAC changer and other network tools.
- **BLE**: scanner, BLE HID keyboard (BadUSB over BLE), spam, sniffers and the BLE suite.
- **IR transmit**: TV-B-Gone and Custom IR (`.ir` files in Flipper Zero format).
- **Files**: view, rename, copy, delete, QR codes, CRC32/MD5, WebUI upload.
- **JavaScript interpreter** (mquickjs) for BruceJS `.js` games/apps.
- **RAM readout** in the status bar (see below).

Not available (hardware absent or deliberately removed):

- **IR receive** ("IR Read") and IR jammer — there is no receiver driver in this port.
  `.ir` files can only be transmitted, not recorded.
- RFID / PN532, Sub-GHz / CC1101, NRF24, GPS, microphone, SD card, Ethernet / W5500.
- **BadUSB over USB** — the USB HID part is removed; BLE HID is kept.
- App Store menu entry (removed to save flash).

## Flash and RAM budget

Partition scheme: **Huge APP (3 MB No OTA / 1 MB SPIFFS)** — `PartitionScheme=huge_app`.

```
nvs        20 KB
otadata     8 KB
app0     3072 KB   (0x300000)  firmware
spiffs    896 KB   (0x0E0000)  LittleFS
coredump   64 KB
```

Current build: **3,044,160 B (96%)** of 3,145,728 B, static RAM **82,564 B (25%)**.
There is ~99 KB of free application space, so new large features need something else removed.

IRAM is the tight resource. The stock ESP32 linker script forces newlib's `strftime`/`strptime`
into internal RAM; that overflowed IRAM by a few hundred bytes. This port therefore keeps a
**patched copy of `sections.ld` in the sketch root** which lets those two objects live in flash.
IRAM usage is now 125,311 of 131,072 B.

JavaScript engine sizing (no PSRAM):

| Largest free block | Engine allocation |
|---|---|
| ≥ 112 KB | 100 KB |
| 80–112 KB | `largest − 12 KB` |
| 16–80 KB | `largest / 2` |

A 4 MB / no-PSRAM board boots with roughly 140 KB free heap and a 110 KB largest contiguous
block, which gives the engine ~96 KB — enough for typical games. After using the WebUI the heap
is fragmented (largest block drops to ~69 KB), so heavy scripts should be started right after a
reboot.

## Building

### Prerequisites

- **Arduino IDE 2.x** (its bundled `arduino-cli` 1.6.x is used by the build script) or any
  `arduino-cli` ≥ 1.6.
- **esp32 core 3.1.3** (`esp32:esp32`).
- Libraries in the Arduino sketchbook (`Documents/Arduino/libraries`):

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
  | **mquickjs** | **0.0.6** (`https://github.com/BruceDevices/mquickjs`) |

  The sketch also uses the libraries bundled in `./libraries`
  (`DisplayDrivers`, `HAL`, `TFT_eSPI`, `PNGdec`, `mquickjs_headers`, …).

### Recommended: `build_flash.ps1`

```powershell
# build and flash to COM3
powershell -NoProfile -ExecutionPolicy Bypass -File .\build_flash.ps1

# another port
powershell -NoProfile -ExecutionPolicy Bypass -File .\build_flash.ps1 -Port COM5

# flash the already built binary
powershell -NoProfile -ExecutionPolicy Bypass -File .\build_flash.ps1 -SkipBuild

# wipe the build directory first (needed after editing build_opt.h)
powershell -NoProfile -ExecutionPolicy Bypass -File .\build_flash.ps1 -Clean
```

Artifacts: build directory `.build`, logs in `.build-logs` (`status.log`, `out.log`, `err.log`),
linker map in `.build/firmware.map`.

### What the script does

- Works around compilers that Windows occasionally leaves suspended (resumes them and logs it).
- Builds with:

  ```
  --fqbn esp32:esp32:esp32:PartitionScheme=huge_app
  --build-property compiler.c.elf.extra_flags=-Wl,--allow-multiple-definition -Wl,--gc-sections -Wl,-Map=.build/firmware.map
  ```

- Copies the patched `sections.ld` into the build directory. The linker resolves the stock
  `-T sections.ld` **relative to its working directory before `-L` paths**, so the patched script
  is picked up without touching the toolchain.
- Uploads at 921600 baud and treats `Hash of data verified` as success.

### Manual arduino-cli

```powershell
arduino-cli compile `
  --fqbn esp32:esp32:esp32:PartitionScheme=huge_app `
  --libraries C:\Users\<you>\Documents\Arduino\libraries `
  --build-path .build `
  --build-property "compiler.c.elf.extra_flags=-Wl,--allow-multiple-definition -Wl,--gc-sections -Wl,-Map=.build/firmware.map" `
  .
```

Run it **from the sketch directory** so `-T sections.ld` resolves to the patched copy.

### Why a plain Arduino IDE build fails

1. Without `--allow-multiple-definition` the link dies on the project's intentional override of
   `ieee80211_raw_frame_sanity_check`.
2. Without the patched `sections.ld`, the link overflows IRAM by a few hundred bytes.

So the firmware must be built with this repository's script (or an equivalent `arduino-cli`
invocation). The IDE will compile the sources but cannot produce a valid binary as-is.

### Important: `build_opt.h` changes require a clean build

`arduino-cli`'s incremental build **does not track `build_opt.h`**, so changing a `-D` flag there
leaves old objects compiled with the previous flags and the link can fail with "undefined
reference". Always use `-Clean` after editing `build_opt.h`.

## Flashing and serial console

- Port: CP2102 → `COM3` (check Device Manager).
- Upload: `build_flash.ps1 -SkipBuild` (or the full command above).
- Serial monitor: **115200** baud.

Useful boot/live log tags:

| Tag | Meaning |
|---|---|
| `[PSRAM]` | PSRAM detection and initial internal heap |
| `[RAMLOG]` | heap/free/largest per boot stage, when `ENABLE_RAM_LOGGING` is defined |
| `[RAM] menu …` | heap snapshot after returning to the main menu |
| `[RAM] Wi-Fi refused …` | Wi-Fi bring-up refused: not enough contiguous DMA memory |
| `[DISPLAY]` | resolved display driver geometry |

## Using the firmware

### Uploading files (LittleFS)

1. On the device: `Files → WebUI → AP mode`.
2. Connect a phone/PC to Wi-Fi **`BruceNet`**, password **`brucenet`**.
3. Open **`http://172.0.0.1`** (login `admin` / `bruce` if asked).
4. Choose **LittleFS** and upload files (`.js`, `.ir`, images, …).

`Files → LittleFS` also lets you browse, rename, copy, delete and open files on the device.

### Running JavaScript apps

`Files → LittleFS → <file>.js → JS Script Run`

- Works with BruceJS `.js` files (dino, Flappy, etc.).
- Launch memory-hungry scripts right after a reboot — WebUI/BLE leave the heap fragmented.
- On this board the engine gets up to ~96 KB. `SyntaxError: not enough memory` means the script
  needs more than that (a reboot usually helps; a too-heavy script needs to be simplified).
- Screen flicker in games is a **script** issue (full-screen redraw every frame), not a firmware
  bug: the ESP32 without PSRAM cannot use a full framebuffer.

### IR files

`IR → Custom IR → LittleFS` opens the **filesystem root** (the old hard-coded `/BruceIR` jump was
removed), so `.ir` files uploaded to the root are visible. Select a file, then:

- **Choose cmd** — pick a button from the file and transmit it;
- **Spam all** — transmit every command in the file.

Files use the Flipper Zero `.ir` text format. Receiving/recording is not supported in this port.

### RAM indicator

The status bar shows `RAM:xxxK` on the right — free **internal** heap in kilobytes, refreshed
whenever the screen is redrawn. Useful to catch fragmentation early: below ~40 KB many radio
features will refuse to start.

## Troubleshooting

**`Low RAM: free BLE/SD first`** when starting Wi-Fi or BLE.
The radio needs a large *contiguous* DMA-capable block, not just free bytes. Stop the WebUI, exit
BLE screens, or reboot. A reboot always restores ~110 KB of contiguous memory.

**Link error: `undefined reference to ramProfileLog`** after enabling `ENABLE_RAM_LOGGING`.
The build was incremental; rebuild with `-Clean`.

**Link error: `.flash.appdesc section must be placed at the beginning of the rodata segment`.**
A second linker script was added before `sections.ld`, so output sections got duplicated. Build
only with the stock flag set plus the patched `sections.ld` in the working directory.

**IRAM overflow at link time.**
The patched `sections.ld` was not picked up (wrong working directory). Confirm in
`.build/firmware.map` that `libc_a-strftime.o` sits in `.flash.text`, not `.iram0.text`.

**Build stops with `exit status 0xffffffff` / "frozen" processes.**
Windows sometimes leaves compiler children suspended; `build_flash.ps1` resumes them. The script
no longer kills `g++`/`gcc` driver processes (they mostly wait for children and look idle).

## Repository layout

```
BruceESP32.ino            sketch entry point
build_opt.h               board/pins/feature flags (changing it needs -Clean)
build_flash.ps1           build + flash driver (arduino-cli)
sections.ld               patched linker script (strftime/strptime → flash)
sections_local.ld         same file, kept as an explicit copy
src/                      firmware sources
include/                  headers, including the generated include/webFiles.h
libraries/                bundled libraries used by the sketch
original_modules/         original Bruce module sources, kept for reference (not compiled)
embedded_resources/       web UI sources (not needed for a build — webFiles.h is committed)
unsupported_sources/      reference copies of upstream libraries / original Bruce (not compiled)
```

`.build/`, `.build-logs/`, `embedded_resources/` and `unsupported_sources/` are not tracked.
`original_modules/` **is** tracked: it archives every upstream module (`core/`, `modules/`) that this
port does not compile, so no source is lost. It lives outside `src/`, therefore Arduino never
builds it.

## Credits and license

- Based on **Bruce** by pr3y and contributors — <https://github.com/pr3y/Bruce>.
- JavaScript engine: **mquickjs** — <https://github.com/BruceDevices/mquickjs>.
- Porting, tuning and debugging were assisted by AI tools: **OpenCode** (agent harness),
  **DeepSeek** (model) and **Codex**.
- The project is distributed under the **GNU AGPL-3.0** (see `LICENSE`), inherited from Bruce.
  Private backups are fine; if you distribute binaries based on this code, the AGPL requires
  making the corresponding source available.
