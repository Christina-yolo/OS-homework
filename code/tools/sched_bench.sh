#!/bin/sh
#lab6 challenge1 2510725
# Automated scheduler benchmark: build/run schedbench under every scheduler,
# collect the kernel's real scheduling statistics, and write a CSV summary.

set -e

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

ALGS="${ALGS:-FIFO SJF SRTF PRIORITY HRRN MLFQ RR STRIDE}"
CSV="${CSV:-tools/sched_results.csv}"
LOGDIR="${LOGDIR:-tools/sched_logs}"
TIMEOUT="${TIMEOUT:-120}"

mkdir -p "$LOGDIR"
mkdir -p "$(dirname "$CSV")"

# make sure the toolchain from ~/.bashrc is visible when called non-interactively
if [ -d /mnt/d/OS/RISC-V/riscv64-unknown-elf-toolchain-10.2.0-2020.12.8-x86_64-linux-ubuntu14/bin ]; then
    PATH=/mnt/d/OS/RISC-V/riscv64-unknown-elf-toolchain-10.2.0-2020.12.8-x86_64-linux-ubuntu14/bin:$PATH
    export PATH
fi

echo "algorithm,scenario,completed,total_ticks,busy_ticks,avg_wait_ticks,avg_turnaround_ticks,avg_response_ticks,cpu_utilization_pct,throughput_procs_per_sec,context_switches,context_switches_per_proc,avg_cpu_ticks,cpu_sum_ticks,cpu_sq_sum_ticks,jain_fairness,min_cpu_ticks,max_cpu_ticks,low_turnaround_ms" > "$CSV"

TMPCSV="$LOGDIR/.rows.csv"
rm -f "$TMPCSV"

for alg in $ALGS; do
    echo "=== building $alg ==="
    make clean > /dev/null 2>&1
    if ! make SCHED="$alg" build-schedbench > "$LOGDIR/build_$alg.log" 2>&1; then
        echo "build failed for $alg (see $LOGDIR/build_$alg.log)" >&2
        exit 1
    fi

    log="$LOGDIR/$alg.log"
    rm -f "$log"
    echo "=== running $alg ==="
    timeout "$TIMEOUT" qemu-system-riscv64 \
        -machine virt -nographic -bios default \
        -device loader,file=bin/ucore.img,addr=0x80200000 \
        -serial "file:$log" -monitor none -no-reboot > /dev/null 2>&1 || true

    case "$alg" in
        RR) class_name="RR_scheduler" ;;
        STRIDE) class_name="stride_scheduler" ;;
        *) class_name="$alg" ;;
    esac
    if ! grep -q "sched class: $class_name" "$log" 2>/dev/null; then
        echo "scheduler $alg was not selected (see $log)" >&2
        exit 1
    fi

    # Timer interrupt output ("100 ticks\n") may land in the middle of a user
    # cprintf line on the serial console; strip it before parsing statistics.
    clean="$LOGDIR/$alg.clean"
    sed 's/100 ticks//g' "$log" > "$clean"

    rows=$(grep -c '^RESULT scenario=' "$clean" || true)
    if [ "$rows" -ne 6 ]; then
        echo "expected 6 scenarios for $alg, got $rows (see $log)" >&2
        exit 1
    fi

    awk -v alg="$alg" '
    /^RESULT scenario=/ {
        delete v
        for (i = 2; i <= NF; i++) {
            split($i, kv, "=")
            v[kv[1]] = kv[2]
        }
        c = v["completed"] + 0
        t = v["total_ticks"] + 0
        b = v["busy_ticks"] + 0
        ctx = v["context_switches"] + 0
        ws = v["wait_sum"] + 0
        ts = v["turnaround_sum"] + 0
        rs = v["response_sum"] + 0
        cs = v["cpu_sum"] + 0
        csq = v["cpu_sq_sum"] + 0
        cmin = v["cpu_min"] + 0
        cmax = v["cpu_max"] + 0
        low = v["low_turnaround_ms"] + 0
        if (c > 0) {
            avg_wait = ws / c
            avg_turn = ts / c
            avg_resp = rs / c
            ctx_per = ctx / c
            avg_cpu = cs / c
            jain = (csq > 0) ? (cs * cs) / (c * csq) : 0
        } else {
            avg_wait = avg_turn = avg_resp = ctx_per = avg_cpu = jain = 0
        }
        util = (t > 0) ? (100.0 * b / t) : 0
        # one tick = 10 ms, so throughput = completed / (total_ticks * 0.01)
        tput = (t > 0) ? (100.0 * c / t) : 0
        printf "%s,%s,%d,%d,%d,%.3f,%.3f,%.3f,%.2f,%.3f,%d,%.3f,%.3f,%d,%d,%.4f,%d,%d,%d\n",
            alg, v["scenario"], c, t, b, avg_wait, avg_turn, avg_resp,
            util, tput, ctx, ctx_per, avg_cpu, cs, csq, jain, cmin, cmax, low
    }' "$clean" >> "$TMPCSV"
done

cat "$TMPCSV" >> "$CSV"
rm -f "$TMPCSV"
echo "CSV written to $CSV ($(($(wc -l < "$CSV") - 1)) rows)"
