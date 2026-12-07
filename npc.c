#include "npc.h"

#include <math.h>
#include "text.h"

Vector3 orb_target_from_text(const char *text)
{
    Vector3 v = (Vector3){ 1.0f, 1.0f, 1.0f };
    if (!text || !*text) return v;

    if (str_contains_ci(text, "spokoj") || str_contains_ci(text, "cisza"))
        v = (Vector3){ 1.05f, 0.95f, 1.05f };
    else if (str_contains_ci(text, "smutek") || str_contains_ci(text, "samot") || str_contains_ci(text, "depres") || str_contains_ci(text, "przygn"))
        v = (Vector3){ 0.90f, 1.25f, 0.90f };
    else if (str_contains_ci(text, "zlosc") || str_contains_ci(text, "gniew") || str_contains_ci(text, "wsciek"))
        v = (Vector3){ 1.30f, 0.80f, 1.30f };
    else if (str_contains_ci(text, "strach") || str_contains_ci(text, "lek") || str_contains_ci(text, "niepok"))
        v = (Vector3){ 1.40f, 0.70f, 1.10f };
    else if (str_contains_ci(text, "nadzie") || str_contains_ci(text, "rado") || str_contains_ci(text, "swiat"))
        v = (Vector3){ 0.90f, 1.30f, 0.90f };
    else if (str_contains_ci(text, "sen") || str_contains_ci(text, "marze"))
        v = (Vector3){ 1.15f, 0.85f, 1.15f };

    return v;
}

int orb_shape_from_text(const char *text)
{
    if (!text || !*text) return 0;
    if (str_contains_ci(text, "ostr") || str_contains_ci(text, "zlosc") || str_contains_ci(text, "gniew"))
        return 1; // cube
    if (str_contains_ci(text, "krag") || str_contains_ci(text, "kolo") || str_contains_ci(text, "pust"))
        return 2; // torus
    if (str_contains_ci(text, "lek") || str_contains_ci(text, "strach") || str_contains_ci(text, "niepok"))
        return 2; // torus
    return 0; // sphere
}

void DrawWisp(Vector3 pos, float t, Color core, Color flame, Color spark)
{
    float bob = sinf(t * 2.2f) * 0.15f;
    Vector3 p = { pos.x, pos.y + 1.4f + bob, pos.z };

    BeginBlendMode(BLEND_ADDITIVE);
    DrawSphere(p, 0.18f, core);

    for (int i = 0; i < 6; i++)
    {
        float a = t * 1.6f + i * (float)(PI * 2.0 / 6.0);
        float r = 0.28f + 0.05f * sinf(t * 3.0f + i);
        Vector3 f = { p.x + cosf(a) * r, p.y + 0.05f * sinf(t * 2.5f + i), p.z + sinf(a) * r };
        float sz = 0.08f + 0.03f * sinf(t * 4.0f + i);
        DrawSphereEx(f, sz, 6, 6, flame);
    }

    DrawSphereEx((Vector3){ p.x, p.y + 0.12f, p.z }, 0.10f, 6, 6, spark);
    EndBlendMode();
}
