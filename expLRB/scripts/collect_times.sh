#!/usr/bin/env bash
# Collect per-chunk wall-clock time of the hadronic-axis campaign from the two
# schedulers and write a tidy CSV consumed by plot_timing.C.
#
# Sources (times are recorded by the schedulers, not by expLRB itself):
#   HTCondor  -> condor_history  (RemoteWallClockTime, JobStatus==4 completed)
#   SLURM     -> sacct           (Elapsed of COMPLETED array tasks)
#
# The axis tags are "<base>__<preset>"; the tag is split into base/preset.
# NOTE: wall time is per 50000-event chunk and depends on THREADS; within one
# base all presets used the same thread count, so intra-base comparison is fair.
#
# Usage:
#   scripts/collect_times.sh [output/timing/chunk_times.csv]
#
# Env (needed only when this runs off-cluster; keeps hosts/credentials out of the repo):
#   CONDOR_SSH   ssh prefix for the HTCondor host, e.g. "ssh user@inter" (default: run condor_history locally)
#   SLURM_SSH    ssh prefix for the SLURM host,    e.g. "ssh slurm"       (default: run sacct locally)
set -euo pipefail

SELF_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$SELF_DIR/.." && pwd)"
OUT="${1:-$ROOT/output/timing/chunk_times.csv}"
mkdir -p "$(dirname "$OUT")"

run_condor() { if [[ -n "${CONDOR_SSH:-}" ]]; then $CONDOR_SSH "$1"; else bash -c "$1"; fi; }
run_slurm()  { if [[ -n "${SLURM_SSH:-}"  ]]; then $SLURM_SSH  "$1"; else bash -c "$1"; fi; }

emit() {  # <scheduler> <name> <cpus> <wall_seconds>
  local sched="$1" name="$2" cpus="$3" wall="$4"
  local tag="${name#expLRB_}"
  [[ "$tag" == *"__"* ]] || return 0
  local base="${tag%%__*}" preset="${tag##*__}"
  echo "$sched,$tag,$base,$preset,$cpus,$wall"
}

{
  echo "scheduler,scenario,base,preset,cpus,wall_s"

  # ---- HTCondor (monolayer variants): name, wall_seconds, request_cpus, status ----
  run_condor "condor_history -af JobBatchName RemoteWallClockTime RequestCpus JobStatus" \
    | awk -F' ' '$1 ~ /__/ && $4 == 4 {print $1" "$3" "$2}' \
    | while read -r name cpus wall; do emit htcondor "$name" "${cpus:-1}" "${wall%.*}"; done

  # ---- SLURM (suspension variants): JobName, Elapsed, AllocCPUS, State ----
  run_slurm "sacct -u \"\${USER:-\$(whoami)}\" -S \"\$(date -d '4 days ago' +%Y-%m-%dT%H:%M:%S)\" -X -n -o JobName%52,Elapsed,AllocCPUS,State" \
    | awk '$1 ~ /__/ && $4 == "COMPLETED" {print $1" "$3" "$2}' \
    | while read -r name cpus el; do
        d=0; rest="$el"
        if [[ "$el" == *-* ]]; then d="${el%%-*}"; rest="${el#*-}"; fi
        IFS=: read -r h m s <<< "$rest"
        sec=$(( 10#${d:-0}*86400 + 10#${h:-0}*3600 + 10#${m:-0}*60 + 10#${s:-0} ))
        emit slurm "$name" "${cpus:-1}" "$sec"
      done
} > "$OUT"

n=$(( $(wc -l < "$OUT") - 1 ))
echo "[collect_times] wrote $OUT ($n chunks)"
