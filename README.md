# 4-Model-Parallel-Processing-Workbench

**Team:** Kernel Turtles

**Group Members:** Sofia Amador, Zack Govin, Chandler Radcliffe, Larry OConnor, Lauren Sanchez

One C++11 program that runs three workloads (LOOP, DOT, PI) with four execution models (sequential, C++11 std::thread, OpenMP, MPI) and three scheduling strategies (STATIC, CYCLIC, DYNAMIC). Every run is validated against the sequential result and timed over repeated runs.

## Test Machine
| Component | Details |
|---|---|
| CPU | Intel Core i7-1250U (2 performance + 8 efficiency cores, 12 hardware threads) |
| OS | Ubuntu on WSL |
| Compiler | g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0, C++11 |
| OpenMP runtime | GCC libgomp (-fopenmp) |
| MPI | Open MPI 4.1.6, single host, default process placement |

## Build
Requires a C++11 compiler with OpenMP, an MPI implementation, and CMake 3.12+.
```bash
cmake -S . -B build
cmake --build build
```
Full compile command (MPI wrapper mpicxx + OpenMP):
```bash
mpicxx -std=c++11 -O2 -fopenmp -pthread -I Seq-Thread-OMP -I OpenMP -I Utils -I MPI \
  Seq-Thread-OMP/main.cpp Seq-Thread-OMP/input.cpp Seq-Thread-OMP/output.cpp \
  Seq-Thread-OMP/workload.cpp Seq-Thread-OMP/thread.cpp OpenMP/openMPExecutor.cpp \
  MPI/mpiExecutor.cpp Utils/timer.cpp Utils/trace.cpp \
  -o 4_Model_Parallel_Processing_Workbench
```
One executable supports all four models.

## Launch (Running Each Mode)
```bash
# SEQUENTIAL, STD_THREAD, OPENMP, TRACE (STD_THREAD/OPENMP)
./build/4_Model_Parallel_Processing_Workbench < input.txt
# MPI, COMPARE, TRACE (MPI)
mpirun -np P ./build/4_Model_Parallel_Processing_Workbench < input.txt
```
P must equal PROCESSES. MPI DYNAMIC and COMPARE need P >= 2. Non-MPI modes must run as one process.

## Input Format
```
WORKLOAD LOOP|DOT|PI
MODE SEQUENTIAL|STD_THREAD|OPENMP|MPI|COMPARE|TRACE
MODEL STD_THREAD|OPENMP|MPI     (only for TRACE)
SIZE n                          (1 to 10^9; TRACE <= 1000)
THREADS t                       (1 to 256)
PROCESSES p                     (1 to 256)
SCHEDULE STATIC|CYCLIC|DYNAMIC
CHUNK c                         (> 0 for CYCLIC/DYNAMIC; ignored for STATIC)
SEED s                          (non-negative)
REPETITIONS r                   (1 to 256)
```
Invalid input prints STATUS: INVALID_INPUT. Under MPI, rank 0 reads the input and broadcasts it.
 
## Output Format
Only rank 0 prints. A single run prints:
```
STATUS, WORKLOAD, MODE, SIZE, PROCESSES (MPI only), WORKERS, SCHEDULE,
RESULT, CHECKSUM, AVG_TIME_MS, BEST_TIME_MS, WORST_TIME_MS, REPETITIONS, VALID
```
- LOOP: RESULT = elements written, CHECKSUM = array checksum
- DOT: RESULT = dot product, CHECKSUM = elements processed
- PI: RESULT = pi estimate, CHECKSUM = points inside the circle
 
COMPARE prints one row per model: VERSION, ACTIVE_WORKERS, RESULT, CHECKSUM, AVG_MS, BEST_MS, WORST_MS, SPEEDUP, EFFICIENCY, then VALID. Speedup = sequential avg / model avg; efficiency = speedup / active workers (MPI DYNAMIC: p - 1).
A mode that can't run in the current launch prints STATUS: UNSUPPORTED_MODE.
 
## Workloads
- **LOOP:** fills out[i] = (i^2 + 3i + 7) mod 1000003 and returns the checksum sum(out[i] * (i + 1)) (unsigned 64-bit). Checked exactly.
- **DOT:** dot product of a[i] = ((i mod 1000) + 1) / 1000 and b[i] = 1 / ((i mod 100) + 1). Checked within 1e-6 relative tolerance.
- **PI:** Monte Carlo; point i comes from a SplitMix64 hash of (seed, i), so all models use the same points. Inside-count checked exactly.
 
## Scheduling Options
- **STATIC:** one contiguous block per worker (CHUNK ignored).
- **CYCLIC:** CHUNK-sized chunks assigned round-robin.
- **DYNAMIC:** the next free worker takes the next chunk (std::thread: atomic counter; OpenMP: schedule(dynamic); MPI: rank 0 manager).
 
## MPI Ranks, Decomposition, and Communication
- Rank 0 reads the input and sends each field with MPI_Bcast; all ranks check PROCESSES = communicator size.
- Each rank builds its own input data and computes only its assigned ranges (STATIC: one block per rank; CYCLIC: chunks round-robin).
- DYNAMIC: rank 0 only manages. Workers send REQUEST; rank 0 replies WORK (next chunk) or STOP. Active workers = p - 1.
- Partial results are combined on rank 0 with MPI_Reduce(MPI_SUM). Timing uses MPI_Barrier before each run and MPI_Reduce(MPI_MAX) for the slowest rank.
 
## Trace Mode
MODE TRACE with MODEL STD_THREAD|OPENMP|MPI runs once on a small input and prints the actual CREATE/INIT, ASSIGN, START, COMPLETE, PARTIAL, JOIN/COLLECTIVE, and REDUCE events for each thread or rank. Not timed.
 
## Race-Condition Demonstration
tests/race_demo.cpp (separate program): 4 threads update a shared counter. The unsafe version loses updates; mutex, atomic, and per-thread totals with a final reduction each fix it, plus an OpenMP unsafe vs. reduction comparison.
```bash
./build/race_demo
cmake -S . -B build-tsan -DCMAKE_CXX_FLAGS="-fsanitize=thread -g"   # ThreadSanitizer
cmake --build build-tsan --target race_demo && ./build-tsan/race_demo
```
 
## Empirical Graphs
For each workload: execution time vs. input size (10^5, 10^6, 10^7) at a fixed worker count, and vs. worker count (1, 2, 4, 6) at n = 10^7. All four models, STATIC, CHUNK 1000, 5 repetitions, averages in ms. Plotted from results.csv. To reproduce:
```bash
timing/run_timing.sh
timing/summarize.sh timing/results/<date>/results.csv > timing/results/<date>/summary.txt
```
 
## Tests
Inputs and expected results: tests/inputs/, tests/TESTS.md. Run all: tests/run_tests.sh.
 
## Known Limitations
- In COMPARE, waiting MPI ranks poll actively and can slow rank 0's thread timings, so the study times each model separately.
- Results come from one laptop with hybrid cores and vary between runs, especially for small inputs.
- MPI trace output from different ranks can appear out of order.
 
## Files
- CMakeLists.txt: build
- Seq-Thread-OMP/: main.cpp (control, MPI setup, timing, COMPARE), input.* (parsing/validation), output.* (reports), workbench.h (shared interface), workload.* (workloads, sequential, validation), thread.* (std::thread)
- OpenMP/openMPExecutor.cpp: OpenMP
- MPI/mpiExecutor.cpp: MPI
- Utils/: timer.cpp, trace.*
- tests/: race_demo.cpp, inputs/, TESTS.md, run_tests.sh, unit test programs
- timing/: timing scripts and results
- notebook.txt: development notebook over each milestone, initial project work distribution