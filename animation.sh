#!/usr/bin/env bash
set -euo pipefail

cleanup() {
  trap - EXIT HUP INT TERM
  trap '' TERM
  kill 0 2>/dev/null || true
}


trap cleanup EXIT HUP INT TERM

./animation.bin &
./3d_vis_manual_pipe.sh &
wait
