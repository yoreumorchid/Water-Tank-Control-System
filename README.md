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
| `part3_sender.cpp` | Part 3 test sender (used only when `PART3_TEST` is true) |
| `analyse_part3.py` | Checks and compares the two Part 3 logs |

Please check [INTERFACES.md](INTERFACES.md) before implementing a task.

All five tasks now have implementations. 
T3 publishes a routine report every 200 ms, logs its job timings and performs fixed computation targeting 3 ms, using the same 2578 iterations/ms calibration as the other tasks. T2 consumes the sender queues and forwards messages to T4. 
T2 supports FIFO and urgent-first selection, set by `cfg::POLICY` in `shared.h`.

## Part 3 policy test

The test sender replaces T1 and T3 so that both policies receive the same messages. The workload and predictions are in [part3_test_plan.md](part3_test_plan.md).

1. In `shared.h`, set `PART3_TEST = true` and `POLICY = Policy::Fifo`. Keep `T5_WORK_MS = 20` in `background.cpp`.
2. Run until `PART3_DONE` appears, then save the Serial Monitor text as `logs/part3_fifo.txt`.
3. Change only `POLICY` to `Policy::UrgentFirst`, run again and save `logs/part3_urgent_first.txt`.
4. Run `python analyse_part3.py logs/part3_fifo.txt logs/part3_urgent_first.txt`.

Set `PART3_TEST = false` and `POLICY = Policy::Fifo` for the normal system.

### Check the message inputs

The sender samples the board clock immediately before each call to `publishMessage()`.
It buffers the results until 2500 ms. Each `GEN` record contains the message ID, type,
scheduled time in ms, measured event time in µs and queue status. The 17 routine
messages in case B share one target time and are published one at a time.

The analysis checks each run against the plan, matches IDs, types and event timestamps
across `GEN`, `TX` and `RX`, and reports differences in measured times between runs.
Append `--csv inputs.csv` to step 4 to save the comparison to a new file.
Append `--require-exact` to fail on any measured difference. This stricter check
fails on the original buffered logs because routine ID 14 differs by 1 µs.
Always use the measured event time for end-to-end calculations.

Run `python -B -m unittest discover -s tests` from the repository root to check
the analysis against the original buffered logs and deliberately invalid traces.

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
