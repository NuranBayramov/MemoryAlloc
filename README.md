# Memory Manager Simulation

## Overview
This program simulates memory allocation using four algorithms:
- First Fit
- Next Fit
- Best Fit
- Worst Fit

Total memory is fixed at 256 MB. The simulation runs a built-in workload
(allocations and deallocations) and logs the memory state after every operation.

## Files
- `memory_manager.c` — all source code (single file)
- `README.md`        — this file
- `report.md`        — design report and algorithm comparison

## How to Compile

gcc -o memory_manager memory_manager.c

## How to Run

./memory_manager

The program will print the full memory map after every allocation or deallocation,
for all four algorithms in sequence.

## Sample Output Format

```
[ALLOCATE] P1 requests 40 MB
  -> Allocated 40 MB to P1 successfully.
  Memory state after operation:
  +-----------+--------+--------+----------+
  | Segment   | Start  | Size   | Status   |
  +-----------+--------+--------+----------+
  | P1        |    0 MB |   40 MB | USED     |
  | FREE      |   40 MB |  216 MB | FREE     |
  +-----------+--------+--------+----------+
```

## Notes
- No external libraries required — pure C (C99).
- The workload is hardcoded in the `run_workload()` function in main.
  You can edit it there to test different scenarios.