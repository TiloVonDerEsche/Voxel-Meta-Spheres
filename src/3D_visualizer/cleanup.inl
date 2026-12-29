static void deleteBufferIfValid(GLuint* buf) {
    if (buf && *buf != 0u) {
        glDeleteBuffers(1, buf);
        *buf = 0u;}}

static void deleteVaoIfValid(GLuint* vao) {
    if (vao && *vao != 0u) {
        glDeleteVertexArrays(1, vao);
        *vao = 0u;}}

static void deleteProgramIfValid(GLuint* prog) {
    if (prog && *prog != 0u) {
        glDeleteProgram(*prog);
        *prog = 0u;}}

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
