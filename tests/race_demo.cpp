//
// Created by Chandler Radcliffe on 12/6/26.
//
// Race Condition Demonstration & Verification
//
// Write-up:
// 1. Why the Unsafe Version Breaks:
//    In the unsafe multithreaded, multiple threads concurrently perform
//    `shared_total += value` on a plain non-atomic shared variable without
//    synchronization.
//    At the machine-instruction level, addition is not atomic; it consists
//    of three steps:
//      (a) Load the current value of `shared_total` from memory into a CPU
//      register.
//      (b) Add the value to the register.
//      (c) Store the updated register value back into memory.
//    When threads run concurrently across multiple CPU cores, their
//    read-modify-write cycles
//    interleave. Thread B may read `shared_total` before Thread A writes
//    its updated value back,
//    causing Thread A's update to be overwritten ("lost update").
//    As a result, the final
//    accumulated value is nondeterministic and significantly lower
//    than the true expected sum.
//
// 2. Why the Fixes are Correct:
//    - Mutex (std::mutex / std::lock_guard):
//      Enforces mutual exclusion. Only one thread can enter the
//      critical section to read, modify, and write the shared
//      variable at any given moment.No interleaving can occur.
//
//    - Atomic (std::atomic<uint64_t>):
//      Utilizes hardware-level atomic instructions
//      so the read-modify-write cycle executes as an indivisible
//      atomic transaction.
//    - Thread-Local Accumulation / Reduction (Workbench Pattern):
//      Eliminates shared memory contention during the parallel loop
//      entirely by giving each thread its own private/local accumulator.
//      Once all parallel worker threads complete,
//      the local partials are combined in a single deterministic reduction.
//      This is both thread-safe and maximizes performance by eliminating
//      synchronization bottlenecks.
//

#include <iostream>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <iomanip>
#include <omp.h>

#include "workbench.h"
#include "workload.h"

using namespace std;

// High-resolution timer helper for the demo
static double get_time_ms() {
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(now.time_since_epoch()).count();
}

int main() {
    const int num_threads = 4;
    const uint64_t total_iterations = 2000000ULL; // 2 million iterations per thread
    const uint64_t total_work = total_iterations * num_threads;

    cout << "=================================================================" << endl;
    cout << "            RACE CONDITION DEMO & SYNCHRONIZATION BENCHMARK      " << endl;
    cout << "=================================================================" << endl;
    cout << "Threads:       " << num_threads << endl;
    cout << "Per Thread:    " << total_iterations << " increments" << endl;
    cout << "Total Work:    " << total_work << " operations" << endl;
    cout << "-----------------------------------------------------------------" << endl << endl;

    // -------------------------------------------------------------
    // 1. Sequential Reference (Ground Truth)
    // -------------------------------------------------------------
    cout << "[1] SEQUENTIAL EXECUTION (Reference Ground Truth)" << endl;
    double t0 = get_time_ms();
    uint64_t seq_total = 0;
    for (uint64_t i = 0; i < total_work; ++i) {
        seq_total += 1;
    }
    double seq_time = get_time_ms() - t0;
    cout << "    Expected Total: " << seq_total << endl;
    cout << "    Time Elapsed:   " << fixed << setprecision(3) << seq_time << " ms" << endl;
    cout << "    Status:         [PASS] (Exact Reference)" << endl << endl;

    // -------------------------------------------------------------
    // 2. Unsafe Multithreaded Execution (Data Race Demonstration)
    // -------------------------------------------------------------
    cout << "[2] UNSAFE MULTITHREADED (Data Race - No Synchronization)" << endl;
    volatile uint64_t unsafe_total = 0; // volatile to ensure reads/writes hit memory
    t0 = get_time_ms();
    {
        vector<thread> workers;
        workers.reserve(num_threads);
        for (int t = 0; t < num_threads; ++t) {
            workers.emplace_back([&unsafe_total, total_iterations]() {
                for (uint64_t i = 0; i < total_iterations; ++i) {
                    unsafe_total = unsafe_total + 1; // Unsynchronized read-modify-write!
                }
            });
        }
        for (auto& w : workers) {
            w.join();
        }
    }
    double unsafe_time = get_time_ms() - t0;
    int64_t lost_updates = static_cast<int64_t>(seq_total) - static_cast<int64_t>(unsafe_total);
    double loss_percent = (static_cast<double>(lost_updates) / seq_total) * 100.0;

    cout << "    Actual Total:   " << unsafe_total << endl;
    cout << "    Expected Total: " << seq_total << endl;
    cout << "    Lost Updates:   " << lost_updates << " (" << setprecision(2) << loss_percent << "% data corruption)" << endl;
    cout << "    Time Elapsed:   " << setprecision(3) << unsafe_time << " ms" << endl;
    if (unsafe_total != seq_total) {
        cout << "    Status:         [FAIL - RACE CONDITION CONFIRMED]" << endl;
    } else {
        cout << "    Status:         [WARNING - Race occurred but by chance equal (rare)]" << endl;
    }
    cout << endl;

    // -------------------------------------------------------------
    // 3. Fix 1: Mutex Synchronization (std::mutex)
    // -------------------------------------------------------------
    cout << "[3] FIX 1: MUTEX SYNCHRONIZATION (std::mutex)" << endl;
    uint64_t mutex_total = 0;
    std::mutex mtx;
    t0 = get_time_ms();
    {
        vector<thread> workers;
        workers.reserve(num_threads);
        for (int t = 0; t < num_threads; ++t) {
            workers.emplace_back([&mutex_total, &mtx, total_iterations]() {
                for (uint64_t i = 0; i < total_iterations; ++i) {
                    lock_guard<mutex> lock(mtx);
                    mutex_total += 1;
                }
            });
        }
        for (auto& w : workers) {
            w.join();
        }
    }
    double mutex_time = get_time_ms() - t0;
    cout << "    Actual Total:   " << mutex_total << endl;
    cout << "    Expected Total: " << seq_total << endl;
    cout << "    Time Elapsed:   " << setprecision(3) << mutex_time << " ms" << endl;
    cout << "    Status:         " << (mutex_total == seq_total ? "[PASS - Correct]" : "[FAIL]") << endl;
    cout << "    Note:           Correctness guaranteed via mutual exclusion, but lock contention adds overhead." << endl;
    cout << endl;

    // -------------------------------------------------------------
    // 4. Fix 2: Atomic Operations (std::atomic)
    // -------------------------------------------------------------
    cout << "[4] FIX 2: ATOMIC OPERATIONS (std::atomic<uint64_t>)" << endl;
    std::atomic<uint64_t> atomic_total(0);
    t0 = get_time_ms();
    {
        vector<thread> workers;
        workers.reserve(num_threads);
        for (int t = 0; t < num_threads; ++t) {
            workers.emplace_back([&atomic_total, total_iterations]() {
                for (uint64_t i = 0; i < total_iterations; ++i) {
                    atomic_total.fetch_add(1, std::memory_order_relaxed);
                }
            });
        }
        for (auto& w : workers) {
            w.join();
        }
    }
    double atomic_time = get_time_ms() - t0;
    cout << "    Actual Total:   " << atomic_total.load() << endl;
    cout << "    Expected Total: " << seq_total << endl;
    cout << "    Time Elapsed:   " << setprecision(3) << atomic_time << " ms" << endl;
    cout << "    Status:         " << (atomic_total == seq_total ? "[PASS - Correct]" : "[FAIL]") << endl;
    cout << "    Note:           Hardware-level atomic fetch_add ensures indivisible updates." << endl;
    cout << endl;

    // -------------------------------------------------------------
    // 5. Fix 3: Thread-Local Reduction (Workbench Best Practice)
    // -------------------------------------------------------------
    cout << "[5] FIX 3: THREAD-LOCAL ACCUMULATION & REDUCTION (Workbench Model)" << endl;
    uint64_t reduction_total = 0;
    t0 = get_time_ms();
    {
        vector<uint64_t> partial_sums(num_threads, 0ULL);
        vector<thread> workers;
        workers.reserve(num_threads);
        for (int t = 0; t < num_threads; ++t) {
            workers.emplace_back([&partial_sums, t, total_iterations]() {
                uint64_t local_sum = 0;
                for (uint64_t i = 0; i < total_iterations; ++i) {
                    local_sum += 1;
                }
                partial_sums[t] = local_sum;
            });
        }
        for (auto& w : workers) {
            w.join();
        }
        for (int t = 0; t < num_threads; ++t) {
            reduction_total += partial_sums[t];
        }
    }
    double reduction_time = get_time_ms() - t0;
    cout << "    Actual Total:   " << reduction_total << endl;
    cout << "    Expected Total: " << seq_total << endl;
    cout << "    Time Elapsed:   " << setprecision(3) << reduction_time << " ms" << endl;
    cout << "    Status:         " << (reduction_total == seq_total ? "[PASS - Correct]" : "[FAIL]") << endl;
    cout << "    Note:           Zero shared memory writes during loop; optimal parallel scaling." << endl;
    cout << endl;

    // -------------------------------------------------------------
    // 6. OpenMP Demo: Unsafe vs. Reduction Clause
    // -------------------------------------------------------------
    cout << "[6] OPENMP COMPARISON: Unsafe vs. reduction(+:sum)" << endl;
    volatile uint64_t omp_unsafe_sum = 0;
    #pragma omp parallel num_threads(num_threads)
    {
        #pragma omp for
        for (uint64_t i = 0; i < total_work; ++i) {
            omp_unsafe_sum = omp_unsafe_sum + 1; // Unsafe shared write
        }
    }
    cout << "    OpenMP (Unsafe shared write): " << omp_unsafe_sum
         << (omp_unsafe_sum != seq_total ? " [FAIL - Data Race]" : " [PASS]") << endl;

    uint64_t omp_safe_sum = 0;
    #pragma omp parallel num_threads(num_threads) reduction(+:omp_safe_sum)
    {
        #pragma omp for
        for (uint64_t i = 0; i < total_work; ++i) {
            omp_safe_sum += 1; // Safe reduction
        }
    }
    cout << "    OpenMP (Safe reduction):      " << omp_safe_sum
         << (omp_safe_sum == seq_total ? " [PASS - Correct]" : " [FAIL]") << endl;

    cout << endl;
    cout << "=================================================================" << endl;
    cout << "SUMMARY OF FINDINGS:" << endl;
    cout << "  - Unsynchronized writes lose updates due to non-atomic R-M-W." << endl;
    cout << "  - Mutex and Atomic fixes restore correctness." << endl;
    cout << "  - Thread-Local partial reduction provides both correctness and" << endl;
    cout << "    peak performance without lock/atomic contention." << endl;
    cout << "=================================================================" << endl;

    return (unsafe_total != seq_total &&
            mutex_total == seq_total &&
            atomic_total == seq_total &&
            reduction_total == seq_total &&
            omp_safe_sum == seq_total) ? 0 : 1;
}
