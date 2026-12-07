#include "terrain.h"

#include <math.h>
#include "raymath.h"
#include "util.h"

Vector3 gZigCenter = { 0.0f, 0.0f, 0.0f };
float gZigBaseY = 0.0f;
float gZigHalf = 22.0f;
float gZigStep = 3.0f;
float gZigStepH = 2.0f;
int gZigSteps = 7;

// Height function: dunes from a sum of waves
float dune_height(float x, float z)
{
    float h = 0.0f;
    h += 1.8f * sinf(0.08f * x + 0.03f * z);
    h += 0.9f * sinf(0.13f * x - 0.06f * z);
    h += 0.4f * sinf(0.25f * x + 0.11f * z);
    return h;
}

static float ziggurat_height(float x, float z)
{
    float dx = fabsf(x - gZigCenter.x);
    float dz = fabsf(z - gZigCenter.z);
    float r = (dx > dz) ? dx : dz;
    if (r > gZigHalf) return -10000.0f;
    int level = (int)(r / gZigStep);
    if (level >= gZigSteps) return -10000.0f;
    return gZigBaseY + (float)(gZigSteps - level) * gZigStepH;
}

static float ziggurat_stairs_height(float x, float z)
{
    float stepH = gZigStepH * 0.5f;
    float stepD = gZigStep;
    float stairW = gZigStep * 1.4f;
    int steps = gZigSteps * 2;
    float zStart = gZigCenter.z + gZigHalf + stepD * 0.5f;
    float zEnd = zStart - steps * stepD;

    if (fabsf(x - gZigCenter.x) > stairW * 0.5f) return -10000.0f;
    if (z > zStart || z < zEnd) return -10000.0f;

    int i = (int)((zStart - z) / stepD);
    if (i < 0) i = 0;
    if (i >= steps) i = steps - 1;
    return gZigBaseY + (float)(i + 1) * stepH;
}

float ground_height(float x, float z)
{
    float h = dune_height(x, z);
    float zh = ziggurat_height(x, z);
    float sh = ziggurat_stairs_height(x, z);
    if (zh > h) h = zh;
    if (sh > h) h = sh;
    return h;
}

void draw_ziggurat(void)
{
    Color baseCol = (Color){ 120, 110, 95, 255 };
    for (int i = 0; i < gZigSteps; i++)
    {
        float half = gZigHalf - (float)i * gZigStep;
        if (half <= 0.0f) break;
        float h = gZigStepH;
        float y = gZigBaseY + (float)i * gZigStepH + h * 0.5f;
        Vector3 size = (Vector3){ half * 2.0f, h, half * 2.0f };
        Vector3 pos = (Vector3){ gZigCenter.x, y, gZigCenter.z };
        DrawCubeV(pos, size, baseCol);
        DrawCubeWiresV(pos, size, (Color){ 80, 75, 65, 255 });
    }

    // simple stairs on the +Z side
    {
        float stepH = gZigStepH * 0.5f;
        float stepD = gZigStep;
        float stairW = gZigStep * 1.4f;
        int steps = gZigSteps * 2;
        for (int i = 0; i < steps; i++)
        {
            float y = gZigBaseY + (i + 0.5f) * stepH;
            float z = gZigCenter.z + gZigHalf + stepD * 0.5f - i * stepD;
            Vector3 size = (Vector3){ stairW, stepH, stepD };
            Vector3 pos = (Vector3){ gZigCenter.x, y, z };
            DrawCubeV(pos, size, (Color){ 110, 100, 85, 255 });
            DrawCubeWiresV(pos, size, (Color){ 70, 65, 55, 255 });
        }
    }

    // small building on the top
    {
        float topHalf = gZigHalf - (float)(gZigSteps - 1) * gZigStep;
        if (topHalf < 4.0f) topHalf = 4.0f;
        float roofH = gZigStepH * 1.4f;
        Vector3 size = (Vector3){ topHalf * 0.8f, roofH, topHalf * 0.8f };
        Vector3 pos = (Vector3){ gZigCenter.x, gZigBaseY + gZigSteps * gZigStepH + roofH * 0.5f, gZigCenter.z };
        DrawCubeV(pos, size, (Color){ 130, 120, 105, 255 });
        DrawCubeWiresV(pos, size, (Color){ 90, 85, 75, 255 });
    }
}

// approximate terrain normal (central differences)
Vector3 dune_normal(float x, float z)
{
    const float eps = 0.5f;
    float hL = dune_height(x - eps, z);
    float hR = dune_height(x + eps, z);
    float hD = dune_height(x, z - eps);
    float hU = dune_height(x, z + eps);
    Vector3 n = { hL - hR, 2.0f * eps, hD - hU };
    return Vector3Normalize(n);
}

// normal of triangle (a, b, c)
static Vector3 tri_normal(Vector3 a, Vector3 b, Vector3 c)
{
    Vector3 ab = Vector3Subtract(b, a);
    Vector3 ac = Vector3Subtract(c, a);
    Vector3 n  = Vector3CrossProduct(ab, ac);
    return Vector3Normalize(n);
}

// terrain mesh generation
Mesh GenDuneMesh(int gridSize, float cellSize)
{
    int vertsPerSide = gridSize;
    int quadPerSide  = gridSize - 1;

    int vertexCount   = vertsPerSide * vertsPerSide;
    int triangleCount = quadPerSide * quadPerSide * 2;

    Mesh mesh = {0};
    mesh.vertexCount   = vertexCount;
    mesh.triangleCount = triangleCount;

    mesh.vertices  = (float *)MemAlloc(vertexCount * 3 * sizeof(float));
    mesh.normals   = (float *)MemAlloc(vertexCount * 3 * sizeof(float));
    mesh.texcoords = (float *)MemAlloc(vertexCount * 2 * sizeof(float));
    mesh.indices   = (unsigned short *)MemAlloc(triangleCount * 3 * sizeof(unsigned short));
    mesh.colors    = (unsigned char *)MemAlloc(vertexCount * 4 * sizeof(unsigned char));

    float half = (vertsPerSide - 1) * cellSize * 0.5f;

    // 1) vertices + uv + initial normals + colors
    for (int z = 0; z < vertsPerSide; z++)
    {
        for (int x = 0; x < vertsPerSide; x++)
        {
            int i = z * vertsPerSide + x;

            float wx = (x * cellSize) - half;
            float wz = (z * cellSize) - half;
            float wy = dune_height(wx, wz);

            mesh.vertices[i*3 + 0] = wx;
            mesh.vertices[i*3 + 1] = wy;
            mesh.vertices[i*3 + 2] = wz;

            // UV (no textures yet)
            mesh.texcoords[i*2 + 0] = (float)x / (float)(vertsPerSide - 1);
            mesh.texcoords[i*2 + 1] = (float)z / (float)(vertsPerSide - 1);

            // normals are computed later
            mesh.normals[i*3 + 0] = 0.0f;
            mesh.normals[i*3 + 1] = 0.0f;
            mesh.normals[i*3 + 2] = 0.0f;

            // color by height (makes dunes readable)
            float t = fclamp((wy + 4.0f) / 8.0f, 0.0f, 1.0f);
            unsigned char r = (unsigned char)(175 + 70*t);
            unsigned char g = (unsigned char)(120 + 70*t);
            unsigned char b = (unsigned char)(70 + 45*t);

            mesh.colors[i*4 + 0] = r;
            mesh.colors[i*4 + 1] = g;
            mesh.colors[i*4 + 2] = b;
            mesh.colors[i*4 + 3] = 255;
        }
    }

    // 2) indices
    int idx = 0;
    for (int z = 0; z < quadPerSide; z++)
    {
        for (int x = 0; x < quadPerSide; x++)
        {
            unsigned short i0 = (unsigned short)( z      * vertsPerSide + x );
            unsigned short i1 = (unsigned short)( z      * vertsPerSide + x + 1 );
            unsigned short i2 = (unsigned short)((z + 1) * vertsPerSide + x );
            unsigned short i3 = (unsigned short)((z + 1) * vertsPerSide + x + 1 );

            // tri 1: i0 i2 i1
            mesh.indices[idx++] = i0;
            mesh.indices[idx++] = i2;
            mesh.indices[idx++] = i1;

            // tri 2: i1 i2 i3
            mesh.indices[idx++] = i1;
            mesh.indices[idx++] = i2;
            mesh.indices[idx++] = i3;
        }
    }

    // 3) normals: accumulate from triangles
    for (int t = 0; t < triangleCount; t++)
    {
        unsigned short ia = mesh.indices[t*3 + 0];
        unsigned short ib = mesh.indices[t*3 + 1];
        unsigned short ic = mesh.indices[t*3 + 2];

        Vector3 a = { mesh.vertices[ia*3+0], mesh.vertices[ia*3+1], mesh.vertices[ia*3+2] };
        Vector3 b = { mesh.vertices[ib*3+0], mesh.vertices[ib*3+1], mesh.vertices[ib*3+2] };
        Vector3 c = { mesh.vertices[ic*3+0], mesh.vertices[ic*3+1], mesh.vertices[ic*3+2] };

        Vector3 n = tri_normal(a, b, c);

        mesh.normals[ia*3+0] += n.x; mesh.normals[ia*3+1] += n.y; mesh.normals[ia*3+2] += n.z;
        mesh.normals[ib*3+0] += n.x; mesh.normals[ib*3+1] += n.y; mesh.normals[ib*3+2] += n.z;
        mesh.normals[ic*3+0] += n.x; mesh.normals[ic*3+1] += n.y; mesh.normals[ic*3+2] += n.z;
    }

    // normalize normals
    for (int i = 0; i < vertexCount; i++)
    {
        Vector3 n = { mesh.normals[i*3+0], mesh.normals[i*3+1], mesh.normals[i*3+2] };
        n = Vector3Normalize(n);
        mesh.normals[i*3+0] = n.x;
        mesh.normals[i*3+1] = n.y;
        mesh.normals[i*3+2] = n.z;
    }

    UploadMesh(&mesh, false);
    return mesh;
}
