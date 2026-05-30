# 🎲 Master-Slave Dice Roller System
### AVR ATmega32 | USART Communication | Proteus Simulation

![Platform](https://img.shields.io/badge/Platform-ATmega32-blue)
![Language](https://img.shields.io/badge/Language-C-brightgreen)
![Simulation](https://img.shields.io/badge/Simulation-Proteus%208-orange)
![License](https://img.shields.io/badge/License-MIT-yellow)
![Status](https://img.shields.io/badge/Status-Completed-success)

---

## 📌 Overview

A two-player digital dice roller game built on two **ATmega32 microcontrollers** communicating over **USART serial communication** in a Master-Slave architecture. Designed and simulated in **Proteus 8 Professional**.

The **Master MCU** handles all game logic — button input, random number generation, turn management, and driving the 7-segment display and LEDs. The **Slave MCU** receives game data and displays the full roll history on a 16x2 LCD in real time.

This project was developed as part of the **MTE 3103 — Microcontroller and Interfacing** coursework.

---

## 🎮 Game Rules

| Roll Result | Outcome |
|---|---|
| Roll **1–5** | Turn ends, switches to other player 🟡 |
| Roll a **6** | Player gets a bonus turn 🟢 |
| Roll **two 6s in a row** | Player gets another bonus turn 🟢 |
| Roll **three 6s in a row** | Turn is **eliminated**, same player restarts from zero 🔴 |

---

## ⚙️ System Architecture

```
┌─────────────────────────────┐         USART (9600 baud)        ┌──────────────────────────────┐
│        MASTER ATmega32       │ ──────────────────────────────►  │        SLAVE ATmega32         │
│                              │   Packet: [0xFF][dice][player]   │                               │
│  • Push Button (PD2)         │           [status][0xFE]         │  • 16x2 LCD (HD44780)         │
│  • 7-Segment Display (PORTC) │                                  │    - Data Bus: PA0–PA7        │
│  • Green LED  (PB0)          │                                  │    - RS: PC2, EN: PC0         │
│  • Red LED    (PB1)          │                                  │  • Displays roll history      │
│  • Yellow LED (PB2)          │                                  │    e.g. "P1: 3 5 6 2"        │
│  • Crystal Oscillator 8MHz   │                                  │  • Crystal Oscillator 8MHz    │
└─────────────────────────────┘                                   └──────────────────────────────┘
```

---

## 🔌 Pin Assignments

### Master ATmega32 (U1)

| Pin | Component | Description |
|---|---|---|
| PORTC (PC0–PC6) | 7-Segment Display | Segments a–g via 330Ω resistor pack |
| PD1 (TXD) | USART TX | Serial output to Slave RXD |
| PD2 (INT0) | Push Button | Active low, internal pull-up |
| PB0 | Green LED | Rolled a 6 — roll again indicator |
| PB1 | Red LED | Three 6s — elimination indicator |
| PB2 | Yellow LED | Turn done — player switching indicator |

### Slave ATmega32 (U2)

| Pin | Component | Description |
|---|---|---|
| PD0 (RXD) | USART RX | Serial input from Master TXD |
| PC2 | LCD RS | Register Select |
| PC0 | LCD EN | Enable |
| PA0–PA7 | LCD D7–D0 | 8-bit data bus (reversed wiring) |

### LCD Connections

| LCD Pin | Name | Connect To |
|---|---|---|
| Pin 1 (VSS) | Ground | GND |
| Pin 2 (VDD) | Power | +5V |
| Pin 3 (VEE) | Contrast | GND |
| Pin 4 (RS) | Register Select | Slave PC2 |
| Pin 5 (RW) | Read/Write | GND |
| Pin 6 (E) | Enable | Slave PC0 |
| Pin 7–14 (D0–D7) | Data Bus | Slave PA7–PA0 |

---

## 📁 Repository Structure

```
Master-Slave-Dice-Roller/
├── README.md
├── .gitignore
├── Codes/
│   ├── Master/
│   │   ├── main.c              ← Master source code
│   │   ├── master.cproj        ← Atmel Studio project file
│   │   ├── master.atsln        ← Atmel Studio solution file
│   │   └── master.hex          ← Compiled hex (load directly into Proteus)
│   └── Slave/
│       ├── main.c              ← Slave source code
│       ├── slave.cproj         ← Atmel Studio project file
│       ├── slave.atsln         ← Atmel Studio solution file
│       └── slave.hex           ← Compiled hex (load directly into Proteus)
└── Circuit/
    ├── Proteus_Circuit.pdsprj  ← Proteus simulation file
    └── Proteus_Circuit.png     ← Circuit diagram screenshot
```

---

## 🛠️ Hardware Components

| Component | Specification | Quantity |
|---|---|---|
| ATmega32 Microcontroller | 8MHz, DIP-40 | 2 |
| 7-Segment Display | Common Cathode | 1 |
| LCD Display | LM016L / HD44780, 16x2 | 1 |
| Crystal Oscillator | 8MHz | 2 |
| Ceramic Capacitor | 22pF | 4 |
| Resistor | 330Ω | Individual + pack |
| Push Button | Momentary | 1 |
| LED Green | 5mm | 1 |
| LED Red | 5mm | 1 |
| LED Yellow | 5mm | 1 |

---

## 🚀 How to Simulate in Proteus

1. Open `Circuit/Proteus_Circuit.pdsprj` in **Proteus 8**
2. Double-click **Master ATmega32 (U1)**:
   - Set `Program File` → `Codes/Master/master.hex`
   - Set `CKSEL Fuses` → `Ext. Crystal High Freq`
   - Set `Clock Frequency` → `8MHz`
3. Double-click **Slave ATmega32 (U2)**:
   - Set `Program File` → `Codes/Slave/slave.hex`
   - Set `CKSEL Fuses` → `Ext. Crystal High Freq`
   - Set `Clock Frequency` → `8MHz`
4. Press the **Play** button to start simulation
5. Click the **push button** to roll the dice!

---

## 🔨 How to Compile in Atmel Studio

1. Open `Codes/Master/master.atsln` in **Atmel Studio 7**
2. Make sure `F_CPU` is set to `8000000UL` in the source
3. Build → `Build Solution` (F7)
4. Find the output hex in `Codes/Master/Debug/master.hex`
5. Repeat the same steps for the Slave project

---

## 📡 USART Communication Protocol

Every game event sends a 5-byte packet from Master to Slave:

```
[ 0xFF ][ dice ][ player ][ status ][ 0xFE ]
   ↑        ↑       ↑         ↑        ↑
 START    1–6    1 or 2    see below   END
```

| Status Byte | Value | Meaning |
|---|---|---|
| `STATUS_NORMAL` | `0x00` | Normal roll (1–5), turn ends |
| `STATUS_EXTRA` | `0x01` | Rolled a 6, roll again |
| `STATUS_ELIM` | `0x02` | Three 6s, turn eliminated |
| `STATUS_RESET` | `0x03` | Turn reset, waiting for next press |

---

---

## 📺 LCD Display Format

```
Line 1: P1: 3 5 6 2        ← Player label + full roll history for current turn
Line 2: Roll Again!         ← Current game status
```

Status messages on Line 2:

| Game Event | LCD Line 2 |
|---|---|
| Rolled a 6 | `Roll Again!` |
| Normal roll ends turn | `Turn Done!` |
| Three 6s in a row | `ELIMINATED!` |
| Waiting for next press | `Press Button...` |

---

## 🧑‍💻 Author

**shimanto008**
Undergraduate Student — Microcontroller and Interfacing (MTE 3103)

---

## 📄 License

This project is licensed under the **MIT License** — you are free to use, modify, and distribute this project for any purpose as long as the original author is credited.

```
MIT License

Copyright (c) 2026 shimanto008

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

---

> ⭐ If you found this project helpful, consider giving it a star on GitHub!
