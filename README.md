# Water Tank Control System

>By WIF3008 Real-Time Systems Group 09

We use an ESP32-C3 and FreeRTOS in Wokwi to simulate water tank control. 
The system should detect a high water level and switch off the inlet pump within 200 ms. We will also test task scheduling and compare FIFO with urgent-first message handling.

## Run the project

1. Open [Wokwi project](https://wokwi.com/projects/483275427459391489).
2. Click the Play button then check serial monitor for output.

The green **Pump status** LED shows the pump state: ON means lit, OFF means unlit. It connects to GPIO4 through a 220-ohm resistor. T4 turns it off when it processes a HighWater message. Keep `diagram.json`, `shared.h` and `shared.cpp` consistent when updating Wokwi.

## Code layout

| File | Responsibility |
| --- | --- |
| `sketch.ino` | Startup and task creation |
| `shared.h` / `shared.cpp` | Common settings, messages, queues, clock and state access |
| `tasks.h` | Task declarations |
| `sensor.cpp` | T1 |
| `transmitter.cpp` | T2 |
| `telemetry.cpp` | T3 |
| `receiver.cpp` | T4 |
| `background.cpp` | T5 |

Please check [INTERFACES.md](INTERFACES.md) before implementing a task.

All five tasks now have implementations. 
T3 publishes a routine report every 200 ms, logs its job timings and performs fixed computation targeting 3 ms, using the same 2578 iterations/ms calibration as the other tasks. T2 consumes the sender queues and forwards messages to T4. 
FIFO is implemented and urgent-first selection is still TODO.

## Working together

- Use the shared interface definitions when implementing your part
- Run changes in Wokwi before committing

## Commit messages

Use this format:

```text
type: short description
```

| Type | Use for |
| --- | --- |
| `feat` | Adding a feature or task |
| `fix` | Fixing a bug |
| `docs` | Updating documentation |
| `test` | Adding tests, test inputs or analysis scripts |
| `refactor` | Reorganizing code without changing its behaviour |
| `chore` | Project setup and maintenance |

Examples:

```text
feat: add T3 routine telemetry
fix: preserve message event timestamps
docs: explain how to run the simulation
test: add normal workload inputs
```
