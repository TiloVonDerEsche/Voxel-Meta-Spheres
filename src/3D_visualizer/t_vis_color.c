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

#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#include <unistd.h> //read(), close()
#endif

#ifdef _WIN32
HANDLE hPipeReaderThread = NULL;
DWORD pipeReaderThreadId = 0;
#else
pthread_t pipeReaderThread;
#endif

#include <limits.h>
// Atomic variable shared between background pipe_reader thread and OpenGL main thread
#include <atomic>
std::atomic<unsigned int> current_TID(0);
std::atomic<bool> replot_requested(false); //Sentinel val UINT_MAX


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

// Track data
Track* tracks = NULL;
unsigned int numTracks = 0;

Config config = {0};

// OpenGL / Instancing Handles
GLuint cylinderVBO = 0;
GLuint cylinderNormalVBO = 0;
GLuint instanceVBO = 0;
GLuint shaderProgram = 0;
int cylinderVertexCount = 0;

static GLuint voxelVAO = 0;
static GLuint voxelVBO = 0;
static GLuint sphereSSBO = 0;
static GLuint atomicCounterBuf = 0;
static GLuint computeProgram = 0;
static GLuint voxelVertexCount = 0;
static GLuint maxVoxelVertices = 0;

// Instance data structure for GPU
typedef struct {
    float start[3];
    float end[3];
    float radii[2]; // hradius, vradius
    float color[3];
} TrackInstanceData;

typedef struct {
    float posRadius[4]; // x, y, z, radius
    float color[4];     // r, g, b, 0
} GPUSphere;

typedef struct {
    float pos[4];
    float normal[4];
    float color[4];
} GPUVoxelVertex;




/************************ GLSL Shaders ********************************/


//******************Vertex & Fragment Shaders**********************//
GLuint compileShader(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);

    GLint success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    const char* typeStr = (type == GL_VERTEX_SHADER) ? "VERTEX" : "FRAGMENT";
    if (!success) {
        char infoLog[512];
        glGetShaderInfoLog(shader, 512, NULL, infoLog);
        fprintf(stderr, "ERROR: %s shader compilation failed:\n%s\n", typeStr, infoLog);
    } else {
        printf("SUCCESS: %s shader compiled successfully.\n", typeStr);
    }
    return shader;
}


//************Compute Shader************//
GLuint compileComputeShader(const char* source) {
    if (!source || source[0] == '\0') {
        fprintf(stderr, "ERROR: Compute shader source is empty or NULL.\n");
        return 0;
    }

    GLuint cs = glCreateShader(GL_COMPUTE_SHADER);
    glShaderSource(cs, 1, &source, NULL);
    glCompileShader(cs);

    GLint ok = 0;
    glGetShaderiv(cs, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(cs, sizeof(log), NULL, log);
        fprintf(stderr, "ERROR: Compute shader compilation failed:\n%s\n", log);
        glDeleteShader(cs);
        return 0;
    }

    GLuint prog = glCreateProgram();
    glAttachShader(prog, cs);
    printf("DEBUG: Compute shader attached to program ID %u.\n", prog);

    glLinkProgram(prog);
    GLint linked = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[1024];
        glGetProgramInfoLog(prog, sizeof(log), NULL, log);
        fprintf(stderr, "ERROR: Compute shader program linking failed (Program ID %u):\n%s\n", prog, log);
        glDetachShader(prog, cs);
        glDeleteShader(cs);
        glDeleteProgram(prog);
        return 0;
    }

    printf("SUCCESS: Compute shader compiled and linked (Program ID: %u).\n", prog);
    glDetachShader(prog, cs);
    glDeleteShader(cs);
    return prog;
}

void initShaders() {
    GLuint vs = compileShader(GL_VERTEX_SHADER, vertexShaderSource);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragmentShaderSource);

    shaderProgram = glCreateProgram();

    glAttachShader(shaderProgram, vs);
    printf("DEBUG: Vertex shader attached to program ID %u.\n", shaderProgram);

    glAttachShader(shaderProgram, fs);
    printf("DEBUG: Fragment shader attached to program ID %u.\n", shaderProgram);

    glLinkProgram(shaderProgram);

    GLint success;
    glGetProgramiv(shaderProgram, GL_LINK_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetProgramInfoLog(shaderProgram, 512, NULL, infoLog);
        fprintf(stderr, "ERROR: Shader program linking failed:\n%s\n", infoLog);
    } else {
        printf("SUCCESS: Shader program linked successfully (Program ID: %u).\n", shaderProgram);
    }

    glDeleteShader(vs);
    glDeleteShader(fs);
}
//********************2D Shader for Sidebar*******************//
static GLuint uiRectProgram = 0;
static GLuint uiRectVAO = 0;
static GLuint uiRectVBO = 0;

static GLuint uiTextProgram = 0;
static GLuint uiTextVAO = 0;
static GLuint uiTextVBO = 0;
static GLuint uiFontTex = 0;
static const size_t UI_MAX_TEXT_VERTS = 4096 * 6; // up to 4096 glyphs

static const char* uiRectVS = R"GLSL(
#version 430 core
layout(location = 0) in vec2 aPos; // pixel coords (top-left origin)
uniform mat4 uOrtho;
void main() {
    gl_Position = uOrtho * vec4(aPos, 0.0, 1.0);
}
)GLSL";

static const char* uiRectFS = R"GLSL(
#version 430 core
uniform vec4 uColor;
out vec4 fragColor;
void main() {
    fragColor = uColor;
}
)GLSL";

static const char* uiTextVS = R"GLSL(
#version 430 core
layout(location = 0) in vec2 aPos; // pixel coords
layout(location = 1) in vec2 aUV;  // [0..1] atlas coords
uniform mat4 uOrtho;
out vec2 vUV;
void main() {
    vUV = aUV;
    gl_Position = uOrtho * vec4(aPos, 0.0, 1.0);
}
)GLSL";

static const char* uiTextFS = R"GLSL(
#version 430 core
in vec2 vUV;
uniform sampler2D uFontAtlas;
uniform vec4 uColor;
out vec4 fragColor;
void main() {
    float alpha = texture(uFontAtlas, vUV).r;
    if (alpha < 0.05) discard;
    fragColor = vec4(uColor.rgb, uColor.a * alpha);
}
)GLSL";

static void makeOrtho2DMat4(float left, float right, float bottom, float top, float* out) {
    memset(out, 0, sizeof(float) * 16);
    out[0]  =  2.0f / (right - left);
    out[5]  =  2.0f / (top - bottom);
    out[10] = -1.0f;
    out[12] = -(right + left) / (right - left);
    out[13] = -(top + bottom) / (top - bottom);
    out[15] =  1.0f;
}

static GLuint linkProgram2D(const char* vsSrc, const char* fsSrc) {
    GLuint vs = compileShader(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fsSrc);
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);

    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetProgramInfoLog(prog, sizeof(log), NULL, log);
        fprintf(stderr, "ERROR: 2D UI program link failed:\n%s\n", log);
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}


/************************** File / Str Functions **********************************/


//Reads uint32 values from stdin, and saves them to current_TID atomic.
#ifdef _WIN32
DWORD WINAPI pipe_reader_thread(LPVOID lpParam) {
#else
void* pipe_reader_thread(void* arg) {
#endif
    printf("[3D_Vis] Starting pipe_reader_thread...\n");

    uint32_t received_value;

    // Read raw bytes from stdin file descriptor
    while (1) {
        ssize_t bytes_read;
#ifdef _WIN32
        DWORD total_read = 0;
        // Using ReadFile for Windows handles/stdin descriptor
	HANDLE hStdin = GetStdHandle(STD_INPUT_HANDLE);
	fprintf(stdout, "[3D_Vis] Calling ReadFile on stdin handle: %p\n", hStdin); fflush(stdout);
        BOOL success = ReadFile(hStdin, &received_value, sizeof(uint32_t), &total_read, NULL);
        if (!success || total_read == 0) {
	   fprintf(stderr, "[3D_Vis] ReadFile failed or EOF reached.\n"
		" GetLastError: %lu\n", GetLastError());
           fflush(stderr);
           break;}
        //NOTE might cause unintended exiting
#else
        bytes_read = read(0, &received_value, sizeof(uint32_t));
        if (bytes_read <= 0) { break; }
        //NOTE might cause unintended exiting
#endif
        //sentinel value, used as signal for replot,
        //due to external track_list.csv modification
        if (received_value == UINT32_MAX) {
            replot_requested.store(true, std::memory_order_release);
            printf("[3D_Vis] Background thread received replot sentinel.\n");
            continue; //skip T_ID logic
        } else if (received_value < numTracks) {
            current_TID = received_value;
        } else {
            current_TID = numTracks - 1;
            fprintf(stderr, "[3D_Vis] Warning: Received out of bounds T_ID: %u, clamped to %u!\n",
              received_value, current_TID.load());
        }
        printf("[3D_Vis] Background thread received T_ID: %u\n", current_TID.load());
    }

    return 0;
}


void start_pipe_listener_thread() {
#ifdef _WIN32
    hPipeReaderThread = CreateThread(NULL, 0, pipe_reader_thread, NULL, 0, &pipeReaderThreadId);
    if (hPipeReaderThread == NULL) {
        fprintf(stderr, "Error: Failed to create Windows pipe reader thread.\n");
    }
#else
    int rc = pthread_create(&pipeReaderThread, NULL, pipe_reader_thread, NULL);
    if (rc != 0) {
        fprintf(stderr, "Error: Failed to create POSIX pthread.\n");
    }
#endif
}



//Close pipeReaderThread, when exiting the 3D_Vis Application
void close_window_callback(void) {
    static int is_closing = 0;
    if (is_closing) return; // Prevent re-entry
    is_closing = 1;

    //cleanup_plot_resources();
    printf("[3D_Vis] Window closed. Shutting down background pipe reader...\n");

    //Force close the underlying input file descriptor/handle
#ifdef _WIN32
    //TODO test on windows!
    HANDLE hStdin = GetStdHandle(STD_INPUT_HANDLE);
    if (hStdin != INVALID_HANDLE_VALUE) {
        CancelSynchronousIo(hPipeReaderThread);
        CloseHandle(hStdin);
    }
#else
    // Cancel the background thread blocked on read(0, ...)
    pthread_cancel(pipeReaderThread);
    close(0);
#endif

    //Join the background thread
#ifdef _WIN32
    if (hPipeReaderThread != NULL) {
        DWORD waitResult = WaitForSingleObject(hPipeReaderThread, 1000);
        if (waitResult == WAIT_TIMEOUT) {
            fprintf(stderr, "[3D_Vis] Warning: Pipe reader thread did not exit in time, terminating...\n");
            TerminateThread(hPipeReaderThread, 1);
        }
        CloseHandle(hPipeReaderThread);
        hPipeReaderThread = NULL;
    }
#else
    void* res;
    int rc = pthread_join(pipeReaderThread, &res);
    if (rc != 0 && rc != ESRCH) {
        fprintf(stderr, "[3D_Vis] Error: Failed to join POSIX pthread (code: %d).\n", rc);
    }
#endif

    printf("[3D_Vis] Exiting 3D_Visualizer...\n");
    exit(0);
}


//----------------

int read_config(const char* filename, Config* config) {
    printf("Opening %s...\n", filename);
    FILE* file = fopen(filename, "r");
    if (file == NULL) {
        fprintf(stderr, "Error: Could not open config file %s\n", filename);
        return FAILURE;
    }

    char line[512];
    while (fgets(line, sizeof(line), file)) {
        char* trimmed = trim(line);
        if (strlen(trimmed) == 0 || trimmed[0] == '/' || trimmed[0] == '#') {
            continue;
        }
        char* key;
        char* value;
        parse_line(trimmed, &key, &value);
        if (!key || !value) continue;

        if (strcmp(key, "tracks_to_plot") == 0) {
            strncpy(config->tracks_to_plot, value, sizeof(config->tracks_to_plot) - 1);
            config->tracks_to_plot[sizeof(config->tracks_to_plot) - 1] = '\0';
        } else if (strcmp(key, "horizontal_radius") == 0) {
            config->horizontal_radius = atof(value);
        } else if (strcmp(key, "vertical_radius") == 0) {
            config->vertical_radius = atof(value);
        } else if (strcmp(key, "debug_prints") == 0) {
            config->debug = atoi(value);
        }
    }
    fclose(file);
    return SUCCESS;
}

void read_track_list(const char* filename) {
    printf("Opening %s...\n", filename);
    FILE* file = fopen(filename, "r");
    if (!file) {
        printf("Failed to open %s\n", filename);
        exit(1);
    }

    const char* fname = "color.cmap";
    FILE* colorf = fopen(fname, "r");
    if(compile_color_config(colorf) == SUCCESS) {
      printf("Compiled %s successfully!\n",fname);
    } else {
      fprintf(stderr,"Failed to compile %s!\n",fname);
      //NOTE should we exit here?
      exit(1);
    }

    char line[256];
    fgets(line, sizeof(line), file); // Skip header

    int count = 0;
    //TODO Replace with fseek end, see NOTE
    while (fgets(line, sizeof(line), file)) count++;
    numTracks = count;
    tracks = (Track*)calloc(numTracks, sizeof(Track));
    rewind(file); //NOTE seek END and then rewind should be better
    fgets(line, sizeof(line), file); // Skip header again

    int i = 0;
    while (fgets(line, sizeof(line), file) && i < numTracks) {
        sscanf(line, "%u,%f,%f,%f, %f,%f,%f, %f,%f, %u, %u,%f, %f",
               &tracks[i].id,
               &tracks[i].start_x, &tracks[i].start_y, &tracks[i].start_z,
               &tracks[i].end_x, &tracks[i].end_y, &tracks[i].end_z,
               &tracks[i].b, &tracks[i].c,
               &tracks[i].g_code,
               &tracks[i].laser_status,  &tracks[i].laser_power,
               &tracks[i].machine_speed);
        tracks[i].hradius = config.horizontal_radius;
        tracks[i].vradius = config.vertical_radius;
        tracks[i].color = (Color){0,0,0};
        map_color(&tracks[i]); //NOTE Uses compiled color_mapper AST
        i++;
    }
    fclose(file);
    if (colorf) fclose(colorf);
}

/****************************************************************/
static void logGLErrors(const char* tag) {
    GLenum e;
    while ((e = glGetError()) != GL_NO_ERROR) {
        fprintf(stderr, "[GLERR:%s] 0x%X\n", tag, e);
    }
}


void initInstancedBuffers() {
    const int segments = 12;
    cylinderVertexCount = segments * 6;

    float* vertices = (float*)malloc(cylinderVertexCount * 3 * sizeof(float));
    float* normals = (float*)malloc(cylinderVertexCount * 3 * sizeof(float));

    int v_idx = 0;
    for (int i = 0; i < segments; i++) {
        float theta1 = (float)i * 2.0f * M_PI / segments;
        float theta2 = (float)(i + 1) * 2.0f * M_PI / segments;

        float x1 = cosf(theta1), y1 = sinf(theta1);
        float x2 = cosf(theta2), y2 = sinf(theta2);

        // Triangle 1
        vertices[v_idx*3 + 0] = x1; vertices[v_idx*3 + 1] = y1; vertices[v_idx*3 + 2] = 0.0f;
        normals[v_idx*3 + 0]  = x1; normals[v_idx*3 + 1]  = y1; normals[v_idx*3 + 2]  = 0.0f;
        v_idx++;
        vertices[v_idx*3 + 0] = x1; vertices[v_idx*3 + 1] = y1; vertices[v_idx*3 + 2] = 1.0f;
        normals[v_idx*3 + 0]  = x1; normals[v_idx*3 + 1]  = y1; normals[v_idx*3 + 2]  = 0.0f;
        v_idx++;
        vertices[v_idx*3 + 0] = x2; vertices[v_idx*3 + 1] = y2; vertices[v_idx*3 + 2] = 0.0f;
        normals[v_idx*3 + 0]  = x2; normals[v_idx*3 + 1]  = y2; normals[v_idx*3 + 2]  = 0.0f;
        v_idx++;

        // Triangle 2
        vertices[v_idx*3 + 0] = x2; vertices[v_idx*3 + 1] = y2; vertices[v_idx*3 + 2] = 0.0f;
        normals[v_idx*3 + 0]  = x2; normals[v_idx*3 + 1]  = y2; normals[v_idx*3 + 2]  = 0.0f;
        v_idx++;
        vertices[v_idx*3 + 0] = x1; vertices[v_idx*3 + 1] = y1; vertices[v_idx*3 + 2] = 1.0f;
        normals[v_idx*3 + 0]  = x1; normals[v_idx*3 + 1]  = y1; normals[v_idx*3 + 2]  = 0.0f;
        v_idx++;
        vertices[v_idx*3 + 0] = x2; vertices[v_idx*3 + 1] = y2; vertices[v_idx*3 + 2] = 1.0f;
        normals[v_idx*3 + 0]  = x2; normals[v_idx*3 + 1]  = y2; normals[v_idx*3 + 2]  = 0.0f;
        v_idx++;
    }

    // Base mesh buffers
    glGenBuffers(1, &cylinderVBO);
    glBindBuffer(GL_ARRAY_BUFFER, cylinderVBO);
    glBufferData(GL_ARRAY_BUFFER, cylinderVertexCount * 3 * sizeof(float), vertices, GL_STATIC_DRAW);

    glGenBuffers(1, &cylinderNormalVBO);
    glBindBuffer(GL_ARRAY_BUFFER, cylinderNormalVBO);
    glBufferData(GL_ARRAY_BUFFER, cylinderVertexCount * 3 * sizeof(float), normals, GL_STATIC_DRAW);

    free(vertices);
    free(normals);

    // Build Instance Data Array
    TrackInstanceData* instanceData = (TrackInstanceData*)malloc(numTracks * sizeof(TrackInstanceData));
    int validCount = 0;
    for (int i = 0; i < numTracks; i++) {
        instanceData[validCount].start[0] = tracks[i].start_x;
        instanceData[validCount].start[1] = tracks[i].start_y;
        instanceData[validCount].start[2] = tracks[i].start_z;

        instanceData[validCount].end[0] = tracks[i].end_x;
        instanceData[validCount].end[1] = tracks[i].end_y;
        instanceData[validCount].end[2] = tracks[i].end_z;

        if (tracks[i].color.r == 0 && tracks[i].color.g == 0 && tracks[i].color.b == 0) {
            instanceData[validCount].color[0] = 0.0f;
            instanceData[validCount].color[1] = 0.0f;
            instanceData[validCount].color[2] = 0.0f;

            //vertex shader will calculate a zero-sized cylinder,
            //GPU rasterizer will discard it
            //-> do not render tracks with color {0,0,0}
            instanceData[validCount].radii[0] = 0.0f;
            instanceData[validCount].radii[1] = 0.0f;
        } else {
            instanceData[validCount].color[0] = tracks[i].color.r / 255.0f;
            instanceData[validCount].color[1] = tracks[i].color.g / 255.0f;
            instanceData[validCount].color[2] = tracks[i].color.b / 255.0f;

            instanceData[validCount].radii[0] = tracks[i].hradius;
            instanceData[validCount].radii[1] = tracks[i].vradius;
        }
        validCount++;
    }

    glGenBuffers(1, &instanceVBO);
    glBindBuffer(GL_ARRAY_BUFFER, instanceVBO);
    glBufferData(GL_ARRAY_BUFFER, numTracks * sizeof(TrackInstanceData), instanceData, GL_STATIC_DRAW);
    free(instanceData);
}

//---------------------------------
void initVoxelMetaballGPU(
    const Track* tracks, unsigned int trackCount,
    float voxelSize, float surfaceMergingThreshold,
    const char* computeSrc
) {
    int sphereCount = (int)(trackCount * 2);
    GPUSphere* spheres = (GPUSphere*)malloc((size_t)sphereCount * sizeof(GPUSphere));

    float minB[3] = { 0.0f, 0.0f, 0.0f };
    float maxB[3] = { 0.0f, 0.0f, 0.0f };

    for (unsigned int i = 0; i < trackCount; i++) {
        float r = 0.5f * (tracks[i].hradius + tracks[i].vradius);
        if (r <= 0.0f) r = 1.0f;

        float col[3] = {
            tracks[i].color.r / 255.0f,
            tracks[i].color.g / 255.0f,
            tracks[i].color.b / 255.0f
        };

        float pts[2][3] = {
            { tracks[i].start_x, tracks[i].start_y, tracks[i].start_z },
            { tracks[i].end_x,   tracks[i].end_y,   tracks[i].end_z }
        };

        for (int p = 0; p < 2; p++) {
            int idx = (int)(i * 2u + (unsigned int)p);
            spheres[idx].posRadius[0] = pts[p][0];
            spheres[idx].posRadius[1] = pts[p][1];
            spheres[idx].posRadius[2] = pts[p][2];
            spheres[idx].posRadius[3] = r;
            spheres[idx].color[0] = col[0];
            spheres[idx].color[1] = col[1];
            spheres[idx].color[2] = col[2];
            spheres[idx].color[3] = 0.0f;

            if (i == 0 && p == 0) {
                minB[0] = maxB[0] = pts[p][0];
                minB[1] = maxB[1] = pts[p][1];
                minB[2] = maxB[2] = pts[p][2];
            }
            for (int k = 0; k < 3; k++) {
                float pad = r * 2.0f + voxelSize * 2.0f;
                if (pts[p][k] - pad < minB[k]) minB[k] = pts[p][k] - pad;
                if (pts[p][k] + pad > maxB[k]) maxB[k] = pts[p][k] + pad;
            }
        }
    }

    //----------Vertex / Triangles Emitted=0 Debug:
    printf("[VoxelDebug] numTracks=%u, sphereCount=%d, minB=(%.2f, %.2f, %.2f), maxB=(%.2f, %.2f, %.2f)\n",
           trackCount, sphereCount, minB[0], minB[1], minB[2], maxB[0], maxB[1], maxB[2]);
    if (sphereCount > 0) {
        printf("[VoxelDebug] sphere[0] pos=(%.2f, %.2f, %.2f) r=%.3f col=(%.2f, %.2f, %.2f)\n",
               spheres[0].posRadius[0], spheres[0].posRadius[1], spheres[0].posRadius[2],
               spheres[0].posRadius[3], spheres[0].color[0], spheres[0].color[1], spheres[0].color[2]);
    }

    if (sphereCount > 0) {
        float r0 = spheres[0].posRadius[3];
        float atCenter = (r0 * r0) / (0.0f + 1e-4f);
        float atStep   = (r0 * r0) / (voxelSize * voxelSize + 1e-4f);
        printf("[VoxelDebug] Sphere0 r=%.3f -> field@center=%.3f, field@1voxelStep=%.3f (thresh=%.3f)\n",
               r0, atCenter, atStep, surfaceMergingThreshold);
    }
    //-----------------TODO Remove

    int nx = (int)ceilf((maxB[0] - minB[0]) / voxelSize) + 1;
    int ny = (int)ceilf((maxB[1] - minB[1]) / voxelSize) + 1;
    int nz = (int)ceilf((maxB[2] - minB[2]) / voxelSize) + 1;

    // Conservative vertex buffer budget; tune based on VRAM and voxelSize
    maxVoxelVertices = (GLuint)((size_t)nx * ny * nz * 12u);
    if (maxVoxelVertices < 60000u) maxVoxelVertices = 60000u;

    computeProgram = compileComputeShader(computeSrc);
    if (computeProgram == 0u) {
        fprintf(stderr, "[VoxelDebug] computeProgram is 0, aborting dispatch.\n");
        free(spheres);
        return;
    }

    glGenBuffers(1, &sphereSSBO);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, sphereSSBO);
    glBufferData(GL_SHADER_STORAGE_BUFFER, (size_t)sphereCount * sizeof(GPUSphere), spheres, GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, sphereSSBO);

    glGenBuffers(1, &voxelVBO);
    glBindBuffer(GL_ARRAY_BUFFER, voxelVBO);
    glBufferData(GL_ARRAY_BUFFER, (size_t)maxVoxelVertices * sizeof(GPUVoxelVertex), NULL, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, voxelVBO);

    GLuint zero = 0u;
    glGenBuffers(1, &atomicCounterBuf);
    glBindBuffer(GL_ATOMIC_COUNTER_BUFFER, atomicCounterBuf);
    glBufferData(GL_ATOMIC_COUNTER_BUFFER, sizeof(GLuint), &zero, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_ATOMIC_COUNTER_BUFFER, 2, atomicCounterBuf);

    // Core 4.3 VAO for rendering voxelVBO
    glGenVertexArrays(1, &voxelVAO);
    glBindVertexArray(voxelVAO);
    glBindBuffer(GL_ARRAY_BUFFER, voxelVBO);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(GPUVoxelVertex), (void*)0);

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(GPUVoxelVertex), (void*)(4 * sizeof(float)));

    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(GPUVoxelVertex), (void*)(8 * sizeof(float)));

    glBindVertexArray(0);

    // Dispatch compute shader once (or whenever spheres/voxelSize/threshold change)
    glUseProgram(computeProgram);
    GLint locSpheres = glGetUniformLocation(computeProgram, "uSphereCount");
    GLint locDim     = glGetUniformLocation(computeProgram, "uGridDim");
    GLint locMin     = glGetUniformLocation(computeProgram, "uGridMin");
    GLint locVoxel   = glGetUniformLocation(computeProgram, "uVoxelSize");
    GLint locThresh  = glGetUniformLocation(computeProgram, "uThreshold");
    printf("[VoxelDebug] Uniform locs: count=%d dim=%d min=%d voxel=%d thresh=%d\n",
           locSpheres, locDim, locMin, locVoxel, locThresh);

   glUniform1i(locSpheres, sphereCount);
   glUniform3i(locDim, nx, ny, nz);
   glUniform3f(locMin, minB[0], minB[1], minB[2]);
   glUniform1f(locVoxel, voxelSize);
   glUniform1f(locThresh, surfaceMergingThreshold);

   // Clear any stale GL error before dispatch
    //while (glGetError() != GL_NO_ERROR) {} //NOTE what?? So we just stall if the gl Error persists?
    logGLErrors("initVoxelMetaballGPU");

    GLuint gx = (GLuint)((nx + 3) / 4);
    GLuint gy = (GLuint)((ny + 3) / 4);
    GLuint gz = (GLuint)((nz + 3) / 4);
    glDispatchCompute(gx, gy, gz);

    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        fprintf(stderr, "[Voxel] GL error after compute dispatch: 0x%X\n", err);
    }

    // Ensure SSBO writes to voxelVBO and atomic counter are visible to vertex/CPU reads
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT | GL_ATOMIC_COUNTER_BARRIER_BIT);

    //---Checking if actual Voxels have been passed, instead of nothing
    printf("[Voxel] Grid: %d x %d x %d (voxels: %llu), maxVerts: %u, voxelSize: %.3f, thresh: %.3f\n",
           nx, ny, nz,
           (unsigned long long)nx * (unsigned long long)ny * (unsigned long long)nz,
           maxVoxelVertices, voxelSize, surfaceMergingThreshold);

    // Clamp counter write if needed: pass uMaxVertices into compute shader before dispatching
    printf("[Voxel] Emitted vertices: %u (triangles: %u)\n",
           voxelVertexCount, voxelVertexCount / 3u);
    //-------TODO Remove


    glBindBuffer(GL_ATOMIC_COUNTER_BUFFER, atomicCounterBuf);
    GLuint* mappedCount = (GLuint*)glMapBufferRange(GL_ATOMIC_COUNTER_BUFFER, 0, sizeof(GLuint), GL_MAP_READ_BIT);
    voxelVertexCount = mappedCount ? (*mappedCount) : 0u;
    glUnmapBuffer(GL_ATOMIC_COUNTER_BUFFER);

    if (voxelVertexCount > maxVoxelVertices) {
        voxelVertexCount = maxVoxelVertices;
    }


    //--------Vertex / Triangles Emitted=0 Debug:
    printf("[VoxelDebug] Post-readback emitted vertices: %u (triangles: %u)\n",
           voxelVertexCount, voxelVertexCount / 3u);

    GLenum postErr = glGetError();
    if (postErr != GL_NO_ERROR) {
        fprintf(stderr, "[VoxelDebug] GL error after atomic counter readback: 0x%X\n", postErr);
    }
    //------------TODO Remove

    glUseProgram(0);
    free(spheres);
}

void renderVoxelMetaballs(const float* projMat, const float* viewMat, float ambientIntensity) {
    if (voxelVertexCount == 0u) return;

    glUseProgram(shaderProgram);
    glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "projection"), 1, GL_FALSE, projMat);
    glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "view"), 1, GL_FALSE, viewMat);
    glUniform1f(glGetUniformLocation(shaderProgram, "ambientIntensity"), ambientIntensity);

    glBindVertexArray(voxelVAO);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)voxelVertexCount);
    glBindVertexArray(0);
    glUseProgram(0);
}

//-------Math Section / OGL Legay Replacement Functions
// Build a right-handed lookAt matrix in column-major order for OpenGL uniforms (Z-up)
static void makeLookAtMat4(
    float eyeX, float eyeY, float eyeZ,
    float centerX, float centerY, float centerZ,
    float upX, float upY, float upZ,
    float* outMat
) {
    float fx = centerX - eyeX;
    float fy = centerY - eyeY;
    float fz = centerZ - eyeZ;
    float flen = sqrtf(fx * fx + fy * fy + fz * fz);
    if (flen > 1e-6f) { fx /= flen; fy /= flen; fz /= flen; }

    // s = normalize(f x up)
    float sx = fy * upZ - fz * upY;
    float sy = fz * upX - fx * upZ;
    float sz = fx * upY - fy * upX;
    float slen = sqrtf(sx * sx + sy * sy + sz * sz);
    if (slen > 1e-6f) { sx /= slen; sy /= slen; sz /= slen; }

    // u = s x f
    float ux = sy * fz - sz * fy;
    float uy = sz * fx - sx * fz;
    float uz = sx * fy - sy * fx;

    outMat[0] = sx;  outMat[4] = sy;  outMat[8]  = sz;  outMat[12] = -(sx * eyeX + sy * eyeY + sz * eyeZ);
    outMat[1] = ux;  outMat[5] = uy;  outMat[9]  = uz;  outMat[13] = -(ux * eyeX + uy * eyeY + uz * eyeZ);
    outMat[2] = -fx; outMat[6] = -fy; outMat[10] = -fz; outMat[14] =  (fx * eyeX + fy * eyeY + fz * eyeZ);
    outMat[3] = 0.0f;outMat[7] = 0.0f;outMat[11] = 0.0f;outMat[15] = 1.0f;
}


//------------Clean Up
static void deleteBufferIfValid(GLuint* buf) {
    if (buf && *buf != 0u) {
        glDeleteBuffers(1, buf);
        *buf = 0u;
    }
}

static void deleteVaoIfValid(GLuint* vao) {
    if (vao && *vao != 0u) {
        glDeleteVertexArrays(1, vao);
        *vao = 0u;
    }
}

static void deleteProgramIfValid(GLuint* prog) {
    if (prog && *prog != 0u) {
        glDeleteProgram(*prog);
        *prog = 0u;
    }
}

void cleanup_plot_resources(void) {
    // Delete OpenGL buffers, VAOs, and shader programs (safe on the GL thread)
    deleteBufferIfValid(&cylinderVBO);
    deleteBufferIfValid(&cylinderNormalVBO);
    deleteBufferIfValid(&instanceVBO);

    deleteVaoIfValid(&voxelVAO);
    deleteBufferIfValid(&voxelVBO);
    deleteBufferIfValid(&sphereSSBO);
    deleteBufferIfValid(&atomicCounterBuf);

    deleteProgramIfValid(&shaderProgram);
    deleteProgramIfValid(&computeProgram);

    // Reset voxel/mesh state
    cylinderVertexCount = 0;
    voxelVertexCount = 0u;
    maxVoxelVertices = 0u;

    // Free CPU track array
    free(tracks);
    tracks = NULL;
    numTracks = 0u;

    logGLErrors("cleanup_plot_resources");
}
//-----

//TODO Refactor this giant file
void point_cam_at_target() {
  // camera facing current_track start point
  if (numTracks > 0) { //TODO make this work
          smoothTargetX = targetX;
          smoothTargetY = targetY;
          smoothTargetZ = targetZ;
          camX = targetX;
          camY = targetY - 50.0f;
          camZ = targetZ + 10.0f;
          orbitRadius = 50.0f;
          orbitAngle = 0.0f;
          orbitPitch = 15.0f;
  }
}

void plot_track_list() {
  cleanup_plot_resources(); //clean previous plot
      read_track_list(config.tracks_to_plot);

  // Initialize Shaders and GPU Instanced Buffers
  initShaders();
  initInstancedBuffers();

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
//---------------------------------



#include "ui_sidebar.inl"

//TODO VOXEL_ / CYLINDER_MODE
// #if defined VOXEL_MODE
//   #include "voxel/shaders.inl"
//   #include "voxel/display.inl"
// #elif defined CYLINDER_MODE
//   #include "cylinder/shaders.inl"
//   #include "cylinder/display.inl"
#include "display.inl"
#include "mouse.inl"
#include "keyboard.inl"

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
