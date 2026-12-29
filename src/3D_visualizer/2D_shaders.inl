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
