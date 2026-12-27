mkfifo /tmp/vis_replot.fifo
exec 3<>/tmp/vis_replot.fifo
./file_watcher.sh &
echo "Using /tmp/vis_replot.fifo as stdin pipe, of 3D_vis!"
./meta_ball_visualizer_x86_64.bin <&3
