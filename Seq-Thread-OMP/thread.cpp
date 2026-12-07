//12/6/2026:
//run_std_thread written by Chandler, trace logging added by Larry
//moved from thread.h->thread.cpp by Sofia so the function body is compiled once

#include "thread.h"

/*
 * description: This function runs a workload using standard threads.
 * It takes an input configuration, workload data, and a trace log
 * as parameters. It returns a WorkloadResult object containing the
 * result of the workload execution.
 *
 * return: A WorkloadResult object containing the result of the
 * workload execution.
 *
 * precondition: The input configuration must have a valid size
 * and number of threads.
 *
 * postcondition: The workload execution is completed and the
 * result is stored in the WorkloadResult object.
 */

/*
 * Most of the work is done via the parallel_for_ranges function.
 *  - this function is responsible for executing the workload in parallel
 *    using standard threads.
 *
 *  - it is in the thread.h file
 */


WorkloadResult run_std_thread(const input& cfg, WorkloadData& data,TraceLog* log) {
    // WorkloadResult object for return
    WorkloadResult result;

    // Initialize result values
    result.value = 0.0;
    result.workers_used = 0;
    result.processed = 0;
    result.checksum = 0;

    const long long n = cfg.size;

    if (n <= 0 || cfg.threads <= 0) {
        throw std::invalid_argument("Invalid input");
    }

    // Calculate number of threads to use
    const int numThreads = static_cast<int>(
        std::min(static_cast<long long>(cfg.threads), n)
    );

    // Initialize workload data
    if (cfg.workload == LOOP) {
        // loop

        // resize loop_out vector
        data.loop_out.resize(static_cast<size_t>(n));

        std::vector<u64> partial_checksums(numThreads, 0ULL);

        // calculate checksum for loop workload
        result.workers_used = parallel_for_ranges(
            cfg,
            // lambda function with threadID, low, and high
            // calculates checksum for loop workload
            [&](int tid, long long lo, long long hi) {
                partial_checksums[tid] += loop_range(
                    data.loop_out,
                    static_cast<u64>(lo),
                    static_cast<u64>(hi)
                );
            }
        ,log);

        // combine partial checksums of loop workload
        for (int tid = 0; tid < numThreads; tid++) {
            if (log!=nullptr) {
                string trace = "PARTIAL thread "+to_string(tid);
                trace+= " value " + to_string(partial_checksums[tid]);
                log->log(trace);
            }
            result.checksum += partial_checksums[tid];
        }

        result.processed = static_cast<u64>(n);
    } else if (cfg.workload == DOT) {
        if (data.a.size() < static_cast<size_t>(n) ||
            data.b.size() < static_cast<size_t>(n)) {
            throw std::invalid_argument("Insufficient data for DOT workload");
        }

        std::vector<double> partial_sums(numThreads, 0.0);

        // calculate checksum for DOT workload
        result.workers_used = parallel_for_ranges(
            cfg,

            // lambda function to calculate partial sum for DOT workload
            [&](int tid, long long lo, long long hi) {
                partial_sums[tid] += dot_range(
                    data.a,
                    data.b,
                    static_cast<u64>(lo),
                    static_cast<u64>(hi)
                );
            }
        ,log);

        // combine partial checksums of DOT workload
        for (int tid = 0; tid < numThreads; tid++) {
            if (log!=nullptr) {
                string trace = "PARTIAL thread "+to_string(tid);
                trace+= " value " + to_string(partial_sums[tid]);
                log->log(trace);
            }
            result.value += partial_sums[tid];
        }

        result.processed = static_cast<u64>(n);
    } else if (cfg.workload == PI) {
        std::vector<u64> partial_counts(numThreads, 0ULL);

        // calculate checksum for Monte Carlo PI workload
        result.workers_used = parallel_for_ranges(
            cfg,

            // lambda function to calculate partial count for PI workload
            [&](int tid, long long lo, long long hi) {
                partial_counts[tid] += pi_range(
                    cfg.seed,
                    static_cast<u64>(lo),
                    static_cast<u64>(hi)
                );
            }
        ,log);

        // combine partial checksums of PI workload
        for (int tid = 0; tid < numThreads; tid++) {
            if (log!=nullptr) {
                string trace = "PARTIAL thread "+to_string(tid);
                trace+= " value " + to_string(partial_counts[tid]);
                log->log(trace);
            }
            result.checksum += partial_counts[tid];
        }

        result.processed = static_cast<u64>(n);
        result.value = 4.0 * static_cast<double>(result.checksum) /
                       static_cast<double>(n);
    } else {
        throw std::invalid_argument("Unknown workload");
    }

    if (log!=nullptr) {
        if (cfg.workload == DOT) {
            log->log("REDUCE final value "+ to_string(result.value));
        }
        else {
            log->log("REDUCE final value "+ to_string(result.checksum));
        }
    }
    return result;
}
