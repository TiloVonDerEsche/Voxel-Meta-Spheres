void initInstancedBuffers() { //TODO Why are we using CylinderVBO for Voxel_Mode???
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

//TODO seperate render() function into Voxel and Cylinder mode, see if defined VOXEL_MODE / CYLINDER_MODE in main.c
