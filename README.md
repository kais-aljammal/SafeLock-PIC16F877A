<p align="center">
  <img src="docs/images/hero-banner.svg" alt="SafeLock — PIC16F877A Digital Safe Lock" width="100%" />
</p>

<p align="center">
  <strong>Non-blocking, power-fail-safe digital safe lock firmware for PIC16F877A.</strong><br />
  Embedded C (MPLAB XC8 `-O2`) · Proteus 8 schematic · Ready-to-flash `.hex` · CRC-8 EEPROM journal · Hardware `RB0/INT` emergency recovery
</p>

<p align="center">
  <img alt="Series" src="https://img.shields.io/badge/SERIES-007-d62828?style=for-the-badge&labelColor=111114" />
  <img alt="MCU" src="https://img.shields.io/badge/MCU-PIC16F877A-0a0a0a?style=for-the-badge&labelColor=111114" />
  <img alt="Compiler" src="https://img.shields.io/badge/COMPILER-XC8_v4.00-0a0a0a?style=for-the-badge&labelColor=111114" />
  <img alt="Clock" src="https://img.shields.io/badge/CLOCK-4_MHz_XT-0a0a0a?style=for-the-badge&labelColor=111114" />
  <img alt="Footprint" src="https://img.shields.io/badge/FLASH_47.1%25-RAM_49.5%25-242429?style=for-the-badge&labelColor=111114" />
</p>

<p align="center">
  <a href="#circuit--simulation-preview">Preview</a> &nbsp;·&nbsp;
  <a href="#system-architecture">Architecture</a> &nbsp;·&nbsp;
  <a href="#pinout--hardware-mapping">Pinout</a> &nbsp;·&nbsp;
  <a href="#quick-start">Quick Start</a>
</p>

---

## Circuit & Simulation Preview

![SafeLock Proteus Circuit Simulation](docs/images/circuit-simulation.png)

| Enter / Verify PIN | Access Granted & Unlocked |
| :---: | :---: |
| ![Verify PIN screen](docs/images/verify-pin.png) | ![Access granted screen](docs/images/access-granted.png) |

---

## Key Features

- **4-Digit PIN & Non-Blocking UI:** Fixed 4-digit PIN, 20s inactivity reset, ignores extra digits without wiping current input, and blocks key hold / multi-key carryover.
- **3-Attempt Lockout:** Three wrong full PIN attempts trigger a **10-second lockout** (`10s` down to `0s`) persisted across power cycles.
- **Hardware Emergency Interrupt (`RB0/INT`) + Master PIN (`7777`):**
  - **1st press:** Prompts `Master PIN:` without changing anything yet.
  - **Correct Master PIN:** Enters `EMERGENCY MODE`, resets user PIN to factory default, restores 3 attempts, unlocks servo, and commits to EEPROM.
  - **Wrong Master PIN (1 attempt):** Locks out for **10s** while leaving user PIN, lock state, and attempts untouched.
  - **2nd press / 20s timeout:** Cancels safely when unauthenticated, or exits `EMERGENCY MODE` cleanly while requiring auth before locking or changing PIN.
- **Power-Fail-Safe EEPROM Journal:** Two-slot layout (`0..9`, `10..19`) with generation counter, CRC-8 checksum, read-back verify, and commit marker written last.
- **Jitter-Free Hardware PWM:** Timer1 + CCP2 drives the 50 Hz servo pulse on `RC1`; Timer2 + CCP1 drives audible cues on `RC2` with zero busy-wait blocking.

---

## System Architecture

### Hardware Block Diagram

```mermaid
flowchart LR
    KP["4x3 / 4x4 Keypad\nCols RA0-RA2 (RA3) | Rows RB4-RB7"] --> PIC["PIC16F877A\n4 MHz XT Crystal"]
    BTN["Emergency Button\nRB0/INT (Active-Low)"] --> PIC
    PIC --> LCD["16x2 LCD (LM016L / 1602A)\nD0-D7: RD0-RD7 | RS: RC0 | E: RC3"]
    PIC --> SRV["5V Positional Servo\nRC1 / CCP2 (50 Hz PWM)"]
    PIC --> BUZ["Passive Sounder\nRC2 / CCP1 (1-2 kHz PWM)"]
    PIC <--> EEP["Internal EEPROM\nTwo-Slot + CRC-8 Journal"]
```

### Emergency & Master PIN State Machine

```mermaid
flowchart TD
    ANY["Any Active Mode\n(Normal / Lockout / Change / Error)"] -->|1st RB0 Press| AUTH["Master PIN Prompt"]
    AUTH -->|Enter 7777 + Submit| EMERG["EMERGENCY MODE\nReset PIN to 1111 · Unlock Servo · Save EEPROM"]
    AUTH -->|Wrong 4-Digit PIN| MLOCK["10s Master Lockout\nNo User Changes"]
    MLOCK -->|10s Expires| ANY
    AUTH -->|RB0 Press or 20s Timeout| ANY
    EMERG -->|2nd RB0 Press| EXIT["Normal Mode\nKeep Unlocked + Factory PIN (Auth Required)"]
```

---

## Pinout & Hardware Mapping

| Peripheral | Signal | PIC16F877A Pin / Port | Notes |
| :--- | :--- | :--- | :--- |
| **16x2 LCD (8-bit)** | `D0–D7` | `RD0–RD7` (pins 19–22, 27–30) | Write-only (`RW` tied to `GND`), PSP disabled |
| **16x2 LCD Control** | `RS`, `E` | `RC0` (pin 15), `RC3` (pin 18) | Whole-port `PORTC` writes avoid RMW glitches |
| **16x2 LCD Contrast** | `VEE` | 10 kΩ Potentiometer (`RV1`) | Adjust for crisp character visibility |
| **Keypad Columns** | `Col 1–3` (`Col 4`) | `RA0–RA2` (`RA3` for 4x4) | Active column LOW, inactive columns Hi-Z |
| **Keypad Rows** | `Row A–D` | `RB4–RB7` (pins 37–40) | 10 kΩ external pull-ups (`R2–R5`) |
| **Emergency Switch** | `INT` | `RB0` (pin 33) | Falling-edge external interrupt + 10 kΩ pull-up (`R6`) |
| **Servo Motor** | `PWM` | `RC1 / CCP2` (pin 16) | 1000 µs lock / 1501 µs open, 20 ms frame |
| **Passive Buzzer** | `PWM` | `RC2 / CCP1` (pin 17) | 2 kHz normal tones, 1 kHz emergency beep |
| **Clock & Reset** | `OSC1/2`, `MCLR` | Pins 13–14, Pin 1 | 4 MHz crystal + 2× 22 pF; 10 kΩ pull-up on `MCLR` |
| **Power** | `VDD` / `VSS` | Pins 11, 32 / Pins 12, 31 | `+5V` / `GND` with 100 nF decoupling caps (`C4`, `C5`) |

---

## Keypad Controls & Default Credentials

Active build (`SAFELOCK_PROFILE_PROTEUS 1` in [`config.h`](FINAL-MP-PROJECT.X/config.h)) targets the **Proteus 4×3 keypad**. A physical `4×4` profile is also staged in `config.h`.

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

## Repository Structure

```text
SafeLock-PIC16F877A/
├── MP FINAL PROJECT V1.pdsprj          # Proteus 8 schematic
├── docs/images/                        # Obsidian hero banner + simulation previews
└── FINAL-MP-PROJECT.X/                 # MPLAB X project (XC8 v4.00, -O2)
    ├── dist/default/production/
    │   └── FINAL-MP-PROJECT.X.production.hex
    ├── config.h · main.c · app.c       # Config, ISR, main loop & state machine
    ├── keypad.c · lcd.c · timer.c      # Input matrix, diff-cached LCD & 20 ms tick
    ├── servo.c · buzzer.c              # Hardware CCP2/CCP1 non-blocking PWM
    └── storage.c · emergency.c         # CRC-8 EEPROM journal & RB0/INT recovery
```

---

## Quick Start

### 1. Simulate in Proteus 8
1. Clone this repo and open **`MP FINAL PROJECT V1.pdsprj`** in **Proteus 8**.
2. Double-click **`U1` (`PIC16F877A`)** → set **Program File** to `FINAL-MP-PROJECT.X/dist/default/production/FINAL-MP-PROJECT.X.production.hex`.
3. Confirm clock is **`4MHz`**, then click **Run Simulation**.

### 2. Rebuild in MPLAB X IDE
Open **`FINAL-MP-PROJECT.X`** in **MPLAB X IDE v6.35+** with **XC8 v4.00** (`-O2`) and run **Clean and Build Main Project**.

### 3. Flash Physical Hardware via MPLAB IPE
Connect a **PICkit 3 / 4 / 5**, select **`PIC16F877A`**, load the `.hex`, and program. Power the servo from a separate `+5V` rail (common `GND` + `470 µF` cap), wire **both** VDD/VSS pairs (`11/32` & `12/31`), and switch `SAFELOCK_PROFILE_PROTEUS` to `0` for a 4×4 keypad.

---

<p align="center">
  <sub>N° MMXXVI / 007 &nbsp;·&nbsp; EMBEDDED C &nbsp;·&nbsp; PIC16F877A &nbsp;·&nbsp; <a href="https://kais.live">KAIS.LIVE &gt;</a></sub>
</p>
