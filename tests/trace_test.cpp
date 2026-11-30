//
// Created by Lawrence O'Connor on 11/8/26.
//

#include <iostream>

#include "workbench.h"
#include "workload.h"
#include "trace.h"

using namespace std;

int main() {
    //Test Config
    input cfg{};
    cfg.threads = 3;
    cfg.size = 10;
    cfg.chunk = 2;
    cfg.seed = 12345;
    cfg.repetitions = 1;

    //Test Data
    WorkloadData data{};


    for (auto schedule:{STATIC,CYCLIC,DYNAMIC}) {
        TraceLog log;
        cfg.workload = LOOP;
        cfg.schedule = schedule;

        //Run OpenMP workloads
        setup_workload(cfg, data);
        WorkloadResult loopResult = run_openmp(cfg, data,&log);
        cfg.workload = DOT;
        setup_workload(cfg, data);
        WorkloadResult dotResult = run_openmp(cfg, data,&log);
        cfg.workload = PI;
        setup_workload(cfg, data);
        WorkloadResult piResult = run_openmp(cfg, data,&log);

        //output
        cout << schedule_to_string(schedule) << "----------" << endl;
        log.print();
    }
    return 0;
}