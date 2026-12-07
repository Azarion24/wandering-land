#pragma once

#include "raylib.h"

// ----- small math helpers -----
static inline float fclamp(float x, float a, float b) { return (x < a) ? a : (x > b) ? b : x; }

static inline float deg2rad(float d) { return d * (float)(PI / 180.0); }
static inline float rad2deg(float r) { return r * (float)(180.0 / PI); }

static inline Color color_lerp(Color a, Color b, float t)
{
    t = fclamp(t, 0.0f, 1.0f);
    Color c = {
        (unsigned char)(a.r + (b.r - a.r) * t),
        (unsigned char)(a.g + (b.g - a.g) * t),
        (unsigned char)(a.b + (b.b - a.b) * t),
        (unsigned char)(a.a + (b.a - a.a) * t)
    };
    return c;
}
