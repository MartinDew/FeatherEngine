#pragma once
static const float PI = 3.141592654f;
static const float TWO_PI = 2 * PI;
static const float PI_RCP = 1.f / 3.141592654f;
static const float HALF_PI = PI / 2;

static const float SMALL_FLOAT_EPSILON = 1e-5f;

inline float DegreesToRadians(float degrees)
{
    return degrees * (PI / 180.0f);
}

static const float MAX_FLOAT = 3.402823466e38;
