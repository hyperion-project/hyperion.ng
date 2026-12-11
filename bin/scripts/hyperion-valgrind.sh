#!/usr/bin/env bash
# Run hyperiond under Valgrind memcheck and analyse leaks.
#
#   hyperion-valgrind.sh run     [-- hyperiond args]   run to completion, full leak check at exit
#   hyperion-valgrind.sh live    [-- hyperiond args]   same, but allows leak checks while running
#   hyperion-valgrind.sh check   [increased|changed|any]  ask the running process for a leak check (use 2nd terminal)
#   hyperion-valgrind.sh report  [logfile]             summarise a log, grouped by project code
#
# Environment: BIN (executable), OUTDIR (logs, default ./valgrind-logs), EXTRA_VG (more valgrind options)
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BIN="${BIN:-$ROOT/build/bin/hyperiond}"
OUTDIR="${OUTDIR:-$PWD/valgrind-logs}"
REPORT="$ROOT/bin/scripts/valgrind_report.py"
mode="${1:-run}"; shift || true
[[ "${1:-}" == "--" ]] && shift

# Qt's regexp JIT triggers false "uninitialised" reports under Valgrind.
export QT_ENABLE_REGEXP_JIT=0
export QT_LOGGING_CONF="${QT_LOGGING_CONF:-$ROOT/qtlogging.ini}"

vg_common=(
  --tool=memcheck
  --leak-check=full
  --show-leak-kinds=definite,indirect,possible
  --errors-for-leak-kinds=definite,possible
  --track-origins=yes          # slower; drop for faster runs
  --num-callers=40
  --keep-debuginfo=yes
  --child-silent-after-fork=yes
  --suppressions="$ROOT/bin/scripts/valgrind.supp"   # known library-global caches (ALSA)
)

latest_log() { ls -t "$OUTDIR"/valgrind.*.log 2>/dev/null | head -n1; }

case "$mode" in
  run|live)
    [[ -x "$BIN" ]] || { echo "Executable not found: $BIN" >&2; exit 1; }
    mkdir -p "$OUTDIR"
    log="$OUTDIR/valgrind.%p.log"
    extra=()
    [[ "$mode" == live ]] && extra+=(--vgdb=full)   # no --vgdb-error: never pauses on errors
    echo "Logging to $OUTDIR (stop hyperiond with Ctrl+C / SIGTERM for the exit leak check)"
    valgrind "${vg_common[@]}" "${extra[@]}" ${EXTRA_VG:-} --log-file="$log" "$BIN" "$@" || true
    f="$(latest_log)"
    [[ -n "$f" ]] && python3 "$REPORT" "$f" --out "$f.report.md" --all
    ;;
  check)
    kind="${1:-increased}"
    pid="$(pgrep -f 'memcheck-.*hyperiond' | head -n1 || true)"
    [[ -n "$pid" ]] || { echo "No Valgrind-ed hyperiond found (start with 'live')." >&2; exit 1; }
    # 'increased' = only leaks new since the last check; 'full' lists each record
    vgdb --pid="$pid" "leak_check full reachable $kind"
    echo "Output goes to the Valgrind log; run '$0 report' to summarise."
    ;;
  report)
    f="${1:-$(latest_log)}"
    [[ -n "$f" && -f "$f" ]] || { echo "No log found" >&2; exit 1; }
    python3 "$REPORT" "$f" --out "$f.report.md" --all
    ;;
  *)
    sed -n '2,10p' "$0"; exit 2 ;;
esac
