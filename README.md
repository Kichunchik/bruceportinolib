# BruceESP32 — Bruce for a DIY ESP32 handheld

> **Forked from [pr3y/Bruce](https://github.com/pr3y/Bruce).** This is a
> hardware-specific port of the Bruce multi-tool firmware, not an official Bruce
> build. The upstream project is the place to look for new features and for
> support on other boards.

**English** | [Русский](README.ru.md)

This port turns a cheap ESP32 DevKit into a small Bruce handheld: a 2.8" ST7789
screen, six push buttons, an nRF24L01+PA+LNA radio and an IR LED. It builds as a
plain **Arduino sketch** (no PlatformIO, no custom board definition) and flashes
with a dialog-driven PowerShell script that asks you for the project folder, the
toolchain, the libraries and the port.

The board has **4 MB flash and no PSRAM**. That is enough for the menu, Wi-Fi,
BLE, IR transmit, the JavaScript interpreter and the nRF24 tools. Everything that
needs hardware this build does not have is compiled out or left as a harmless
stub.

---

## Table of contents

1. [Features](#features)
2. [Hardware](#hardware)
3. [Wiring](#wiring)
4. [What works and what does not](#what-works-and-what-does-not)
5. [Install from zero](#install-from-zero)
6. [Build and flash](#build-and-flash)
7. [Using the script](#using-the-script)
8. [First boot and controls](#first-boot-and-controls)
9. [Using the firmware](#using-the-firmware)
10. [Flash, RAM and IRAM](#flash-ram-and-iram)
11. [Troubleshooting](#troubleshooting)
12. [Repository layout](#repository-layout)
13. [Credits and license](#credits-and-license)

---

## Features

- The complete Bruce menu, themes, brightness, screensaver and status bar.
- **Wi-Fi:** scan and connect, WebUI in AP and STA mode, beacon spam,
  deauth/disassoc, TCP client/server, SOCKS4, MAC changer and the other tools
  that only need the ESP32 radio.
- **Bluetooth LE:** scanner, BLE HID keyboard (BadUSB over BLE), spammers,
  sniffers and the BLE suite.
- **nRF24L01+PA+LNA:** Information, 2.4 GHz Spectrum, MouseJack, NRF Jammer and
  a raw SPI test.
- **IR transmit:** TV-B-Gone and Custom IR (`.ir` files in Flipper Zero format).
- **JS Runner** as a main-menu app: choose LittleFS or SD, then a `.js`/`.bjs`
  script.
- **Files:** browse, open, rename, copy, delete, QR codes and hashes.
- **Clock**, **Timer**, RAM readout in the status bar.

---

## Hardware

### Bill of materials

| Part | What to buy | Notes |
|---|---|---|
| MCU board | ESP32 DevKit, 30 pins, ESP32-D0WD-V3, CP2102 | 4 MB flash, PSRAM not needed |
| Display | ST7789V2, 2.8", 240×280 | 3.3 V logic, touch panel not used |
| Buttons | 6 tactile switches | one side to GND, internal pull-ups |
| Radio | nRF24L01+PA+LNA with SMA antenna | **3.3 V only**, never 5 V |
| Capacitor | 220 µF / 16 V electrolytic | across the nRF24 VCC/GND pins, as close as possible |
| IR LED | 940 nm LED + series resistor | transmit only |
| Power | USB, or 3.7 V Li-ion with a boost converter | do not feed 5 V into the 3.3 V rail |
| Enclosure | printable or project box | leave room for the antenna and the capacitor |

The PA+LNA radio draws current spikes. Without the capacitor it browns out and
answers `STATUS 0x00` on SPI.

### Pin map

| Function | GPIO | Notes |
|---|---:|---|
| ST7789 CS | 5 | TFT_eSPI |
| ST7789 DC | 16 | |
| ST7789 RST | 4 | |
| Backlight | 17 | PWM brightness |
| Display SPI SCK | 18 | separate bus from the radio |
| Display SPI MOSI | 23 | |
| Display SPI MISO | — | not connected, the panel only receives |
| Button LEFT | 13 | to GND, `INPUT_PULLUP`, pressed = LOW |
| Button UP | 14 | to GND |
| Button RIGHT | 27 | to GND |
| Button DOWN | 32 | to GND |
| Button OK | 25 | to GND |
| Button BACK | 33 | to GND |
| BOOT | 0 | short press = OK, hold ≥ 650 ms = Back/Esc |
| IR transmitter | 26 | IR LED |
| nRF24 SCK | 22 | HSPI |
| nRF24 MISO | 34 | HSPI, input-only pin is fine |
| nRF24 MOSI | 21 | HSPI |
| nRF24 CSN | 15 | |
| nRF24 CE | 2 | |
| nRF24 IRQ | — | not used, the status is polled over SPI |

> **GPIO21 and GPIO22 belong to the nRF24.** The I²C bus is therefore disabled
> in this port. Do not attach I²C devices to 21/22 while the radio is installed.

### nRF24 module pinout

Looking at the module from the component side with the antenna pointing away
from you, the 2×4 header is:

| Pin | Signal | Connect to |
|---:|---|---|
| 1 | GND | GND |
| 2 | VCC | **3.3 V** |
| 3 | CE | GPIO2 |
| 4 | CSN | GPIO15 |
| 5 | SCK | GPIO22 |
| 6 | MOSI | GPIO21 |
| 7 | MISO | GPIO34 |
| 8 | IRQ | not connected |

Solder the 220 µF capacitor **directly across VCC and GND on the module**.

---

## Wiring

```text
ESP32 DevKit                         ST7789 (240x280)
   3V3  ---------------------------  VCC
   GND  ---------------------------  GND
   G5   ---------------------------  CS
   G16  ---------------------------  DC
   G4   ---------------------------  RST
   G17  ---------------------------  BLK (backlight)
   G18  ---------------------------  SCL / SCK
   G23  ---------------------------  SDA / MOSI

ESP32 DevKit                         nRF24L01+PA+LNA
   3V3  ---+-----------------------  VCC (pin 2)   +-- 220 uF --+
   GND  ---+--- GND ----------------+ GND (pin 1)   +-----------+
   G2   ---------------------------  CE  (pin 3)
   G15  ---------------------------  CSN (pin 4)
   G22  ---------------------------  SCK (pin 5)
   G21  ---------------------------  MOSI(pin 6)
   G34  ---------------------------  MISO(pin 7)
                                      IRQ (pin 8) not connected

Buttons (all six, identical):
   GPIO 13 / 14 / 27 / 32 / 25 / 33  ----[ button ]---- GND
```

### Rules that save hours

- Use **one common ground**: every button and the radio go to the same GND
  rail, then one wire to the ESP32.
- Keep button wires short, 5–15 cm. Long loose wires pick up noise.
- Optional but effective: 100 nF from each button GPIO to GND at the board.
- Keep the antenna away from the display flex cable, the USB cable and the
  button wires.
- Never hot-plug the nRF24 while the board is powered.
- The PA+LNA module gets warm in `NRF Jammer`; that mode transmits constantly
  and stops itself after 30 seconds.

---

## What works and what does not

### Works

- Menu, themes, rotation, brightness, LittleFS, WebUI.
- Wi-Fi tools that only need the internal radio.
- BLE scanner, BLE HID keyboard, spam and the BLE suite.
- IR transmit (`.ir` files in the filesystem root or any folder).
- Files: browse, open, rename, copy, delete, QR, hashes.
- JavaScript interpreter (mquickjs): `.js`/`.bjs`, about 100 KB of engine memory.
- nRF24: SPI test, Spectrum, MouseJack, NRF Jammer.
- JS Runner main-menu app with LittleFS/SD selection and `.js` filtering.

### Does not work

Missing hardware or deliberately removed to fit the 4 MB flash:

- SD card — there is no socket. The SD entry only appears if a card is detected.
- IR receive and recording — no receiver.
- RFID/NFC (PN532, ST25R3916), Sub-GHz (CC1101), GPS, microphone, Ethernet,
  LoRa.
- **BadUSB over USB** — the USB HID path is removed. BLE HID is kept.
- App Store entry — removed to save flash.

---

## Install from zero

This chapter assumes a blank ESP32 board, a fresh Windows PC and no previous
Arduino setup.

### 1. Install Arduino IDE and the ESP32 core

1. Download and install **Arduino IDE 2.x** from
   <https://www.arduino.cc/en/software>.
2. Open **File → Preferences → Additional boards manager URLs** and add:
   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
3. Open **Tools → Board → Boards Manager**, search for **esp32** by Espressif
   and install version **3.1.3** (or a later 3.x).
4. Select **Tools → Board → ESP32 Dev Module**.
5. Set:
   - **Flash size:** 4 MB
   - **Partition Scheme:** Huge APP (3 MB No OTA / 1 MB SPIFFS)
   - **Upload speed:** 921600 (drop to 115200 if uploads fail)
   - **Port:** the COM port that appears when the board is plugged in

If no port appears, install the **CP210x USB to UART bridge** driver from
Silicon Labs (CH340 boards need the CH340 driver instead).

### 2. Install the libraries

Use **Tools → Manage Libraries**:

| Library | Tested version |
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

The sketch also uses the libraries bundled in [`libraries/`](libraries); do not
delete that folder.

### 3. Get the source

Clone the repository, or download the ZIP from GitHub and unpack it:

```powershell
git clone https://github.com/Kichunchik/bruceportinolib.git
cd bruceportinolib
```

The folder must contain `BruceESP32.ino`, `build_opt.h`, `sections.ld`, `src/`
and `libraries/`.

---

## Build and flash

Open PowerShell in the repository folder and run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build_flash.ps1
```

The script is interactive by design. It asks, in this order:

1. **Project folder** — where the `.ino` lives. Press Enter to accept the folder
   the script is in.
2. **arduino-cli.exe** — the copy bundled with the Arduino IDE is suggested.
3. **Arduino libraries folder** — `Documents\Arduino\libraries` is suggested.
   Type `-` to build with the bundled libraries only.
4. **Serial port** — a numbered list of detected ports plus `[0] no upload`.
5. **Upload speed** — 921600 by default.
6. **Confirmation** — a summary of every path and the port, then `Start? [Y/n]`.

Nothing is written or flashed before you confirm.

### Script options

Every question can be answered on the command line. The script then only asks
for what is still missing.

| Option | Meaning |
|---|---|
| `-Sketch <folder>` | project folder |
| `-Cli <path>` | path to `arduino-cli.exe` |
| `-Libs <folder>` | Arduino libraries folder |
| `-Port <COMx>` | serial port (skips the port question) |
| `-UploadSpeed <baud>` | upload baud rate, e.g. `115200` |
| `-Fqbn <fqbn>` | override the board / partition scheme |
| `-BuildPath <folder>` | build folder, default `<project>\.build` |
| `-SkipBuild` | flash the existing binary, do not compile |
| `-Clean` | wipe the build folder first |
| `-NoUpload` | compile only |
| `-NoPrompt` | never ask; use switches and detection (automation) |
| `-Erase` | full chip erase with esptool before uploading |
| `-Monitor` | open a serial monitor after flashing |
| `-MonitorBaud <baud>` | monitor speed, 115200 by default |
| `-ListPorts` | print serial ports and exit |
| `-FlashBin <file> -Offset <addr>` | flash a prebuilt `.bin` with esptool |
| `-Verify` | let esptool verify the write |
| `-KillStale` | kill leftover compiler processes first |

Examples:

```powershell
# flash the binary from the last build on a known port
.\build_flash.ps1 -SkipBuild -Port COM5

# compile only, no board needed
.\build_flash.ps1 -NoPrompt -NoUpload

# slow, reliable upload for fussy USB-serial chips
.\build_flash.ps1 -UploadSpeed 115200

# flash a prebuilt image on a machine without the toolchain
.\build_flash.ps1 -FlashBin .\firmware.bin -Port COM5

# flash, then watch the serial log
.\build_flash.ps1 -Monitor
```

### Machine-local defaults

Create `build_flash.local.ps1` next to the script (there is an example file)
to keep your own port and paths. It is **git-ignored**, so your machine details
never reach the repository:

```powershell
$LocalPort = 'COM5'
$LocalLibs = 'C:\Users\you\Documents\Arduino\libraries'
```

In the dialog these values are offered as the suggested answers; with
`-NoPrompt` they are used directly.

### Outputs

- firmware: `<project>\.build\BruceESP32.ino.bin`
- status: `.build-logs\status.log`
- compiler output: `.build-logs\out.log`, `.build-logs\err.log`
- linker map: `.build\firmware.map`

### Manual arduino-cli build

If you prefer the command line directly:

```powershell
arduino-cli compile `
  --fqbn esp32:esp32:esp32:PartitionScheme=huge_app `
  --libraries "C:\Users\<you>\Documents\Arduino\libraries" `
  --build-path .build `
  --build-property "compiler.c.elf.extra_flags=-Wl,--allow-multiple-definition -Wl,--gc-sections -Wl,-Map=.build/firmware.map" `
  .
```

Run it **from the repository root** so the linker finds the patched
`sections.ld`.

### Why a plain Arduino IDE build can fail

1. The project overrides `ieee80211_raw_frame_sanity_check`, so the link needs
   `-Wl,--allow-multiple-definition`.
2. The stock ESP32 linker script puts `strftime`/`strptime` into IRAM, which
   overflows by a few hundred bytes here. The repository ships a patched
   `sections.ld` that moves them to flash.

The IDE compiles the sources but may not link them without those two changes.
Use the script or the manual command above.

### `build_opt.h` changes require a clean build

`arduino-cli` does not track `build_opt.h` as a dependency. After changing any
`-D` flag there, run with `-Clean`, otherwise old objects are linked with new
flags and the build can fail with undefined references.

---

## First boot and controls

- **LEFT / UP / RIGHT / DOWN** move the selection.
- **OK** (GPIO25) confirms.
- **BACK** (GPIO33) goes back.
- **BOOT** short press = OK; hold ≥ 650 ms = Back/Esc.
- The display runs in landscape, rotation 1.

Good first checks:

1. **Other → NRF24 Test** should print:
   ```text
   SCK 22  MISO 34  MOSI 21
   CSN 15  CE 2
   begin: OK
   chip:  FOUND
   STATUS 0x0E
   write test 0x0C (want 0x0C)
   ```
2. **NRF24 → Spectrum** draws a live 2.4 GHz band. Receive only, safe.
3. **JS Runner → LittleFS** lists `.js` files and runs one.

`STATUS 0x00` means MISO is held low: check the MISO/CSN wiring, 3.3 V and the
220 µF capacitor. `0xFF` means the module has no power or MISO is floating.

---

## Using the firmware

### Uploading files to LittleFS

1. On the device: **Files → WebUI → AP mode**.
2. Connect a phone or PC to Wi-Fi **`BruceNet`**, password **`brucenet`**.
3. Open **<http://172.0.0.1>**.
4. Log in with **`admin`** / **`bruce`** if asked.
5. Choose **LittleFS** and upload `.js`, `.ir`, images and other files.

**Files → LittleFS** also lets you browse, rename, copy and delete files on the
device.

### Running JavaScript

Main menu → **JS Runner**:

- **LittleFS** — file picker filtered to `.js`/`.bjs`.
- **SD Card** — shown only when a card is detected.
- **Scripts** — browse the usual script folders (`/scripts`, `/BruceScripts`,
  `/BruceJS`).

Memory tips for a 4 MB board without PSRAM:

- Start heavy scripts right after a reboot; the WebUI and BLE fragment the heap.
- The engine gets up to about 100 KB. `SyntaxError: not enough memory` means the
  script is too heavy or the heap is fragmented.
- Screen flicker in games is usually the script redrawing everything every
  frame; there is no full framebuffer without PSRAM.

### IR files

**IR → Custom IR → LittleFS** opens the filesystem root, so `.ir` files uploaded
there are visible. Select a file, then **Choose cmd** to send one command or
**Spam all** to send every command. The format is Flipper Zero text `.ir`.
Recording is not supported.

### nRF24 tools

| Menu item | What it does |
|---|---|
| Information | Disclaimer and module notes |
| Spectrum | Sweeps 2.4 GHz and draws channel load / waterfall |
| MouseJack | Scans for vulnerable wireless mice/keyboards and can inject HID |
| NRF Jammer | Transmits on selected channel sets; stops after 30 s |
| Test (in Other) | Raw SPI read/write check, `STATUS`, `CONFIG`, pin dump |

`NRF Jammer` modes include `WiFi`, `BLEch`, `BLE Adv Pri`, `Bluetooth`, `USB`,
`Video Stream`, `RC`, `Zigbee` and `Full`. Use it only on your own equipment:
jamming other people's radio is illegal in most countries and can disrupt
emergency services.

### RAM indicator

The status bar shows `RAM:xxxK` on the right, the free internal heap in
kilobytes. Below roughly 40 KB many radio features refuse to start. A reboot
restores the largest contiguous block.

---

## Flash, RAM and IRAM

Partition scheme: **Huge APP (3 MB No OTA / 1 MB SPIFFS)**.

```text
nvs        20 KB
otadata     8 KB
app0     3072 KB   (0x300000)  firmware
spiffs    896 KB   (0x0E0000)  LittleFS
coredump   64 KB
```

The full build is about **3.07 MB**, which leaves roughly **75–80 KB** free in
the application partition. Static RAM is about **25%**. Adding a large feature
usually means removing another one.

IRAM is the tight resource. The patched `sections.ld` keeps newlib's
`strftime`/`strptime` in flash instead of IRAM. If you see an IRAM overflow,
make sure the build was started from the repository root and that
`.build\firmware.map` shows `libc_a-strftime.o` in `.flash.text`.

JavaScript engine sizing (no PSRAM):

| Largest free block | Engine allocation |
|---|---|
| ≥ 112 KB | 100 KB |
| 80–112 KB | largest − 12 KB |
| 16–80 KB | largest / 2 |

A fresh boot gives roughly 140 KB free heap and a ~110 KB largest block. After
opening the WebUI the largest block can drop to ~69 KB, so run memory-hungry
scripts early.

---

## Troubleshooting

**`STATUS 0x00` in NRF24 Test.**
MISO is held low. Check MISO (GPIO34) and CSN (GPIO15) wiring, the 3.3 V supply
and the 220 µF capacitor at the module. A dead module usually gives `0xFF`.

**`STATUS 0xFF`.**
No power, or MISO floating. Check VCC/GND and the MISO wire.

**Phantom button presses.**
Use one common ground, shorter wires, 100 nF from each GPIO to GND, and resolder
weak Dupont joints. The firmware only debounces for 25 ms; it does not try to
mask bad wiring.

**The script cannot find the board / the port list is empty.**
Install the USB-serial driver (CP210x or CH340), try another USB cable that
carries data, and check Device Manager. Press Enter and pick a port from the
list, or pass `-Port COMx`.

**Upload stops with `The chip stopped responding`.**
Retry with `-SkipBuild`, lower the speed (`-UploadSpeed 115200`), use another
USB port, or hold BOOT while plugging the board in.

**`Low RAM: free BLE/SD first` when starting Wi-Fi or BLE.**
The radio needs a large contiguous DMA block. Exit the WebUI/BLE screens or
reboot.

**`undefined reference to ramProfileLog`.**
Incremental build after changing flags; run with `-Clean`.

**Link error about `.flash.appdesc` or an IRAM overflow.**
The patched `sections.ld` was not picked up. Build from the repository root with
the script.

**Build hangs or exits with `exit status 0xffffffff`.**
Windows sometimes leaves compiler children suspended. The script resumes them
and logs `REVIVED suspended ...` in `.build-logs\status.log`; if it still hangs,
close the Arduino IDE and run with `-KillStale`.

**Everything builds but nothing appears on the screen.**
Check the backlight pin (GPIO17), the display CS/DC/RST pins and `rotation` in
`build_opt.h`. A blank but lit panel usually means a wiring problem, not a
software one.

**No boot logo: only `Booting`, then the menu.**
`Config → System → InstaBoot` is ON, which deliberately skips the whole boot
animation. Turn it OFF. The first boot after this firmware also clears an
InstaBoot value that noisy button wires may have toggled by accident (marker
`/bootsplash.v1`), so the splash comes back once by itself.

**The boot splash stays blank for several seconds.**
The selected theme points at a `boot_img` file that is missing or cannot be
decoded. The firmware now falls back to the built-in Bruce logo, but remove the
broken file or turn the theme boot image off for a clean start.

---

## Repository layout

```text
BruceESP32.ino               sketch entry point
build_opt.h                  board, pins and feature flags (needs -Clean after edits)
build_flash.ps1              interactive build + flash helper
build_flash.local.ps1.example   template for personal, git-ignored defaults
sections.ld                  patched linker script (strftime/strptime to flash)
src/                         firmware sources
include/                     headers
libraries/                   libraries bundled with the sketch
original_modules/            upstream module sources kept for reference (not compiled)
pin_probe/                   standalone wiring / button / SPI diagnostic sketch
hw_test/                     standalone hardware test sketch
```

`.build/`, `.build-logs/`, `build_flash.local.ps1` and the temporary
`.build-test` / `.build-probe` folders are ignored by git. `original_modules/`
**is** tracked: it archives upstream modules that this port does not compile, so
no source is lost. It lives outside `src/`, so Arduino never builds it.

---

## Credits and license

- Based on **Bruce** by pr3y and contributors — <https://github.com/pr3y/Bruce>.
- JavaScript engine: **mquickjs** — <https://github.com/BruceDevices/mquickjs>.
- Distributed under the **GNU AGPL-3.0** (see `LICENSE`), inherited from Bruce.
  Private backups are fine; if you distribute binaries based on this code, the
  AGPL requires you to make the corresponding source available.
