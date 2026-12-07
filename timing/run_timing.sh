#!/bin/bash
# Times every model over a grid of workloads, sizes, worker counts and
# schedules, and saves:
#   timing/results/<date>/machine.txt  compiler, MPI, CPU info
#   timing/results/<date>/raw.txt      every COMPARE table, as printed
#   timing/results/<date>/results.csv  one row per model per run
#
# usage:
#   timing/run_timing.sh
# Change the grid with environment variables, e.g.
#   SIZES="100000 1000000" WORKERS="2 4" timing/run_timing.sh
#
# Worker count W means THREADS W for std::thread / OpenMP and
# PROCESSES max(W, 2) for MPI.
# MPI DYNAMIC uses p - 1 workers.
#
# Created by Zack Govin, 12/6/2026.

EXE=${1:-./build/4_Model_Parallel_Processing_Workbench}
WORKLOADS=${WORKLOADS:-"LOOP DOT PI"}
SIZES=${SIZES:-"100000 1000000 10000000"}
WORKERS=${WORKERS:-"1 2 4 8"}
SCHEDULES=${SCHEDULES:-"STATIC CYCLIC DYNAMIC"}
CHUNK=${CHUNK:-1000}
REPS=${REPS:-5}
SEED=${SEED:-12345}
MPIRUN=${MPIRUN:-mpirun}

OUT="timing/results/$(date +%Y-%m-%d_%H%M)"
mkdir -p "$OUT"
CORES=$(nproc)

# ---- record the machine ----
{
    echo "date:      $(date)"
    echo "host:      $(hostname)"
    echo "cores:     $CORES (nproc)"
    echo "load:      $(uptime)"
    lscpu 2>/dev/null | grep -E "Model name|^CPU\(s\)|Thread\(s\) per core|Core\(s\) per socket|Socket\(s\)"
    echo; echo "compiler:"; g++ --version | head -1
    echo; echo "MPI:"; $MPIRUN --version 2>&1 | head -2
    echo; echo "grid: WORKLOADS=$WORKLOADS SIZES=$SIZES WORKERS=$WORKERS"
    echo "      SCHEDULES=$SCHEDULES CHUNK=$CHUNK REPS=$REPS SEED=$SEED"
    echo "method: each model timed in its own run (see run_timing.sh)"
} > "$OUT/machine.txt"

echo "workload,size,schedule,chunk,threads,processes,version,active_workers,avg_ms,best_ms,worst_ms,speedup,efficiency,valid" > "$OUT/results.csv"

field() { echo "$1" | sed -n "s/^$2: *//p" | head -1; }

make_input() {   # workload mode size threads processes schedule
    printf "WORKLOAD %s\nMODE %s\nSIZE %s\nTHREADS %s\nPROCESSES %s\nSCHEDULE %s\nCHUNK %s\nSEED %s\nREPETITIONS %s\n" \
        "$1" "$2" "$3" "$4" "$5" "$6" "$CHUNK" "$SEED" "$REPS"
}

# run one model, append one CSV row
run_one() {   # workload size schedule threads processes mode np
    local w=$1 n=$2 s=$3 t=$4 p=$5 mode=$6 np=$7 out
    if [[ "$np" == "0" ]]; then
        out=$(make_input "$w" "$mode" "$n" "$t" "$p" "$s" | "$EXE" 2>&1)
    else
        out=$(make_input "$w" "$mode" "$n" "$t" "$p" "$s" | $MPIRUN $MPIRUN_FLAGS -np "$np" "$EXE" 2>&1)
    fi
    { echo "===== $w n=$n $s threads=$t processes=$p $mode"; echo "$out"; echo; } >> "$OUT/raw.txt"

    local workers avg best worst valid
    workers=$(field "$out" WORKERS); avg=$(field "$out" AVG_TIME_MS)
    best=$(field "$out" BEST_TIME_MS); worst=$(field "$out" WORST_TIME_MS)
    valid=$(field "$out" VALID)
    if [[ -z "$avg" ]]; then
        echo "  !! $mode gave no timing (STATUS: $(field "$out" STATUS)) - see raw.txt"
        return
    fi
    [[ "$mode" == "SEQUENTIAL" ]] && SEQ_AVG=$avg
    awk -v w="$w" -v n="$n" -v s="$s" -v c="$CHUNK" -v t="$t" -v p="$p" -v m="$mode" \
        -v k="$workers" -v a="$avg" -v b="$best" -v x="$worst" -v seq="$SEQ_AVG" -v v="$valid" \
        'BEGIN { sp = (a > 0) ? seq / a : 0; ef = (k > 0) ? sp / k : 0;
                 printf "%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%.3f,%.3f,%s\n", w, n, s, c, t, p, m, k, a, b, x, sp, ef, v }' \
        >> "$OUT/results.csv"
}

for w in $WORKLOADS; do
  for n in $SIZES; do
    echo "run $w n=$n SEQUENTIAL (baseline)"
    SEQ_AVG=""
    run_one "$w" "$n" STATIC 1 1 SEQUENTIAL 0
    [[ -z "$SEQ_AVG" ]] && { echo "  no sequential baseline, skipping $w n=$n"; continue; }
    for W in $WORKERS; do
      if (( W > CORES )); then
          echo "skip $w n=$n W=$W: more workers than the $CORES cores (oversubscribed)"
          continue
      fi
      for s in $SCHEDULES; do
        echo "run $w n=$n W=$W $s"
        run_one "$w" "$n" "$s" "$W" 1 STD_THREAD 0
        run_one "$w" "$n" "$s" "$W" 1 OPENMP 0
        p=$W
        [[ "$s" == "DYNAMIC" && $p -lt 2 ]] && p=2     # manager + at least 1 worker
        if (( p <= CORES )); then
            run_one "$w" "$n" "$s" 1 "$p" MPI "$p"
        fi
      done
    done
  done
done

echo
echo "done: $OUT"
echo "  rows in results.csv: $(( $(wc -l < "$OUT/results.csv") - 1 ))"
bad=$(awk -F, 'NR>1 && $14 != "YES"' "$OUT/results.csv" | wc -l)
echo "  rows without VALID: YES: $bad"
