#include <iostream>
#include <mpi.h>
#include <algorithm>
#include <cmath>
#include <__math/logarithms.h>

#include "../Seq-Thread-OMP/input.h"
#include "../Seq-Thread-OMP/workload.h"
#include "../Seq-Thread-OMP/workbench.h"

using namespace std;

WorkloadResult run_mpi(const input& config, WorkloadData& data, int rank,
    int size, TraceLog* log) {

    if (log!=nullptr) {
        log->log("INIT rank " + to_string(rank));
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
            //calculate the local checksums in a range
            if (config.schedule == STATIC) {
                if (log!=nullptr && start < end) {
                    string trace = "ASSIGN rank " + to_string(rank);
                    trace += " range [" + to_string(start) + ", " + to_string(end) + "]";
                    log->log(trace);
                    log->log("START rank " + to_string(rank));
                }
                localChecksum = loop_range(data.loop_out, start, end);

                if (log!=nullptr && start < end) {
                    log->log("COMPLETE rank " + to_string(rank));
                }
            }
            //calcualte the local checksums using multiple chunks
            else if (config.schedule == CYCLIC) {
                count = 0;
                for (long long i = cyclicStart; i < config.size; i += stride) {
                    long long chunkEnd = min(i + config.chunk, config.size);

                    if (log!=nullptr && i < chunkEnd) {
                        string trace = "ASSIGN rank " + to_string(rank);
                        trace += " range [" + to_string(i) + ", " + to_string(chunkEnd) + "]";
                        log->log(trace);
                        log->log("START rank " + to_string(rank));
                    }

                    localChecksum += loop_range(data.loop_out, i, chunkEnd);
                    count += chunkEnd - i;

                    if (log!=nullptr && i < chunkEnd) {
                        log->log("COMPLETE rank " + to_string(rank));
                    }
                }
            }

            //calculate the overall total
            u64 globalChecksum = 0;
            if (log!=nullptr) {
                log->log("PARTIAL rank " + to_string(rank) + " value = " + to_string(localChecksum));
            }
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

                if (log!=nullptr && start < end) {
                    string trace = "ASSIGN rank " + to_string(rank);
                    trace += " range [" + to_string(start) + ", " + to_string(end) + "]";
                    log->log(trace);
                    log->log("START rank " + to_string(rank));
                }

                localSum = dot_range(data.a, data.b, start, end);
                globalSum = 0.0;

                if (log!=nullptr && start < end) {
                    log->log("COMPLETE rank " + to_string(rank));
                }
            }
            //calcualte local sum in chunks
            else if (config.schedule == CYCLIC) {
                count = 0;
                for (long long i = cyclicStart; i < config.size; i += stride) {
                    long long chunkEnd = min(i + config.chunk, config.size);

                    if (log!=nullptr && i < chunkEnd) {
                        string trace = "ASSIGN rank " + to_string(rank);
                        trace += " range [" + to_string(i) + ", " + to_string(chunkEnd) + "]";
                        log->log(trace);
                        log->log("START rank " + to_string(rank));
                    }

                    localSum += dot_range(data.a, data.b, i, chunkEnd);
                    count += chunkEnd - i;

                    if (log!=nullptr && i < chunkEnd) {
                        log->log("COMPLETE rank " + to_string(rank));
                    }
                }
            }

            if (log!=nullptr) {
                log->log("PARTIAL rank " + to_string(rank) + " value = " + to_string(localSum));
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

                if (log!=nullptr && start < end) {
                    string trace = "ASSIGN rank " + to_string(rank);
                    trace += " range [" + to_string(start) + ", " + to_string(end) + "]";
                    log->log(trace);
                    log->log("START rank " + to_string(rank));
                }

                localInside = pi_range(config.seed, start, end);
                globalInside = 0;

                if (log!=nullptr && start < end) {
                    log->log("COMPLETE rank " + to_string(rank));
                }
            }
            else if (config.schedule == CYCLIC) {
                count = 0;
                for (long long i = cyclicStart; i < config.size; i += stride) {
                    long long chunkEnd = min(i + config.chunk, config.size);

                    if (log!=nullptr && i < chunkEnd) {
                        string trace = "ASSIGN rank " + to_string(rank);
                        trace += " range [" + to_string(i) + ", " + to_string(chunkEnd) + "]";
                        log->log(trace);
                        log->log("START rank " + to_string(rank));
                    }

                    localInside += pi_range(config.seed, i, chunkEnd);
                    count += chunkEnd - i;

                    if (log!=nullptr && i < chunkEnd) {
                        log->log("COMPLETE rank " + to_string(rank));
                    }
                }
            }

            if (log!=nullptr) {
                log->log("PARTIAL rank " + to_string(rank) + " value = " + to_string(localInside));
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
            if (log!=nullptr) {
                log->log("START rank " + to_string(rank));
            }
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
            if (log!=nullptr) {
                log->log("COMPLETE rank " + to_string(rank));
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

                if (log!=nullptr) {
                    string trace = "ASSIGN rank " + to_string(rank);
                    trace+= " range [" + to_string(chunkStart) + ", " + to_string(chunkEnd) + "]";
                    log->log(trace);
                    log->log("START rank " + to_string(rank));
                }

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

                if (log!=nullptr) {
                    log->log("COMPLETE rank " + to_string(rank));
                }
            }
        }

        if (config.workload == LOOP) {
            u64 globalChecksum = 0;

            if (log!=nullptr) {
                log->log("PARTIAL rank " + to_string(rank) + " value = " + to_string(localChecksum));
            }
            MPI_Reduce(&localChecksum, &globalChecksum, 1,
                       MPI_UNSIGNED_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);

            if (rank == 0) {
                //output: info for global checksum
                result.checksum = globalChecksum;
            }
        }
        else if (config.workload == DOT) {
            double globalSum = 0.0;

            if (log!=nullptr) {
                log->log("PARTIAL rank " + to_string(rank) + " value = " + to_string(localSum));
            }
            MPI_Reduce(&localSum, &globalSum, 1,
                       MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);

            if (rank == 0) {
                //output: info for global sum
                result.value = globalSum;
            }
        }
        else if (config.workload == PI) {
            u64 globalInside = 0;

            if (log!=nullptr) {
                log->log("PARTIAL rank " + to_string(rank) + " value = " + to_string(localInside));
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

    if (log!=nullptr) {
        log->log("COLLECTIVE complete rank " + to_string(rank));
        if (rank == 0) {
            if (config.workload == DOT) {
                log->log("REDUCE final = " + to_string(result.value));
            }
            else {
                log->log("REDUCE final = " + to_string(result.checksum));
            }
        }
    }

    return result;
}