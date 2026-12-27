#!/usr/bin/env bash

set -euo pipefail
fifo="/tmp/vis_replot.fifo"

cleanup() {
  trap - EXIT HUP INT TERM
  # Prevent TERM from killing this handler before children are signaled
  trap '' TERM
  kill 0 2>/dev/null || true
}

trap cleanup EXIT HUP INT TERM

[[ -p "$fifo" ]] || mkfifo "$fifo"
exec 3<>"$fifo"

./file_watcher.sh &
watcher_pid=$!
echo "Using $fifo as stdin pipe of 3D_vis!"
./meta_ball_visualizer_x86_64.bin <&3 || true

# Stop the watcher once the visualizer exits
kill "$watcher_pid" 2>/dev/null || true
wait "$watcher_pid" 2>/dev/null || true
