#!/usr/bin/env bash
# 180 s on-CPU capture, then a separate 60 s off-CPU and round-trip capture.
# Run with: sudo bash capture.sh
# Starts the existing feedhandler container, and stops it again afterwards.
set -euo pipefail
[[ $EUID -eq 0 ]] || { echo "Run with sudo"; exit 1; }
cd "$(dirname "$(readlink -f "$0")")"
[[ ! -e oncpu_bpftrace.txt ]] || { echo "oncpu_bpftrace.txt already exists; not overwriting"; exit 1; }

FH=exchangesim-feedhandler-1
DB=exchangesim-db-1
WARMUP=20 ONCPU=180 OFFCPU=60
export BPFTRACE_MAX_MAP_KEYS=65536
started=0

cleanup() {
    if [[ $started -eq 1 ]]; then echo "Stopping the feedhandler container"; docker stop -t 20 "$FH" >/dev/null || true; fi
    sysctl kernel.perf_event_paranoid=4
    chown -R "${SUDO_UID:-0}:${SUDO_GID:-0}" .
}
trap cleanup EXIT

oncpu() { cat <<BT
profile:hz:999 /comm == "feedhandler_coi" || comm == "postgres"/ {
    @stacks[comm, pid, ustack(perf, 127), kstack(perf, 127)] = count();
}
profile:hz:999 /pid != 0/ { @all_cpu[comm] = count(); }
interval:s:$1 { exit(); }
BT
}
latency() { cat <<BT
uprobe:$2:PQexec { @q[tid] = str(arg1, 24); @t[tid] = nsecs; }
uretprobe:$2:PQexec /@t[tid]/ { printf("%s|%d\n", @q[tid], nsecs - @t[tid]); delete(@t, tid); delete(@q, tid); }
uprobe:$2:PQexecPrepared { @p[tid] = nsecs; }
uretprobe:$2:PQexecPrepared /@p[tid]/ { printf("INSERT|%d\n", nsecs - @p[tid]); delete(@p, tid); }
tracepoint:syscalls:sys_enter_fdatasync /comm == "postgres"/ { @f[tid] = nsecs; }
tracepoint:syscalls:sys_exit_fdatasync /@f[tid]/ { printf("fdatasync %d|%d\n", pid, nsecs - @f[tid]); delete(@f, tid); }
interval:s:$1 { exit(); }
BT
}
ticks() {  # pid, comm, user and system CPU ticks (10 ms each)
    for p in $(pgrep -x 'postgres|feedhandler_coi'); do
        awk -v w="$1" '{ gsub(/[()]/, ""); print w, $1, $2, $(NF-38), $(NF-37) }' "/proc/$p/stat" 2>/dev/null || true
    done
}
processes() { ps -eo pid,ppid,comm,args | grep -E ' (postgres|feedhandler_coi) ' | grep -v grep; }

echo "Checking the tracing tools"
oncpu 1 > .check.bt; bpftrace .check.bt >/dev/null
offcputime-bpfcc -f -d -p $$ 1 >/dev/null || echo "offcputime does not work here; continuing without the off-CPU stacks"
rm .check.bt

if [[ $(docker inspect -f '{{.State.Running}}' "$FH") != true ]]; then docker start "$FH" >/dev/null; started=1; fi
echo "Feedhandler running; warming up for $WARMUP s"
sleep "$WARMUP"
FHPID=$(docker inspect -f '{{.State.Pid}}' "$FH")
[[ $(cat "/proc/$FHPID/comm") == feedhandler_coi ]] || { echo "Feedhandler is not running"; docker logs --tail 5 "$FH"; exit 1; }
FHBIN=/proc/$FHPID/root/usr/local/bin/feedhandler_coinbase
# The feedhandler's Postgres backend is the only one serving a remote client on the market data database; health checks connect from 127.0.0.1
BACKEND=$(pgrep -f '^postgres: .* exchangesim_marketdata [0-9.]+\([0-9]+\)' | while read -r p; do grep -qa '127\.0\.0\.1(' /proc/$p/cmdline || echo "$p"; done | paste -sd, || true)
WALWRITER=$(pgrep -f '^postgres: walwriter')
[[ -n $BACKEND ]] || { echo "No feedhandler Postgres backend found"; exit 1; }
latency 1 "$FHBIN" > .check.bt; bpftrace .check.bt >/dev/null; rm .check.bt

{ echo "feedhandler=$FHPID backend=$BACKEND walwriter=$WALWRITER"; processes; } > processes.txt

echo "On-CPU capture: $ONCPU s"
ticks start > cpu_ticks.txt
echo "oncpu_start $(date +%s%N)" > windows.txt
oncpu "$ONCPU" > oncpu.bt
bpftrace oncpu.bt > oncpu_bpftrace.txt 2> oncpu_bpftrace.err
echo "oncpu_end $(date +%s%N)" >> windows.txt
ticks end >> cpu_ticks.txt

echo "Off-CPU and round-trip capture: $OFFCPU s"
latency "$OFFCPU" "$FHBIN" > latency.bt
echo "offcpu_start $(date +%s%N)" >> windows.txt
bpftrace latency.bt > latency.txt 2> latency.err & LAT=$!
offcputime-bpfcc -f -d -p "$FHPID,$BACKEND,$WALWRITER" "$OFFCPU" > offcpu.folded 2> offcpu.err || echo "offcputime failed; see offcpu.err"
wait $LAT || echo "latency trace failed; see latency.err"
echo "offcpu_end $(date +%s%N)" >> windows.txt

{ echo "after: feedhandler=$(docker inspect -f '{{.State.Pid}}' "$FH")"; processes; } >> processes.txt
docker logs --since 10m "$FH" > feedhandler.log 2>&1
echo "Capture finished"
