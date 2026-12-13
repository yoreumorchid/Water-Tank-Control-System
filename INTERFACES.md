# Shared interfaces

The common setup and T3's periodic publishing are implemented. T1, T2, T4 and T5 are still placeholders.

## Files to work on

| Task | File |
| --- | --- |
| T1: level sensor | `sensor.cpp` |
| T2: transmitter and FIFO | `transmitter.cpp` |
| T3: routine telemetry | `telemetry.cpp` |
| T4: receiver and pump control | `receiver.cpp` |
| T5: background workload | `background.cpp` |

## Common rules

- All tasks call `waitForStart()` first. The shared starting tick is `startTick`.
- Water levels use millilitres. The starting state is 8500 mL with the pump ON.
- GPIO4 is reserved for the green pump-status LED. It is lit when the pump is ON.
- `nowUs()` returns microseconds from one shared epoch. Divide by 1000 for milliseconds.
- `cfg` in `shared.h` holds periods, deadlines, queue size and the future policy setting.
- Priorities are assigned in `sketch.ino`: T4=5, T2=4, T1=3, T3=2, T5=1.

**To Team**: Could we record time in microseconds (μs) to capture sub-millisecond intervals, and store water levels as integers in milliliters (mL) (e.g., recording 8.5 L as 8500)? When generating reports, these values ​​can then be converted back into milliseconds (ms) and liters (L).

## Functions already available

| Function | Purpose |
| --- | --- |
| `readTank()` | Get a consistent snapshot of water level and pump state |
| `setLevelMl(value)` | Update the water level; used by T1 |
| `setPumpOn(on)` | Update the pump state and its LED output; used by T4 |
| `publishMessage(type, levelMl, eventUs)` | Allocate an ID and enqueue sequence, send to the matching queue and notify T2 |

`publishMessage()` returns `ok`, `messageId` and `queuedUs`. A full queue returns `ok=false`; the caller must record the failure. The helper never retries. `queuedUs` is sampled after the send and before notifying T2, so a producer can retain its enqueue completion time even if T2 preempts it.

## Message and queue contract

Use the `Message` struct from `shared.h`
**do not define a second format**

- `id`: unique message ID within the run.
- `type`: `Routine` or `HighWater`.
- `levelMl`: water-level snapshot.
- `enqueueSeq`: shared order across both sender queues
- `eventUs`: original event generation time. Preserve it throughout the message path.
- `enqueueUs`: sender enqueue attempt time, sampled before the queue call.
- `arrivalUs`: initially zero; T2 must fill it when forwarding to the receiver queue.

T1 publishes to `urgentQueue`; T3 publishes to `routineQueue`. T2 selects and transmits messages, then sends to `receiverQueue`. T4 receives from it. T2 should check both queues before waiting on its task notification.

Message selection, the simulated transmission delay, T4's pump-control logic and computation workloads are not implemented yet. T4 can call `setPumpOn(false)` to turn off the pump state and LED together. `cfg::POLICY` is reserved for the future T2 implementation and currently has no effect.

T3 prints `JOB,T3,job_id,release_us,start_us,finish_us,msg_id,level_ml,status`. Scheduled releases are 0, 200000, 400000 us, and so on. Failed sends use `finish_us=-1` and status QUEUE_FULL, not successful completion. Until T2 consumes messages, the 16-message routine queue fills after about 3.2 seconds. T3's planned 3 ms computation still needs calibration; Serial logging adds overhead, so these are basic integration logs.

For timing records, agree on task/job IDs and `release_us`, `start_us`, `finish_us` before integrating the tasks. Periodic releases must remain the scheduled times even if starts are late; tick conversion and boundary alignment still need to be handled by the task implementations.
