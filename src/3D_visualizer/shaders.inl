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
