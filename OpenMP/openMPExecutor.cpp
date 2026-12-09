//
// Created by Lawrence O'Connor on 11/8/26.
//

#include "workload.h"
#include "workbench.h"
#include <omp.h>
#include <iostream>
#include <algorithm>

using namespace std;

WorkloadResult run_openmp(const input &cfg, WorkloadData &data,TraceLog* log) {
    WorkloadResult result{};
    const u64 n = static_cast<u64>(cfg.size); //total workload size

    u64 checksum = 0; //LOOP checksum or PI count
    double dotSum = 0.0;
    int workers;

    if (cfg.schedule == CYCLIC) {

        //Assign chunks cyclically
        omp_set_schedule(omp_sched_static,1);
    }
    else if (cfg.schedule == DYNAMIC) {

        //Assign chunks as threads are available
        omp_set_schedule(omp_sched_dynamic,1);
    }

    //Create parallel region with cfg.threads amount of threads & combine each thread's results
    #pragma omp parallel num_threads(cfg.threads) reduction(+:checksum, dotSum)
    {
        int threadId = omp_get_thread_num();
        int threadCount = omp_get_num_threads(); //number of threads
        if (log!=nullptr) {
            log->log("CREATE thread " + to_string(threadId));
        }

        if (threadId == 0) {
            workers = threadCount;
        }
        if (cfg.schedule == STATIC) {
            u64 blockSize = n / threadCount; //base work units per thread
            u64 remainder = n % threadCount; //Remainder work units

            u64 start = threadId * blockSize + min<u64>(threadId, remainder);
            u64 end = start + blockSize;

            //Distribute remaining work to first threads
            if (threadId < remainder) {
                end++;
            }
            if (log!=nullptr&&start<end) {
                string trace = "ASSIGN thread " + to_string(threadId);
                trace += " range [" + to_string(start) + ", " + to_string(end
                    - 1) + "]";
                log->log(trace);
                log->log("START thread " + to_string(threadId));

            }

            if (cfg.workload == LOOP) {
                checksum += loop_range(data.loop_out, start, end);
            }
            else if (cfg.workload == DOT) {
                dotSum += dot_range(data.a,data.b, start, end);
            }
            else if (cfg.workload == PI) {
                checksum += pi_range(cfg.seed, start, end);
            }
            if (log!=nullptr&&start<end) {
                log->log("COMPLETE thread "+ to_string(threadId));
            }
        }

        //Cyclic and Dynamic branch
        else {
            u64 chunkSize = cfg.chunk; //work units per chunk
            u64 numChunks = (n+chunkSize-1)/chunkSize; //Total number of chunks

//Distribute chunks (using schedule set by omp_set_schedule())
#pragma omp for schedule(runtime)
            for (u64 i = 0; i < numChunks; i++) {

                u64 start = i*chunkSize;
                u64 end = start + chunkSize;

                //Prevent final chunk from exceeding workload size
                if (end>n) {
                    end = n;
                }
                if (log!=nullptr&&start<end) {
                    string trace = "ASSIGN thread " + to_string(threadId);
                    trace += " range [" + to_string(start) + ", " + to_string(end
                        - 1) + "]";
                    log->log(trace);
                    log->log("START thread " + to_string(threadId));

                }
                if (cfg.workload == LOOP) {
                    checksum += loop_range(data.loop_out, start, end);
                }
                else if (cfg.workload == DOT) {
                    dotSum += dot_range(data.a,data.b, start, end);
                }
                else if (cfg.workload == PI) {
                    checksum += pi_range(cfg.seed, start, end);
                }
                if (log!=nullptr&&start<end) {
                    log->log("COMPLETE thread "+ to_string(threadId));
                }
            }
        }
        if (log!=nullptr) {
            string trace = "PARTIAL thread " + to_string(threadId);
            if (cfg.workload == DOT) {
                trace+=" value " + to_string(dotSum);
            }
            else {
                trace+=" value " + to_string(checksum);
            }
            log->log(trace);
        }
    }

    //Store results to return
    result.processed = n;
    result.checksum = checksum;
    result.workers_used = workers;

    if (cfg.workload == DOT) {
        result.value = dotSum; //Store final dot
    }
    else if (cfg.workload == PI) {
        result.value = 4.0*static_cast<double>(checksum)/n; //Store estimated PI
    }

    if (log!=nullptr) {
        log->log("JOIN openmp complete");
        if (cfg.workload == DOT) {
            log->log("REDUCE final value " +to_string(dotSum));
        }
        else {
            log->log("REDUCE final value " + to_string(checksum));
        }
    }
    return result;
}
