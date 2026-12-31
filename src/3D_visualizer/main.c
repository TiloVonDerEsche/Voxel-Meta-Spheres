#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <ctype.h>

#define FREEGLUT_STATIC 1
#include <GL/glew.h>
#include <GL/freeglut.h>
#include <GL/glu.h>

// parse_line and trim
#include "helper_funcs.h"
#include "shaders_embedded.h"

//For new OpenGL version renderUI
#include <vector>
#include <string.h>


#include <limits.h>
// Atomic variable shared between background pipe_reader thread and OpenGL main thread
#include <atomic>
std::atomic<unsigned int> current_TID(0);
//reacts to Sentinel val UINT_MAX over stdin pipe
std::atomic<bool> replot_requested(false);

#include "cm/cm.h" //color_mapper
int compile_color_config(FILE* fp);
void map_color(Track* t);

#define SPEED 0.3f
#define SIDEBAR_WIDTH 270

typedef enum { CAM_FREECAM, CAM_ORBIT } CamMode;
CamMode currentCamMode = CAM_ORBIT;

//Camera variables
float camX = 0.0f, camY = 0.0f, camZ = 50.0f;
float camRoll = 0.0f, camPitch = 15.0f, camYaw = 0.0f;

//Specific Orbit mode variables
float orbitRadius = 50.0f;
float orbitAngle = 0.0f;     // Azimuth angle around the target in XY plane
float orbitPitch = 15.0f;    // Elevation angle above/below XY plane

// Smoothed target position for interpolation
float smoothTargetX = 0.0f, smoothTargetY = 0.0f, smoothTargetZ = 0.0f;
float targetX = 0.0f, targetY = 0.0f, targetZ = 0.0f;

int lastX = 0, lastY = 0;

int frameCount = 0;
float fps = 0.0f;
int previousTime = 0;
char fpsString[16] = "FPS: 0";

unsigned int rate_of_change = 1;
char rocString[32] = "Rate of Change: 1";

// Ambient Light Control Variable
float ambientIntensity = 0.2f;
char ambientString[32] = "Ambient Light Intensity: 0.2";

char TID_String[16] =    "T_ID: 0";
char camStrPos[32] =     "Pos: (0.0, 0.0, 0.0)";
char camStrTarget[32] =  "Target: (0.0, 0.0, 0.0)";
char camStrYaw[32] =     "Yaw: 0.0°";
char camStrPitch[32] =   "Pitch: 0.0°";
char camStrTYaw[32] =    "Target Yaw: 0.0°";
char camStrTPitch[32] =  "Target Pitch: 0.0°";
char camStrDir[32] =     "Direction: (0.0, 0.0, 0.0)";
char camStrDis[32] =     "Distance: 0.0";
char camStrForward[32] = "Forward: (0.0, 0.0, 0.0)";

//----ui button coords-----//
rect btn_cam_mode = {0};

int buttonDown = 0;
int keys[256] = {0};

//Set in read_file.inl
Config config = {0};

// Track data, Set in read_file.inl
Track* tracks = NULL;
unsigned int numTracks = 0;


#include "lookat.inl" // makeOrtho Matrix
#include "shaders.inl"
#include "2D_shaders.inl"

//TODO find SegFault, produced by using animation.sh for a few seconds
#include "pipe_reader.inl"
#include "read_file.inl"

static void logGLErrors(const char* tag) { //glDebug.inl
    GLenum e;
    while ((e = glGetError()) != GL_NO_ERROR) {
        fprintf(stderr, "[GLERR:%s] 0x%X\n", tag, e);
    }
}

#define VOXEL_MODE

//TODO Reimplement glorious CYLINDER_MODE
//NOTE Should we let CYLINDER_MODE remain on the old OPENGL Version
//for compatibility?
#if defined VOXEL_MODE
   #include "voxel_render.inl"
//   #include "voxel_shaders.inl"
// #include "voxel/display.inl"
#elif defined CYLINDER_MODE
   #include "cylinder_render.inl"
// #include "cylinder/shaders.inl"
// #include "cylinder/display.inl"
#else
   printf("Both VOXEL_ and CYLINDER_MODE are deactivated!\n\
   Use f.e.: #define CYLINDER_MODE");
#endif

#include "ui_sidebar.inl"
#include "display.inl"
#include "cleanup.inl"

void plot_track_list() {
  cleanup_plot_resources(); //clean previous plot
  read_track_list(config.tracks_to_plot);

  // Initialize Shaders and GPU Instanced Buffers
  initShaders();

  
  #if defined CYLINDER_MODE
    initInstancedBuffers();
  #endif

  // Compile compute shader once & build initial voxel metaball VBO on GPU
  float testVoxelSize = 0.1f;
  float testMergeThreshold = 0.1f;
  initVoxelMetaballGPU(
      tracks,
      numTracks,
      testVoxelSize,
      testMergeThreshold,
      computeShaderSource // your #version 430 core compute shader string
  );
}

#include "mouse.inl"
#include "keyboard.inl"

//---------------------------------

int main(int argc, char** argv) {
    read_config("plot.cconf", &config);

    //glut init routine
    glutInit(&argc, argv);

    //OpenGL version
    glutInitContextVersion(4, 3);
    glutInitContextProfile(GLUT_CORE_PROFILE);
    //glut Window config
    glutSetOption(
        GLUT_ACTION_ON_WINDOW_CLOSE,
        GLUT_ACTION_EXIT);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(800, 600);
    glutCreateWindow("3D Track Visualizer - Instanced");
    //------

    //glew init routine
    GLenum err = glewInit();
    if (err != GLEW_OK) {
        fprintf(stderr,"[3D_Vis] Error: GLEW initialization failed: %s\n",
		glewGetErrorString(err));
        return 1;
    } else {
      printf("[3D_Vis] Glew initialized sucessfully!\n");
    }

    const GLubyte* version = glGetString(GL_VERSION);
    printf("OpenGL Version: %s\n", version);
    //------

    initUIResources();

    glDisable(GL_CULL_FACE); // TODO Remove
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    //register callbacks
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutEntryFunc(mouseEntry);
    glutMouseFunc(mouse);
    glutMouseWheelFunc(mouseWheel);
    glutMotionFunc(motion);
    glutKeyboardFunc(keyDown);
    glutKeyboardUpFunc(keyUp);
    glutSpecialFunc(specialKeyDown);
    glutSpecialUpFunc(specialKeyUp);
    glutTimerFunc(0, handle_keyboard, 0);
    glutCloseFunc(close_window_callback);

    //Start the background thread to listen to the Dashboard via stdin pipe
    start_pipe_listener_thread();

    plot_track_list();
    //Init target
    if (numTracks > 0) {
    targetX = tracks[0].start_x;
    targetY = tracks[0].start_y;
    targetZ = tracks[0].start_z; }

    printf("[3D_Vis] Entering GLUT main loop...\n");
    glutMainLoop();

    return 0;
}
