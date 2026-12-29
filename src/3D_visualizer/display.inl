//********************display********************//
void display() {
    frameCount++;
    int currentTime = glutGet(GLUT_ELAPSED_TIME);
    int timeInterval = currentTime - previousTime;

    if (timeInterval > 1000) {
        fps = frameCount / (timeInterval / 1000.0f);
        previousTime = currentTime;
        frameCount = 0;
        snprintf(fpsString, sizeof(fpsString), "FPS: %.1f", fps);
    }

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    int winWidth = glutGet(GLUT_WINDOW_WIDTH);
    int winHeight = glutGet(GLUT_WINDOW_HEIGHT);
    int renderWidth = winWidth - SIDEBAR_WIDTH;
    //Prevent dividing by 0, or inverting the projection
    if (renderWidth < 1) renderWidth = 1;
    if (winHeight < 1) winHeight = 1;

    // Render 3D Scene, Restricted to Right Side
    // Set viewport only for the 3D portion
    glViewport(SIDEBAR_WIDTH, 0, renderWidth, winHeight);

    float aspect = (float)renderWidth / (float)winHeight;

    // Projection Matrix (gluPerspective equivalent)
    float fov = 45.0f * M_PI / 180.0f;
    float f = 1.0f / tanf(fov / 2.0f);
    float zNear = 0.1f, zFar = 1000.0f;
    GLfloat projMat[16] = {
        f / aspect, 0.0f, 0.0f, 0.0f,
        0.0f, f, 0.0f, 0.0f,
        0.0f, 0.0f, (zFar + zNear) / (zNear - zFar), -1.0f,
        0.0f, 0.0f, (2.0f * zFar * zNear) / (zNear - zFar), 0.0f
    };

    // Calculate camera position based on mode
    unsigned int cTID = current_TID.load();
    if (cTID >= numTracks) cTID = numTracks - 1;
    targetX = tracks[cTID].start_x;
    targetY = tracks[cTID].start_y;
    targetZ = tracks[cTID].start_z;

    // Smoothly interpolate (lerp) current target toward the goal target
    // A factor around  0.05f provides a snappy yet smooth glide
    float lerpFactor = 0.001f; //TODO set this via plot.cconf
    smoothTargetX += (targetX - smoothTargetX) * lerpFactor;
    smoothTargetY += (targetY - smoothTargetY) * lerpFactor;
    smoothTargetZ += (targetZ - smoothTargetZ) * lerpFactor;

    if (currentCamMode == CAM_ORBIT) {
        float radAngle = orbitAngle * (float)M_PI / 180.0f;
        float radPitch = orbitPitch * (float)M_PI / 180.0f;

        // Spherical coordinates mapping relative to target vertex (XY plane base)
        camX = smoothTargetX + orbitRadius * cosf(radPitch) * sinf(radAngle);
        camY = smoothTargetY + orbitRadius * cosf(radPitch) * cosf(radAngle);
        camZ = smoothTargetZ + orbitRadius * sinf(radPitch);
    }

    //glMatrixMode(GL_MODELVIEW); //NOTE why in the middle
    //glLoadIdentity();

    GLfloat viewMat[16];
    if (currentCamMode == CAM_FREECAM) {
        float yawRad = camYaw * (float)M_PI / 180.0f;
        float pitchRad = camPitch * (float)M_PI / 180.0f;
        float forwardX = sinf(yawRad) * cosf(pitchRad);
        float forwardY = cosf(yawRad) * cosf(pitchRad);
        float forwardZ = sinf(pitchRad);

        makeLookAtMat4(
            camX, camY, camZ,
            camX + forwardX, camY + forwardY, camZ + forwardZ,
            0.0f, 0.0f, 1.0f,
            viewMat
        ); // Z is up
    } else {
        // Orbit mode: Look directly at the target vertex
        makeLookAtMat4(
            camX, camY, camZ,
            smoothTargetX, smoothTargetY, smoothTargetZ,
            0.0f, 0.0f, 1.0f,
            viewMat
        );
    }


    //GLfloat viewMat[16];
    //glGetFloatv(GL_MODELVIEW_MATRIX, viewMat);

    // Render GPU-generated voxel metaball mesh
    renderVoxelMetaballs(projMat, viewMat, ambientIntensity);

    //Only draw metaballs voxel mesh for now!
    /*
    //--Cylinder Rendering routine:
    // Use Custom Shader Program
    glUseProgram(shaderProgram);
    glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "projection"), 1, GL_FALSE, projMat);
    glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "view"), 1, GL_FALSE, viewMat);
    glUniform1f(glGetUniformLocation(shaderProgram, "ambientIntensity"), ambientIntensity);

    // Bind Cylinder Mesh & Instance Attributes
    glEnableVertexAttribArray(0); // aPos
    glBindBuffer(GL_ARRAY_BUFFER, cylinderVBO);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);

    glEnableVertexAttribArray(1); // aNormal
    glBindBuffer(GL_ARRAY_BUFFER, cylinderNormalVBO);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);

    // Instance attributes from instanceVBO
    glBindBuffer(GL_ARRAY_BUFFER, instanceVBO);
    size_t stride = sizeof(TrackInstanceData);

    glEnableVertexAttribArray(2); // aStart
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glVertexAttribDivisor(2, 1);

    glEnableVertexAttribArray(3); // aEnd
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glVertexAttribDivisor(3, 1);

    glEnableVertexAttribArray(4); // aRadii
    glVertexAttribPointer(4, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
    glVertexAttribDivisor(4, 1);

    glEnableVertexAttribArray(5); // aColor
    glVertexAttribPointer(5, 3, GL_FLOAT, GL_FALSE, stride, (void*)(8 * sizeof(float)));
    glVertexAttribDivisor(5, 1);

    // Draw all instances up to current_TID in a single call!
    unsigned int drawCount = (cTID < numTracks) ? cTID : numTracks - 1;
    if (drawCount > 0) {
        glDrawArraysInstanced(GL_TRIANGLES, 0, cylinderVertexCount, drawCount);
    }

    // Reset divisors
    glVertexAttribDivisor(2, 0);
    glVertexAttribDivisor(3, 0);
    glVertexAttribDivisor(4, 0);
    glVertexAttribDivisor(5, 0);

    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glDisableVertexAttribArray(3);
    glDisableVertexAttribArray(4);
    glDisableVertexAttribArray(5);
    glUseProgram(0);
    //---------------------------------
    */


    //=================================================
    // Render UI sidebar overlay, Full Window Viewport
    //=================================================
    glViewport(0, 0, winWidth, winHeight); //Reset viewport to cover entire window
    cameraText();
    renderUI();

    glutSwapBuffers();
}

void reshape(int w, int h) {
      //Just trigger a redisplay; the viewports are handled in display()
      glutPostRedisplay();
}
