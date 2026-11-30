#include <mpi.h>    //MPI_Init_thread, MPI_Bcast, MPI_Reduce, etc
#include <iostream> //cin, cout, cerr
#include <omp.h>    // brew install libomp for Mac, toolchain will need to be updated if on CLION
#include <thread>   //thread::hardware_concurrency to count cores
#include <string>
#include <vector>
#include <new>      //bad_alloc

#include "input.h"      //input struct and parse_input()
#include "workbench.h"  //shared structs and TODO functions
#include "output.h" //print_status() and print single report
#include "thread.h"

using namespace std;

//this executable can run all models, starts depending on MODE in input file:
//1. SEQUENTIAL, STD_THREAD, OPENMP, TRACE (thread/openmp)
//  ./workbench < test.txt
//2. MPI, TRACE with MODEL MPI
//  mpirun -np 4 ./workbench < test.txt
// -np 4 = 4 copies, must match PROCESSES  
//when there are many copies, only rank 0 reads input file and prints results
//every rank shuts MPI down before exiting


/*
 * description: checks if the selected mode runs on MPI processes
 * return: true for MODE MPI or TRACE with MODEL MPI, else false
 * precondition: cfg is parsed (rank 0) or broadcast (other ranks)
 * postcondition: no data changes
 */
static bool uses_mpi(const input& cfg){
    return cfg.mode == MODE_MPI || (cfg.mode == TRACE && cfg.model == MODEL_MPI);
}

/*
 * description: sends rank 0's cfg to every rank one field at a time, rebuilds strings
 * return: none
 * precondition: MPI is initialized, every rank calls this at the same point
 * postcondition: cfg on every rank matches rank 0's cfg
 */
static void broadcast_config(input& cfg){
    //copy enums into ints so they can be sent directly
    int workload = (int) cfg.workload;
    int mode = (int) cfg.mode;
    int model = (int) cfg.model;
    int schedule = (int) cfg.schedule;

    //format: MPI_Bcast(address, how many, type, sender rank, group)
    //if rank 0, sends value
    //else rank, recieves value into same variable
    MPI_Bcast(&workload, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&mode, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&model, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&cfg.size, 1, MPI_LONG_LONG, 0, MPI_COMM_WORLD);
    MPI_Bcast(&cfg.threads, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&cfg.processes, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&schedule, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&cfg.chunk, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&cfg.seed, 1, MPI_UNSIGNED_LONG_LONG, 0, MPI_COMM_WORLD);
    MPI_Bcast(&cfg.repetitions, 1, MPI_INT, 0, MPI_COMM_WORLD);

    //turn nums back into enums
    cfg.workload = (WORKLOAD) workload;
    cfg.mode = (MODE) mode;
    cfg.model = (MODEL) model;
    cfg.schedule = (SCHEDULE) schedule;

    cfg.workload_str = workload_to_string(cfg.workload);
    cfg.mode_str = mode_to_string(cfg.mode);
    cfg.model_str = model_to_string(cfg.model);
    cfg.schedule_str = schedule_to_string(cfg.schedule);
}

/*
 * description: checks if mode can run with num of processes started
 * return: true if mode can run, else false
 * precondition: valid cfg and broadcast to every rank
 * postcondition: cfg unchanged, err set only when false is returned
 */
static bool mode_supported(const input& cfg, int size, string& err){
    if(cfg.mode == COMPARE){
        err = "COMPARE mode is not implemented yet (ExperimentRunner comes in a later milestone).";
        return false;
    }
    if(!uses_mpi(cfg) && size != 1){
        err = "MODE " + cfg.mode_str + " runs as one process; launch it without mpirun (or with -np 1).";
        return false;
    }
    return true;
}

/*
 * description: runs workload once using model picked from MODE
 * return: run's result for MPI, only valid on rank 0
 * precondition: setup_workload has filled data
 * postcondition: cfg is unchanged, for LOOP data.loop_out holds new vals
 */
static WorkloadResult run_selected_model(const input& cfg, WorkloadData& data, int rank, int size){
    if(cfg.mode == STD_THREAD){
        return run_std_thread(cfg, data,nullptr);   //threads version
    }
    if(cfg.mode == OPENMP){
        return run_openmp(cfg, data,nullptr);       //openMP version
    }
    if(cfg.mode == MODE_MPI){
        return run_mpi(cfg, data, rank, size);  //MPI version (result only valid on rank 0)
    }
    return run_sequential(cfg, data);       //sequential (one thread) version
}
//clear LOOP array before each run
static void reset_outputs(const input& cfg, WorkloadData& data){
    if(cfg.workload == LOOP){
        for(size_t i = 0; i < data.loop_out.size(); i++){
            data.loop_out[i] = 0;
        }
    }
}

/*
 * description: prints warning if (requested threads || MPI processes > cores)
 * return: none
 * precondition: valid cfg, called on rank 0 only
 * postcondition: no data changes
 */
static void warning_msg(const input& cfg, int size){
    unsigned int cores = thread::hardware_concurrency();   //0 means unknown
    if(cores == 0){
        return;
    }
    bool uses_threads = cfg.mode == STD_THREAD || cfg.mode == OPENMP ||
        (cfg.mode == TRACE && cfg.model != MODEL_MPI);
    if(uses_threads && (unsigned int) cfg.threads > cores){
        cerr << "WARNING: THREADS " << cfg.threads << " is more than the "
             << cores << " hardware threads on this machine" << endl;
    }
    if(uses_mpi(cfg) && (unsigned int) size > cores){
        cerr << "WARNING: " << size << " MPI processes is more than the "
             << cores << " hardware threads on this machine" << endl;
    }
}

/*
 * description: reads, validates, and broadcasts input, then runs TRACE or timed repetitions, prints the report
 * return: 0= success, 1= invalid input, 2= unsupported mode
 * precondition: MPI initialized with at least MPI_THREAD_FUNNELED
 * postcondition: only rank 0 printed output, every rank returns so main can call MPI_Finalize
 */
static int run_workbench(int rank, int size){
    input config;   //settings read from input file
    string err;

    //1. read/check input, rank 0 reads stdin
    int input_valid = 0;
    if(rank == 0){
        if(parse_input(cin, config, err)){
            input_valid = 1;   //input is good
        }else{
            input_valid = 0;   //input is bad, print why
            print_status("INVALID_INPUT");
            cerr << "Reason: " << err << endl;
        }
    }
    //rank 0 relays to every rank whether input is valid
    MPI_Bcast(&input_valid, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if(!input_valid){
        return 1;   //every rank stops together
    }

    //rank 0 sends config to every rank
    broadcast_config(config);

    //PROCESSES must match how many ranks mpirun started
    if(!validate_mpi_comm_size(config, size, err)){
        if(rank == 0){
            print_status("INVALID_INPUT");
            cerr << "Reason: " << err << endl;
        }
        return 1;
    }

    //2. check if mode can run
    if(!mode_supported(config, size, err)){
        if(rank == 0){
            print_status("UNSUPPORTED_MODE");
            cerr << "Reason: " << err << endl;
        }
        return 2;
    }
    //threads num > cores num, too many MPI ranks
    if(rank == 0){
        warning_msg(config, size);
    }

    //both not timed:
    //every rank builds its own copy of the input arrays
    //rank 0 also computes sequential answer to validate against
    WorkloadData data;          //arrays workload uses
    WorkloadResult reference;   //correct answer from sequential version
    int setup_ok = 1;
    try{
        //3. build arrays, every rank builds its own copy
        setup_workload(config, data);
        //4.compares against correct answer
        if(rank == 0){
            reference = run_sequential(config, data);
        }
    }catch(const bad_alloc&){
        setup_ok = 0;
    }
    //if any rank ran out of memory, all ranks stop to avoid waiting forever
    int all_setup_ok = 0;
    MPI_Allreduce(&setup_ok, &all_setup_ok, 1, MPI_INT, MPI_MIN, MPI_COMM_WORLD);
    if(!all_setup_ok){
        if(rank == 0){
            print_status("INVALID_INPUT");
            cerr << "Reason: not enough memory for SIZE " << config.size << endl;
        }
        return 1;
    }

    //not timed
    //5. TRACE runs once on a small input, validates, prints
    if(config.mode == TRACE){
        if(rank == 0){
            print_trace_header(config);
        }
        reset_outputs(config, data);
        WorkloadResult res = run_trace(config, data, rank, size);   //prints TRACE lines (rank 0 only for MPI)
        if(rank == 0){
            bool valid = validate_result(config, res, reference);
            print_trace_footer(config, res, valid);
        }
        return 0;
    }

    vector<double> times_ms;    //time of each repetition in milliseconds (rank 0 only)
    WorkloadResult last_result = reference;
    bool all_valid = true;

    //6. run model picked REPETITION times, each run timed
    for(int rep = 0; rep < config.repetitions; rep++){
        reset_outputs(config, data);    //clear old results (not timed)

        //all ranks start the clock at the same time
        if(uses_mpi(config)){
            MPI_Barrier(MPI_COMM_WORLD);    
        }
        double start_ms = timer_now_ms();
        WorkloadResult res = run_selected_model(config, data, rank, size);
        double end_ms = timer_now_ms();

        //job is only done when the slowest rank is done, so rank 0 keeps the MAX time
        double my_time = end_ms - start_ms;
        double job_time = my_time;
        if(uses_mpi(config)){
            MPI_Reduce(&my_time, &job_time, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
        }

        //only rank 0 has the combined result, so only rank 0 validates
        if(rank == 0){
            times_ms.push_back(job_time);
            if(!validate_result(config, res, reference)){
                all_valid = false;
                cerr << "Repetition " << (rep + 1) << " did not match the sequential reference." << endl;
            }
            last_result = res;
        }
    }

    //7. report avg best worst times
    if(rank == 0){
        TimingStats stats = summarize_times(times_ms);
        print_single_report(config, last_result, stats, all_valid);
    }
    return 0;
}

int main(int argc, char* argv[]) {
    //FUNNELED: threads/OpenMP may run in a rank, but only the main thread calls MPI
    int provided = 0;
    MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided);
    //finds which process it is and how many there are
    int rank = 0;   //this process's id (0 reads input/prints)
    int size = 1;   //how many processes mpirun started
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    int exit_code = 0;
    if(provided < MPI_THREAD_FUNNELED){
        //MPI library can't safely mix threads and MPI, so don't run anything
        if(rank == 0){
            print_status("UNSUPPORTED_MODE");
            cerr << "Reason: this MPI library does not support MPI_THREAD_FUNNELED." << endl;
        }
        exit_code = 2;
    }else{
        //success
        exit_code = run_workbench(rank, size);
    }

    //shut down MPI, every rank always reaches this line
    MPI_Finalize();
    return exit_code;
}