mkfifo /tmp/vis_replot.fifo
exec 3<>/tmp/vis_replot.fifo
./meta_ball_visualizer_x86_64.bin <&3
