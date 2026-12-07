#!/bin/bash
# Runs every test written up in tests/TESTS.md and reports PASS / FAIL.
#   usage:  tests/run_tests.sh
# On a machine with fewer cores than the biggest -np, Open MPI needs:
#   MPIRUN_FLAGS=--oversubscribe tests/run_tests.sh
#
# TESTS.md is the only place expected results are written. For each test
# this script reads:
#   ### <name>.txt                  -> input file tests/inputs/<name>.txt
#   the command line                -> "mpirun -np N" means run with N ranks
#   - Expected: STATUS: X, ...      -> what to check, comma separated:
#       STATUS: X      exact          CHECKSUM: x    exact
#       WORKERS: x     exact          RESULT: x      within 1e-6 relative
#       VALID: YES     exact          4 rows         COMPARE table rows
#       trace lines    CREATE/INIT, ASSIGN and REDUCE trace lines exist
#
# Created by Zack Govin, 12/6/2026.

EXE=${1:-./build/4_Model_Parallel_Processing_Workbench}
DIR=$(cd "$(dirname "$0")" && pwd)
MPIRUN=${MPIRUN:-mpirun}
pass=0; fail=0

field() { echo "$1" | sed -n "s/^$2: *//p" | head -1 | xargs; }

run_test() {   # $1 = name, $2 = ranks (0 = no mpirun), $3 = expected line
    local name=$1 np=$2 expected=$3 out ok=1 why_fail="" item key want got

    if [[ "$np" == "0" ]]; then
        out=$("$EXE" < "$DIR/inputs/$name.txt" 2>/dev/null)
    else
        out=$($MPIRUN $MPIRUN_FLAGS -np "$np" "$EXE" < "$DIR/inputs/$name.txt" 2>/dev/null)
    fi

    IFS=',' read -ra items <<< "$expected"
    for item in "${items[@]}"; do
        [[ $ok == 0 ]] && break
        item=$(echo "$item" | sed 's/(.*)//' | xargs)      # drop "(...)" notes
        case "$item" in
            STATUS:*|CHECKSUM:*|WORKERS:*|VALID:*)
                key=${item%%:*}; want=$(echo "${item#*:}" | xargs); got=$(field "$out" "$key")
                [[ "$got" == "$want" ]] || { ok=0; why_fail="$key was '$got', expected $want"; } ;;
            RESULT:*)
                want=$(echo "${item#*:}" | xargs); got=$(field "$out" RESULT)
                awk -v a="$got" -v b="$want" 'BEGIN{d=a-b; if(d<0)d=-d; s=(b>1?b:1); exit !(a!="" && d<=1e-6*s)}' \
                    || { ok=0; why_fail="RESULT was '$got', expected about $want"; } ;;
            *rows)
                want=${item%% *}; got=$(echo "$out" | grep -cE '^(SEQUENTIAL|STD_THREAD|OPENMP|MPI) ')
                [[ "$got" == "$want" ]] || { ok=0; why_fail="COMPARE had $got rows, expected $want"; } ;;
            "trace lines"*)
                echo "$out" | grep -qiE '^trace:.*(CREATE|INIT)' && echo "$out" | grep -qiE '^trace:.*ASSIGN' \
                    && echo "$out" | grep -qiE '^trace:.*REDUCE' \
                    || { ok=0; why_fail="missing CREATE/INIT, ASSIGN or REDUCE trace lines"; } ;;
        esac
    done

    if [[ $ok == 1 ]]; then pass=$((pass+1)); echo "PASS  $name"
    else fail=$((fail+1)); echo "FAIL  $name  ($why_fail)"; fi
}

# Walk TESTS.md: collect name, ranks and expected line for each "### " test.
name=""; np=0
while IFS= read -r line; do
    if [[ "$line" =~ ^###\ +([A-Za-z0-9_]+)\.txt ]]; then
        name=${BASH_REMATCH[1]}; np=0
    elif [[ -n "$name" && "$line" =~ mpirun\ +-np\ +([0-9]+) ]]; then
        np=${BASH_REMATCH[1]}
    elif [[ -n "$name" && "$line" =~ ^-\ Expected:\ *(.*)$ ]]; then
        run_test "$name" "$np" "${BASH_REMATCH[1]}"
        name=""
    fi
done < "$DIR/TESTS.md"

echo "----"; echo "$pass passed, $fail failed"
[[ $fail == 0 ]]
