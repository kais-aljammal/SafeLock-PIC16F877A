# SafeLock — PIC16F877A Digital Safe Lock

![MCU](https://img.shields.io/badge/MCU-PIC16F877A-0071C5?style=for-the-badge)
![Compiler](https://img.shields.io/badge/Compiler-MPLAB%20XC8%20v4.00-red?style=for-the-badge)
![Clock](https://img.shields.io/badge/Clock-4%20MHz%20XT-2ea44f?style=for-the-badge)
![Simulation](https://img.shields.io/badge/Proteus-8%20Project%20Included-blue?style=for-the-badge)
![Memory](https://img.shields.io/badge/Flash%2047.1%25-RAM%2049.5%25-informational?style=for-the-badge)

A non-blocking, power-fail-safe **PIC16F877A digital safe lock** built in Embedded C (XC8 `-O2`) with a Proteus 8 schematic, ready-to-flash `.hex` firmware, hardware `RB0/INT` emergency recovery gated by a fixed Master PIN, and two-slot CRC-8 EEPROM persistence.

---

## Circuit & Live Simulation Preview

![SafeLock Proteus Circuit Simulation](docs/images/circuit-simulation.png)

| Enter / Verify PIN | Access Granted & Unlocked |
| :---: | :---: |
| ![Verify PIN screen](docs/images/verify-pin.png) | ![Access granted screen](docs/images/access-granted.png) |

---

## Key Features

- **4-Digit PIN & Non-Blocking UI:** Fixed 4-digit PIN, 20s inactivity reset, ignores extra digits without wiping current input, and blocks key hold / multi-key carryover.
- **3-Attempt Lockout:** Three wrong full PIN attempts trigger a **10-second lockout** (`10s` down to `0s`) persisted across power cycles.
- **Hardware Emergency Interrupt (`RB0/INT`) + Master PIN:**
  - **1st press:** Prompts `Master PIN:` without changing anything yet.
  - **Correct Master PIN (`7777`):** Enters `EMERGENCY MODE`, resets user PIN to factory default, restores 3 attempts, unlocks the servo, and saves to EEPROM.
  - **Wrong Master PIN (1 attempt):** Locks out for **10 seconds** (`Wrong master PIN`) while leaving the user PIN, lock state, and attempt count completely untouched.
  - **Cancel (2nd press or 20s timeout):** Returns safely with nothing changed.
  - **2nd press while in `EMERGENCY MODE`:** Exits directly (no Master PIN re-entry needed), keeping the factory PIN and unlocked servo while requiring authentication again before locking or changing the PIN.
- **Power-Fail-Safe EEPROM Storage:** Compact two-slot journal (`0..9`, `10..19`) with generation counter, CRC-8 checksum, read-back verify, and commit marker written last.
- **Jitter-Free Servo & PWM Buzzer:** Timer1 + CCP2 hardware compare drives the 50 Hz servo pulse on `RC1`, while Timer2 + CCP1 drives distinct audible tones on `RC2` without blocking the main loop.

---

## System Architecture & State Flow

### Hardware Block Diagram

```mermaid
flowchart LR
    KP["4x3 / 4x4 Keypad<br/>Cols RA0-RA2 (RA3) | Rows RB4-RB7"] --> PIC["PIC16F877A<br/>4 MHz XT Crystal"]
    BTN["Emergency Button<br/>RB0/INT (Active-Low)"] --> PIC
    PIC --> LCD["16x2 LCD (LM016L / 1602A)<br/>D0-D7: RD0-RD7 | RS: RC0 | E: RC3"]
    PIC --> SRV["5V Positional Servo<br/>RC1 / CCP2 (50 Hz PWM)"]
    PIC --> BUZ["Passive Sounder<br/>RC2 / CCP1 (1-2 kHz PWM)"]
    PIC <--> EEP["Internal EEPROM<br/>Two-Slot + CRC-8 Journal"]
```

### Emergency & Master PIN Flow

```mermaid
flowchart TD
    ANY["Any Active Mode<br/>(Normal / Lockout / Change / Error)"] -->|1st RB0 Press| AUTH["Master PIN Prompt"]
    AUTH -->|Enter 7777 + Submit| EMERG["EMERGENCY MODE<br/>Reset PIN to 1111, Unlock Servo, Save EEPROM"]
    AUTH -->|Wrong 4-Digit PIN (1 Try)| MLOCK["10s Master Lockout<br/>No User Changes"]
    MLOCK -->|10s Expires| ANY
    AUTH -->|RB0 Press or 20s Timeout| ANY
    EMERG -->|2nd RB0 Press| EXIT["2s Welcome -> Normal Mode<br/>Keep Unlocked + Factory PIN (Auth Required)"]
```

---

## Pinout & Hardware Mapping

| Peripheral | Signal | PIC16F877A Pin / Port | Notes |
|---|---|---|---|
| **16x2 LCD (8-bit)** | `D0–D7` | `RD0–RD7` (pins 19–22, 27–30) | Write-only (`RW` tied to `GND`), PSP disabled |
| **16x2 LCD Control** | `RS`, `E` | `RC0` (pin 15), `RC3` (pin 18) | Whole-port `PORTC` writes avoid RMW glitches |
| **16x2 LCD Contrast** | `VEE` | 10 kΩ Potentiometer (`RV1`) | Adjust for crisp character visibility |
| **Keypad Columns** | `Col 1–3` (`Col 4`) | `RA0–RA2` (`RA3` for 4x4) | Active column LOW, inactive columns Hi-Z |
| **Keypad Rows** | `Row A–D` | `RB4–RB7` (pins 37–40) | 10 kΩ external pull-ups (`R2–R5`) |
| **Emergency Switch** | `INT` | `RB0` (pin 33) | Falling-edge external interrupt + 10 kΩ pull-up (`R6`) |
| **Servo Motor** | `PWM` | `RC1 / CCP2` (pin 16) | 1000 us lock / 1501 us open, 20 ms frame |
| **Passive Buzzer** | `PWM` | `RC2 / CCP1` (pin 17) | 2 kHz normal tones, 1 kHz emergency beep |
| **Clock & Reset** | `OSC1/2`, `MCLR` | Pins 13–14, Pin 1 | 4 MHz crystal + 2x 22 pF; 10 kΩ pull-up on `MCLR` |
| **Power** | `VDD` / `VSS` | Pins 11, 32 / Pins 12, 31 | `+5V` / `GND` with 100 nF decoupling caps (`C4`, `C5`) |

---

## Keypad Controls & Default Credentials

> The active build (`SAFELOCK_PROFILE_PROTEUS 1` in [config.h](FINAL-MP-PROJECT.X/config.h)) targets the **Proteus 4x3 keypad**. A separate hardware `4x4` profile is also staged in `config.h` for physical assembly later.

| Action | Proteus 4x3 (Active) | Physical 4x4 (Staged) |
|---|---|---|
| **PIN Digits** | `1–8` | `0–9` |
| **Submit / Enter** | `9` | `A` |
| **Clear Input** | `*` | `B` |
| **Change PIN** *(when authenticated)* | `#` | `C` |
| **Manual Lock** *(when authenticated)* | `0` | `D` |
| **Factory User PIN** | `1111` | `0000` |
| **Master PIN (Fixed)** | `7777` | `7777` |

---

## Repository Structure & Firmware Modules

```text
.
├── MP FINAL PROJECT V1.pdsprj          # Proteus 8 schematic
├── README.md
├── docs/images/                        # Simulation screenshots
└── FINAL-MP-PROJECT.X/                 # MPLAB X project (XC8 v4.00, -O2)
    ├── Makefile
    ├── nbproject/                      # Project & build configuration (configurations.xml, project.xml)
    ├── dist/default/production/
    │   └── FINAL-MP-PROJECT.X.production.hex   # Ready-to-flash production HEX
    ├── config.h                        # Clock, profile settings, factory & master PIN, timeouts
    ├── main.c                          # PIC config bits, GPIO setup, shared ISR, main loop
    ├── app.c / app.h                   # State machine, UI prompts, lockout & emergency auth logic
    ├── keypad.c / keypad.h             # Matrix scanner, debounce, anti-carryover, key mapping
    ├── lcd.c / lcd.h                   # 8-bit HD44780 driver with 2x16 diff cache
    ├── servo.c / servo.h               # Timer1 + CCP2 compare jitter-free 50 Hz PWM
    ├── buzzer.c / buzzer.h             # Timer2 + CCP1 non-blocking tone patterns
    ├── storage.c / storage.h           # Two-slot EEPROM writer with CRC-8 & read-back check
    ├── emergency.c / emergency.h       # RB0/INT latch + main-loop debounce & boot recovery
    └── timer.c / timer.h               # Atomic 20 ms monotonic tick counter
```

---

## How to Run (Teammate Quick Start)

### 1. Simulate in Proteus 8 (Fastest)
1. Clone or download this repository.
2. Open **`MP FINAL PROJECT V1.pdsprj`** in **Proteus 8**.
3. Double-click the microcontroller **`U1` (`PIC16F877A`)** and set **Program File** to:
   ```text
   FINAL-MP-PROJECT.X/dist/default/production/FINAL-MP-PROJECT.X.production.hex
   ```
   *(Proteus saves the original author's local path inside `.pdsprj`, so each teammate should point `U1` to their local cloned `.hex` path once.)*
4. Ensure **Processor Clock Frequency** is **`4MHz`**, then click **Run Simulation**.

### 2. Rebuild Firmware in MPLAB X IDE
1. Open **`FINAL-MP-PROJECT.X`** in **MPLAB X IDE v6.35+** with **XC8 v4.00** (`-O2`).
2. Click **Clean and Build Main Project** — outputs compile to:
   `FINAL-MP-PROJECT.X/dist/default/production/FINAL-MP-PROJECT.X.production.hex`.

### 3. Flash Physical Hardware via MPLAB IPE
1. Connect your programmer (e.g., **PICkit 3 / 4 / 5**) to the PIC16F877A ICSP pins.
2. Open **MPLAB IPE**, select device **`PIC16F877A`**, browse to `FINAL-MP-PROJECT.X.production.hex`, and click **Program**.
3. **Physical Breadboard Reminders:**
   - Power the **servo** from a separate **5V channel** (`+5V` + `470 uF` cap) and tie **GND** of both 5V channels together so motor spikes do not trigger brown-out resets (`BOREN = ON`).
   - Connect **both** hidden power pairs on the 40-pin PIC: pins **11 & 32** (`VDD` -> `+5V`) and pins **12 & 31** (`VSS` -> `GND`), with 100 nF decoupling caps right beside each pair.
   - For a real 1602A LCD backlight, connect LCD pin **15** through a **220 Ω resistor** to `+5V` and pin **16** to `GND`.
   - Switch `SAFELOCK_PROFILE_PROTEUS` in `config.h` when transitioning from the Proteus 4x3 keypad to the physical 4x4 keypad.
