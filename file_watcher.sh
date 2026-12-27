echo "Running file_watcher.sh!"
echo "Listening to modifications of test.nc..."
echo "If modified, sending UINT32_MAX, to /tmp/vis_replot.fifo!"

set -eu

REPO_DIR="/home/tilo/work/metaballs"
TARGET="./test.nc"
CMD="./generate_track_list_x86_64.bin"

# Set VIS_PIPE to a FIFO path if you want file_watcher.sh to send the sentinel.
# Leave unset/empty while debugging only the interpreter step.
VIS_PIPE="/tmp/vis_replot.fifo"

send_replot_sentinel() {
  [ -n "$VIS_PIPE" ] || return 0
  # 4 bytes of 0xFF == UINT32_MAX (0xFFFFFFFF)
  printf "\xff\xff\xff\xff" > "$VIS_PIPE"
}

while inotifywait -q -e close_write,moved_to "$TARGET"; do
  (
    cd "$REPO_DIR"
    "$CMD"
  )
  send_replot_sentinel
done

