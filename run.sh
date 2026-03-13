#!/usr/bin/env bash
set -euo pipefail

LOG_FILE="${1:-access.log}"
THREADS="${2:-4}"

if [[ ! -f "$LOG_FILE" ]]; then
    echo "Error: log file not found: $LOG_FILE" >&2
    exit 1
fi

if ! [[ "$THREADS" =~ ^[0-9]+$ ]] || [[ "$THREADS" -lt 1 ]]; then
    echo "Error: threads must be a positive integer" >&2
    exit 1
fi

make release >/dev/null

echo "Running log analyzer"
echo "Log file : $LOG_FILE"
echo "Threads  : $THREADS"
echo ""

./log_analyzer "$LOG_FILE" "$THREADS"