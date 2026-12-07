//
// Created by Lawrence O'Connor on 11/28/26.
//

#include "trace.h"
#include "workbench.h"
#include <iostream>
#include <mpi.h>

using namespace std;

void TraceLog::log(const string& event) {
    lock_guard<mutex> lock(logMutex);
    events.push_back(event);
}

void TraceLog::print() {
    lock_guard<mutex> lock(logMutex);

    for (const auto& event : events) {
        cout << "TRACE: " << event << std::endl;
    }
}

WorkloadResult run_trace(const input& cfg, WorkloadData& data, int rank, int size) {
    TraceLog log;
    WorkloadResult result{};
    if (cfg.model == MODEL_OPENMP) {
        result = run_openmp(cfg, data, &log);
        log.print();
    }
    else if (cfg.model == MODEL_STD_THREAD) {
        result = run_std_thread(cfg, data, &log);
        log.print();
    }
    else if (cfg.model == MODEL_MPI) {
        result = run_mpi(cfg, data, rank, size, &log);
        for (int i = 0; i < size; i++) {
            if (rank == i) {
                log.print();
            }
            MPI_Barrier(MPI_COMM_WORLD);
        }
    }
    return result;
}