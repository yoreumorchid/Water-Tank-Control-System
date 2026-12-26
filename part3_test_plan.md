# Part 3 test plan (written before any run)

Both runs use the same code and settings. Only `cfg::POLICY` in `shared.h` changes.
`cfg::PART3_TEST = true`, `T5_WORK_MS = 20`, link delay 10 ms, urgent deadline 200 ms.

| Case | Routine messages | Urgent message |
|---|---|---|
| A (example in the brief) | 100 ms, 102 ms | 104 ms |
| B (long backlog) | 17 at 300 ms | 304 ms |

Predictions assume 12 ms per message: T2 1 ms + link 10 ms + T4 1 ms.
Printing and tick rounding are ignored, so measured times should be longer.

| Case | Policy | Delivery order | Urgent response | Deadline (200 ms) |
|---|---|---|---|---|
| A | FIFO | R, R, U | 3 x 12 - 4 = 32 ms | Met |
| A | Urgent-first | R, U, R | 2 x 12 - 4 = 20 ms | Met |
| B | FIFO | 17 R, then U | 18 x 12 - 4 = 212 ms | Missed |
| B | Urgent-first | R, U, then 16 R | 2 x 12 - 4 = 20 ms | Met |

Logs: `logs/part3_fifo.txt` and `logs/part3_urgent_first.txt`.

## Change made after the first pair of runs (26 Dec 2026)

The predictions above were not changed. In the first runs T2 and T4 waited for the serial port while
printing, so each message took about 26 ms. `sketch.ino` now sets an 8192-byte serial transmit buffer
when `PART3_TEST` is true, and both policies were run again. First runs: `logs/part3_*_unbuffered.txt`.
