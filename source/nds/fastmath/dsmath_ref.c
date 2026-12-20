// The C behind the special cases of the maths kernels (dsmath_*.s). Hand written for Banjo (see tools/dsmath_import.py).
// The kernels hand over here for infinities and NaNs, magnitudes outside their range and non affine matrices.
#include <math.h>
#include "dsmath.h"

typedef unsigned int u32;


// infinity / NaN only: add + 2^eadj * sum
float dsmRefFDot(const float *a, int as, const float *b, int bs, int n, float add, int eadj) {
    float sum = 0.0f;
    int i;

    for (i = 0; i < n; i++) {
        sum += a[i * as] * b[i * bs];
    }
    while (eadj > 0) {
        sum *= 2.0f;
        eadj--;
    }
    return add + sum;
}

// a matrix with an infinity or NaN in it: libultra's guMtxCatF loop
void dsmRefMat4Mul(void *dst, const void *a, const void *b) {
    const float (*l)[4] = (const float (*)[4])a;
    const float (*r)[4] = (const float (*)[4])b;
    float t[4][4];
    int i, j, k;

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            t[i][j] = 0.0f;
            for (k = 0; k < 4; k++) {
                t[i][j] += l[i][k] * r[k][j];
            }
        }
    }
    dsmMat4Copy(dst, t);
}

// either matrix not affine (a projection)
void dsmMat4MulGeneral(void *dst, const void *a, const void *b) {
    const float *l = (const float *)a;
    const float *r = (const float *)b;
    float t[16];
    int i, j;

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            t[i * 4 + j] = dsmFDot(l + i * 4, 1, r + j, 4, 4, 0.0f, 0);
        }
    }
    dsmMat4Copy(dst, t);
}

void dsmRotRowsSlow(float *ra, float *rb, float c, float s) {
    int k;

    for (k = 0; k < 3; k++) {
        float a = ra[k], b = rb[k];

        ra[k] = c * a + s * b;
        rb[k] = c * b - s * a;
    }
}

void dsmVec3CrossSlow(float *dst, const float *a, const float *b) {
    float ax = a[0], ay = a[1], az = a[2];
    float bx = b[0], by = b[1], bz = b[2];

    dst[0] = ay * bz - az * by;
    dst[1] = az * bx - ax * bz;
    dst[2] = ax * by - ay * bx;
}

int dsmRefNormal(float *dst, const float *src) {
    float x = src[0], y = src[1], z = src[2];
    float len = dsmSqrtF(x * x + y * y + z * z);
    float inv;

    if (len == 0.0f) {
        return 0;
    }
    inv = 1.0f / len;
    dst[0] = x * inv;
    dst[1] = y * inv;
    dst[2] = z * inv;
    return 1;
}

// libultra's guMtxF2L: for dst == src, and for elements past the 16.16 range
void dsmRefF2L(void *mtx, const void *mf) {
    const float *f = (const float *)mf;
    u32 *ai = (u32 *)mtx;
    u32 *af = (u32 *)mtx + 8;
    int i;

    for (i = 0; i < 8; i++) {
        int e1 = (int)(f[i * 2] * 65536.0f);
        int e2 = (int)(f[i * 2 + 1] * 65536.0f);

        *ai++ = ((u32)e1 & 0xFFFF0000u) | (((u32)e2 >> 16) & 0xFFFFu);
        *af++ = (((u32)e1 << 16) & 0xFFFF0000u) | ((u32)e2 & 0xFFFFu);
    }
}

float dsmAtan2Slow(float y, float x) {
    return atan2f(y, x);
}
