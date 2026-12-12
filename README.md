<div align="center">

<img src="docs/sauron_preview.gif" width="220" height="220" alt="ESP32-C3 Eye of Sauron live procedural animation" style="border-radius:50%" />

# 🔥 ESP32-C3 & ESP32-S3 Eye of Sauron & Smart Radar Hub

**30–45+ FPS procedural flaming Eye of Sauron (plus 5-in-1 Live ADS-B Aircraft Radar & Weather Hub) for ESP32-C3, ESP32-S3, and Waveshare ESP32-S3-LCD-1.28 + 1.28" GC9A01 240×240 round IPS display — No SD card or PSRAM required.**

[![1-Click Web Flasher](https://img.shields.io/badge/%E2%9A%A1_1--Click_Web_Flasher-Flash_in_Browser-ff6a00?style=for-the-badge)](https://michame78.github.io/esp32-sauron-eye/)
[![Download Latest Release](https://img.shields.io/github/v/release/michame78/esp32-sauron-eye?style=for-the-badge&color=d92b00&label=Release_.BIN)](https://github.com/michame78/esp32-sauron-eye/releases)
[![License: MIT](https://img.shields.io/badge/License-MIT-22c55e?style=for-the-badge)](LICENSE)

[![MCU](https://img.shields.io/badge/MCU-ESP32--C3_%7C_ESP32--S3-0284c7?style=flat-square)](#hardware--wiring)
[![Display](https://img.shields.io/badge/Display-GC9A01_1.28%22_240x240_IPS-f97316?style=flat-square)](#hardware--wiring)
[![Frame Rate](https://img.shields.io/badge/Performance-30%2B_FPS_Ping--Pong_DMA-eab308?style=flat-square)](#how-it-hits-30-fps-on-an-fpu-less-esp32-c3)
[![PlatformIO](https://img.shields.io/badge/Build-PlatformIO_%2F_Arduino-8b5cf6?style=flat-square)](#build-from-source-platformio)

[**⚡ Flash Directly in Browser**](https://michame78.github.io/esp32-sauron-eye/) • [**📦 Download `.BIN`**](https://github.com/michame78/esp32-sauron-eye/releases) • [**🔌 Wiring Diagram**](#hardware--wiring) • [**🇨🇿 Český návod**](#-český-přehled-a-rychlý-start)

</div>

---

## ✨ What Makes This Eye Different?

Most round-display "eyeball" projects play back pre-rendered MJPEG/GIF loops from an SD card or render static bitmaps. **This firmware synthesizes every single flame billow, iris filament, eyelid curve, and pupil dilation procedurally in real time at ~30–33 FPS** on a tiny single-core **ESP32-C3 SuperMini** — and adds a live **smartphone touchpad**, **smooth color & shape morphing**, **scheduled Night Sleep Mode**, and a full **5-in-1 ADS-B Aircraft Radar & Weather Station**.

<p align="center">
  <img src="docs/palettes_banner.png" width="100%" alt="6 Morphing Fire Palettes and 4 Morphing Pupil Shapes" />
</p>

### 🔥 Key Highlights
- **🎲 Smooth Random All-Morph Mode:** Seamlessly cross-fades across **6 fire palettes** (~1.4s RGB morph), **4 pupil geometries** (~0.9s shape morph), **5 base moods**, and **8 cinematic Lord of the Rings choreographies** — never repeats the exact same look twice.
- **6 Fire Palettes:**
  1. 🔥 **Mordor** *(Classic Eye of Sauron molten orange & white-hot rim)*
  2. 💜 **Ringwraith / Nazgûl** *(Morgul ultraviolet & arcane magenta)*
  3. 💙 **Blue Ice-Fire** *(White Walker / blue plasma flame)*
  4. 💚 **Necromancer of Dol Guldur** *(Fel emerald fire)*
  5. 🩸 **Blood Magma** *(Deep obsidian & scarlet volcano)*
  6. ☀️ **Golden Maiar** *(Molten sun gold)*
- **4 Morphing Pupil Shapes:** 🐱 **Cat-Slit (Sauron)** • 🐉 **Dragon Diamond (Smaug)** • 🗡️ **Razor Needle** • ⚫ **Demon Oval / Orb**
- **8 Autonomous Cinematic Sequences:**
  - 💍 *"I See You!" (One Ring Lock-On)* — nervous twitching, dead-center snap, razor 2px slit, white-hot flare
  - 🗼 *Barad-dûr Searchlight* — sweeping across Gorgoroth with sudden suspicious snap-back
  - 👀 *Reptile Double-Take* — rapid double-blink + asymmetric slanted dragon brow
  - 💓 *Heartbeat of the One Ring* — cardiac *lub-DUB* pupil & flame thermal pulsing
  - 🌋 *Mount Doom Collapse* — violent panic spin collapsing into smoldering embers, then re-awakening
  - 🐉 *Dragon Roll & Asymmetric Scowl* — menacing 360° roll with dynamic V-brow tilt
  - 🌀 *Palantír Hypnosis* — swirling slit tilt & deep breathing thermal waves
  - ⚡ *Berserk Predator Frenzy* — high-velocity predatory gaze snaps
- **📱 Live Smartphone Eye Touchpad & Web UI:** Drag your finger on a virtual flaming eye on your phone/PC and the physical display tracks your finger in real time with critically-damped spring-damper physics + 3D perspective foreshortening!
- **🌙 Scheduled Night Sleep Mode (`22:00 – 07:00`):** Automatically sleeps at night (choose **Pure Black 0% light** or **10% Smoldering Ember breathing slit**) and wakes up in the morning. Works via NTP or automatic 1-tap smartphone clock sync when completely offline!
- **📡 Optional 24 GHz mmWave Radar (`HLK-LD2410B`) & 🚨 Eye Alarm:** Plug in an optional `HLK-LD2410B` radar (sees right through 3D-printed PLA/PETG!) for **auto-wake when you enter the room**, **auto-sleep when the room is empty**, **real-time distance/proximity reactions** (tightening slit & faster flames as you approach), and a **stroboscopic Eye Alarm** (`🚨 Oční alarm`) that flashes crimson/ice-blue + `! ALARM !` + Web UI alert on motion!
- **📶 Zero-Code Built-in Wi-Fi Scanner & Web OTA:** No hardcoded credentials needed. Boots as a portable `Sauron-Eye` hotspot (`http://192.168.4.1`) with a built-in 2.4 GHz Wi-Fi scanner and browser `.bin` firmware updater.
- **✈️ Bonus 5-in-1 Smart Desk Hub Modes:** Switch anytime (or auto-cycle) between **Eye of Sauron**, **Live ADS-B Aircraft Radar** (real-time planes overhead via `adsb.fi` with runway vectors & sweep), **Closest Flight Cockpit Card**, **3-Day Open-Meteo Weather Station**, **NTP Analog/Digital Ring Clock**, and **System Telemetry**.

---

## ⚡ 1-Click Browser Installation (No IDE Required!)

Have an **ESP32-C3**, **ESP32-S3** (SuperMini / Zero / DevKitC-1), or an all-in-one **Waveshare ESP32-S3-LCD-1.28**? Plug it into USB-C and flash directly from Chrome, Edge, or Opera — the Web Flasher **auto-detects `ESP32-C3` vs `ESP32-S3`**:

👉 **[Open 1-Click Web Flasher (`https://michame78.github.io/esp32-sauron-eye/`)](https://michame78.github.io/esp32-sauron-eye/)**

Or download prebuilt binaries from [**GitHub Releases**](https://github.com/michame78/esp32-sauron-eye/releases):
- **ESP32-C3 (`esp32c3_round`):**
  - `SauronEye_C3_FullFlash_0x0.bin` *(full merged image at `0x0000`)*
  - `SauronEye_C3_WebOTA.bin` *(wireless browser update)*
- **ESP32-S3 + External GC9A01 (`esp32s3_round` — S3 Zero / SuperMini / DevKitC-1):**
  - `SauronEye_S3_FullFlash_0x0.bin` *(full merged image at `0x0000`, compatible with 4 MB / 8 MB / 16 MB Flash)*
  - `SauronEye_S3_WebOTA.bin` *(wireless browser update)*
- **Waveshare ESP32-S3-LCD-1.28 / Touch-LCD-1.28 All-in-One (`esp32s3_waveshare_128`):**
  - `SauronEye_S3_Waveshare128_FullFlash_0x0.bin` *(full merged image at `0x0000`)*
  - `SauronEye_S3_Waveshare128_WebOTA.bin` *(wireless browser update)*

```bash
# Manual flash via esptool.py (ESP32-C3 or ESP32-S3):
esptool.py --chip esp32c3 --port COM12 write_flash 0x0 SauronEye_C3_FullFlash_0x0.bin
esptool.py --chip esp32s3 --port COM14 write_flash 0x0 SauronEye_S3_FullFlash_0x0.bin
```

---

## 🔌 Hardware & Wiring

**Supported Boards:**
1. **`ESP32-C3 SuperMini`** + `1.28" GC9A01` *(single-core 160 MHz RISC-V — ~30+ FPS)*
2. **`ESP32-S3 SuperMini / ESP32-S3-Zero / ESP32-S3-DevKitC-1`** + `1.28" GC9A01` *(dual-core 240 MHz LX7 + hardware FPU, Core 0 Wi-Fi/TLS + Core 1 rendering — ~45+ FPS)*
3. **`Waveshare ESP32-S3-LCD-1.28` / `Touch-LCD-1.28`** *(all-in-one metal-bezel round display — zero wiring needed!)*

### Option A: ESP32-C3 SuperMini ↔ GC9A01

<p align="center">
  <img src="docs/wiring.svg" width="100%" alt="ESP32-C3 SuperMini to GC9A01 1.28 Round Display Wiring Diagram" />
</p>

| GC9A01 Display Pin | ESP32-C3 SuperMini Pin | Function |
| :--- | :--- | :--- |
| **`VCC`** | **`3V3`** | ⚠️ **Strictly 3.3V!** *(Do NOT connect to 5V)* |
| **`GND`** | **`GND`** | Common Ground |
| **`SCL`** *(SCK / CLK)* | **`GPIO 4`** | Hardware SPI2 Clock |
| **`SDA`** *(MOSI / DIN)* | **`GPIO 3`** | Hardware SPI2 MOSI |
| **`RES`** *(RST)* | **`GPIO 0`** | Display Hardware Reset |
| **`DC`** *(RS)* | **`GPIO 10`** | Data / Command Select |
| **`CS`** | **`GPIO 1`** | Chip Select |

### Option B: ESP32-S3 (Zero / SuperMini / DevKitC-1) ↔ GC9A01

<p align="center">
  <img src="docs/wiring_s3.svg" width="100%" alt="ESP32-S3 to GC9A01 1.28 Round Display Wiring Diagram" />
</p>

| GC9A01 Display Pin | ESP32-S3 Pin (`esp32s3_round`) | Waveshare S3-LCD-1.28 (`esp32s3_waveshare_128`) | Function |
| :--- | :--- | :--- | :--- |
| **`VCC`** | **`3V3`** | *Built-in* | ⚠️ **Strictly 3.3V!** |
| **`GND`** | **`GND`** | *Built-in* | Common Ground |
| **`SCL`** *(SCK)* | **`GPIO 12`** | `GPIO 10` *(internal)* | Hardware FSPI Clock |
| **`SDA`** *(MOSI)* | **`GPIO 11`** | `GPIO 11` *(internal)* | Hardware FSPI MOSI |
| **`CS`** | **`GPIO 10`** | `GPIO 9` *(internal)* | Chip Select |
| **`DC`** | **`GPIO 9`** | `GPIO 8` *(internal)* | Data / Command Select |
| **`RES`** *(RST)* | **`GPIO 14`** | `GPIO 14` *(internal)* | Display Hardware Reset |
| **`BLK`** *(optional)* | **`GPIO 13`** *(optional)* | `GPIO 2` *(internal PWM)* | PWM Backlight (0% off in Black Sleep!) |

### Option C: Optional 24 GHz mmWave Presence Radar (`HLK-LD2410B`)

Works invisibly **behind 3D-printed PLA/PETG walls** — auto-detected over UART (`256000` baud, 0% impact when not connected!):

| `HLK-LD2410B` Pin | ESP32-C3 SuperMini | ESP32-S3 (`esp32s3_round`) | Note |
| :--- | :--- | :--- | :--- |
| **`VCC` (5V)** | **`5V`** *(VBUS)* | **`5V`** *(VBUS)* | ⚠️ Requires **5V** power *(UART pins are 3.3V-safe)* |
| **`GND`** | **`GND`** | **`GND`** | Common Ground |
| **`TX`** | **`GPIO 20`** *(RX)* | **`GPIO 4`** *(RX)* | Radar TX → ESP32 RX |
| **`RX`** | **`GPIO 21`** *(TX)* | **`GPIO 5`** *(TX)* | Radar RX → ESP32 TX |

> [!IMPORTANT]
> **Hardware tip for 7-pin GC9A01 modules:** Because the LED backlight is hardwired to `3.3V` and the IPS panel uses color inversion (`INVON`), sending `SLPIN (0x10)` or `DISPOFF (0x28)` disables crystal drive and turns the entire screen bright white! Our Night Sleep Mode intentionally keeps the IPS matrix active and drives pure `0x0000` black pixels while throttling CPU refresh to `20 Hz` (`delay(50)`), delivering deep black darkness and cool idle temperatures.

---

## 🧠 How It Hits 30+ FPS on an FPU-less ESP32-C3

The `ESP32-C3` runs a single-core 160 MHz RISC-V CPU **without a hardware floating-point unit (FPU)** and only 320 KB SRAM (not enough for a full double-buffered 240×240 RGB565 framebuffer alongside Wi-Fi + TLS stacks). Naive per-pixel `atan2f()`, `sqrtf()`, `powf()`, and blocking SPI pushes crawl at ~7 FPS.

To achieve **30.2+ FPS** (`~27 ms` CPU render overlapped with `80 MHz` SPI DMA):
1. **Ping-Pong Double-Buffered Strip DMA (`2× 240×40` `LGFX_Sprite`):** While the GDMA engine streams strip `N` over SPI at 80 MHz in the background, the RISC-V core renders strip `N+1` in `IRAM_ATTR` (`-O3`).
2. **Zero Soft-FP in the Pixel Loop:**
   - `16 KB` pre-filtered seamless 2-octave smoothstep noise texture (`128×128`) with fixed-point `1/16` sub-texel vertical interpolation.
   - `4 KB` zero-division octant `atan2` lookup table (`512` angular steps around `2π`) + `2 KB` integer `isqrt` LUT.
   - Precomputed eyelid & 4 pupil geometry power curves (`s_pupilPresets[4][288]`) allowing **15-microsecond integer morphing** between cat-slit, dragon diamond, razor, and demon orb shapes.
3. **2-Pass Coarse-to-Fine Rasterizer:** Evaluates multi-octave radial flame turbulence on a `4×2` grid (`61` points/row) with bilinear fixed-point interpolation across scanlines, then composites **full-resolution `1/16 px` subpixel anti-aliased** pupil edges, blazing iris rim, and asymmetric dragon eyelids on every pixel.
4. **Smart Background TLS Gating:** Pauses background `mbedTLS` ADS-B/Weather handshakes whenever dedicated Eye of Sauron mode (`autoCycleS == 0`) is active, eliminating 400 ms single-core TLS stalls.

---

## 🏰 Recommended 3D Printable Enclosures

This firmware pairs perfectly with any **1.28" GC9A01** 3D-printed prop or desk housing:
- **Barad-dûr Tower (Eye of Sauron):** Search Printables / MakerWorld for *"Eye of Sauron 1.28 GC9A01"* or *"Barad-dur ESP32 round display"* (inspired by Wekster's iconic mini Barad-dûr tower build!).
- **Desk Radar / Smart Pod:** Fits any standard `1.28" GC9A01` round (`Ø 39.5 mm`) or square (`36 × 44.5 mm`) PCB desk stand. Use `Rotace displeje (0–3)` right inside the Web UI if your cable exits from the top or side!

---

## 🛠️ Build from Source (PlatformIO)

```bash
git clone https://github.com/michame78/esp32-sauron-eye.git
cd esp32-sauron-eye

# Optional: copy src/secrets.h.example to src/secrets.h if you want pre-baked Wi-Fi
# (otherwise just connect to the "Sauron-Eye" hotspot -> http://192.168.4.1 after flashing!)
# Build & upload for your target board:
pio run -e esp32c3_round -t upload          # ESP32-C3 SuperMini + GC9A01
pio run -e esp32s3_round -t upload          # ESP32-S3 Zero / SuperMini / DevKitC + GC9A01
pio run -e esp32s3_waveshare_128 -t upload  # All-in-One Waveshare ESP32-S3-LCD-1.28
```

---

## 🇨🇿 Český přehled a rychlý start

Kompletní firmware **Sauronova oka (~30+ FPS na ESP32-C3, ~45+ FPS dvoujádrově na ESP32-S3)** a chytrého **5v1 ADS-B leteckého radaru a meteostanice** pro **ESP32-C3 SuperMini**, **ESP32-S3 (Zero / SuperMini / DevKitC)** i hotovou kulatou desku **Waveshare ESP32-S3-LCD-1.28** s displejem **GC9A01 (240×240)**.

### Co všechno umí:
- **🎲 Plynulé náhodné střídání všeho:** Automaticky a plynule prolíná **všech 6 barev ohně** (Mordor, Nazgûl fialová, Modrý plamen, Nekromant zelená, Krvavá láva, Zlatý Maiar), **4 tvary zorničky** (kočičí čepel, dračí kosočtverec, žiletka, démonický ovál), **5 základních nálad** a **8 filmových scén** (*Vidím tě!, Maják Barad-dûr, Dvojitý záškub, Tep Prstenu, Otřes Hory osudu, Dračí škleb, Hypnóza Palantíru, Záchvat vzteku*).
- **📱 Živý touchpad v mobilu / PC:** Otevři IP adresu oka v prohlížeči a táhni prstem po virtuálním oku — fyzické oko okamžitě sleduje tvůj prst.
- **🌙 Noční spánek (`22:00 – 07:00`):** Automatické vypnutí do **černého spánku** nebo **dřímajícího uhlíku (10 % žár)** přes noc + tlačítko *Uspat / Probudit teď*. Funguje přes internetový čas (NTP) i offline synchronizací času z mobilu.
- **📡 Volitelný 24 GHz radar (`HLK-LD2410B`) & 🚨 Oční alarm:** Po připojení čidla (funguje i skrz 3D tištěnou stěnu!) se oko samo probudí při vstupu do místnosti, uspí se v prázdné místnosti, reaguje na vzdálenost a v režimu **Oční alarm** spustí při pohybu stroboskopický poplach (`! ALARM !`) na displeji i ve webovém rozhraní (včetně tlačítka *Test alarmu*).
- **📶 Nastavení Wi-Fi bez programování:** Při prvním spuštění vytvoří Wi-Fi síť **`Sauron-Eye`** -> otevři **`http://192.168.4.1`**, vyber svou domácí 2.4 GHz Wi-Fi ze skeneru a ulož.
- **⚡ Nahrání na 1 kliknutí z prohlížeče (automaticky pozná ESP32-C3 i ESP32-S3!):** Připoj desku přes USB-C, otevři **[Web Flasher](https://michame78.github.io/esp32-sauron-eye/)** v Chrome nebo Edge a klikni na **Flash Firmware via USB**.

---

## 📜 License

Released under the [MIT License](LICENSE). If you build a Barad-dûr tower or desk eye with this firmware, drop a ⭐ on the repo and share a photo in Issues / Discussions!
