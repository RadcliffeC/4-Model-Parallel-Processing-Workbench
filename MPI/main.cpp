#include <iostream>
#include <mpi.h>
#include <algorithm>
#include "../Seq-Thread-OMP/input.h"
#include "../Seq-Thread-OMP/workload.h"

using namespace std;

int main(int argc, char* argv[]) {
    int provided;

    //starts the MPI environment with thread support
    MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided);
    
    //checks that threads are supporting
    if (provided < MPI_THREAD_FUNNELED) {
        cerr << "Error: Insufficient MPI thread support." << endl;
        
        MPI_Abort(MPI_COMM_WORLD, 1);
    }
    
    int rank;
    int size;

    //gives each process an identity and determines how many exist
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    
    input config{};
    string err;
    
    bool parseCheck = false;

    if (rank == 0) {
        //reads what the user wants to compute
        parseCheck = parse_input(cin, config, err);
    }
    
    //tells every process whether the input was valid from rank0
    MPI_Bcast(&parseCheck, 1, MPI_CXX_BOOL, 0, MPI_COMM_WORLD);
    
    if (parseCheck == false) {
        if (rank == 0) {
            cerr << "Error: " << err << endl;
        }
        MPI_Finalize();
        return 1;
    }
    
    //broadcast input info from rank0 to all ranks
    MPI_Bcast(&config.chunk, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&config.seed, 1, MPI_UNSIGNED_LONG_LONG, 0, MPI_COMM_WORLD);
    MPI_Bcast(&config.repetitions, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&config.size, 1, MPI_LONG_LONG_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&config.threads, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&config.processes, 1, MPI_INT, 0, MPI_COMM_WORLD);
    
    //cast enums to int to broadcast info and cast back to enum
    int workload = static_cast<int>(config.workload);
    MPI_Bcast(&workload, 1, MPI_INT, 0, MPI_COMM_WORLD);
    config.workload = static_cast<WORKLOAD>(workload);
    
    int mode = static_cast<int>(config.mode);
    MPI_Bcast(&mode, 1, MPI_INT, 0, MPI_COMM_WORLD);
    config.mode = static_cast<MODE>(mode);
    
    int model = static_cast<int>(config.model);
    MPI_Bcast(&model, 1, MPI_INT, 0, MPI_COMM_WORLD);
    config.model = static_cast<MODEL>(model);
    
    int schedule = static_cast<int>(config.schedule);
    MPI_Bcast(&schedule, 1, MPI_INT, 0, MPI_COMM_WORLD);
    config.schedule = static_cast<SCHEDULE>(schedule);
    
    // reconstruct config strings from broadcasted enums
    config.workload_str = workload_to_string(config.workload);
    config.mode_str = mode_to_string(config.mode);
    config.model_str = model_to_string(config.model);
    config.schedule_str = schedule_to_string(config.schedule);
    
    //checks if processes created equals requested number
    bool validSize = validate_mpi_comm_size(config, size, err);
    if (!validSize) {
        if (rank == 0) {
            cerr << "Error: " << err << endl;
        }
        MPI_Finalize();
        return 1;
    }
    
    //static scheduling
    long long base;
    long long remainder;
    
    base = config.size / size;
    remainder = config.size % size;
    
    long long count = base + (rank < remainder ? 1:0);
    long long start = rank * base + min<long long>(rank, remainder);
    long long end = start + count;
    
    //cyclic scheduling
    long long cyclicStart = rank * config.chunk;
    long long stride = size * config.chunk;
    
    //dynamic scheduling
    const int REQUEST = 1;  // I need work
    const int WORK = 2;     // Here's some work
    const int STOP = 3;     // There's no more work
    
    //initialize the workload
    WorkloadData data;
    setup_workload(config, data);
    WorkloadResult result = {};
    
    //output info: workers used
    if (config.schedule == STATIC || config.schedule == CYCLIC) {
        result.workers_used = size;
    }
    else if (config.schedule == DYNAMIC) {
        result.workers_used = size - 1;
    }
    
    if (config.schedule != DYNAMIC) {
        //calculate loop
        u64 localChecksum = 0;
        if (config.workload == LOOP) {
            //calcualte the local checksums in a range
            if (config.schedule == STATIC) {
                localChecksum = loop_range(data.loop_out, start, end);
            }
            //calcualte the local checksums using multiple chunks
            else if (config.schedule == CYCLIC) {
                count = 0;
                for (long long i = cyclicStart; i < config.size; i += stride) {
                    long long chunkEnd = min(i + config.chunk, config.size);
                    localChecksum += loop_range(data.loop_out, i, chunkEnd);
                    count += chunkEnd - i;
                }
            }
            
            //calculate the overall total
            u64 globalChecksum = 0;
            MPI_Reduce(&localChecksum, &globalChecksum, 1,
                       MPI_UNSIGNED_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
            
            //print out total from rank 0 only
            if (rank == 0) {
                //output: info for global checksum
                result.checksum = globalChecksum;
            }
            
        } //calculate dot product
        else if (config.workload == DOT) {
            double localSum = 0.0;
            double globalSum = 0.0;
            //calculate local sum in range
            if (config.schedule == STATIC) {
                localSum = dot_range(data.a, data.b, start, end);
                globalSum = 0.0;
            }
            //calcualte local sum in chunks
            else if (config.schedule == CYCLIC) {
                count = 0;
                for (long long i = cyclicStart; i < config.size; i += stride) {
                    long long chunkEnd = min(i + config.chunk, config.size);
                    localSum += dot_range(data.a, data.b, i, chunkEnd);
                    count += chunkEnd - i;
                }
            }
            MPI_Reduce(&localSum, &globalSum, 1,
                       MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
            if (rank == 0) {
                //output: info for global sum
                result.value = globalSum;
            }
            
            
        } //calculate PI
        else if (config.workload == PI) {
            u64 localInside = 0;
            u64 globalInside = 0;
            if (config.schedule == STATIC) {
                localInside = pi_range(config.seed, start, end);
                globalInside = 0;
            }
            else if (config.schedule == CYCLIC) {
                count = 0;
                for (long long i = cyclicStart; i < config.size; i += stride) {
                    long long chunkEnd = min(i + config.chunk, config.size);
                    localInside += pi_range(config.seed, i, chunkEnd);
                    count += chunkEnd - i;
                }
            }
            MPI_Reduce(&localInside, &globalInside, 1,
                       MPI_UNSIGNED_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
            if (rank == 0) {
                double piEstimate = 4.0 * globalInside/config.size;
                //output: info for pi and global inside
                result.value = piEstimate;
                result.checksum = globalInside;
            }
        }
    } //dynamic scheduling
    else {
        u64 localChecksum = 0;
        double localSum = 0.0;
        u64 localInside = 0;
        count = 0;
        //manager does everything bc only one process requested
        if (size == 1){
            count = config.size;
            if (config.workload == LOOP) {
                localChecksum = loop_range(data.loop_out,
                                            0, config.size);
            }
            else if (config.workload == DOT) {
                localSum = dot_range(data.a, data.b, 0, config.size);
            }
            else if (config.workload == PI) {
                localInside = pi_range(config.seed, 0, config.size);
            }
            
        } //manager
        else if (rank == 0) {
            long long nextStart = 0;
            int activeWorkers = size - 1;
            
            while (activeWorkers > 0) {
                MPI_Status status;
                int request;
                
                MPI_Recv(&request, 1, MPI_INT, MPI_ANY_SOURCE, REQUEST,
                         MPI_COMM_WORLD, &status);
                int worker = status.MPI_SOURCE;
                
                //assign chunks to available workers
                if (nextStart < config.size) {
                    long long chunkEnd = min(nextStart+config.chunk, config.size);
                    long long bounds[] = {nextStart, chunkEnd};
                    MPI_Send(bounds, 2, MPI_LONG_LONG_INT, worker, WORK,
                        MPI_COMM_WORLD);
                    nextStart = chunkEnd;
                } //all chunks have been assigned
                else {
                    MPI_Send(nullptr, 0, MPI_LONG_LONG_INT, worker, STOP,
                            MPI_COMM_WORLD);
                    activeWorkers--;
                }
            }
        } //workers
        else {
            count = 0;
            while (true) {
                int request = 1;
                //request work from manager
                MPI_Send(&request, 1, MPI_INT, 0, REQUEST, MPI_COMM_WORLD);
                
                long long bounds[2];
                MPI_Status status;
                
                //checks if there isn't any more work
                MPI_Recv(bounds, 2, MPI_LONG_LONG_INT, 0, MPI_ANY_TAG,
                         MPI_COMM_WORLD, &status);
                if (status.MPI_TAG == STOP) {
                    break;
                }
                
                long long chunkStart = bounds[0];
                long long chunkEnd = bounds[1];

                //perform computations with dynamic starts/ends
                if (config.workload == LOOP) {
                    localChecksum += loop_range(data.loop_out,
                                            chunkStart, chunkEnd);
                }
                else if (config.workload == DOT) {
                    localSum += dot_range(data.a, data.b, chunkStart,
                                            chunkEnd);
                }
                else if (config.workload == PI) {
                    localInside += pi_range(config.seed, chunkStart,
                                            chunkEnd);
                }
                
                count += chunkEnd - chunkStart;
            }
        }
        
        if (config.workload == LOOP) {
            u64 globalChecksum = 0;
            MPI_Reduce(&localChecksum, &globalChecksum, 1,
                       MPI_UNSIGNED_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
            if (rank == 0) {
                //output: info for global checksum
                result.checksum = globalChecksum;
            }
        }
        else if (config.workload == DOT) {
            double globalSum = 0.0;
            MPI_Reduce(&localSum, &globalSum, 1,
                       MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
            if (rank == 0) {
                //output: info for global sum
                result.value = globalSum;
            }
        }
        else if (config.workload == PI) {
            u64 globalInside = 0;
            MPI_Reduce(&localInside, &globalInside, 1,
                       MPI_UNSIGNED_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
            if (rank == 0) {
                double piEstimate = 4.0 * globalInside/config.size;
                //output: info for pi and global inside
                result.value = piEstimate;
                result.checksum = globalInside;
            }
        }
    }
    
    long long globalProcessed = 0;
    MPI_Reduce(&count, &globalProcessed, 1, MPI_LONG_LONG_INT,
               MPI_SUM, 0, MPI_COMM_WORLD);
    
    if (rank == 0) {
        //outut: info for global processed
        result.processed = globalProcessed;
        if (globalProcessed != config.size) {
            cerr << "Error: Processed count mismatch." << endl;
        }
    }
    
    //shuts down the MPI environment
    MPI_Finalize();
    
    return 0;
}
