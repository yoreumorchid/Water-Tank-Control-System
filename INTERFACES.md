# Shared interfaces

All five tasks now have implementations. 
T3 includes fixed computation targeting 3 ms per job. 

## Files to work on

| Task | File |
| --- | --- |
| T1: level sensor | `sensor.cpp` |
| T2: transmitter, FIFO and urgent-first | `transmitter.cpp` |
| T3: routine telemetry | `telemetry.cpp` |
| T4: receiver and pump control | `receiver.cpp` |
| T5: background workload | `background.cpp` |

## Common rules

- All tasks call `waitForStart()` first. The shared starting tick is `startTick`.
- Water levels use millilitres. The starting state is 8500 mL with the pump ON.
- GPIO4 is reserved for the green pump-status LED. It is lit when the pump is ON.
- `nowUs()` returns microseconds from one shared epoch. Divide by 1000 for milliseconds.
- `cfg` in `shared.h` holds periods, deadlines, queue size and the policy setting. T2 supports both `Policy::Fifo` and `Policy::UrgentFirst`.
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

T1 publishes to `urgentQueue` and T3 publishes to `routineQueue`. 
T2 selects and transmits messages, then sends to `receiverQueue`. 
T4 receives from it. T2 should check both queues before waiting on its task notification.

T2 selects messages using the active policy, performs its computation, waits for the simulated link delay and forwards messages to T4. T4 processes them and calls `setPumpOn(false)` for HighWater, switching off the pump state and LED together.

T3 prints `JOB,T3,job_id,release_us,start_us,finish_us,msg_id,level_ml,status`. Scheduled releases are 0, 200000, 400000 us, and so on. Failed sends use `finish_us=-1` and status QUEUE_FULL. OK means enqueue succeeded; a completed job meets its 200 ms deadline only when `finish_us - release_us <= 200000`.

T3 performs `3 * 2578 = 7734` loop iterations per job before generating its report. This reuses the existing T5 calibration as an estimate of 3 ms CPU computation. A preempted job's start-to-finish time can exceed 3 ms because it includes interference, enqueue operations and other overheads. 

Use task/job IDs and `release_us`, `start_us`, `finish_us` to match timing records. Periodic releases remain the scheduled times even when starts are late. T1, T3 and T5 convert periods to ticks and align their releases with the common microsecond epoch.
