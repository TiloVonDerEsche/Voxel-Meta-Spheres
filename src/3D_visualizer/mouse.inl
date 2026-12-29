// Handle Mouse Clicks for UI Buttons
void uiMouseHandler(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN) {
        // Check if click is inside the sidebar button bounds
        if (x >= btn_cam_mode.xleft &&  x <= btn_cam_mode.xright &&
            y >= btn_cam_mode.yupper && y <= btn_cam_mode.ylower) {

              if (currentCamMode == CAM_ORBIT) {
                // Switching from Orbit to Freecam:
                // Keep current camX, camY, camZ and synchronize Freecam Yaw,Pitch
                // so that we look directly at the smoothed target vertex.
                float dx = targetX - camX;
                float dy = targetY - camY;
                float dz = targetZ - camZ;

                float horizontal = sqrtf(dx * dx + dy * dy);
                camYaw = atan2f(dx, dy) * 180.0f / (float)M_PI;
                camPitch = atan2f(dz, horizontal) * 180.0f / (float)M_PI;

                currentCamMode = CAM_FREECAM;
                printf("[UI] Camera mode switched to: Freecam\n");

              } else{
                currentCamMode = CAM_ORBIT;
                printf("[UI] Camera mode switched to: Orbit\n");
              }

            glutPostRedisplay();
        }
    }
}

void mouse(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON) {
        buttonDown = (state == GLUT_DOWN);
        lastX = x;
        lastY = y;
        uiMouseHandler(button, state, x, y);
    }
}

void mouseEntry(int state) {
    if (state == GLUT_ENTERED) {
        rate_of_change = 1;
        for (int i = 0; i < 256; i++) keys[i] = 0;
    }
}

void mouseWheel(int button, int direction, int x, int y) {
    float wheel_speed = SPEED * rate_of_change * 2.0f;

    // direction > 0 means scroll forward (wheel up), corresponding to 'w'
    // direction < 0 means scroll backward (wheel down), corresponding to 's'
    if (direction > 0) {
        if (currentCamMode == CAM_ORBIT) {
            orbitRadius -= wheel_speed;
            if (orbitRadius < 1.0f) orbitRadius = 1.0f;
        } else {
            // Freecam: scroll forward moves forward
            float yawRad = camYaw * M_PI / 180.0f;
            camX += sinf(yawRad) * wheel_speed;
            camY += cosf(yawRad) * wheel_speed;
        }
    } else {
        if (currentCamMode == CAM_ORBIT) {
            orbitRadius += wheel_speed;
        } else {
            // Freecam: scroll backward moves backward
            float yawRad = camYaw * M_PI / 180.0f;
            camX -= sinf(yawRad) * wheel_speed;
            camY -= cosf(yawRad) * wheel_speed;
        }
    }
    glutPostRedisplay();
}


void motion(int x, int y) {
    if (buttonDown) {
        if (currentCamMode == CAM_FREECAM) {
            camYaw += (x - lastX) * 0.1f;
            camPitch -= (y - lastY) * 0.1f;
            if (camPitch > 89.0f) camPitch = 89.0f;
            if (camPitch < -89.0f) camPitch = -89.0f;
        } else {
            // Orbit mode mouse panning / looking around target
            orbitAngle += (x - lastX) * 0.2f;
            orbitPitch += (y - lastY) * 0.2f;
            if (orbitPitch > 89.0f) orbitPitch = 89.0f;
            if (orbitPitch < -89.0f) orbitPitch = -89.0f;
        }
        lastX = x;
        lastY = y;
        glutPostRedisplay();
    }
}
