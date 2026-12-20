<p align="center">
  <img src="docs/images/hero-banner.svg" alt="SafeLock — PIC16F877A Digital Safe Lock Firmware" width="100%" />
</p>

<p align="center">
  <img alt="MCU PIC16F877A" src="https://img.shields.io/badge/MCU-PIC16F877A-0A2E1F?style=flat-square&labelColor=051910&color=4ADE80" />
  <img alt="Compiler XC8 v4.00" src="https://img.shields.io/badge/XC8-v4.00_(-O2)-D4A359?style=flat-square&labelColor=051910" />
  <img alt="Clock 4 MHz XT" src="https://img.shields.io/badge/CLOCK-4_MHz_XT-4ADE80?style=flat-square&labelColor=051910" />
  <img alt="Flash 47.1%" src="https://img.shields.io/badge/FLASH-47.1%25-1E5F42?style=flat-square&labelColor=051910" />
  <img alt="RAM 49.5%" src="https://img.shields.io/badge/RAM-49.5%25-1E5F42?style=flat-square&labelColor=051910" />
</p>

---

## Hardware Specification Summary

| Parameter | Value / Implementation |
| :--- | :--- |
| **Target Microcontroller** | Microchip `PIC16F877A` (40-pin PDIP, 8K Flash, 256B EEPROM) |
| **Oscillator &amp; Toolchain** | `4 MHz XT` crystal · MPLAB X IDE v6.35+ · `XC8 v4.00 (-O2)` |
| **Actuation &amp; Audio** | Timer1 + `CCP2` (50 Hz Servo on `RC1`) · Timer2 + `CCP1` (1–2 kHz Buzzer on `RC2`) |
| **Non-Volatile Storage** | Two-slot EEPROM journal (`0..9`, `10..19`) with generation counter &amp; **CRC-8** commit marker |
| **Emergency Recovery** | Active-low hardware interrupt **`RB0/INT`** + fixed Master PIN (`7777`) |
| **Security Policy** | 4-digit PIN, 20s inactivity reset, 3-attempt → **10s persistent lockout** |

---

## Proteus 8 Circuit &amp; Simulation Preview

![SafeLock Proteus Circuit Simulation](docs/images/circuit-simulation.png)

| Enter / Verify PIN | Access Granted &amp; Unlocked |
| :---: | :---: |
| ![Verify PIN screen](docs/images/verify-pin.png) | ![Access granted screen](docs/images/access-granted.png) |

---

## Silkscreen Pinout Map

<p align="center">
  <img src="docs/images/pinout-card.svg" alt="SafeLock PIC16F877A silkscreen hardware pinout map" width="100%" />
</p>

| Peripheral | Signal | PIC16F877A Pin / Port | Notes |
| :--- | :--- | :--- | :--- |
| **16×2 LCD (8-bit)** | `D0–D7` | `RD0–RD7` (pins 19–22, 27–30) | Write-only (`RW` tied to `GND`), PSP disabled |
| **16×2 LCD Control** | `RS`, `E` | `RC0` (pin 15), `RC3` (pin 18) | Whole-port `PORTC` writes avoid RMW glitches |
| **16×2 LCD Contrast** | `VEE` | 10 kΩ Potentiometer (`RV1`) | Adjust for crisp character visibility |
| **Keypad Columns** | `Col 1–3` (`Col 4`) | `RA0–RA2` (`RA3` for 4×4) | Active column LOW, inactive columns Hi-Z |
| **Keypad Rows** | `Row A–D` | `RB4–RB7` (pins 37–40) | 10 kΩ external pull-ups (`R2–R5`) |
| **Emergency Switch** | `INT` | `RB0` (pin 33) | Falling-edge external interrupt + 10 kΩ pull-up (`R6`) |
| **Servo Motor** | `PWM` | `RC1 / CCP2` (pin 16) | 1000 µs lock / 1501 µs open, 20 ms frame |
| **Passive Buzzer** | `PWM` | `RC2 / CCP1` (pin 17) | 2 kHz normal tones, 1 kHz emergency beep |
| **Clock &amp; Reset** | `OSC1/2`, `MCLR` | Pins 13–14, Pin 1 | 4 MHz crystal + 2× 22 pF; 10 kΩ pull-up on `MCLR` |
| **Power** | `VDD` / `VSS` | Pins 11, 32 / Pins 12, 31 | `+5V` / `GND` with 100 nF decoupling caps (`C4`, `C5`) |

---

## Emergency &amp; Master PIN State Machine

```mermaid
flowchart TD
    ANY["Any Active Mode\n(Normal / Lockout / Change / Error)"] -->|1st RB0 Press| AUTH["Master PIN Prompt"]
    AUTH -->|Enter 7777 + Submit| EMERG["EMERGENCY MODE\nReset PIN to 1111 · Unlock Servo · Save EEPROM"]
    AUTH -->|Wrong 4-Digit PIN| MLOCK["10s Master Lockout\nNo User Changes"]
    MLOCK -->|10s Expires| ANY
    AUTH -->|RB0 Press or 20s Timeout| ANY
    EMERG -->|2nd RB0 Press| EXIT["Normal Mode\nKeep Unlocked + Factory PIN (Auth Required)"]
```

- **1st press:** Prompts `Master PIN:` without changing anything yet.
- **Correct Master PIN:** Enters `EMERGENCY MODE`, resets user PIN to factory default, restores 3 attempts, unlocks servo, and commits to CRC-8 EEPROM journal.
- **Wrong Master PIN (1 attempt):** Locks out for **10s** while leaving user PIN, lock state, and attempts untouched.
- **2nd press / 20s timeout:** Cancels safely when unauthenticated, or exits `EMERGENCY MODE` cleanly while requiring auth before locking or changing PIN.

---

## Keypad Controls &amp; Default Credentials

Active build (`SAFELOCK_PROFILE_PROTEUS 1` in [`config.h`](FINAL-MP-PROJECT.X/config.h)) targets the **Proteus 4×3 keypad**. A physical `4×4` profile is staged in `config.h`.

| Action | Proteus 4×3 (Active) | Physical 4×4 (Staged) |
| :--- | :---: | :---: |
| **PIN Digits** | `1–8` | `0–9` |
| **Submit / Enter** | `9` | `A` |
| **Clear Input** | `*` | `B` |
| **Change PIN** *(when authenticated)* | `#` | `C` |
| **Manual Lock** *(when authenticated)* | `0` | `D` |
| **Factory User PIN** | `1111` | `0000` |
| **Master PIN (Fixed)** | `7777` | `7777` |

---

## Firmware Quick Start

1. **Simulate in Proteus 8:** Open **`MP FINAL PROJECT V1.pdsprj`** → double-click **`U1` (`PIC16F877A`)** → load `FINAL-MP-PROJECT.X/dist/default/production/FINAL-MP-PROJECT.X.production.hex` → confirm **`4MHz`** → click **Run Simulation**.
2. **Rebuild in MPLAB X IDE:** Open **`FINAL-MP-PROJECT.X`** in **MPLAB X IDE v6.35+** with **XC8 v4.00** (`-O2`) → **Clean and Build Main Project**.
3. **Flash Hardware via MPLAB IPE:** Connect a **PICkit 3 / 4 / 5** → select **`PIC16F877A`** → program `.hex`. Power the servo from a separate `+5V` rail (common `GND` + `470 µF` cap), wire **both** VDD/VSS pairs (`11/32` &amp; `12/31`), and set `SAFELOCK_PROFILE_PROTEUS` to `0` for a 4×4 keypad.

<details>
<summary><strong>📁 Repository Layout</strong></summary>

```text
SafeLock-PIC16F877A/
├── MP FINAL PROJECT V1.pdsprj          # Proteus 8 schematic
├── docs/images/                        # PCB hero banner, pinout card & simulation PNGs
└── FINAL-MP-PROJECT.X/                 # MPLAB X project (XC8 v4.00, -O2)
    ├── dist/default/production/
    │   └── FINAL-MP-PROJECT.X.production.hex
    ├── config.h · main.c · app.c       # Config, ISR, main loop & state machine
    ├── keypad.c · lcd.c · timer.c      # Input matrix, diff-cached LCD & 20 ms tick
    ├── servo.c · buzzer.c              # Hardware CCP2/CCP1 non-blocking PWM
    └── storage.c · emergency.c         # CRC-8 EEPROM journal & RB0/INT recovery
```

</details>

---

<sub>PCB-SL877A &nbsp;·&nbsp; Bare-Metal Embedded C &nbsp;·&nbsp; Ready-to-Flash `.hex` Included</sub>
