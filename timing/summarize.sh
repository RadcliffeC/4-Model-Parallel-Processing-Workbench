#!/bin/bash
# Turns a results.csv from run_timing.sh into readable tables:
#   1. speedup and efficiency for every run
#   2. every case where a parallel model was SLOWER than sequential
#   3. run-to-run variability
# usage:  timing/summarize.sh timing/results/<date>/results.csv > summary.txt
# Created by Zack Govin, 12/6/2026.

CSV=${1:?usage: timing/summarize.sh path/to/results.csv}

echo "SPEEDUP / EFFICIENCY  (speedup = sequential avg / model avg;"
echo "                       efficiency = speedup / active workers)"
awk -F, 'NR > 1 && $7 == "SEQUENTIAL" {
    printf "\n%s n=%s   (sequential baseline: %s ms avg)\n", $1, $2, $9
    printf "  %-8s %-7s %-11s %7s %10s %9s %10s\n", "schedule", "W", "model", "workers", "avg_ms", "speedup", "efficiency"
    next
}
NR > 1 {
    printf "  %-8s %-7s %-11s %7s %10s %9s %10s\n", $3, ($7 == "MPI" ? $6 : $5), $7, $8, $9, $12, $13
}' "$CSV"

echo
echo "SLOWER THAN SEQUENTIAL  (speedup < 1)"
awk -F, 'NR > 1 && $7 != "SEQUENTIAL" && $12 + 0 < 1 {
    printf "  %-4s n=%-9s %-8s W=%-2s %-11s speedup %s\n", $1, $2, $3, ($7 == "MPI" ? $6 : $5), $7, $12; found = 1
} END { if (!found) print "  (none)" }' "$CSV"

echo
echo "VARIABILITY  (worst / best time across the repetitions, largest first)"
awk -F, 'NR > 1 && $10 + 0 > 0 {
    printf "%.2f  %-4s n=%-9s %-8s W=%-2s %-11s best %s ms, worst %s ms\n", $11 / $10, $1, $2, $3, ($7 == "MPI" ? $6 : $5), $7, $10, $11
}' "$CSV" | sort -rn | head -10 | sed 's/^/  /'

echo
echo "RUNS WITHOUT VALID: YES"
awk -F, 'NR > 1 && $14 != "YES" { print "  " $0; found = 1 } END { if (!found) print "  (none)" }' "$CSV"
