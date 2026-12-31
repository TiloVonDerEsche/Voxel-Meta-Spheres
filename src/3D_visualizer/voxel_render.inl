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

    printf("\rvoxelVertexCount %% 3u=%u\
           \r\nvoxelVertexCount %% 4u=%u\
	   \r\nvoxelVertexCount %% 6u=%u\n",
	   voxelVertexCount % 3u,
	   voxelVertexCount % 4u,
	   voxelVertexCount % 6u);
    if (voxelVertexCount > maxVoxelVertices) {
        voxelVertexCount = maxVoxelVertices;
	printf("[VoxelError] Reached maxVoxelVertices!\n");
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
