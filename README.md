# Water Tank Control System

>By WIF3008 Real-Time Systems Group 09

We use an ESP32-C3 and FreeRTOS in Wokwi to simulate water tank control. 
The system should detect a high water level and switch off the inlet pump within 200 ms. We will also test task scheduling and compare FIFO with urgent-first message handling.

## Update the Wokwi simulator

Open the [group Wokwi project](https://wokwi.com/projects/483275427459391489) or your own copy.

**Please make sure always use the latest code pulled from repository.**

| Run | `PART3_TEST` | `POLICY` | `DEMO_DISPLAY` | `T5_WORK_MS` |
| --- | --- | --- | --- | --- |
| Normal tank demo (water level rises) | `false` | `Policy::Fifo` | `true` | `20` |
| Part 3 demo (FIFO) | `true` | `Policy::Fifo` | `true` | `20` |
| Part 3 demo (Urgent-first) | `true` | `Policy::UrgentFirst` | `true` | `20` |
| Part 2 normal | `false` | `Policy::Fifo` | `false` | `20` |
| Part 2 stress | `false` | `Policy::Fifo` | `false` | `95` |
| Part 3 (FIFO) | `true` | `Policy::Fifo` | `false` | `20` |
| Part 3 (Urgent-first) | `true` | `Policy::UrgentFirst` | `false` | `20` |

To demonstrate both policies, run the two Part 3 demo rows back to back. Stop after `PART3_DONE`, change only `POLICY`, then click Play again. Both runs use the same workload and show the OLED and Serial Monitor together. Use the display-off rows for timing evidence.

## Collect the Part 3 logs

1. **FIFO.** In `shared.h`, set `PART3_TEST = true` and `POLICY = Policy::Fifo`. Click Play, wait for `PART3_DONE`, then save the Serial Monitor output as `logs/part3_fifo.txt`.
2. **Urgent-first.** Change only `POLICY` to `Policy::UrgentFirst`. Run again until `PART3_DONE` and save the output as `logs/part3_urgent_first.txt`.
3. **Check the results.** Run `python analyse_part3.py logs/part3_fifo.txt logs/part3_urgent_first.txt` from the repository folder.

The two runs use the same [test workload](part3_test_plan.md). To return to normal tank operation, set `PART3_TEST = false` and `POLICY = Policy::Fifo`.

### Check the message inputs

The sender samples the board clock immediately before each call to `publishMessage()`.
It buffers the results until 2500 ms. Each `GEN` record contains the message ID, type,
scheduled time in ms, measured event time in µs and queue status. The 17 routine
messages in case B share one target time and are published one at a time.

The analysis checks each run against the plan, matches IDs, types and event timestamps
across `GEN`, `TX` and `RX`, and reports differences in measured times between runs.
Append `--csv inputs.csv` to step 3 to save the comparison to a new file.
Append `--require-exact` to fail on any measured difference. This stricter check
fails on the original buffered logs because routine ID 14 differs by 1 µs.
Always use the measured event time for end-to-end calculations.

Run `python -B -m unittest discover -s tests` from the repository root to check
the analysis against the original buffered logs and deliberately invalid traces.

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
| `dashboard.cpp` / `dashboard.h` | Optional OLED dashboard for the simulation |
| `analyse_part3.py` | Checks and compares the two Part 3 logs |

Please check [INTERFACES.md](INTERFACES.md) before implementing a task.

All five tasks now have implementations.
T3 publishes a routine report every 200 ms, logs its job timings and performs fixed computation targeting 3 ms, using the same 2578 iterations/ms calibration as the other tasks. T2 consumes the sender queues and forwards messages to T4.
T2 supports FIFO and urgent-first selection, set by `cfg::POLICY` in `shared.h`.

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
