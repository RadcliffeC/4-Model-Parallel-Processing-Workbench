cmake_minimum_required(VERSION 3.12)
project(4_Model_Parallel_Processing_Workbench)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

if(APPLE)
    execute_process(COMMAND brew --prefix libomp
                    OUTPUT_VARIABLE LIBOMP_PREFIX
                    OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(LIBOMP_PREFIX)
        set(OpenMP_CXX_FLAGS "-Xpreprocessor -fopenmp -I${LIBOMP_PREFIX}/include")
        set(OpenMP_CXX_LIB_NAMES "omp")
        set(OpenMP_omp_LIBRARY "${LIBOMP_PREFIX}/lib/libomp.dylib")
    endif()
endif()

find_package(OpenMP REQUIRED)
find_package(Threads REQUIRED)
find_package(MPI REQUIRED)

include_directories(Seq-Thread-OMP OpenMP Utils MPI)

set(CORE_SOURCES
        Seq-Thread-OMP/input.cpp
        Seq-Thread-OMP/input.h
        Seq-Thread-OMP/output.cpp
        Seq-Thread-OMP/output.h
        Seq-Thread-OMP/workbench.h
        Seq-Thread-OMP/workload.cpp
        Seq-Thread-OMP/workload.h
        Seq-Thread-OMP/thread.cpp
        Seq-Thread-OMP/thread.h
        OpenMP/openMPExecutor.cpp
        MPI/mpiExecutor.cpp
        Utils/timer.cpp
        Utils/trace.cpp
        Utils/trace.h
)

add_executable(4_Model_Parallel_Processing_Workbench Seq-Thread-OMP/main.cpp ${CORE_SOURCES}
        Utils/trace.cpp
        Utils/trace.h)
target_link_libraries(4_Model_Parallel_Processing_Workbench PRIVATE OpenMP::OpenMP_CXX Threads::Threads MPI::MPI_CXX)
target_compile_options(4_Model_Parallel_Processing_Workbench PRIVATE -Wall -Wextra)

add_executable(openmp_test
        tests/openmp_test.cpp
        ${CORE_SOURCES}
)
target_link_libraries(openmp_test PRIVATE OpenMP::OpenMP_CXX MPI::MPI_CXX)

add_executable(trace_test
        tests/trace_test.cpp
        ${CORE_SOURCES}
)
target_link_libraries(trace_test PRIVATE OpenMP::OpenMP_CXX MPI::MPI_CXX)

add_executable(timer_test tests/timer_test.cpp ${CORE_SOURCES})
target_link_libraries(timer_test PRIVATE OpenMP::OpenMP_CXX Threads::Threads MPI::MPI_CXX)

add_executable(race_demo tests/race_demo.cpp ${CORE_SOURCES})
target_link_libraries(race_demo PRIVATE OpenMP::OpenMP_CXX Threads::Threads MPI::MPI_CXX)
