#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 4 ]]; then
    echo "Usage: $0 OSM_XML NEW_RESULTS_DIRECTORY SXML_BASEX_COMPARE BASEX_JAR" >&2
    exit 2
fi

suite=$(cd "$(dirname "$0")" && pwd)
input=$(realpath "$1")
driver=$(realpath "$3")
jar=$(realpath "$4")
mkdir "$2"
results=$(realpath "$2")

valgrind=${VALGRIND:-valgrind}
java=${JAVA:-java}
javac=${JAVAC:-javac}
cc=${CC:-cc}
jni=${JNI_INCLUDE_DIR:-${JAVA_HOME:+$JAVA_HOME/include}}
if [[ -z $jni ]]; then
    echo "Set JAVA_HOME to a JDK or set JNI_INCLUDE_DIR" >&2
    exit 2
fi

export SXML_BENCH_EVALUATIONS=${SXML_BENCH_EVALUATIONS:-1}
export SXML_BENCH_BASEX_WARMUP=${SXML_BENCH_BASEX_WARMUP:-3}
export SXML_BENCH_MAX_STEPS=${SXML_BENCH_MAX_STEPS:-18446744073709551615}
sxml_warmup=${SXML_BENCH_SXML_WARMUP:-$SXML_BENCH_BASEX_WARMUP}
basex_heap=${BASEX_HEAP:-6g}
phase=${OSM_BENCH_PHASE:-evaluate}
case "$phase" in
    load|prepare|evaluate|batch|batch-costs|all|verify) ;;
    *) echo "OSM_BENCH_PHASE must be load, prepare, evaluate, batch, batch-costs, all, or verify" >&2; exit 2 ;;
esac
workloads=(inventory highway-classes resolve-way-nodes)
if [[ -n ${OSM_BENCH_WORKLOAD:-} ]]; then
    case "$OSM_BENCH_WORKLOAD" in
        inventory|highway-classes|resolve-way-nodes) workloads=("$OSM_BENCH_WORKLOAD") ;;
        *) echo "Unknown OSM_BENCH_WORKLOAD" >&2; exit 2 ;;
    esac
fi
declare -a valgrind_headers=()
if [[ -n ${VALGRIND_INCLUDE_DIR:-} ]]; then
    valgrind_headers=(-I"$VALGRIND_INCLUDE_DIR")
fi
"$javac" -cp "$jar" -d "$results" "$suite/../basex/BaseXBench.java"
"$cc" -O3 -shared -fPIC -I"$jni" -I"$jni/linux" "${valgrind_headers[@]}" \
    "$suite/../basex/markers.c" -o "$results/libmarkers.so"

{
    printf 'input_bytes=%s\n' "$(wc -c < "$input")"
    sha256sum "$input" "$driver" "$jar"
    uname -sm
    if [[ $phase != verify ]]; then "$valgrind" --version; fi
    "$java" -version 2>&1
    printf 'evaluations=%s\nsxml_warmup=%s\nbasex_warmup=%s\nbasex_heap=%s\nsxml_max_steps=%s\n' \
        "$SXML_BENCH_EVALUATIONS" "$sxml_warmup" "$SXML_BENCH_BASEX_WARMUP" "$basex_heap" "$SXML_BENCH_MAX_STEPS"
} > "$results/metadata.txt"
printf 'phase\tworkload\tsxml_instructions\tbasex_instructions\n' > "$results/results.tsv"

count_instructions() {
    # Each measured region resets instrumentation. The footer sums the
    # region's records, even when the header's summary uses an earlier dump.
    awk '/^totals:/ {count=$2} END {if (count > 0) print count; else exit 1}' "$1"
}

basex_command=(
    "$java" -Duser.home="$results" -Djava.io.tmpdir="$results" -Xbatch -XX:+UseSerialGC
    -XX:ActiveProcessorCount=1 -Xmx"$basex_heap" -XX:+UnlockDiagnosticVMOptions -XX:-ImplicitNullChecks
    -XX:ErrorFile="$results/hs_err_pid%p.log" -XX:-CreateCoredumpOnCrash -cp "$results:$jar"
    BaseXBench
)

compare() {
    local phase=$1 name=$2 query="$suite/$2.xq" prefix="$results/$1-$2"
    printf 'Measuring %s %s\n' "$phase" "$name" >&2
    local -a sxml_prefix=() basex_prefix=()
    if [[ $phase != verify ]]; then
        local -a callgrind=("$valgrind" --tool=callgrind --collect-atstart=no --instr-atstart=no)
        sxml_prefix=("${callgrind[@]}" --callgrind-out-file="$prefix-sxml.cg")
        basex_prefix=("${callgrind[@]}" --callgrind-out-file="$prefix-basex.cg")
    fi
    local execution=$phase
    if [[ $phase == verify ]]; then execution=evaluate; fi
    SXML_BENCH_PHASE="$execution" "${sxml_prefix[@]}" \
        "$driver" "$query" "$input" "$sxml_warmup" > "$prefix-sxml.out" 2> "$prefix-sxml.log"
    SXML_BENCH_PHASE="$execution" "${basex_prefix[@]}" "${basex_command[@]}" \
        "$query" "$input" "$results/libmarkers.so" > "$prefix-basex.out" 2> "$prefix-basex.log"
    cmp "$prefix-sxml.out" "$prefix-basex.out"
    if [[ $phase == verify ]]; then
        printf '%s\t%s\t-\t-\n' "$phase" "$name" | tee -a "$results/results.tsv"
        return
    fi
    local sxml_count basex_count
    sxml_count=$(count_instructions "$prefix-sxml.cg")
    basex_count=$(count_instructions "$prefix-basex.cg")
    printf '%s\t%s\t%s\t%s\n' "$phase" "$name" "$sxml_count" "$basex_count" | tee -a "$results/results.tsv"
}

if [[ $phase == batch || $phase == batch-costs ]]; then
    for workload in "${workloads[@]}"; do
        printf '%s\t%s\n' "$suite/$workload.xq" "$results/$workload-sxml.out" >> "$results/sxml.queries"
        printf '%s\t%s\n' "$suite/$workload.xq" "$results/$workload-basex.out" >> "$results/basex.queries"
    done
    callgrind=("$valgrind" --tool=callgrind --collect-atstart=no --instr-atstart=no)
    printf 'Measuring %s in SXML\n' "$phase" >&2
    SXML_BENCH_PHASE="$phase" "${callgrind[@]}" --callgrind-out-file="$results/batch-sxml.cg" \
        "$driver" "$results/sxml.queries" "$input" "$sxml_warmup" 2> "$results/batch-sxml.log"
    printf 'Measuring %s in BaseX\n' "$phase" >&2
    SXML_BENCH_PHASE="$phase" "${callgrind[@]}" --callgrind-out-file="$results/batch-basex.cg" \
        "${basex_command[@]}" "$results/basex.queries" "$input" "$results/libmarkers.so" 2> "$results/batch-basex.log"
    part=1
    workload_phase=$phase
    if [[ $phase == batch-costs ]]; then
        sxml_count=$(count_instructions "$results/batch-sxml.cg.$part")
        basex_count=$(count_instructions "$results/batch-basex.cg.$part")
        printf 'load\tdocument\t%s\t%s\n' "$sxml_count" "$basex_count" | tee -a "$results/results.tsv"
        part=2
        workload_phase=prepare
    fi
    for workload in "${workloads[@]}"; do
        cmp "$results/$workload-sxml.out" "$results/$workload-basex.out"
        sxml_count=$(count_instructions "$results/batch-sxml.cg.$part")
        basex_count=$(count_instructions "$results/batch-basex.cg.$part")
        printf '%s\t%s\t%s\t%s\n' "$workload_phase" "$workload" "$sxml_count" "$basex_count" | tee -a "$results/results.tsv"
        part=$((part + 1))
    done
    exit 0
fi

if [[ $phase == load || $phase == all ]]; then compare load inventory; fi
if [[ $phase != load ]]; then
    for workload in "${workloads[@]}"; do
        case "$phase" in
            verify|prepare) compare "$phase" "$workload" ;;
            all) compare prepare "$workload"; compare evaluate "$workload" ;;
            evaluate) compare evaluate "$workload" ;;
        esac
    done
fi
