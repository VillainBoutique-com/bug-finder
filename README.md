# 🐛 Bug Finder — Flipper Zero Counter-Surveillance App

A Technical Surveillance Countermeasures (TSCM) scanner app for the Flipper Zero.
Checks Sub-GHz radio, NFC and infrared for signals that may come from hidden
transmitters.

> **Bluetooth scanning does not work yet.** The screen and matching logic exist, but
> the app never receives Bluetooth advertisements, so the BLE list stays empty.
> An empty list does **not** mean no Bluetooth devices are nearby.

---

## 📡 What It Detects

| Scan Mode | Sensor | Target Devices |
|---|---|---|
| **RF Sweep** | Sub-GHz CC1101 radio | RF bugs, wireless mics, 433/868/915 MHz transmitters, GSM bugs |
| **BLE Scan** | Bluetooth LE | **Not working yet:** no devices are received |
| **NFC/RFID** | 13.56 MHz NFC | NFC-tagged surveillance hardware, proximity trackers |
| **IR Scan** | Infrared RX | Pulsed infrared sources. Steady night-vision LEDs may not register |
| **Full Sweep** | RF, NFC and IR | Combined sweep with a unified hit log |

> **Note:** Wi-Fi scanning (ESP32 Dev Board) is supported as a future extension.
> The app will display a "Wi-Fi module not found" notice if the board is absent.

---

## 🎮 Controls

| Screen | Button | Action |
|---|---|---|
| Main Menu | ↑ / ↓ | Navigate menu |
| Main Menu | OK | Start selected scan |
| Scan screens | ← / → | Adjust RF threshold (RF Sweep only) |
| BLE List | ↑ / ↓ | Scroll device list |
| Any screen | Back | Return to main menu / stop scan |
| Alert screen | OK or Back | Dismiss alert, continue scanning |

---

## 🚨 Alert System

When a signal is detected above threshold:
- **LED**: Red flash (high threat) or orange (medium)
- **Vibration**: Motor pulse
- **Audio**: 3-beep tone (high) or single beep (medium)
- **Screen**: Full-screen white flash with signal description and threat level

Threat levels:
- 🟡 **LOW** — Signal above threshold but weak (−85 to −75 dBm)
- 🟠 **MEDIUM** — Stronger signal (~−75 to −65 dBm), device within 10m
- 🔴 **HIGH** — Very strong signal (> −65 dBm), device within 3m

---

## 🔧 Building

### Prerequisites

- Flipper Zero running **Unleashed firmware** (recommended) or Official firmware
- [Flipper Zero build toolchain (fbt)](https://github.com/flipperdevices/flipperzero-firmware)

### Steps

```bash
# 1. Clone the Unleashed firmware (if not done already)
git clone --recursive https://github.com/DarkFlippers/unleashed-firmware.git
cd unleashed-firmware

# 2. Copy this app folder into the applications_user directory
cp -r /path/to/BugFinder applications_user/bug_finder

# 3. Build the FAP
./fbt fap_bug_finder

# 4. The output will be at:
#    build/f7-firmware-D/.extapps/bug_finder.fap
```

### Installing to Flipper

```bash
# Option A: Auto-copy via USB (if Flipper connected)
./fbt fap_bug_finder FORCE=1

# Option B: Manual copy
# Copy bug_finder.fap to the SD card: /apps/Tools/bug_finder.fap
```

---

## 📁 File Structure

```
Bug Finder/
├── application.fam      # App manifest (build config)
├── bug_finder.h         # Shared state, enums, structs
├── bug_finder.c         # Main entry point, event loop, callbacks
├── rf_scanner.h/.c      # Sub-GHz frequency sweep (CC1101)
├── ble_scanner.h/.c     # Bluetooth LE scanner (unfinished: no receive hook)
├── nfc_scanner.h/.c     # NFC/RFID polling (13.56 MHz + 125 kHz)
├── ir_scanner.h/.c      # Infrared burst detection
├── views.h/.c           # All OLED canvas rendering
├── bug_finder_10px.png  # 10×10 app icon (1-bit)
└── README.md            # This file
```

---

## 🎯 RF Frequencies Scanned

| Band | Frequencies | Common Uses |
|---|---|---|
| 315 MHz | 315.000 | US garage openers, old RF bugs |
| 433 MHz | 433.075, **433.920**, 434.050, 434.775 | Most common worldwide bug frequency |
| 868 MHz | 868.000, 868.300, 868.350, 869.525 | EU ISM, GSM bug relays, LoRa |
| 915 MHz | 902–928 MHz (multiple) | US ISM, wireless mics, baby monitors |
| Other | 418, 434.42, 458.6875, 868.95 MHz | Specialised surveillance hardware |

The **default alert threshold is −85 dBm**. Adjust with ← / → in RF Sweep mode.

---

## ⚠️ Limitations & Tips

- **RF bugs in burst mode** (transmit only periodically to avoid detection) may be missed during a short sweep. Run the scan for at least 2–3 minutes.
- **IR scanning works best in a dark room** — ambient light drowns out IR LED pulses.
- **BLE scanning is unfinished.** Use a phone Bluetooth scanner app for BLE devices.
- This app is a **detection aid**, not a certified TSCM instrument. For critical security sweeps, use professional equipment in addition to this app.

---

## 🔒 Legal Notice

Use only in spaces you own or have permission to sweep. Scanning for radio signals on third-party property may be restricted by local law.

---

*Bug Finder v1.0 — Built for Unleashed Firmware*
