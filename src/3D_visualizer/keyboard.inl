
void keyDown(unsigned char key, int x, int y) { keys[tolower(key)] = 1; }
void keyUp(unsigned char key, int x, int y) { keys[tolower(key)] = 0; }

void specialKeyDown(int key, int x, int y) {
    // mode keys
    if (key == GLUT_KEY_CTRL_L || key == GLUT_KEY_CTRL_R) {
        rate_of_change *= 100;
    }
    if (key == GLUT_KEY_SHIFT_L || key == GLUT_KEY_SHIFT_R) {
        rate_of_change *= 10;
    }

    // arrow keys
    unsigned int current_TID_changed = 0;

    if (key == GLUT_KEY_LEFT) {
        current_TID -= rate_of_change;
        if (numTracks <= current_TID) { // underflow feature
            current_TID = numTracks;
        }
        current_TID_changed = 1;
    } else if (key == GLUT_KEY_RIGHT) {
        current_TID += rate_of_change;
        if (numTracks <= current_TID) { // overflow feature
            current_TID = 0;
        }
        current_TID_changed = 1;
    }

    if (current_TID_changed) {
        snprintf(TID_String, sizeof(TID_String), "T_ID: %u", current_TID.load());
    }
}

void specialKeyUp(int key, int x, int y) {
    // mode keys
    if (key == GLUT_KEY_CTRL_L || key == GLUT_KEY_CTRL_R) {
        rate_of_change /= 100;
    }
    if (key == GLUT_KEY_SHIFT_L || key == GLUT_KEY_SHIFT_R) {
        rate_of_change /= 10;
    }

    if (rate_of_change < 1) { rate_of_change = 1; } // lower clamp to 1
}


void handle_movement() {
  float speed = SPEED * rate_of_change;

  if (currentCamMode == CAM_FREECAM) {
      float yawRad = camYaw * M_PI / 180.0f;
      float forwardX = sinf(yawRad), forwardY = cosf(yawRad);
      float rightX = cosf(yawRad), rightY = -sinf(yawRad);

      if (keys['w']) { camX += forwardX * speed; camY += forwardY * speed; }
      if (keys['s']) { camX -= forwardX * speed; camY -= forwardY * speed; }
      if (keys['a']) { camX -= rightX * speed; camY -= rightY * speed; }
      if (keys['d']) { camX += rightX * speed; camY += rightY * speed; }
      if (keys[' ']) { camZ += speed; }
      if (keys['c']) { camZ -= speed; }
  } else { //CAM_ORBIT
      //TODO set sensitivity via plot.cconf or sensitivity sliders
      //-> perhaps save sens in plot.cconf and adjust them live via sliders
      float orbit_speed_factor = 1.0;
      if (keys['w']) { orbitRadius -= speed * orbit_speed_factor;
      if(orbitRadius < 1.0f) {orbitRadius = 1.0f;}}
      if (keys['s']) { orbitRadius += speed * orbit_speed_factor; }
      // A/D move the camera along the orbit circle around the target vertex
      if (keys['a']) { orbitAngle -= speed * 2.0f; }
      if (keys['d']) { orbitAngle += speed * 2.0f; }
      // SPACE/C can be used to elevate the orbit plane or angle relative to the XY plane
      if (keys[' ']) { orbitPitch += speed * 2.0f; if (orbitPitch > 89.0f) {orbitPitch = 89.0f;}}
      if (keys['c']) { orbitPitch -= speed * 2.0f; if (orbitPitch < -89.0f) {orbitPitch = -89.0f;}}
  }
}

void handle_ambient_intensity() {
  unsigned int ambient_changed = 0;
  if (keys['i']) { ambientIntensity += 0.01f; if (ambientIntensity > 1.0f) ambientIntensity = 1.0f; ambient_changed = 1; }
  else if (keys['k']) { ambientIntensity -= 0.01f; if (ambientIntensity < 0.0f) ambientIntensity = 0.0f; ambient_changed = 1; }

  //Update Debug Sidepanel
  if (ambient_changed) {
      snprintf(ambientString, sizeof(ambientString), "Ambient Light Intensity: %.2f", ambientIntensity);
  }

  snprintf(rocString, sizeof(rocString), "Rate of Change: %u", rate_of_change);
}

static int rerender_cooldown_active = 0;
static void clear_rerender_cooldown(int trash) {(void)trash;
    rerender_cooldown_active = 0;
}

void handle_rerender() {
    bool replot_from_pipe =
     replot_requested.exchange(false, std::memory_order_acq_rel);

    if ((keys['r'] || replot_from_pipe) &&
         !rerender_cooldown_active) {
        rerender_cooldown_active = 1;
        glutTimerFunc(100, clear_rerender_cooldown, 0);
        plot_track_list(); // Re-Render
    }
}


void handle_keyboard(int garbage) {
    handle_movement();
    handle_ambient_intensity();
    handle_rerender();
    if (keys['u']) { point_cam_at_target(); }

    glutPostRedisplay();
    glutTimerFunc(16, handle_keyboard, 0);
}
