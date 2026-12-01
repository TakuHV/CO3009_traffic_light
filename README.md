# co3009-traffic-light

Two-road traffic light system on the **XNUCLEO-F103RB** board (STM32F103RB) – course project for
*Microprocessors – Microcontrollers (CO3009)*, Ho Chi Minh City University of Technology.

The system runs a cooperative scheduler (O(1) update, periodic and one-shot tasks) and three
state machines: **Automatic**, **Manual** and **Timing adjustment**. Light states, remaining
times, menus and temperature/humidity are shown on a 16x2 I2C LCD. The two roads are never
Green at the same time.

## Features

| Mode | What it does |
|---|---|
| Automatic (start-up) | Road 1 Red / Road 2 Green → Red/Amber → Green/Red → Amber/Red. Defaults: Red 5 s, Amber 2 s, Green 3 s. LCD shows each road's light and remaining seconds. |
| Manual | Button 1 steps the lights; the Green road always goes through a 3 s Amber buffer. |
| Timing adjustment | Red is always Green + Amber. Limits: Amber ≥ 2 s, Green ≥ 3 s, Red ≤ 99 s; values wrap around inside the valid range; hold +/− for fast change. Save applies the new times immediately. |
| Temperature / humidity | DHT20 read every 2 s (CRC checked); `--.-` is shown after 3 failed reads in a row. |
| Restore defaults | Hold Button 4 on the main Automatic screen; applied immediately. |

## Hardware

| Device | Grove slot | STM32 pin |
|---|---|---|
| Traffic light 1 | D3–D4 | PB3, PB5 |
| Traffic light 2 | D5–D6 | PB4, PB10 |
| Buttons 1, 2 | D7–D8 | PA8, PA9 |
| Buttons 3, 4 | D9–D10 | PC7, PB6 |
| DHT20 (0x38), LCD (0x21) | I2C slot | PB8 (SCL), PB9 (SDA) |
| Heartbeat LED | on board | PA5 (LD2) |

Light module code {A, B}: Amber = 01, Green = 10, Red = 11.
Set the shield's power switch to **5V** (the LCD needs 5 V).

## Folder structure

```
CO3009_traffic_light/                 repository root
├── STM32CubeIDEproject/             
│   ├── Core/
│   │   ├── Inc/   global.h, scheduler.h, software_timer.h, button.h,
│   │   │          traffic_light.h, lcd.h, dht20.h, ui.h,
│   │   │          fsm_main.h, fsm_automatic.h, fsm_manual.h, fsm_tuning.h
│   │   ├── Src/   main.c and the corresponding .c files
│   │   └── Startup/
│   ├── Drivers/                      STM32 HAL and CMSIS
│   ├── co3009-traffic-light.ioc
│   └── STM32F103RBTX_FLASH.ld
├── docs/                             project documents and report
├── diagrams/                         diagrams and images
├── .gitignore
└── README.md
```

## Build and flash

1. `git clone` this repository.
2. STM32CubeIDE → **File → Open Projects from File System** → select the inner
   `co3009-traffic-light` folder (the one containing the `.ioc` file).
3. Check the configuration: board NUCLEO-F103RB, **SYS → Debug: Serial Wire**.
4. **Project → Clean**, then **Build** (Ctrl + B), then **Run** to flash the board.

## How to use

LCD main screen (Automatic):

```
1RED:05 2GRN:03
MAN ENV TUN RST
```

Line 2 shows the role of Buttons 1–4.

| Button | Automatic (main screen) | Manual | Timing adjustment |
|---|---|---|---|
| 1 (D7) | Press: go to Manual | Press: next state · Hold 1 s: back to Automatic | Select: Red · Edit: +1 (hold: fast) |
| 2 (D8) | Press: temperature/humidity screen (press again to return) | – | Select: Amber · Edit: −1 (hold: fast) |
| 3 (D9) | Press: go to Timing adjustment | – | Select: Green · Edit: Save |
| 4 (D10) | Hold 1 s: restore default times | – | Select: back to Automatic · Edit: back without saving |

A short press is detected on release (< 1 s); a hold is detected once at 1 s.
LED LD2 blinks every 0.5 s while the scheduler is running.

## Software design

* `scheduler.c` – task array sorted by relative delay; `SCH_Update()` (TIM2, 10 ms) is O(1)
  and records ticks that arrive while the first task is already due, so periodic tasks do not drift.
* Modules: `software_timer`, `button` (debounce, press / hold / repeat), `traffic_light`
  (blocks two Greens), `dht20`, `lcd` (only changed characters are sent), `ui` (pop-ups).
* State machines: `fsm_main` (mode dispatch), `fsm_automatic`, `fsm_manual`, `fsm_tuning`.
  They contain no HAL calls.

| Task | Delay | Period |
|---|---|---|
| `timer_run` | 0 ms | 10 ms |
| `button_scan` | 0 ms | 10 ms |
| `fsm_main_run` | 10 ms | 50 ms |
| `dht20_task` (+ one-shot read after 100 ms) | 500 ms | 2000 ms |
| `heartbeat_task` | 0 ms | 500 ms |

The full report is in `docs/Result_CO3009.docx`.
