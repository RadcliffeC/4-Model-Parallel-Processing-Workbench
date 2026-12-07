//12/6/2026:
//run_std_thread written by Chandler, trace logging added by Larry
//moved from thread.h->thread.cpp by Sofia so the function body is compiled once

#include "thread.h"

WorkloadResult run_std_thread(const input& cfg, WorkloadData& data,TraceLog* log) {
    WorkloadResult result;

    result.value = 0.0;
    result.workers_used = 0;
    result.processed = 0;
    result.checksum = 0;

    const long long n = cfg.size;

    if (n <= 0 || cfg.threads <= 0) {
        throw std::invalid_argument("Invalid input");
    }

    const int numThreads = static_cast<int>(
        std::min(static_cast<long long>(cfg.threads), n)
    );

    if (cfg.workload == LOOP) {
        data.loop_out.resize(static_cast<size_t>(n));

        std::vector<u64> partial_checksums(numThreads, 0ULL);

        result.workers_used = parallel_for_ranges(
            cfg,
            [&](int tid, long long lo, long long hi) {
                partial_checksums[tid] += loop_range(
                    data.loop_out,
                    static_cast<u64>(lo),
                    static_cast<u64>(hi)
                );
            }
        ,log);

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

        result.workers_used = parallel_for_ranges(
            cfg,
            [&](int tid, long long lo, long long hi) {
                partial_sums[tid] += dot_range(
                    data.a,
                    data.b,
                    static_cast<u64>(lo),
                    static_cast<u64>(hi)
                );
            }
        ,log);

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

        result.workers_used = parallel_for_ranges(
            cfg,
            [&](int tid, long long lo, long long hi) {
                partial_counts[tid] += pi_range(
                    cfg.seed,
                    static_cast<u64>(lo),
                    static_cast<u64>(hi)
                );
            }
        ,log);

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
