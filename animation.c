#include <stdio.h>
#include <unistd.h>

#define START 5
#define END 50
#define STEP 0.1

unsigned int condition(int progress, int direction) {
    if(direction==1) {
    return progress <= END;}
    else if (direction==-1) {
      return progress >= START;
    }
}

int main(void) {
    const char *path = "test.nc";
    const useconds_t delay_us = 50000; /* 0.x seconds between updates */
 
    int progress = START;
    int direction = 1;
    for (;;) {
        if(!condition(progress, direction)) {
	  direction *= -1;
        }
            double x_end = progress * STEP;

            FILE *fp = fopen(path, "w");
            if (!fp) {
                perror("fopen");
                return 1;
            }

            fprintf(fp,
                    "G00 X0\n"
                    "LASER_ON G01 X%.1f\n"
                    "LASER_OFF\n",
                    x_end);

            fflush(fp);
            fclose(fp);

            usleep(delay_us);
	    progress += direction;
    }
}
