#pragma once

#include "raylib.h"

// glowing wisp with orbiting flames: both NPCs are drawn this way
void DrawWisp(Vector3 pos, float t, Color core, Color flame, Color spark);

// the orb above Waldemar reacts to emotions in the player's message (text is ASCII-folded)
Vector3 orb_target_from_text(const char *text);
int orb_shape_from_text(const char *text); // 0 = sphere, 1 = cube, 2 = torus
