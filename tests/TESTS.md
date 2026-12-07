# Core and IO Test Cases
## 12/6/2026: created by sofia for milestone 4
These tests check the parser, input validation, mode checks, and COMPARE mode. The input files are in tests/inputs/ folders.

## How to run:
Build and run each from the repo root.

First build.
    
    cmake -S . -B build
    cmake --build build

Then run.
Examples on how to run each specfic file and what to expect below.

## Invalid input (spec requires 3)
### invalid_missing_label.txt
    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/invalid_missing_label.txt

- Expected: STATUS: INVALID_INPUT
- Checks: 1000 without its SIZE label is rejected
- Why: every field must have its label

### invalid_bad_number.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/invalid_bad_number.txt

- Expected: STATUS: INVALID_INPUT
- Checks: SIZE 12abc is rejected
- Why: stoll only reads the 12, so the whole input must be a number

### invalid_negative_seed.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/invalid_negative_seed.txt

- Expected: STATUS: INVALID_INPUT
- Checks: SEED -1 is rejected
- Why: SEED is unsigned, so -1 would turn into a huge number

## Process count and Mode checks

### invalid_process_mismatch.txt

    mpirun -np 2 ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/invalid_process_mismatch.txt

- Expected: STATUS: INVALID_INPUT
- Checks: PROCESSES 4 does not match the 2 ranks mpirun started
- Why: tests validate_mpi_comm_size, all ranks exit together

### invalid_compare_one_process.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/invalid_compare_one_process.txt

- Expected: STATUS: INVALID_INPUT
- Checks: COMPARE with PROCESSES 1 is rejected
- Why: spec says COMPARE needs at least 2 MPI ranks

### unsupported_openmp_under_mpirun.txt

    mpirun -np 2 ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/unsupported_openmp_under_mpirun.txt

- Expected: STATUS: UNSUPPORTED_MODE
- Checks: OPENMP mode under mpirun is refused
- Why: spec says unavailable modes give a status instead of running another model

## Thread-count / process-count edge cases (spec requires 3)

### edge_threads_more_than_size.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/edge_threads_more_than_size.txt

- Expected: STATUS: OK, WORKERS: 5, CHECKSUM: 355, VALID: YES
- Checks: THREADS 8 on SIZE 5 only uses 5 threads
- Why: more threads than items

### edge_chunk_bigger_than_size.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/edge_chunk_bigger_than_size.txt

- Expected: STATUS: OK, WORKERS: 2, CHECKSUM: 100, VALID: YES
- Checks: CHUNK 1000 on SIZE 100 is one chunk, so 1 thread does all the work
- Why: more threads than chunks, the idle thread must not break the result

### edge_mpi_dynamic_two_ranks.txt

    mpirun -np 2 ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/edge_mpi_dynamic_two_ranks.txt

- Expected: STATUS: OK, WORKERS: 1, CHECKSUM: 7815, VALID: YES
- Checks: DYNAMIC MPI with 2 ranks = 1 manager + 1 worker
- Why: smallest DYNAMIC MPI run, rank 0 only hands out chunks
- TODO: needs more mpi code to run this test

## COMPARE (speedup / efficiency tables)

### compare_dot_large_faster.txt

    mpirun -np 2 ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/compare_dot_large_faster.txt

- Expected: STATUS: OK, 4 rows, VALID: YES
- Checks: speedup/efficiency table on SIZE 20,000,000
- Why: large input, so parallel should be faster than sequential
- TODO: needs more mpi code to run this test

### compare_loop_small_slower.txt

    mpirun -np 2 ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/compare_loop_small_slower.txt

- Expected: STATUS: OK, 4 rows, VALID: YES
- Checks: parallel is SLOWER than sequential on SIZE 1000
- Why: Milestone 4 spec requires a slower case, starting threads/ranks costs more than the tiny amount of work
- TODO: needs more mpi code to run this test

## Results
TODO: record the results for each run (date, pass/fail) in the notebook under Successful / Failed Test Cases.

# Workload, Scheduling, and Trace Test Cases
## 12/6/2026: created by Zack for milestone 4
These tests check that every workload gives the right answer in every model and schedule, and that trace mode works. Expected values come from the sequential run.

## LOOP workload
### loop_small_one.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/loop_small_one.txt

- Expected: STATUS: OK, CHECKSUM: 7, VALID: YES
- Checks: smallest SIZE

### loop_small_partial_chunk.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/loop_small_partial_chunk.txt

- Expected: STATUS: OK, CHECKSUM: 3685, VALID: YES
- Checks: CHUNK 3 on SIZE 10 leaves a last chunk of 1

### loop_small_odd_chunk.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/loop_small_odd_chunk.txt

- Expected: STATUS: OK, CHECKSUM: 249836583000, VALID: YES
- Checks: CHUNK 7 does not divide SIZE

### loop_large_thread.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/loop_large_thread.txt

- Expected: STATUS: OK, CHECKSUM: 6548153312882837604, VALID: YES
- Checks: large run, checksum wraps past 2^64 and still matches

### loop_large_openmp.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/loop_large_openmp.txt

- Expected: STATUS: OK, CHECKSUM: 7745873132686003510, VALID: YES
- Checks: large CYCLIC run matches sequential

### loop_large_mpi.txt

    mpirun -np 3 ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/loop_large_mpi.txt

- Expected: STATUS: OK, CHECKSUM: 6548153312882837604, VALID: YES
- Checks: large MPI DYNAMIC run matches sequential

## DOT workload
### dot_small_one.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/dot_small_one.txt

- Expected: STATUS: OK, RESULT: 0.001000, VALID: YES
- Checks: one element

### dot_small_ten.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/dot_small_ten.txt

- Expected: STATUS: OK, RESULT: 0.010000, VALID: YES
- Checks: every product is 0.001, total 0.01

### dot_small_thousand.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/dot_small_thousand.txt

- Expected: STATUS: OK, RESULT: 24.343199, VALID: YES
- Checks: matches exact fraction sum 24.343198829...

### dot_large_thread.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/dot_large_thread.txt

- Expected: STATUS: OK, RESULT: 243431.988291, VALID: YES
- Checks: large run within the 1e-6 relative tolerance

### dot_large_openmp.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/dot_large_openmp.txt

- Expected: STATUS: OK, RESULT: 486863.976569, VALID: YES
- Checks: large CYCLIC run within tolerance

### dot_large_mpi.txt

    mpirun -np 4 ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/dot_large_mpi.txt

- Expected: STATUS: OK, RESULT: 243431.988291, VALID: YES
- Checks: large MPI CYCLIC run within tolerance

## Monte Carlo PI
### pi_small.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/pi_small.txt

- Expected: STATUS: OK, CHECKSUM: 798, VALID: YES
- Checks: exactly 798 inside

### pi_medium.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/pi_medium.txt

- Expected: STATUS: OK, CHECKSUM: 786510, VALID: YES
- Checks: 786510 inside

### pi_large_mpi.txt

    mpirun -np 2 ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/pi_large_mpi.txt

- Expected: STATUS: OK, CHECKSUM: 7854632, VALID: YES
- Checks: different seed, MPI STATIC

## Every schedule in every model
### sched_std_thread_static.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/sched_std_thread_static.txt

- Expected: STATUS: OK, CHECKSUM: 2499500051284044, VALID: YES
- Checks: STD_THREAD with STATIC gives the sequential checksum

### sched_std_thread_cyclic.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/sched_std_thread_cyclic.txt

- Expected: STATUS: OK, CHECKSUM: 2499500051284044, VALID: YES
- Checks: STD_THREAD with CYCLIC gives the sequential checksum

### sched_std_thread_dynamic.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/sched_std_thread_dynamic.txt

- Expected: STATUS: OK, CHECKSUM: 2499500051284044, VALID: YES
- Checks: STD_THREAD with DYNAMIC gives the sequential checksum

### sched_openmp_static.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/sched_openmp_static.txt

- Expected: STATUS: OK, CHECKSUM: 2499500051284044, VALID: YES
- Checks: OPENMP with STATIC gives the sequential checksum

### sched_openmp_cyclic.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/sched_openmp_cyclic.txt

- Expected: STATUS: OK, CHECKSUM: 2499500051284044, VALID: YES
- Checks: OPENMP with CYCLIC gives the sequential checksum

### sched_openmp_dynamic.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/sched_openmp_dynamic.txt

- Expected: STATUS: OK, CHECKSUM: 2499500051284044, VALID: YES
- Checks: OPENMP with DYNAMIC gives the sequential checksum

### sched_mpi_static.txt

    mpirun -np 3 ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/sched_mpi_static.txt

- Expected: STATUS: OK, CHECKSUM: 2499500051284044, VALID: YES
- Checks: MPI with STATIC gives the sequential checksum

### sched_mpi_cyclic.txt

    mpirun -np 3 ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/sched_mpi_cyclic.txt

- Expected: STATUS: OK, CHECKSUM: 2499500051284044, VALID: YES
- Checks: MPI with CYCLIC gives the sequential checksum

### sched_mpi_dynamic.txt

    mpirun -np 3 ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/sched_mpi_dynamic.txt

- Expected: STATUS: OK, CHECKSUM: 2499500051284044, VALID: YES
- Checks: MPI with DYNAMIC gives the sequential checksum

## Trace mode
### trace_std_thread.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/trace_std_thread.txt

- Expected: STATUS: OK, trace lines for CREATE, ASSIGN, START, COMPLETE, PARTIAL, JOIN, REDUCE
- Checks: small TRACE run for STD_THREAD

### trace_openmp.txt

    ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/trace_openmp.txt

- Expected: STATUS: OK, trace lines for CREATE, ASSIGN, START, COMPLETE, PARTIAL, JOIN, REDUCE
- Checks: small TRACE run for OPENMP

### trace_mpi.txt

    mpirun -np 2 ./build/4_Model_Parallel_Processing_Workbench < tests/inputs/trace_mpi.txt

- Expected: STATUS: OK, trace lines for CREATE, ASSIGN, START, COMPLETE, PARTIAL, JOIN, REDUCE
- Checks: small TRACE run for MPI
- TODO: MPI trace mode isn't written yet, so this test fails until it is

## Still to add
- Race-condition demo test