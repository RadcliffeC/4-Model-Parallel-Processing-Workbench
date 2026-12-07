//
// Created by Chandler Radcliffe on 11/9/26.
//

#ifndef INC_4_MODEL_PARALLEL_PROCESSING_WORKBENCH_THREAD_H
#define INC_4_MODEL_PARALLEL_PROCESSING_WORKBENCH_THREAD_H
#include "input.h"
#include "workload.h"

#include <thread>
#include <atomic>
#include <stdexcept>
#include <algorithm>
#include <vector>

template<class Function>
int parallel_for_ranges(const input& cfg, Function function,TraceLog* log) {
    const long long n = cfg.size;

    // set number of threads
    const int numThreads = static_cast<int>(
        std::min(static_cast<long long>(cfg.threads), n)
    );


    // reserve space for threads
    std::vector<std::thread> workers;
    workers.reserve(numThreads);

    // set chunk size
    const long long chunk = std::max(1, cfg.chunk);
    std::atomic<long long> next_index(0);

    // emplace threads and log creation
    for (int tid = 0; tid < numThreads; tid++) {
        if (log!=nullptr) {
            log->log("CREATE thread " + to_string(tid));
        }
        workers.emplace_back([&, tid]() {

            // static:
                /*
                 * divides range to evenly allocate work to each thread
                 */
            if (cfg.schedule == STATIC) {
                const long long start = (static_cast<long long>(tid) * n) / numThreads;
                const long long end = (static_cast<long long>(tid + 1) * n) / numThreads;

                if (start < end) {
                    // log assignments
                    if (log!=nullptr) {
                        string trace = "ASSIGN thread "+to_string(tid);
                        trace+= " range [" + to_string(start) + ", " + to_string(end
                            - 1) + "]";
                        log->log(trace);
                        log->log("START thread "+to_string(tid));
                    }

                    // run the fucntion passed to the thread
                    //  - in thread.cpp, this is a lambda function
                    //      which calculates the checksum depending on workload
                    function(tid, start, end);

                    // log completion
                    if (log!=nullptr) {
                        log->log("COMPLETE thread "+to_string(tid));
                    }
                }
            } else if (cfg.schedule == CYCLIC) {

                // calculate the end of the range for this thread
                for (long long start = static_cast<long long>(tid) * chunk;
                     start < n;
                     start += static_cast<long long>(numThreads) * chunk) {
                    const long long end = std::min(start + chunk, n);

                    // log the range assigned to this thread
                    if (log!=nullptr) {
                        string trace = "ASSIGN thread "+to_string(tid);
                        trace+= " range [" + to_string(start) + ", " + to_string(end
                            - 1) + "]";
                        log->log(trace);
                        log->log("START thread "+to_string(tid));
                    }

                    // run lambda function passed from thread.cpp
                    //   - which calculates the checksum depending on workload
                    function(tid, start, end);

                    // log completion of thread
                    if (log!=nullptr) {
                        log->log("COMPLETE thread "+to_string(tid));
                    }

                }
            } else if (cfg.schedule == DYNAMIC) {
                // dynamically assign ranges to threads
                while (true) {
                    const long long start = next_index.fetch_add(
                        chunk,
                        std::memory_order_relaxed
                    );

                    if (start >= n) {
                        break;
                    }

                    const long long end = std::min(start + chunk, n);

                    // log the range assigned to this thread
                    if (log!=nullptr) {
                        string trace = "ASSIGN thread "+to_string(tid);
                        trace+= " range [" + to_string(start) + ", " + to_string(end
                            - 1) + "]";
                        log->log(trace);
                        log->log("START thread "+to_string(tid));
                    }

                    // run lambda function passed from thread.cpp
                    //   - which calculates the checksum depending on workload
                    function(tid, start, end);

                    // log completion
                    if (log!=nullptr) {
                        log->log("COMPLETE thread "+to_string(tid));
                    }
                }
            }
        });
    }

    int tid = 0;

    // join threads and log completion
    for (std::thread& worker : workers) {
        worker.join();
        if (log!=nullptr) {
            log->log("JOIN thread " + to_string(tid));
        }
        tid++;
    }

    return numThreads;
}

//declaration
WorkloadResult run_std_thread(const input& cfg, WorkloadData& data,TraceLog* log);


#endif // INC_4_MODEL_PARALLEL_PROCESSING_WORKBENCH_THREAD_H
