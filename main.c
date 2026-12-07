#include "raylib.h"
#include "raymath.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <string.h>
#include <ctype.h>
#include "npc.h"
#include "shader.h"
#include "sky.h"
#include "terrain.h"
#include "text.h"
#include "util.h"
#if defined(_WIN32)
#include "gpt_client.h"
#endif

int main(void)
{
    InitWindow(1280, 720, "Wandering Land - dunes v0");
    SetTargetFPS(60);
    // ESC is handled in the loop: closes the dialog if open, otherwise quits
    SetExitKey(KEY_NULL);

    // chat font needs Polish letters, which raylib's default font lacks; fall back to a stock Windows font
    const char *fontPaths[] = {
        "assets/fonts/DejaVuSans.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/arial.ttf"
    };
    for (int f = 0; f < (int)(sizeof(fontPaths)/sizeof(fontPaths[0])) && !gUiFontLoaded; f++)
    {
        if (!FileExists(fontPaths[f])) continue;
        int codepoints[128 + 18];
        int count = 0;
        for (int c = 32; c <= 126; c++) codepoints[count++] = c;
        for (int i = 0; i < gPolishCodepointCount; i++) codepoints[count++] = gPolishCodepoints[i];
        gUiFont = LoadFontEx(fontPaths[f], 28, codepoints, count);
        if (gUiFont.texture.id == 0) continue;
        SetTextureFilter(gUiFont.texture, TEXTURE_FILTER_BILINEAR);
        gUiFontLoaded = true;
    }

    InitAudioDevice();
#if defined(_MSC_VER)
    _tzset();
#else
    tzset();
#endif

    // Camera: walking on terrain
    Camera3D cam = {0};
    cam.position   = (Vector3){ 12.0f, 2.0f, 12.0f };
    cam.target     = (Vector3){ 0.0f, 2.0f, 0.0f };
    cam.up         = (Vector3){ 0.0f, 1.0f, 0.0f };
    cam.fovy       = 60.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    DisableCursor();

    // Shader
    Shader sh = LoadShaderFromMemory(sceneVsCode, sceneFsCode);
    int locLightDir = GetShaderLocation(sh, "lightDir");
    int locViewPos = GetShaderLocation(sh, "viewPos");
    int locAmbient = GetShaderLocation(sh, "ambientStrength");
    int locSunIntensity = GetShaderLocation(sh, "sunIntensity");
    int locFogColor = GetShaderLocation(sh, "fogColor");
    int locFogStart = GetShaderLocation(sh, "fogStart");
    int locFogEnd   = GetShaderLocation(sh, "fogEnd");
    int locPointPos = GetShaderLocation(sh, "pointPos");
    int locPointColor = GetShaderLocation(sh, "pointColor");
    int locPointRange = GetShaderLocation(sh, "pointRange");
    int locPointIntensity = GetShaderLocation(sh, "pointIntensity");
    int locSpecBoost = GetShaderLocation(sh, "specBoost");

    Vector3 lightDir = (Vector3){ -0.4f, -1.0f, -0.2f };
    float ambientInit = 0.35f;
    float sunIntInit = 1.0f;
    Vector3 fogColor = (Vector3){ 0.65f, 0.70f, 0.75f };
    float fogStart = 45.0f;
    float fogEnd   = 120.0f;

    SetShaderValue(sh, locLightDir, &lightDir, SHADER_UNIFORM_VEC3);
    SetShaderValue(sh, locAmbient, &ambientInit, SHADER_UNIFORM_FLOAT);
    SetShaderValue(sh, locSunIntensity, &sunIntInit, SHADER_UNIFORM_FLOAT);
    SetShaderValue(sh, locFogColor, &fogColor, SHADER_UNIFORM_VEC3);
    SetShaderValue(sh, locFogStart, &fogStart, SHADER_UNIFORM_FLOAT);
    SetShaderValue(sh, locFogEnd,   &fogEnd,   SHADER_UNIFORM_FLOAT);
    {
        float specBoostInit = 0.0f;
        SetShaderValue(sh, locSpecBoost, &specBoostInit, SHADER_UNIFORM_FLOAT);
    }


    // Terrain
    const int duneGrid = 200;
    const float duneCell = 4.5f; // 3x larger area without more triangles
    const float duneHalf = (duneGrid - 1) * duneCell * 0.5f;
    Mesh duneMesh = GenDuneMesh(duneGrid, duneCell);
    Model duneModel = LoadModelFromMesh(duneMesh);
    duneModel.materials[0].shader = sh;
    // do NOT set maps[DIFFUSE].color, the color comes from mesh.colors

    // floating "slab" (placeholder)
    const float slabSizeX = 17.0f;
    const float slabSizeZ = 17.0f;
    Model orbSphere = LoadModelFromMesh(GenMeshSphere(slabSizeX * 0.5f, 32, 32));
    Model orbCube = LoadModelFromMesh(GenMeshCube(slabSizeX * 0.9f, slabSizeX * 0.9f, slabSizeX * 0.9f));
    Model orbTorus = LoadModelFromMesh(GenMeshTorus(slabSizeX * 0.25f, slabSizeX * 0.10f, 16, 32));

    orbSphere.materials[0].shader = sh;
    orbCube.materials[0].shader = sh;
    orbTorus.materials[0].shader = sh;

    orbSphere.materials[0].maps[MATERIAL_MAP_DIFFUSE].color = (Color){ 120, 130, 140, 255 };
    orbCube.materials[0].maps[MATERIAL_MAP_DIFFUSE].color = (Color){ 120, 130, 140, 255 };
    orbTorus.materials[0].maps[MATERIAL_MAP_DIFFUSE].color = (Color){ 120, 130, 140, 255 };
    Vector3 slabPos = (Vector3){ 0.0f, 22.5f, -8.0f };
    const float slabBaseY = slabPos.y;
    const float slabBobAmp = 1.2f;
    const float slabBobSpeed = 0.8f;
    Vector3 orbScale = (Vector3){ 1.0f, 1.0f, 1.0f };
    Vector3 orbTarget = (Vector3){ 1.0f, 1.0f, 1.0f };
    const float orbMorphSpeed = 3.2f;
    int orbShape = 0; // 0=sphere, 1=cube, 2=torus


    Vector3 torchOffsets[] = {
        { -slabSizeX * 0.5f, 0.0f, -slabSizeZ * 0.5f },
        {  slabSizeX * 0.5f, 0.0f, -slabSizeZ * 0.5f },
        { -slabSizeX * 0.5f, 0.0f,  slabSizeZ * 0.5f },
        {  slabSizeX * 0.5f, 0.0f,  slabSizeZ * 0.5f }
    };

    // walking controls
    Vector3 camPos = cam.position;
    const Vector3 spawnPos = cam.position;
    {
        Vector3 spawnForward = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
        gZigCenter = Vector3Add(spawnPos, Vector3Scale(spawnForward, -28.0f));
        gZigCenter.y = 0.0f;
        gZigSteps = (int)(gZigHalf / gZigStep);
        if (gZigSteps < 1) gZigSteps = 1;
        gZigBaseY = dune_height(gZigCenter.x, gZigCenter.z);
    }
    float camYaw = 0.0f;
    float camPitch = 0.0f;
    const float camSpeed = 6.5f;
    const float mouseSens = 0.0025f;
    const float eyeHeight = 1.7f;
    float jumpVel = 0.0f;
    float jumpOffset = 0.0f;
    const float gravity = 16.0f;

    float talkTimer = 0.0f;
    bool dialogOpen = false;
    int dialogMode = 0; // 0=static, 1=GPT
    int dialogIndex = 0;
    int dialogNode = 0;
    const char *playerLine = NULL;
    const char *npcLine = NULL;
#if defined(_WIN32)
    char gptLine[GPT_RESULT_CAP] = {0};
#endif
    char chatLines[CHAT_HISTORY_CAP][CHAT_MSG_CAP] = {0};
    int chatCount = 0;
    int chatScrollLines = 0;
    char inputBuf[140] = {0};
    int inputLen = 0;
#if defined(_WIN32)
    GptRequest *gptReq = NULL;
    int gptPendingLine = -1;
    GptRequest *gptCheckReq = NULL;
    int gptCheckStatus = 0; // 0=pending/none, 1=ok, -1=fail, -2=no or invalid API key
    char gptCheckLine[256] = {0};
    float gptCheckTimer = 0.0f;
    int gptCheckAttempts = 0;
    float gptCheckRetry = 0.0f;
    bool gptAvailable = true;
    float gptOfflineMsg = 0.0f;
    float gptStatusMsg = 0.0f;
    char gptLastError[220] = {0};
    float gptErrorTimer = 0.0f;
#endif
    float titleTimer = 0.0f;
    const float titleHold = 2.0f;
    const float titleFade = 1.2f;
    const float titleDuration = 2.0f + 1.2f;
    const float titleMaxWait = 10.0f;
    float titleHoldTimer = -1.0f;
    // start on the title; the API key screen is shown only if the connection check reports no/invalid key
    int screenState = 1; // 0=api, 1=title, 2=game
    bool apiKeySkipped = false; // player chose to play without a key, do not ask again
    char apiKeyBuf[260] = {0};
    int apiKeyLen = 0;
    int apiCaret = 0;
    int apiViewStart = 0;
    float apiRepeatTimer = 0.0f;
    int apiRepeatDir = 0; // -1 left, 1 right
    float apiBackspaceTimer = 0.0f;
    int prevScreenState = -1;
    bool apiInputActive = false;
    float apiBlink = 0.0f;
    float waveTimer = 0.0f;
    int wavePlayed = 0;

    typedef struct DialogNode {
        const char *npc;
        const char *opt[5];
        int next[5];
    } DialogNode;

    // -1 = end, -2 = stay, -3 = back to root
    DialogNode nodes[] = {
        {
            "No elo. Czego chcesz?",
            {
                "Hej, wszystko gra?",
                "Skad ta kula?",
                "Co tu robisz o tej porze?",
                "Widzialem dziwne swiatlo.",
                "[KONIEC]"
            },
            { 1, 2, 3, 4, -1 }
        },
        {
            "Wszystko gra. Jest cicho.",
            {
                "Wygladasz na zmeczonego.",
                "Jak dlugo tu jestes?",
                "Jest tu niebezpiecznie?",
                "Powrot.",
                "[KONIEC]"
            },
            { -2, 6, 7, -3, -1 }
        },
        {
            "Zawsze tu byla. Po prostu ja zauwazylismy.",
            {
                "Kto ja zbudowal?",
                "Moge tam wejsc?",
                "Dlaczego lewituje?",
                "Powrot.",
                "[KONIEC]"
            },
            { 8, 9, 10, -3, -1 }
        },
        {
            "Patrze. Ktos musi.",
            {
                "Na co patrzysz?",
                "W ogole stad odchodzisz?",
                "Potrzebujesz pomocy?",
                "Powrot.",
                "[KONIEC]"
            },
            { 11, 12, 13, -3, -1 }
        },
        {
            "To swiatlo nie jest dla ciebie.",
            {
                "Widziales je wczesniej?",
                "Skad sie bierze?",
                "Jest niebezpieczne?",
                "Powrot.",
                "[KONIEC]"
            },
            { 14, 15, 16, -3, -1 }
        },
        {
            "Trzymaj sie cieplych rzeczy.",
            {
                "Jak pochodnie?",
                "A jak zgasna?",
                "Jest tu bezpieczne miejsce?",
                "Powrot.",
                "[KONIEC]"
            },
            { 17, 18, 19, -3, -1 }
        },
        {
            "Dni sie tu zlewaja. Przestalem liczyc.",
            { "Powrot.", "[KONIEC]", "", "", "" },
            { -3, -1, -2, -2, -2 }
        },
        {
            "Piasek szybko chowa slady. Uwazaj.",
            { "Powrot.", "[KONIEC]", "", "", "" },
            { -3, -1, -2, -2, -2 }
        },
        {
            "Nikt sie do niej nie przyznaje. I to problem.",
            { "Powrot.", "[KONIEC]", "", "", "" },
            { -3, -1, -2, -2, -2 }
        },
        {
            "Jesli dasz rade. Rusza sie, gdy ty sie ruszasz.",
            { "Powrot.", "[KONIEC]", "", "", "" },
            { -3, -1, -2, -2, -2 }
        },
        {
            "Ona chce lewitowac. Tylko tyle.",
            { "Powrot.", "[KONIEC]", "", "", "" },
            { -3, -1, -2, -2, -2 }
        },
        {
            "Horyzont. Cisza. Zle gwiazdy.",
            { "Powrot.", "[KONIEC]", "", "", "" },
            { -3, -1, -2, -2, -2 }
        },
        {
            "Tylko gdy robi sie zbyt jasno.",
            { "Powrot.", "[KONIEC]", "", "", "" },
            { -3, -1, -2, -2, -2 }
        },
        {
            "Najpierw pomoz sobie.",
            { "Powrot.", "[KONIEC]", "", "", "" },
            { -3, -1, -2, -2, -2 }
        },
        {
            "Tak. Z kazdym razem jest blizej.",
            { "Powrot.", "[KONIEC]", "", "", "" },
            { -3, -1, -2, -2, -2 }
        },
        {
            "Z wydm. Z dolu.",
            { "Powrot.", "[KONIEC]", "", "", "" },
            { -3, -1, -2, -2, -2 }
        },
        {
            "Wszystko tu jest niebezpieczne.",
            { "Powrot.", "[KONIEC]", "", "", "" },
            { -3, -1, -2, -2, -2 }
        },
        {
            "Tak. I trzymaj sie ludzi.",
            { "Powrot.", "[KONIEC]", "", "", "" },
            { -3, -1, -2, -2, -2 }
        },
        {
            "Wtedy uciekaj.",
            { "Powrot.", "[KONIEC]", "", "", "" },
            { -3, -1, -2, -2, -2 }
        },
        {
            "Juz nie.",
            { "Powrot.", "[KONIEC]", "", "", "" },
            { -3, -1, -2, -2, -2 }
        }
    };


    Music music = LoadMusicStream("assets/audio/creepyloop-v2.ogg");
    music.looping = true;
    SetMusicVolume(music, 0.35f);
    PlayMusicStream(music);

    Sound mumble = LoadSound("assets/audio/whisper-1.ogg");
    SetSoundVolume(mumble, 0.5f);
    float mumbleTimer = 0.0f;

    while (!WindowShouldClose())
    {
        if (!dialogOpen && IsKeyPressed(KEY_ESCAPE)) break;
        float dt = GetFrameTime();
        if (screenState != prevScreenState)
        {
            if (screenState == 0) ShowCursor();
            else DisableCursor();
            if (screenState == 1)
            {
#if defined(_WIN32)
                // always check: with no key typed, the server uses its own key (OPENAI_API_KEY)
                if (gptCheckReq) gpt_request_free(gptCheckReq);
                gptCheckReq = gpt_check_start(apiKeyBuf);
                gptCheckStatus = 0;
                gptCheckLine[0] = '\0';
                gptCheckTimer = 0.0f;
                gptCheckAttempts = 1;
                gptCheckRetry = 0.6f;
#endif
            }
            prevScreenState = screenState;
        }
        if (screenState == 1)
        {
            titleTimer += dt;
#if defined(_WIN32)
            // titleHoldTimer starts once the connection check has finished
            if (titleHoldTimer >= 0.0f)
            {
                titleHoldTimer += dt;
                if (titleHoldTimer >= titleHold + titleFade)
                {
                    screenState = 2;
                }
            }
            else if (titleTimer >= titleDuration + titleMaxWait)
            {
                // fallback: if check never returns, move on
                screenState = 2;
            }
#else
            if (titleTimer >= titleHold + titleFade) screenState = 2;
#endif
        }

#if defined(_WIN32)
        if (gptOfflineMsg > 0.0f) gptOfflineMsg -= dt;
        if (gptStatusMsg > 0.0f) gptStatusMsg -= dt;
        if (gptErrorTimer > 0.0f) gptErrorTimer -= dt;
#endif
        {
            float t = fclamp(dt * orbMorphSpeed, 0.0f, 1.0f);
            orbScale = Vector3Lerp(orbScale, orbTarget, t);
        }
        UpdateMusicStream(music);
        Vector2 md = GetMouseDelta();
        camYaw   -= md.x * mouseSens;
        camPitch -= md.y * mouseSens;
        camPitch = fclamp(camPitch, -1.2f, 1.2f);

        Vector3 forwardXZ = { sinf(camYaw), 0.0f, cosf(camYaw) };
        Vector3 rightXZ   = { cosf(camYaw), 0.0f, -sinf(camYaw) };

        if (!dialogOpen && screenState == 2)
        {
            if (IsKeyDown(KEY_W)) camPos = Vector3Add(camPos, Vector3Scale(forwardXZ, camSpeed * dt));
            if (IsKeyDown(KEY_S)) camPos = Vector3Subtract(camPos, Vector3Scale(forwardXZ, camSpeed * dt));
            if (IsKeyDown(KEY_D)) camPos = Vector3Subtract(camPos, Vector3Scale(rightXZ, camSpeed * dt));
            if (IsKeyDown(KEY_A)) camPos = Vector3Add(camPos, Vector3Scale(rightXZ, camSpeed * dt));
        }

        if (fabsf(camPos.x) > duneHalf || fabsf(camPos.z) > duneHalf)
        {
            camPos.x = spawnPos.x;
            camPos.z = spawnPos.z;
            jumpOffset = 0.0f;
            jumpVel = 0.0f;
        }

        float groundY = ground_height(camPos.x, camPos.z);
        if (!dialogOpen && screenState == 2 && jumpOffset <= 0.0f && IsKeyPressed(KEY_SPACE))
        {
            jumpVel = 6.5f;
        }
        jumpVel -= gravity * dt;
        jumpOffset += jumpVel * dt;
        if (jumpOffset < 0.0f)
        {
            jumpOffset = 0.0f;
            jumpVel = 0.0f;
        }
        camPos.y = groundY + eyeHeight + jumpOffset;

        Vector3 forward = {
            sinf(camYaw) * cosf(camPitch),
            sinf(camPitch),
            cosf(camYaw) * cosf(camPitch)
        };
        cam.position = camPos;
        cam.target = Vector3Add(camPos, forward);

        Vector3 dudePos = { slabPos.x, 0.0f, slabPos.z };
        dudePos.y = dune_height(dudePos.x, dudePos.z);
        Vector3 redPos = (Vector3){ -dudePos.x, 0.0f, -dudePos.z };
        redPos.y = dune_height(redPos.x, redPos.z);
        float talkDist = Vector3Distance(camPos, dudePos);
        float talkDistRed = Vector3Distance(camPos, redPos);
        bool nearNpc = (talkDist < 3.5f);
        bool nearGpt = (talkDistRed < 3.5f);
        Vector3 toNpc = Vector3Normalize(Vector3Subtract(dudePos, camPos));
        Vector3 camFwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
        float lookDot = Vector3DotProduct(camFwd, toNpc);
        if (!dialogOpen && screenState == 2 && (nearNpc || nearGpt) && IsKeyPressed(KEY_E))
        {
            dialogOpen = true;
            dialogMode = nearGpt ? 1 : 0;
            playerLine = NULL;
            npcLine = NULL;
            dialogIndex = 0;
            dialogNode = 0;
            if (dialogMode == 0) npcLine = nodes[dialogNode].npc;
#if defined(_WIN32)
            if (dialogMode == 1) gpt_reset();
            if (dialogMode == 1 && !gptAvailable) gptOfflineMsg = 2.0f;
#endif
            chatCount = 0;
            chatScrollLines = 0;
            inputLen = 0;
            inputBuf[0] = '\0';
            if (dialogMode == 1) chat_push(chatLines, &chatCount, "WALDEMAR: ...");
            chatScrollLines = 0;
        }
        if (dialogOpen)
        {
            if (IsKeyPressed(KEY_ZERO) || IsKeyPressed(KEY_ESCAPE))
            {
                dialogOpen = false;
                playerLine = NULL;
                npcLine = NULL;
                StopSound(mumble);
                mumbleTimer = 0.0f;
#if defined(_WIN32)
                if (dialogMode == 1) gpt_reset();
                if (gptReq)
                {
                    gpt_request_free(gptReq);
                    gptReq = NULL;
                    gptPendingLine = -1;
                }
#endif
                inputLen = 0;
                inputBuf[0] = '\0';
            }
            else
            {
                if (dialogMode == 1)
                {
                    if (gptReq)
                    {
                        if (gpt_request_poll(gptReq, gptLine, (int)sizeof(gptLine)))
                        {
                            if (gptPendingLine >= 0 && gptPendingLine < chatCount)
                            {
                                if (gptLine[0])
                                {
                                    chat_sanitize(gptLine);
                                    if (strncmp(gptLine, "HTTP ", 5) == 0 || strncmp(gptLine, "error:", 6) == 0)
                                    {
                                        snprintf(chatLines[gptPendingLine], CHAT_MSG_CAP, "WALDEMAR: (blad polaczenia)");
                                        snprintf(gptLastError, sizeof(gptLastError), "%.200s", gptLine);
                                        gptErrorTimer = 6.0f;
                                    }
                                    else
                                    {
                                        snprintf(chatLines[gptPendingLine], CHAT_MSG_CAP, "WALDEMAR: %s", gptLine);
                                    }
                                }
                                else
                                    snprintf(chatLines[gptPendingLine], CHAT_MSG_CAP, "WALDEMAR: (brak odpowiedzi)");
                            }
                            gpt_request_free(gptReq);
                            gptReq = NULL;
                            gptPendingLine = -1;
                            chatScrollLines = 0;
                        }
                    }
                    // text input (GPT)
                    int ch = GetCharPressed();
                    while (ch > 0)
                    {
                        // ASCII + Polish letters (the chat font has nothing else); stored as UTF-8
                        bool polish = false;
                        for (int i = 0; i < gPolishCodepointCount; i++)
                            if (ch == gPolishCodepoints[i]) polish = true;
                        if ((ch >= 32 && ch <= 126) || polish)
                        {
                            int size = 0;
                            const char *utf8 = CodepointToUTF8(ch, &size);
                            if (inputLen + size < (int)sizeof(inputBuf))
                            {
                                memcpy(inputBuf + inputLen, utf8, size);
                                inputLen += size;
                                inputBuf[inputLen] = '\0';
                            }
                        }
                        ch = GetCharPressed();
                    }
                    if (IsKeyPressed(KEY_BACKSPACE) && inputLen > 0)
                    {
                        // remove the whole UTF-8 character, not just its last byte
                        do { inputLen--; } while (inputLen > 0 && ((unsigned char)inputBuf[inputLen] & 0xC0) == 0x80);
                        inputBuf[inputLen] = '\0';
                    }
                    if (IsKeyPressed(KEY_ENTER) && inputLen > 0)
                    {
                        if (str_ieq(inputBuf, "koniec"))
                        {
                            dialogOpen = false;
                            playerLine = NULL;
                            npcLine = NULL;
                            StopSound(mumble);
                            mumbleTimer = 0.0f;
#if defined(_WIN32)
                            if (dialogMode == 1) gpt_reset();
                            if (gptReq)
                            {
                                gpt_request_free(gptReq);
                                gptReq = NULL;
                                gptPendingLine = -1;
                            }
#endif
                            inputLen = 0;
                            inputBuf[0] = '\0';
                            continue;
                        }
                        if (!gptReq)
                        {
                            char userLine[CHAT_LINE_CAP + 32];
                            snprintf(userLine, sizeof(userLine), "TY: %s", inputBuf);
                            chat_push(chatLines, &chatCount, userLine);
                            chat_push(chatLines, &chatCount, "WALDEMAR: ...");
                            chatScrollLines = 0;
                            gptPendingLine = chatCount - 1;
#if defined(_WIN32)
                            char folded[sizeof(inputBuf)];
                            fold_polish_ascii(inputBuf, folded, (int)sizeof(folded));
                            orbTarget = orb_target_from_text(folded);
                            orbShape = orb_shape_from_text(folded);
                            gptReq = gpt_request_start(inputBuf, apiKeyBuf);
#endif
                            if (!gptReq)
                            {
                                if (gptPendingLine >= 0 && gptPendingLine < chatCount)
                                    snprintf(chatLines[gptPendingLine], CHAT_MSG_CAP, "WALDEMAR: (brak odpowiedzi)");
                                gptPendingLine = -1;
                            }
                        }
                        inputLen = 0;
                        inputBuf[0] = '\0';
                    }
                }
                else
                {
                    if (IsKeyPressed(KEY_UP)) dialogIndex = (dialogIndex + 4) % 5;
                    if (IsKeyPressed(KEY_DOWN)) dialogIndex = (dialogIndex + 1) % 5;
                    if (IsKeyPressed(KEY_ONE)) dialogIndex = 0;
                    if (IsKeyPressed(KEY_TWO)) dialogIndex = 1;
                    if (IsKeyPressed(KEY_THREE)) dialogIndex = 2;
                    if (IsKeyPressed(KEY_FOUR)) dialogIndex = 3;
                    if (IsKeyPressed(KEY_FIVE)) dialogIndex = 4;
                    if (IsKeyPressed(KEY_ENTER))
                    {
                        int next = nodes[dialogNode].next[dialogIndex];
                        const char *opt = nodes[dialogNode].opt[dialogIndex];
                        if (opt && opt[0] != '\0') playerLine = opt;
                        if (next == -1)
                        {
                            dialogOpen = false;
                            playerLine = NULL;
                            npcLine = NULL;
                            StopSound(mumble);
                            mumbleTimer = 0.0f;
#if defined(_WIN32)
                            if (dialogMode == 1) gpt_reset();
#endif
                        }
                        else if (next == -3)
                        {
                            dialogNode = 0;
                            npcLine = nodes[dialogNode].npc;
                            PlaySound(mumble);
                            mumbleTimer = 5.0f;
                        }
                        else if (next == -2)
                        {
                            npcLine = nodes[dialogNode].npc;
                            PlaySound(mumble);
                            mumbleTimer = 5.0f;
                        }
                        else
                        {
                            dialogNode = next;
                            npcLine = nodes[dialogNode].npc;
                            PlaySound(mumble);
                            mumbleTimer = 5.0f;
                        }
                    }
                }
            }
        }
        if (talkDist > 6.0f) wavePlayed = 0;
        if (!wavePlayed && talkDist < 4.5f && lookDot > 0.85f)
        {
            waveTimer = 1.1f;
            wavePlayed = 1;
        }
        if (talkTimer > 0.0f) talkTimer -= dt;
        if (mumbleTimer > 0.0f)
        {
            mumbleTimer -= dt;
            if (mumbleTimer <= 0.0f) StopSound(mumble);
        }
        if (waveTimer > 0.0f) waveTimer -= dt;

        float t = (float)GetTime();
        const float torchHeight = 1.4f;
        const float torchEmbed = 0.6f;

        time_t now = time(NULL);
        struct tm *lt = localtime(&now);
        char timeBuf[32] = "??:??:??";
        char dateBuf[32] = "????-??-??";
        char tzLine[64] = "TZ: UTC?";
        if (lt)
        {
            strftime(timeBuf, sizeof(timeBuf), "%H:%M:%S", lt);
            strftime(dateBuf, sizeof(dateBuf), "%Y-%m-%d", lt);
        }

        // real sun cycle for Wroclaw (lat/lon)
        const float wroLat = 51.1079f;
        const float wroLon = 17.0385f;
        int wroOffsetMin = wroclaw_offset_minutes(now);
        time_t wroTime = now + wroOffsetMin * 60;
        struct tm *wro = gmtime(&wroTime);
        float sunElev = 0.0f;
        float sunAz = 0.0f;
        if (wro)
        {
            int dayOfYear = wro->tm_yday + 1;
            float localMinutes = (float)(wro->tm_hour * 60 + wro->tm_min) + wro->tm_sec / 60.0f;
            sun_position(wroLat, wroLon, dayOfYear, localMinutes, (float)wroOffsetMin, &sunElev, &sunAz);
        }
        float dayFactor = fclamp((sunElev + 6.0f) / 12.0f, 0.0f, 1.0f);
        float sunInt = dayFactor;
        float ambient = 0.08f + 0.27f * dayFactor;
        int torchOn = (sunElev < -0.5f) ? 1 : 0;

        // torch point lights (must come after torchOn is known)
        Vector3 pointPos[4];
        Vector3 pointColor[4];
        float pointRange[4];
        float pointIntensity[4];
        for (int i = 0; i < 4; i++)
        {
            Vector3 p = Vector3Add(slabPos, torchOffsets[i]);
            float groundY = dune_height(p.x, p.z);
            Vector3 n = dune_normal(p.x, p.z);
            Vector3 groundPos = (Vector3){ p.x, groundY, p.z };
            Vector3 basePos = Vector3Subtract(groundPos, Vector3Scale(n, torchEmbed));
            Vector3 topPos = Vector3Add(basePos, Vector3Scale(n, torchHeight));
            pointPos[i] = Vector3Add(topPos, Vector3Scale(n, 0.15f));
            float flicker = 0.9f + 0.1f * (sinf(t * 3.5f + i * 1.2f) + 0.5f * sinf(t * 7.1f + i));
            pointColor[i] = (Vector3){ 1.4f, 0.85f - 0.1f * (float)i / 3.0f, 0.35f };
            pointRange[i] = 9.0f;
            pointIntensity[i] = torchOn ? (2.0f * flicker) : 0.0f;
        }

        SetShaderValueV(sh, locPointPos, pointPos, SHADER_UNIFORM_VEC3, 4);
        SetShaderValueV(sh, locPointColor, pointColor, SHADER_UNIFORM_VEC3, 4);
        SetShaderValueV(sh, locPointRange, pointRange, SHADER_UNIFORM_FLOAT, 4);
        SetShaderValueV(sh, locPointIntensity, pointIntensity, SHADER_UNIFORM_FLOAT, 4);

        snprintf(tzLine, sizeof(tzLine), "TZ: UTC%+02d", wroOffsetMin / 60);

        float sunAzRad = deg2rad(sunAz);
        float sunElRad = deg2rad(sunElev);
        Vector3 sunDir = {
            sinf(sunAzRad) * cosf(sunElRad),
            sinf(sunElRad),
            cosf(sunAzRad) * cosf(sunElRad)
        };
        Vector3 lightDir = Vector3Scale(sunDir, -1.0f);

        Color skyTopDay = (Color){ 150, 195, 235, 255 };
        Color skyBotDay = (Color){ 85, 140, 200, 255 };
        Color skyTopNight = (Color){ 10, 15, 30, 255 };
        Color skyBotNight = (Color){ 2, 5, 12, 255 };
        Color skyTop = color_lerp(skyTopNight, skyTopDay, dayFactor);
        Color skyBot = color_lerp(skyBotNight, skyBotDay, dayFactor);

        Vector3 fogDay = (Vector3){ 0.62f, 0.68f, 0.74f };
        Vector3 fogNight = (Vector3){ 0.05f, 0.06f, 0.08f };
        Vector3 fogNow = {
            fogNight.x + (fogDay.x - fogNight.x) * dayFactor,
            fogNight.y + (fogDay.y - fogNight.y) * dayFactor,
            fogNight.z + (fogDay.z - fogNight.z) * dayFactor
        };

        SetShaderValue(sh, locLightDir, &lightDir, SHADER_UNIFORM_VEC3);
        SetShaderValue(sh, locAmbient, &ambient, SHADER_UNIFORM_FLOAT);
        SetShaderValue(sh, locSunIntensity, &sunInt, SHADER_UNIFORM_FLOAT);
        SetShaderValue(sh, locFogColor, &fogNow, SHADER_UNIFORM_VEC3);
        SetShaderValue(sh, locViewPos, &cam.position, SHADER_UNIFORM_VEC3);

        BeginDrawing();

        if (screenState == 0)
        {
            ClearBackground(BLACK);
            int screenW = GetScreenWidth();
            int screenH = GetScreenHeight();
            int fontSize = 22;
            const char *line0 = (apiKeyLen > 0) ? "Podany klucz API zostal odrzucony."
                                                : "Serwer nie ma zapisanego klucza API.";
            int line0W = MeasureText(line0, 18);
            DrawText(line0, (screenW - line0W) / 2, screenH / 2 - 125, 18, (Color){ 255, 170, 170, 255 });
            const char *line1 = "Do pelni doznan niezbedne jest podanie klucza API Chata GPT:";
            int line1W = MeasureText(line1, fontSize);
            DrawText(line1, (screenW - line1W) / 2, screenH / 2 - 90, fontSize, RAYWHITE);

            Rectangle inputBox = { (float)(screenW / 2 - 260), (float)(screenH / 2 - 40), 520, 34 };
            DrawRectangleRec(inputBox, (Color){ 20, 20, 20, 255 });
            DrawRectangleLinesEx(inputBox, 1, apiInputActive ? (Color){ 200, 200, 200, 255 } : (Color){ 120, 120, 120, 255 });
            const char *placeholder = "<miejsce na klucz>";
            const char *shown = (apiKeyLen > 0) ? apiKeyBuf : placeholder;
            Color shownCol = (apiKeyLen > 0) ? RAYWHITE : (Color){ 140, 140, 140, 255 };
            int textX = (int)(inputBox.x + 10);
            int textY = (int)(inputBox.y + 6);
            int textW = (int)(inputBox.width - 20);
            int fontSz = 18;
            char clipped[160];
            if (apiKeyLen > 0)
            {
                int len = (int)strlen(apiKeyBuf);
                if (apiCaret < 0) apiCaret = 0;
                if (apiCaret > len) apiCaret = len;
                if (apiViewStart < 0) apiViewStart = 0;
                if (apiViewStart > len) apiViewStart = len;

                // keep caret visible by shifting view start
                while (apiViewStart < len)
                {
                    int count = apiCaret - apiViewStart;
                    if (count < 0) count = 0;
                    if (count >= (int)sizeof(clipped)) count = (int)sizeof(clipped) - 1;
                    memcpy(clipped, apiKeyBuf + apiViewStart, count);
                    clipped[count] = '\0';
                    if (MeasureText(clipped, fontSz) <= textW) break;
                    apiViewStart++;
                }
                while (apiViewStart > 0)
                {
                    int count = apiCaret - (apiViewStart - 1);
                    if (count < 0) count = 0;
                    if (count >= (int)sizeof(clipped)) count = (int)sizeof(clipped) - 1;
                    memcpy(clipped, apiKeyBuf + apiViewStart - 1, count);
                    clipped[count] = '\0';
                    if (MeasureText(clipped, fontSz) > textW) break;
                    apiViewStart--;
                }

                int count = len - apiViewStart;
                if (count >= (int)sizeof(clipped)) count = (int)sizeof(clipped) - 1;
                memcpy(clipped, apiKeyBuf + apiViewStart, count);
                clipped[count] = '\0';
                while (MeasureText(clipped, fontSz) > textW && count > 0)
                {
                    count--;
                    clipped[count] = '\0';
                }
                DrawText(clipped, textX, textY, fontSz, shownCol);
            }
            else
            {
            DrawText(shown, textX, textY, fontSz, shownCol);
        }

            apiBlink += dt;
            if (apiBlink > 1.0f) apiBlink -= 1.0f;
            if (apiInputActive && apiBlink < 0.5f)
            {
                int caretX = textX;
                if (apiKeyLen > 0)
                {
                    int len = (int)strlen(apiKeyBuf);
                    int caretIndex = apiCaret;
                    if (caretIndex < 0) caretIndex = 0;
                    if (caretIndex > len) caretIndex = len;
                    int start = apiViewStart;
                    int count = caretIndex - start;
                    if (count < 0) count = 0;
                    if (count >= (int)sizeof(clipped)) count = (int)sizeof(clipped) - 1;
                    memcpy(clipped, apiKeyBuf + start, count);
                    clipped[count] = '\0';
                    int w = MeasureText(clipped, fontSz);
                    caretX = textX + w + 2;
                }
                DrawRectangle(caretX, textY + 2, 2, fontSz - 2, RAYWHITE);
            }

            // length hint to catch truncation
            char lenLine[64];
            snprintf(lenLine, sizeof(lenLine), "Dlugosc klucza: %d", apiKeyLen);
            DrawText(lenLine, (int)inputBox.x, (int)(inputBox.y + inputBox.height + 6), 16, (Color){ 160, 160, 160, 255 });

            Rectangle btn = { (float)(screenW / 2 - 160), (float)(screenH / 2 + 20), 320, 38 };
            Vector2 mp = GetMousePosition();
            bool hover = CheckCollisionPointRec(mp, btn);
            Color btnCol = hover ? (Color){ 40, 40, 40, 255 } : (Color){ 25, 25, 25, 255 };
            DrawRectangleRec(btn, btnCol);
            DrawRectangleLinesEx(btn, 1, (Color){ 160, 160, 160, 255 });
            const char *btnText = "Graj bez klucza API";
            int btnW = MeasureText(btnText, 20);
            DrawText(btnText, (int)(btn.x + (btn.width - btnW) / 2), (int)(btn.y + 9), 20, RAYWHITE);

            if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
            {
                apiInputActive = CheckCollisionPointRec(mp, inputBox);
                if (!apiInputActive) apiCaret = apiKeyLen;
            }

            int ch = GetCharPressed();
            while (ch > 0)
            {
                if (apiInputActive && ch >= 32 && ch <= 126 && apiKeyLen < (int)sizeof(apiKeyBuf) - 1)
                {
                    memmove(apiKeyBuf + apiCaret + 1, apiKeyBuf + apiCaret, apiKeyLen - apiCaret + 1);
                    apiKeyBuf[apiCaret] = (char)ch;
                    apiKeyLen++;
                    apiCaret++;
                }
                ch = GetCharPressed();
            }
            if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) && IsKeyPressed(KEY_V))
            {
                const char *clip = GetClipboardText();
                if (apiInputActive && clip)
                {
                    for (int i = 0; clip[i] != '\0' && apiKeyLen < (int)sizeof(apiKeyBuf) - 1; i++)
                    {
                        char c = clip[i];
                        if (c >= 32 && c <= 126)
                        {
                            memmove(apiKeyBuf + apiCaret + 1, apiKeyBuf + apiCaret, apiKeyLen - apiCaret + 1);
                            apiKeyBuf[apiCaret] = c;
                            apiKeyLen++;
                            apiCaret++;
                        }
                    }
                }
            }
            if (apiInputActive && IsKeyPressed(KEY_BACKSPACE) && apiKeyLen > 0 && apiCaret > 0)
            {
                memmove(apiKeyBuf + apiCaret - 1, apiKeyBuf + apiCaret, apiKeyLen - apiCaret + 1);
                apiKeyLen--;
                apiCaret--;
                apiBackspaceTimer = 0.35f;
            }
            if (apiInputActive && IsKeyDown(KEY_BACKSPACE) && apiKeyLen > 0 && apiCaret > 0)
            {
                apiBackspaceTimer -= dt;
                if (apiBackspaceTimer <= 0.0f)
                {
                    memmove(apiKeyBuf + apiCaret - 1, apiKeyBuf + apiCaret, apiKeyLen - apiCaret + 1);
                    apiKeyLen--;
                    apiCaret--;
                    apiBackspaceTimer = 0.05f;
                }
            }
            if (!IsKeyDown(KEY_BACKSPACE))
            {
                apiBackspaceTimer = 0.0f;
            }
            if (apiInputActive && IsKeyPressed(KEY_DELETE) && apiKeyLen > apiCaret)
            {
                memmove(apiKeyBuf + apiCaret, apiKeyBuf + apiCaret + 1, apiKeyLen - apiCaret);
                apiKeyLen--;
            }
            if (apiInputActive)
            {
                if (IsKeyPressed(KEY_LEFT) && apiCaret > 0)
                {
                    apiCaret--;
                    apiRepeatDir = -1;
                    apiRepeatTimer = 0.35f;
                }
                if (IsKeyPressed(KEY_RIGHT) && apiCaret < apiKeyLen)
                {
                    apiCaret++;
                    apiRepeatDir = 1;
                    apiRepeatTimer = 0.35f;
                }
                bool leftDown = IsKeyDown(KEY_LEFT);
                bool rightDown = IsKeyDown(KEY_RIGHT);
                if ((leftDown && apiRepeatDir == -1) || (rightDown && apiRepeatDir == 1))
                {
                    apiRepeatTimer -= dt;
                    if (apiRepeatTimer <= 0.0f)
                    {
                        if (apiRepeatDir == -1 && apiCaret > 0) apiCaret--;
                        if (apiRepeatDir == 1 && apiCaret < apiKeyLen) apiCaret++;
                        apiRepeatTimer = 0.05f;
                    }
                }
                else if (!leftDown && !rightDown)
                {
                    apiRepeatDir = 0;
                }
            }
            if (IsKeyPressed(KEY_ENTER))
            {
                if (apiKeyLen > 0) apiKeyLen = sanitize_key(apiKeyBuf, apiKeyLen);
                if (apiKeyLen == 0) apiKeyBuf[0] = '\0';
                apiKeySkipped = (apiKeyLen == 0);
                screenState = 1;
                titleTimer = 0.0f;
                titleHoldTimer = -1.0f;
            }
            if (hover && IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
            {
                apiKeyLen = 0;
                apiKeyBuf[0] = '\0';
                apiKeySkipped = true;
                apiInputActive = false;
                screenState = 1;
                titleTimer = 0.0f;
                titleHoldTimer = -1.0f;
            }

            EndDrawing();
            continue;
        }

        // simple sky gradient (2D background)
        ClearBackground(skyBot);
        DrawRectangleGradientV(0, 0, GetScreenWidth(), GetScreenHeight(),
                               skyTop,
                               skyBot);

        BeginMode3D(cam);

        {
            float specBoost = 0.0f;
            SetShaderValue(sh, locSpecBoost, &specBoost, SHADER_UNIFORM_FLOAT);
        }
        DrawModel(duneModel, (Vector3){0,0,0}, 1.0f, WHITE);
        draw_ziggurat();
        Vector3 slabDrawPos = slabPos;
        slabDrawPos.y = slabBaseY + sinf((float)GetTime() * slabBobSpeed) * slabBobAmp;
        {
            float specBoost = 8.0f;
            SetShaderValue(sh, locSpecBoost, &specBoost, SHADER_UNIFORM_FLOAT);
        }
        Model *orbModel = &orbSphere;
        if (orbShape == 1) orbModel = &orbCube;
        else if (orbShape == 2) orbModel = &orbTorus;
        DrawModelEx(*orbModel, slabDrawPos, (Vector3){ 0.0f, 1.0f, 0.0f }, 0.0f, orbScale, WHITE);
        {
            float specBoost = 0.0f;
            SetShaderValue(sh, locSpecBoost, &specBoost, SHADER_UNIFORM_FLOAT);
        }

        // sun and moon on the sky (3D)
        float skyDist = 220.0f;
        Vector3 sunPos = Vector3Add(cam.position, Vector3Scale(sunDir, skyDist));
        if (sunElev > -8.0f)
        {
            DrawSphere(sunPos, 6.0f, (Color){ 255, 230, 160, 255 });
        }

        float moonPhase = moon_phase_fraction(now);
        float illum = 0.5f * (1.0f - cosf(2.0f * (float)PI * moonPhase));
        float moonAz = fmodf(sunAz + 180.0f, 360.0f);
        float moonElev = fclamp(-sunElev + 10.0f, 5.0f, 60.0f);
        float moonAzRad = deg2rad(moonAz);
        float moonElRad = deg2rad(moonElev);
        Vector3 moonDir = {
            sinf(moonAzRad) * cosf(moonElRad),
            sinf(moonElRad),
            cosf(moonAzRad) * cosf(moonElRad)
        };
        Vector3 moonPos = Vector3Add(cam.position, Vector3Scale(moonDir, skyDist));
        if (sunElev < 5.0f)
        {
            float r = 4.5f;
            unsigned char moonAlpha = (unsigned char)(70 + 185 * illum);
            DrawSphere(moonPos, r, (Color){ 220, 220, 235, moonAlpha });
            Vector3 darkOffset = Vector3Scale(sunDir, r * 0.6f);
            DrawSphere(Vector3Add(moonPos, darkOffset), r, (Color){ 10, 15, 30, 255 });
        }

        // wisps under the orb (red = GPT)
        DrawWisp(dudePos, t,
                 (Color){ 255, 230, 160, 220 },
                 (Color){ 255, 170, 80, 180 },
                 (Color){ 255, 210, 130, 200 });
        DrawWisp(redPos, t,
                 (Color){ 255, 120, 120, 220 },
                 (Color){ 255, 60, 60, 180 },
                 (Color){ 255, 150, 150, 200 });

        // torches at the 4 corners around the orb
        Color torchWood = (Color){ 90, 70, 50, 255 };
        Color flameCol = (Color){ 255, 190, 80, 255 };
        for (int i = 0; i < 4; i++)
        {
            Vector3 p = Vector3Add(slabPos, torchOffsets[i]);
            float groundY = dune_height(p.x, p.z);
            Vector3 n = dune_normal(p.x, p.z);
            Vector3 groundPos = (Vector3){ p.x, groundY, p.z };
            Vector3 basePos = Vector3Subtract(groundPos, Vector3Scale(n, torchEmbed));
            Vector3 topPos = Vector3Add(basePos, Vector3Scale(n, torchHeight));
            DrawCylinderEx(basePos, topPos, 0.11f, 0.09f, 6, torchWood);
            float flicker = 0.85f + 0.15f * sinf(t * (2.8f + i) + i * 1.7f);
            if (torchOn)
            {
                Vector3 flamePos = Vector3Add(topPos, Vector3Scale(n, 0.15f));
                DrawSphereEx(flamePos, 0.24f * flicker, 6, 6, flameCol);
                DrawSphereEx(Vector3Add(flamePos, Vector3Scale(n, 0.15f)), 0.16f * flicker, 6, 6, (Color){ 255, 220, 130, 255 });
            }
        }


        EndMode3D();

        if (screenState == 2)
        {
            DrawText("WASD + mouse | SPACE jump | ESC close dialog / quit", 20, 20, 18, RAYWHITE);
            DrawText(TextFormat("FPS: %d", GetFPS()), 20, 45, 18, RAYWHITE);
#if defined(_WIN32)
            if (gptStatusMsg > 0.0f && gptCheckStatus != 0)
            {
                const char *msg = (gptCheckStatus == 1) ? "Polaczenie udane"
                                : (gptCheckStatus == -2) ? "Brak klucza API"
                                : "Nie udalo sie polaczyc z serwerem GPT";
                Color col = (gptCheckStatus == 1) ? (Color){ 200, 255, 200, 255 } : (Color){ 255, 200, 200, 255 };
                int msgW = MeasureText(msg, 20);
                int msgX = (GetScreenWidth() - msgW) / 2;
                DrawText(msg, msgX, 20, 20, col);
            }
            if (gptErrorTimer > 0.0f && gptLastError[0] != '\0')
            {
                char errLine[260];
                snprintf(errLine, sizeof(errLine), "GPT: %.200s", gptLastError);
                DrawText(errLine, 20, 70, 18, (Color){ 255, 140, 140, 255 });
            }
#endif
            if (!dialogOpen && nearNpc)
            {
                const char *hint = "Nacisnij E zeby porozmawiac";
                Vector2 hintPos = GetWorldToScreen((Vector3){ dudePos.x, dudePos.y + 1.6f, dudePos.z }, cam);
                int hintW = MeasureText(hint, 18);
                int hintX = (int)(hintPos.x - hintW * 0.5f);
                int hintY = (int)(hintPos.y - 28);
                DrawText(hint, hintX, hintY, 18, RAYWHITE);
            }
        if (!dialogOpen && nearGpt)
        {
            const char *hint = "Nacisnij E (czerwony ognik)";
            Vector2 hintPos = GetWorldToScreen((Vector3){ redPos.x, redPos.y + 1.6f, redPos.z }, cam);
            int hintW = MeasureText(hint, 18);
            int hintX = (int)(hintPos.x - hintW * 0.5f);
            int hintY = (int)(hintPos.y - 28);
            DrawText(hint, hintX, hintY, 18, (Color){ 255, 180, 180, 255 });
        }
#if defined(_WIN32)
        if (!dialogOpen && gptOfflineMsg > 0.0f)
        {
            const char *msg = "GPT offline - brak polaczenia";
            Vector2 msgPos = GetWorldToScreen((Vector3){ redPos.x, redPos.y + 2.0f, redPos.z }, cam);
            int msgW = MeasureText(msg, 18);
            int msgX = (int)(msgPos.x - msgW * 0.5f);
            int msgY = (int)(msgPos.y - 40);
            DrawText(msg, msgX, msgY, 18, (Color){ 255, 120, 120, 255 });
        }
#endif
        }
        if (screenState == 2 && dialogOpen)
        {
            if (dialogMode == 1)
            {
                int boxW = 760;
                int boxH = 340;
                int screenW = GetScreenWidth();
                int screenH = GetScreenHeight();
                int boxX = (screenW - boxW) / 2;
                int boxY = screenH - boxH - 40;
                DrawRectangle(boxX, boxY, boxW, boxH, (Color){ 8, 8, 10, 220 });
                DrawRectangleLines(boxX, boxY, boxW, boxH, (Color){ 220, 220, 220, 200 });
                ui_draw_text("ROZMOWA (GPT)", boxX + 12, boxY + 8, 18.0f, (Color){ 255, 180, 180, 255 });

                int textX = boxX + 12;
                int textY = boxY + 34;
                int lineH = 20;
                int maxLines = (boxH - 86) / lineH;
                int maxWidth = boxW - 20;
                char wrapped[512][CHAT_LINE_CAP];
                int wrappedCount = 0;
                for (int i = 0; i < chatCount && wrappedCount < 512; i++)
                {
                    int added = wrap_text_lines(chatLines[i], 18, maxWidth, wrapped + wrappedCount, 512 - wrappedCount);
                    wrappedCount += added;
                }

                int maxScroll = (wrappedCount > maxLines) ? (wrappedCount - maxLines) : 0;
                float wheel = GetMouseWheelMove();
                if (wheel != 0.0f)
                {
                    chatScrollLines -= (int)wheel;
                    if (chatScrollLines < 0) chatScrollLines = 0;
                    if (chatScrollLines > maxScroll) chatScrollLines = maxScroll;
                }
                if (IsKeyPressed(KEY_PAGE_UP)) chatScrollLines += 3;
                if (IsKeyPressed(KEY_PAGE_DOWN)) chatScrollLines -= 3;
                if (IsKeyDown(KEY_UP)) chatScrollLines += 1;
                if (IsKeyDown(KEY_DOWN)) chatScrollLines -= 1;
                if (chatScrollLines < 0) chatScrollLines = 0;
                if (chatScrollLines > maxScroll) chatScrollLines = maxScroll;
                int start = maxScroll - chatScrollLines;
                const char *USER_LABEL = "TY: ";
                const char *NPC_LABEL = "WALDEMAR: ";
                for (int i = 0; i < maxLines && (start + i) < wrappedCount; i++)
                {
                    const char *line = wrapped[start + i];
                    if (strncmp(line, USER_LABEL, (int)strlen(USER_LABEL)) == 0)
                        draw_colored_prefix_line(line, textX, textY + i * lineH, 18, USER_LABEL, (Color){ 120, 220, 120, 255 }, RAYWHITE);
                    else if (strncmp(line, NPC_LABEL, (int)strlen(NPC_LABEL)) == 0)
                        draw_colored_prefix_line(line, textX, textY + i * lineH, 18, NPC_LABEL, (Color){ 255, 120, 120, 255 }, RAYWHITE);
                    else
                        ui_draw_text(line, textX, textY + i * lineH, 18.0f, RAYWHITE);
                }

                // scroll bar
                if (maxScroll > 0)
                {
                    int sbX = boxX + boxW - 10;
                    int sbY = boxY + 34;
                    int sbH = boxH - 86;
                    DrawRectangle(sbX, sbY, 3, sbH, (Color){ 60, 60, 60, 255 });
                    float thumbH = fmaxf(20.0f, sbH * ((float)maxLines / (float)wrappedCount));
                    float t = (float)chatScrollLines / (float)maxScroll;
                    int thumbY = (int)(sbY + (sbH - thumbH) * t);
                    DrawRectangle(sbX, thumbY, 3, (int)thumbH, (Color){ 180, 180, 180, 255 });
                }

                DrawRectangle(boxX + 8, boxY + boxH - 40, boxW - 16, 30, (Color){ 12, 12, 16, 220 });
                DrawRectangleLines(boxX + 8, boxY + boxH - 40, boxW - 16, 30, (Color){ 120, 120, 120, 160 });
                char inputLine[180];
                snprintf(inputLine, sizeof(inputLine), ">%s", inputBuf);
                ui_draw_text(inputLine, boxX + 14, boxY + boxH - 34, 18.0f, (Color){ 200, 220, 255, 255 });
            }
            else
            {
                int boxW = 520;
                int boxH = 190;
                int screenW = GetScreenWidth();
                int screenH = GetScreenHeight();
                int boxX = (screenW - boxW) / 2;
                int boxY = screenH - boxH - 40;
                DrawRectangle(boxX, boxY, boxW, boxH, (Color){ 8, 8, 10, 220 });
                DrawRectangleLines(boxX, boxY, boxW, boxH, (Color){ 220, 220, 220, 200 });
                DrawText("OGNIK", boxX + 12, boxY + 10, 18, (Color){ 255, 220, 150, 255 });

                int listX = boxX + 12;
                int listY = boxY + 38;
                for (int i = 0; i < 5; i++)
                {
                    Color c = (i == dialogIndex) ? (Color){ 255, 230, 170, 255 } : RAYWHITE;
                    char line[180];
                    const char *opt = nodes[dialogNode].opt[i];
                    if (!opt || opt[0] == '\0') continue;
                    snprintf(line, sizeof(line), "%d) %s", i + 1, opt);
                    DrawText(line, listX, listY + i * 18, 18, c);
                }

                if (npcLine)
                {
                    int respY = boxY - 46;
                    int respH = 44;
                    DrawRectangle(boxX, respY, boxW, respH, (Color){ 10, 10, 12, 200 });
                    DrawRectangleLines(boxX, respY, boxW, respH, (Color){ 220, 220, 220, 180 });
                    DrawText(npcLine, boxX + 12, respY + 12, 18, RAYWHITE);
                }
            }
        }

        if (screenState == 2)
        {
            int fontSize = 18;
            int pad = 20;
            int screenW = GetScreenWidth();
            char timeDate[80];
            snprintf(timeDate, sizeof(timeDate), "%s  %s", timeBuf, dateBuf);
            char coordLine[80];
            snprintf(coordLine, sizeof(coordLine), "Lat: 51.1079  Lon: 17.0385");
            int timeW = MeasureText(timeDate, fontSize);
            int tzW = MeasureText(tzLine, fontSize);
            int coordW = MeasureText(coordLine, fontSize);
            DrawText(timeDate, screenW - timeW - pad, 20, fontSize, RAYWHITE);
            DrawText(tzLine, screenW - tzW - pad, 45, fontSize, RAYWHITE);
            DrawText(coordLine, screenW - coordW - pad, 70, fontSize, RAYWHITE);
        }

        if (screenState == 1)
        {
            float alpha = 1.0f;
#if defined(_WIN32)
            float fadeT = titleHoldTimer; // advanced in the update step above, not here
#else
            float fadeT = titleTimer;
#endif
            if (fadeT > titleHold)
            {
                float t = (fadeT - titleHold) / titleFade;
                alpha = 1.0f - fclamp(t, 0.0f, 1.0f);
            }
            int a = (int)(alpha * 255.0f);
            DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), (Color){ 0, 0, 0, (unsigned char)a });
            Color titleCol = (Color){ 255, 255, 255, (unsigned char)a };
            int fontSize = 72;
            const char *title = "Podroz";
            int textW = MeasureText(title, fontSize);
            int x = (GetScreenWidth() - textW) / 2;
            int y = (GetScreenHeight() - fontSize) / 2;
            DrawText(title, x, y, fontSize, titleCol);
#if defined(_WIN32)
            if (gptCheckReq)
            {
                gptCheckTimer += dt;
                if (gpt_request_poll(gptCheckReq, gptCheckLine, (int)sizeof(gptCheckLine)))
                {
                    if (gptCheckLine[0] != '\0' && strncmp(gptCheckLine, "error:", 6) != 0)
                        gptCheckStatus = 1;
                    else if (gpt_request_http_status(gptCheckReq) == 401)
                        gptCheckStatus = -2;
                    else
                        gptCheckStatus = -1;
                    gpt_request_free(gptCheckReq);
                    gptCheckReq = NULL;
                    if (gptCheckStatus == -2 && !apiKeySkipped)
                    {
                        // server has no usable key: ask the player for one
                        screenState = 0;
                        apiInputActive = true;
                        apiCaret = apiKeyLen;
                    }
                    else
                    {
                        if (titleHoldTimer < 0.0f) titleHoldTimer = 0.0f;
                        // do not hard-disable GPT on transient check failure
                        gptStatusMsg = 3.0f;
                    }
                }
                else if (gptCheckTimer > 12.0f) // must stay below titleDuration + titleMaxWait
                {
                    gptCheckStatus = -1;
                    gpt_request_free(gptCheckReq);
                    gptCheckReq = NULL;
                    if (titleHoldTimer < 0.0f) titleHoldTimer = 0.0f;
                    // do not hard-disable GPT on transient check failure
                    gptStatusMsg = 3.0f;
                }
            }
            else if (gptCheckStatus == 0 && gptCheckAttempts < 3)
            {
                gptCheckRetry -= dt;
                if (gptCheckRetry <= 0.0f)
                {
                    gptCheckReq = gpt_check_start(apiKeyBuf);
                    gptCheckTimer = 0.0f;
                    gptCheckAttempts++;
                    gptCheckRetry = 0.6f;
                }
            }

            const char *status = NULL;
            Color stCol = RAYWHITE;
            if (gptCheckStatus == 1)
            {
                status = "Polaczenie udane";
                stCol = (Color){ 200, 255, 200, 255 };
            }
            else if (gptCheckStatus == -1)
            {
                status = "Nie udalo sie polaczyc z serwerem GPT";
                stCol = (Color){ 255, 200, 200, 255 };
            }
            else if (gptCheckStatus == -2)
            {
                status = "Brak klucza API";
                stCol = (Color){ 200, 200, 200, 255 };
            }
            else
            {
                status = "Sprawdzanie polaczenia...";
                stCol = (Color){ 200, 200, 200, 255 };
            }
            int stW = MeasureText(status, 20);
            int stX = (GetScreenWidth() - stW) / 2;
            int stY = y + fontSize + 16;
            DrawText(status, stX, stY, 20, stCol);
#endif
        }

        EndDrawing();
    }

    UnloadModel(orbSphere);
    UnloadModel(orbCube);
    UnloadModel(orbTorus);
    UnloadModel(duneModel);
    UnloadShader(sh);
    UnloadSound(mumble);
    UnloadMusicStream(music);
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
