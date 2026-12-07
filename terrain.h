#pragma once

#include "raylib.h"

// ziggurat placement; main sets the center and base height next to the spawn point
extern Vector3 gZigCenter;
extern float gZigBaseY;
extern float gZigHalf;
extern float gZigStep;
extern float gZigStepH;
extern int gZigSteps;

// dune height at (x, z): a sum of sine waves
float dune_height(float x, float z);
Vector3 dune_normal(float x, float z);
// walkable height: dunes, ziggurat terraces and stairs
float ground_height(float x, float z);
void draw_ziggurat(void);
// dune terrain mesh (gridSize x gridSize vertices) colored by height and uploaded to the GPU
Mesh GenDuneMesh(int gridSize, float cellSize);
