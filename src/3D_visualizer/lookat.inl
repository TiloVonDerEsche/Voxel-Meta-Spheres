//-------Math Section / OGL Legay Replacement Functions

static void makeOrtho2DMat4(float left, float right, float bottom, float top,
  float* out) {
    memset(out, 0, sizeof(float) * 16);
    out[0]  =  2.0f / (right - left);
    out[5]  =  2.0f / (top - bottom);
    out[10] = -1.0f;
    out[12] = -(right + left) / (right - left);
    out[13] = -(top + bottom) / (top - bottom);
    out[15] =  1.0f;
}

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
