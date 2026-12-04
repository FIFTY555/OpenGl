#define _CRT_SECURE_NO_WARNINGS
#define GLFW_EXPOSE_NATIVE_WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>
#pragma comment(lib, "imm32.lib")
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Shader.h"
#include "Camera.h"

#include <iostream>
#include <vector>
#include <random>
#include <sstream>
#include <ctime>
#include <cmath>
#include <stdio.h>
#include <string.h>

const int   GRID_N = 41;
const float CELL   = 4.0f;
const float CEIL_H = 3.4f;
const float EYE_H  = 1.62f;
const float RADIUS = 0.35f;
const int   ITEM_N = 8;

const int   SCR_W = 1280;
const int   SCR_H = 720;

bool  openCell[GRID_N][GRID_N];
float gp[GRID_N + 1][GRID_N + 1];

std::vector<float> gVerts;
unsigned int gVAO = 0, gVBO = 0;
unsigned int gCubeVAO = 0, gCubeVBO = 0;

struct Item
{
    glm::vec3 pos;
    bool taken;
};

Item gItems[ITEM_N];
int  gCollected = 0;

glm::vec3 gExitPos(0.0f, -200.0f, 0.0f);
bool gExitActive = false;
bool gEscaped = false;

glm::vec3 gEntityPos(0.0f, -200.0f, 0.0f);
glm::vec3 gEntityTarget(0.0f, -200.0f, 0.0f);

Camera camera(glm::vec3(0.0f, EYE_H, 0.0f));
float  lastX = SCR_W / 2.0f;
float  lastY = SCR_H / 2.0f;
bool   firstMouse = true;
float  deltaTime = 0.0f, lastFrame = 0.0f;
float  gWalkPhase = 0.0f;
bool   gShotDone = false;
bool   gF2Down = false;
int    gShotCount = 0;
bool   gShotMode = false;
int    gShotIdx = 0;
int    gShotPhase = 0;
bool   gShotApplied = false;
float  gShotTimer = 0.0f;
float  gDropScale = 1.0f;
float  gDropTall = 1.0f;
struct WaterDrop
{
    glm::vec3 pos;
    float vy;
    float wait;
};

WaterDrop gDrops[20];

bool  gBlockActive = false;
int   gBlockI = 0, gBlockJ = 0;
float gBlockTimer = 0.0f;
float gBlockCooldown = 8.0f;

const int   LIGHT_N = 17;
glm::vec3 gLightPos[LIGHT_N];
glm::vec3 gLightColor(0.78f, 0.88f, 1.02f);
glm::vec3 gFogColor(0.045f, 0.058f, 0.068f);
float gFogStart = 5.0f, gFogEnd = 40.0f;

std::mt19937 gRng;

float worldX(float gx) { return (gx - GRID_N / 2.0f) * CELL; }
float worldZ(float gy) { return (gy - GRID_N / 2.0f) * CELL; }

float heightAtWorld(float wx, float wz)
{
    float gx = wx / CELL + GRID_N / 2.0f;
    float gy = wz / CELL + GRID_N / 2.0f;

    if (gx < 0.0f) gx = 0.0f;
    if (gy < 0.0f) gy = 0.0f;
    if (gx > (float)(GRID_N - 1)) gx = (float)(GRID_N - 1);
    if (gy > (float)(GRID_N - 1)) gy = (float)(GRID_N - 1);

    int x0 = (int)floor(gx), y0 = (int)floor(gy);
    float fx = gx - (float)x0, fy = gy - (float)y0;

    float h00 = gp[y0][x0];
    float h10 = gp[y0][x0 + 1];
    float h01 = gp[y0 + 1][x0];
    float h11 = gp[y0 + 1][x0 + 1];

    return (h00 * (1 - fx) + h10 * fx) * (1 - fy) + (h01 * (1 - fx) + h11 * fx) * fy;
}

bool isWalkable(float wx, float wz)
{
    for (int k = 0; k < 4; k++)
    {
        float ox = (k == 0 || k == 3) ? RADIUS : -RADIUS;
        float oz = (k < 2) ? RADIUS : -RADIUS;

        float gx = (wx + ox) / CELL + GRID_N / 2.0f;
        float gy = (wz + oz) / CELL + GRID_N / 2.0f;

        int i = (int)floor(gx);
        int j = (int)floor(gy);
        if (i < 0 || j < 0 || i >= GRID_N || j >= GRID_N) return false;
        if (!openCell[i][j]) return false;
        if (gBlockActive && i == gBlockI && j == gBlockJ) return false;
    }
    return true;
}

void generateMaze()
{
    for (int i = 0; i < GRID_N; i++)
        for (int j = 0; j < GRID_N; j++)
            openCell[i][j] = false;

    std::vector<std::pair<int, int> > stack;
    openCell[1][1] = true;
    stack.push_back(std::make_pair(1, 1));

    int dirs[4][2] = { {2,0}, {-2,0}, {0,2}, {0,-2} };

    while (!stack.empty())
    {
        int ci = stack.back().first;
        int cj = stack.back().second;

        std::vector<int> cand;
        for (int d = 0; d < 4; d++)
        {
            int ni = ci + dirs[d][0];
            int nj = cj + dirs[d][1];
            if (ni > 0 && nj > 0 && ni < GRID_N - 1 && nj < GRID_N - 1 && !openCell[ni][nj])
                cand.push_back(d);
        }
        if (cand.empty()) { stack.pop_back(); continue; }

        int pick = cand[gRng() % cand.size()];
        int ni = ci + dirs[pick][0];
        int nj = cj + dirs[pick][1];

        openCell[(ci + ni) / 2][(cj + nj) / 2] = true;
        openCell[ni][nj] = true;
        stack.push_back(std::make_pair(ni, nj));
    }

    int extra = 90;
    for (int t = 0; t < extra; t++)
    {
        int i = 1 + (int)(gRng() % (GRID_N - 2));
        int j = 1 + (int)(gRng() % (GRID_N - 2));
        if (openCell[i][j]) continue;

        int cnt = 0;
        if (openCell[i - 1][j]) cnt++;
        if (openCell[i + 1][j]) cnt++;
        if (openCell[i][j - 1]) cnt++;
        if (openCell[i][j + 1]) cnt++;
        if (cnt >= 2) openCell[i][j] = true;
    }
}

void buildHeights()
{
    for (int x = 0; x <= GRID_N; x++)
        for (int y = 0; y <= GRID_N; y++)
        {
            float sum = 0.0f;
            int   cnt = 0;

            for (int a = x - 1; a <= x; a++)
                for (int b = y - 1; b <= y; b++)
                {
                    if (a < 0 || b < 0 || a >= GRID_N || b >= GRID_N) continue;
                    if (!openCell[a][b]) continue;

                    float h = 1.45f * sinf(a * 0.34f)
                            + 1.10f * cosf(b * 0.30f)
                            + 0.50f * sinf((a + b) * 0.22f);
                    sum += h;
                    cnt++;
                }

            gp[y][x] = (cnt > 0) ? (sum / (float)cnt) : 0.0f;
        }
}

void pushVertex(float x, float y, float z, float nx, float ny, float nz, float type)
{
    gVerts.push_back(x);  gVerts.push_back(y);  gVerts.push_back(z);
    gVerts.push_back(nx); gVerts.push_back(ny); gVerts.push_back(nz);
    gVerts.push_back(type);
}

void pushTri(float ax, float ay, float az,
             float bx, float by, float bz,
             float cx, float cy, float cz,
             float nx, float ny, float nz, float type)
{
    pushVertex(ax, ay, az, nx, ny, nz, type);
    pushVertex(bx, by, bz, nx, ny, nz, type);
    pushVertex(cx, cy, cz, nx, ny, nz, type);
}

void buildGeometry()
{
    gVerts.clear();

    for (int i = 0; i < GRID_N; i++)
        for (int j = 0; j < GRID_N; j++)
        {
            if (!openCell[i][j]) continue;

            float x0 = worldX((float)i),     x1 = worldX((float)(i + 1));
            float z0 = worldZ((float)j),     z1 = worldZ((float)(j + 1));

            float h00 = gp[j][i],     h10 = gp[j][i + 1];
            float h01 = gp[j + 1][i], h11 = gp[j + 1][i + 1];

            pushTri(x0, h00, z0,  x1, h10, z0,  x1, h11, z1,  0.0f, 1.0f, 0.0f, 0.0f);
            pushTri(x0, h00, z0,  x1, h11, z1,  x0, h01, z1,  0.0f, 1.0f, 0.0f, 0.0f);

            float c00 = h00 + CEIL_H, c10 = h10 + CEIL_H;
            float c01 = h01 + CEIL_H, c11 = h11 + CEIL_H;
            pushTri(x0, c00, z0,  x1, c10, z0,  x1, c11, z1,  0.0f, -1.0f, 0.0f, 2.0f);
            pushTri(x0, c00, z0,  x1, c11, z1,  x0, c01, z1,  0.0f, -1.0f, 0.0f, 2.0f);

            if (!openCell[i - 1][j])
            {
                pushTri(x0, h00, z0, x0, h00 + CEIL_H, z0, x0, h01 + CEIL_H, z1, 1.0f, 0.0f, 0.0f, 1.0f);
                pushTri(x0, h00, z0, x0, h01 + CEIL_H, z1, x0, h01, z1, 1.0f, 0.0f, 0.0f, 1.0f);
            }
            if (!openCell[i + 1][j])
            {
                pushTri(x1, h10, z0, x1, h10 + CEIL_H, z0, x1, h11 + CEIL_H, z1, -1.0f, 0.0f, 0.0f, 1.0f);
                pushTri(x1, h10, z0, x1, h11 + CEIL_H, z1, x1, h11, z1, -1.0f, 0.0f, 0.0f, 1.0f);
            }
            if (!openCell[i][j - 1])
            {
                pushTri(x0, h00, z0, x1, h10, z0, x1, h10 + CEIL_H, z0, 0.0f, 0.0f, 1.0f, 1.0f);
                pushTri(x0, h00, z0, x1, h10 + CEIL_H, z0, x0, h00 + CEIL_H, z0, 0.0f, 0.0f, 1.0f, 1.0f);
            }
            if (!openCell[i][j + 1])
            {
                pushTri(x0, h01, z1, x1, h11, z1, x1, h11 + CEIL_H, z1, 0.0f, 0.0f, -1.0f, 1.0f);
                pushTri(x0, h01, z1, x1, h11 + CEIL_H, z1, x0, h01 + CEIL_H, z1, 0.0f, 0.0f, -1.0f, 1.0f);
            }
        }
}

void buildCube()
{
    float v[36][3] = {
        {-0.5f,-0.5f, 0.5f},{ 0.5f,-0.5f, 0.5f},{ 0.5f, 0.5f, 0.5f},
        {-0.5f,-0.5f, 0.5f},{ 0.5f, 0.5f, 0.5f},{-0.5f, 0.5f, 0.5f},
        { 0.5f,-0.5f,-0.5f},{-0.5f,-0.5f,-0.5f},{-0.5f, 0.5f,-0.5f},
        { 0.5f,-0.5f,-0.5f},{-0.5f, 0.5f,-0.5f},{ 0.5f, 0.5f,-0.5f},
        {-0.5f, 0.5f, 0.5f},{ 0.5f, 0.5f, 0.5f},{ 0.5f, 0.5f,-0.5f},
        {-0.5f, 0.5f, 0.5f},{ 0.5f, 0.5f,-0.5f},{-0.5f, 0.5f,-0.5f},
        {-0.5f,-0.5f,-0.5f},{ 0.5f,-0.5f,-0.5f},{ 0.5f,-0.5f, 0.5f},
        {-0.5f,-0.5f,-0.5f},{ 0.5f,-0.5f, 0.5f},{-0.5f,-0.5f, 0.5f},
        { 0.5f,-0.5f, 0.5f},{ 0.5f,-0.5f,-0.5f},{ 0.5f, 0.5f,-0.5f},
        { 0.5f,-0.5f, 0.5f},{ 0.5f, 0.5f,-0.5f},{ 0.5f, 0.5f, 0.5f},
        {-0.5f,-0.5f,-0.5f},{-0.5f,-0.5f, 0.5f},{-0.5f, 0.5f, 0.5f},
        {-0.5f,-0.5f,-0.5f},{-0.5f, 0.5f, 0.5f},{-0.5f, 0.5f,-0.5f}
    };
    float n[6][3] = {
        {0.0f,0.0f,1.0f},{0.0f,0.0f,-1.0f},{0.0f,1.0f,0.0f},
        {0.0f,-1.0f,0.0f},{1.0f,0.0f,0.0f},{-1.0f,0.0f,0.0f}
    };

    std::vector<float> cubeData;
    for (int f = 0; f < 6; f++)
    {
        for (int k = 0; k < 6; k++)
        {
            int idx = f * 6 + k;
            cubeData.push_back(v[idx][0]);
            cubeData.push_back(v[idx][1]);
            cubeData.push_back(v[idx][2]);
            cubeData.push_back(n[f][0]);
            cubeData.push_back(n[f][1]);
            cubeData.push_back(n[f][2]);
            cubeData.push_back(3.0f);
        }
    }

    glGenVertexArrays(1, &gCubeVAO);
    glGenBuffers(1, &gCubeVBO);
    glBindVertexArray(gCubeVAO);
    glBindBuffer(GL_ARRAY_BUFFER, gCubeVBO);
    glBufferData(GL_ARRAY_BUFFER, (GLsizei)(cubeData.size() * sizeof(float)), cubeData.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
}

std::vector<std::pair<int, int> > collectOpenCells()
{
    std::vector<std::pair<int, int> > cells;
    for (int i = 0; i < GRID_N; i++)
        for (int j = 0; j < GRID_N; j++)
            if (openCell[i][j]) cells.push_back(std::make_pair(i, j));
    return cells;
}

glm::vec3 cellCenter(int i, int j)
{
    float cx = worldX((float)i) + CELL * 0.5f;
    float cz = worldZ((float)j) + CELL * 0.5f;
    return glm::vec3(cx, heightAtWorld(cx, cz), cz);
}

void pickLights()
{
    int k = 0;
    for (int a = 0; a < 4; a++)
        for (int b = 0; b < 4; b++)
        {
            int ti = (int)((a + 0.5f) * GRID_N / 4.0f);
            int tj = (int)((b + 0.5f) * GRID_N / 4.0f);

            int bestI = -1, bestJ = -1;
            float bestD = 1e9f;
            for (int i = 0; i < GRID_N; i++)
                for (int j = 0; j < GRID_N; j++)
                {
                    if (!openCell[i][j]) continue;
                    float d = (float)((i - ti) * (i - ti) + (j - tj) * (j - tj));
                    if (d < bestD) { bestD = d; bestI = i; bestJ = j; }
                }

            glm::vec3 c = cellCenter(bestI, bestJ);
            gLightPos[k] = glm::vec3(c.x, c.y + CEIL_H - 0.25f, c.z);
            k++;
        }

    gLightPos[16] = glm::vec3(0.0f, 0.0f, 0.0f);
}

void placeItems()
{
    std::vector<std::pair<int, int> > cells = collectOpenCells();
    glm::vec3 start = cellCenter(1, 1);

    gCollected = 0;
    for (int k = 0; k < ITEM_N; k++)
    {
        gItems[k].taken = false;
        gItems[k].pos = glm::vec3(0.0f, -200.0f, 0.0f);

        for (int t = 0; t < 400; t++)
        {
            int idx = (int)(gRng() % cells.size());
            glm::vec3 c = cellCenter(cells[idx].first, cells[idx].second);
            if (glm::distance(c, start) < 22.0f) continue;

            bool tooClose = false;
            for (int q = 0; q < k; q++)
                if (glm::distance(gItems[q].pos, c) < 16.0f) tooClose = true;
            if (tooClose) continue;

            gItems[k].pos = glm::vec3(c.x, c.y + 1.1f, c.z);
            break;
        }
    }
}

void placeExit()
{
    std::vector<std::pair<int, int> > cells = collectOpenCells();
    glm::vec3 start = cellCenter(1, 1);

    float best = -1.0f;
    glm::vec3 farPos = start;
    for (int p = 0; p < (int)cells.size(); p++)
    {
        glm::vec3 c = cellCenter(cells[p].first, cells[p].second);
        float d = glm::distance(c, start);
        if (d > best) { best = d; farPos = c; }
    }

    gExitPos = glm::vec3(farPos.x, farPos.y + 1.0f, farPos.z);
}

void initEntity()
{
    std::vector<std::pair<int, int> > cells = collectOpenCells();
    glm::vec3 start = cellCenter(1, 1);

    glm::vec3 farPos = start;
    float best = -1.0f;
    for (int p = 0; p < (int)cells.size(); p++)
    {
        glm::vec3 c = cellCenter(cells[p].first, cells[p].second);
        float d = glm::distance(c, start);
        if (d > best) { best = d; farPos = c; }
    }

    gEntityPos = glm::vec3(farPos.x, farPos.y + 1.1f, farPos.z);
    gEntityTarget = gEntityPos;
}

void updateDrops(float dt);

bool keyDown(GLFWwindow* window, int glfwKey, int vkCode)
{
    if (glfwGetKey(window, glfwKey) == GLFW_PRESS) return true;
    if (glfwGetWindowAttrib(window, GLFW_FOCUSED) == 0) return false;
    return (GetAsyncKeyState(vkCode) & 0x8000) != 0;
}

void processInput(GLFWwindow* window, float dt)
{
    if (keyDown(window, GLFW_KEY_ESCAPE, VK_ESCAPE))
        glfwSetWindowShouldClose(window, true);

    glm::vec3 flatFront = camera.GetFlatFront();
    glm::vec3 flatRight = camera.GetFlatRight();

    float spd = camera.MovementSpeed;
    if (keyDown(window, GLFW_KEY_LEFT_SHIFT, VK_SHIFT)) spd *= 1.7f;

    float v = spd * dt;
    if (v > 0.30f) v = 0.30f;

    glm::vec3 move(0.0f);
    if (keyDown(window, GLFW_KEY_W, 0x57)) move += flatFront * v;
    if (keyDown(window, GLFW_KEY_S, 0x53)) move -= flatFront * v;
    if (keyDown(window, GLFW_KEY_A, 0x41)) move -= flatRight * v;
    if (keyDown(window, GLFW_KEY_D, 0x44)) move += flatRight * v;

    if (glm::length(move) > 0.0001f)
    {
        float nx = camera.Position.x + move.x;
        float nz = camera.Position.z + move.z;

        if (isWalkable(nx, nz))
        {
            camera.Position.x = nx;
            camera.Position.z = nz;
        }
        else
        {
            if (isWalkable(nx, camera.Position.z)) camera.Position.x = nx;
            if (isWalkable(camera.Position.x, nz)) camera.Position.z = nz;
        }

        gWalkPhase += glm::length(move) * 2.2f;
    }

    float bob = sinf(gWalkPhase) * 0.035f;
    camera.Position.y = heightAtWorld(camera.Position.x, camera.Position.z) + EYE_H + bob;
}

void updateGame(float t, float dt)
{
    for (int k = 0; k < ITEM_N; k++)
    {
        if (gItems[k].taken) continue;
        if (glm::distance(camera.Position, gItems[k].pos) < 1.9f)
        {
            gItems[k].taken = true;
            gCollected++;
        }
    }

    if (gCollected >= ITEM_N) gExitActive = true;

    if (gExitActive && !gEscaped)
    {
        if (glm::distance(camera.Position, gExitPos) < 2.2f)
            gEscaped = true;
    }

    glm::vec3 dir = gEntityTarget - gEntityPos;
    dir.y = 0.0f;

    if (glm::length(dir) < 0.6f)
    {
        std::vector<std::pair<int, int> > cells = collectOpenCells();
        if (!cells.empty())
        {
            int idx = (int)(gRng() % cells.size());
            glm::vec3 c = cellCenter(cells[idx].first, cells[idx].second);
            gEntityTarget = glm::vec3(c.x, 0.0f, c.z);
        }
    }
    else
    {
        glm::vec3 n = glm::normalize(dir);
        float spd = 1.15f;
        if (glm::distance(camera.Position, gEntityPos) < 16.0f) spd = 1.6f;
        else if (glm::distance(camera.Position, gEntityPos) < 34.0f) spd = 1.35f;

        glm::vec3 np = gEntityPos + n * spd * dt;
        if (isWalkable(np.x, np.z))
        {
            gEntityPos.x = np.x;
            gEntityPos.z = np.z;
        }
        else
        {
            gEntityTarget = gEntityPos;
        }
    }

    gEntityPos.y = heightAtWorld(gEntityPos.x, gEntityPos.z) + 1.1f;
    updateDrops(dt);

    if (!gBlockActive)
    {
        gBlockCooldown -= dt;
        if (gBlockCooldown <= 0.0f)
        {
            glm::vec3 fwd = camera.GetFlatFront();
            float px = camera.Position.x + fwd.x * CELL * 2.8f;
            float pz = camera.Position.z + fwd.z * CELL * 2.8f;

            int bi = (int)floor(px / CELL + GRID_N / 2.0f);
            int bj = (int)floor(pz / CELL + GRID_N / 2.0f);

            if (bi > 0 && bj > 0 && bi < GRID_N && bj < GRID_N && openCell[bi][bj])
            {
                gBlockActive = true;
                gBlockI = bi;
                gBlockJ = bj;
                gBlockTimer = 4.5f;
            }
            else
            {
                gBlockCooldown = 1.5f;
            }
        }
    }
    else
    {
        gBlockTimer -= dt;
        if (gBlockTimer <= 0.0f)
        {
            gBlockActive = false;
            gBlockCooldown = 8.0f + (float)(gRng() % 700) / 100.0f;
        }
    }
}


void respawnDrop(int k)
{
    int ci = (int)floor(camera.Position.x / CELL + GRID_N / 2.0f);
    int cj = (int)floor(camera.Position.z / CELL + GRID_N / 2.0f);

    int i = 1, j = 1;
    for (int t = 0; t < 60; t++)
    {
        int oi = (int)(gRng() % 7) - 3;
        int oj = (int)(gRng() % 7) - 3;
        int ni = ci + oi;
        int nj = cj + oj;
        if (ni > 0 && nj > 0 && ni < GRID_N && nj < GRID_N && openCell[ni][nj])
        {
            i = ni;
            j = nj;
            break;
        }
    }

    float ox = (float)(gRng() % 1000) / 1000.0f;
    float oz = (float)(gRng() % 1000) / 1000.0f;

    float wx = worldX((float)i) + CELL * (0.15f + 0.7f * ox);
    float wz = worldZ((float)j) + CELL * (0.15f + 0.7f * oz);
    float fy = heightAtWorld(wx, wz);

    gDrops[k].pos  = glm::vec3(wx, fy + CEIL_H - 0.06f, wz);
    gDrops[k].vy   = 0.0f;
    gDrops[k].wait = 0.5f + (float)(gRng() % 1200) / 1000.0f;
}


void initDrops()
{
    for (int k = 0; k < 20; k++)
    {
        respawnDrop(k);
        gDrops[k].wait = (float)k * 0.35f;
    }
}

void updateDrops(float dt)
{
    for (int k = 0; k < 20; k++)
    {
        if (gDrops[k].wait > 0.0f)
        {
            gDrops[k].wait -= dt;
            continue;
        }

        gDrops[k].vy += 11.0f * dt;
        gDrops[k].pos.y -= gDrops[k].vy * dt;

        float fy = heightAtWorld(gDrops[k].pos.x, gDrops[k].pos.z);
                if (gDrops[k].pos.y <= fy + 0.03f)
        {
            gDrops[k].pos.y = fy + 0.03f;
            gDrops[k].vy = 0.0f;
            gDrops[k].wait = 0.28f;
        }
    }
}

void framebuffer_size_callback(GLFWwindow* window, int w, int h)
{
    glViewport(0, 0, w, h);
}

void mouse_callback(GLFWwindow* window, double xposBase, double yposBase)
{
    float xpos = (float)xposBase;
    float ypos = (float)yposBase;

    if (firstMouse)
    {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos;
    lastX = xpos;
    lastY = ypos;

    camera.ProcessMouseMovement(xoffset, yoffset);
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    camera.Zoom -= (float)yoffset;
    if (camera.Zoom < 25.0f) camera.Zoom = 25.0f;
    if (camera.Zoom > 75.0f) camera.Zoom = 75.0f;
}

void saveBMP(int w, int h, const char* path)
{
    unsigned char* data = new unsigned char[(size_t)w * (size_t)h * 3];
    glReadPixels(0, 0, w, h, GL_BGR, GL_UNSIGNED_BYTE, data);

    FILE* f = fopen(path, "wb");
    if (!f) { delete[] data; return; }

    unsigned int   fileSize = 54 + (unsigned int)((size_t)w * (size_t)h * 3);
    unsigned int   zero     = 0;
    unsigned int   offset   = 54;
    unsigned int   hdrSize  = 40;
    int            wi       = w;
    int            hi       = h;
    unsigned short planes   = 1;
    unsigned short bpp      = 24;

    fwrite("BM", 1, 2, f);
    fwrite(&fileSize, 4, 1, f);
    fwrite(&zero, 4, 1, f);
    fwrite(&offset, 4, 1, f);
    fwrite(&hdrSize, 4, 1, f);
    fwrite(&wi, 4, 1, f);
    fwrite(&hi, 4, 1, f);
    fwrite(&planes, 2, 1, f);
    fwrite(&bpp, 2, 1, f);
    fwrite(&zero, 4, 1, f);
    fwrite(&zero, 4, 1, f);
    fwrite(&zero, 4, 1, f);
    fwrite(&zero, 4, 1, f);
    fwrite(&zero, 4, 1, f);
    fwrite(&zero, 4, 1, f);

    int pad = (4 - (w * 3) % 4) % 4;
    for (int y = 0; y < h; y++)
    {
        fwrite(data + (size_t)y * (size_t)w * 3, 3, (size_t)w, f);
        for (int q = 0; q < pad; q++) fputc(0, f);
    }
    fclose(f);
    delete[] data;
}


struct CorrCell
{
    int i, j, dir, run;
};

int dirRun(int i, int j, int dir)
{
    int ds[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
    int cnt = 0;
    for (int st = 1; st <= 8; st++)
    {
        int ni = i + ds[dir][0] * st;
        int nj = j + ds[dir][1] * st;
        if (ni <= 0 || nj <= 0 || ni >= GRID_N || nj >= GRID_N) break;
        if (!openCell[ni][nj]) break;
        cnt++;
    }
    return cnt;
}

void bestRunAt(int i, int j, int& run, int& dir)
{
    run = 0;
    dir = 0;
    for (int q = 0; q < 4; q++)
    {
        int c = dirRun(i, j, q);
        if (c > run) { run = c; dir = q; }
    }
}

float yawForDir(int dir)
{
    if (dir == 0) return 0.0f;
    if (dir == 1) return 180.0f;
    if (dir == 2) return 90.0f;
    return -90.0f;
}

std::vector<CorrCell> getCorridorCells()
{
    std::vector<CorrCell> all;
    for (int i = 1; i < GRID_N - 1; i++)
        for (int j = 1; j < GRID_N - 1; j++)
        {
            if (!openCell[i][j]) continue;
            int r = 0, d = 0;
            bestRunAt(i, j, r, d);
            if (r < 4) continue;
            CorrCell c;
            c.i = i; c.j = j; c.dir = d; c.run = r;
            all.push_back(c);
        }

    for (size_t a = 0; a < all.size(); a++)
        for (size_t b = a + 1; b < all.size(); b++)
            if (all[b].run > all[a].run)
            {
                CorrCell t = all[a];
                all[a] = all[b];
                all[b] = t;
            }

    std::vector<CorrCell> keep;
    for (size_t a = 0; a < all.size(); a++)
    {
        bool ok = true;
        for (size_t b = 0; b < keep.size(); b++)
        {
            int di = all[a].i - keep[b].i;
            int dj = all[a].j - keep[b].j;
            if (di * di + dj * dj < 90) { ok = false; break; }
        }
        if (ok) keep.push_back(all[a]);
        if (keep.size() >= 20) break;
    }
    return keep;
}

void lookAtFrom(glm::vec3 eye, glm::vec3 target)
{
    camera.Position = eye;
    glm::vec3 d = target - eye;
    float len = glm::length(d);
    if (len < 0.0001f) len = 0.0001f;
    camera.Yaw = atan2f(d.z, d.x) * 57.29578f;
    camera.Pitch = asinf(d.y / len) * 57.29578f;
    camera.ProcessMouseMovement(0.0f, 0.0f);
}

bool cellOf(glm::vec3 p, int& ci, int& cj)
{
    ci = (int)floor(p.x / CELL + GRID_N / 2.0f);
    cj = (int)floor(p.z / CELL + GRID_N / 2.0f);
    if (ci < 1) ci = 1;
    if (cj < 1) cj = 1;
    if (ci > GRID_N - 2) ci = GRID_N - 2;
    if (cj > GRID_N - 2) cj = GRID_N - 2;
    if (!openCell[ci][cj])
    {
        bool found = false;
        for (int r = 1; r <= 6 && !found; r++)
            for (int a = -r; a <= r && !found; a++)
                for (int b = -r; b <= r && !found; b++)
                {
                    int ni = ci + a, nj = cj + b;
                    if (ni < 1 || nj < 1 || ni > GRID_N - 2 || nj > GRID_N - 2) continue;
                    if (!openCell[ni][nj]) continue;
                    ci = ni; cj = nj; found = true;
                }
        if (!found) return false;
    }
    return true;
}

glm::vec3 openEyeNear(int ci, int cj, float dist)
{
    int ds[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
    int r = 0, d = 0;
    bestRunAt(ci, cj, r, d);
    if (r <= 0)
    {
        r = 1;
        for (int q = 0; q < 4; q++)
        {
            int ni = ci + ds[q][0], nj = cj + ds[q][1];
            if (ni < 1 || nj < 1 || ni > GRID_N - 2 || nj > GRID_N - 2) continue;
            if (openCell[ni][nj]) { d = q; break; }
        }
    }
    glm::vec3 base = cellCenter(ci, cj);
    glm::vec3 p = base + glm::vec3(ds[d][0] * dist, 0.0f, ds[d][1] * dist);
    p.y = heightAtWorld(p.x, p.z) + EYE_H;
    return p;
}

void setupShot(int idx, int& phase)
{
    phase = 0;
    gDropScale = 1.0f;
    gDropTall = 1.0f;
    std::vector<CorrCell> corr = getCorridorCells();

    if (idx == 1)
    {
        int ci = 1, cj = 1;
        cellOf(gLightPos[0], ci, cj);
        glm::vec3 eye = openEyeNear(ci, cj, CELL * 1.5f);
        lookAtFrom(eye, gLightPos[0]);
        return;
    }

    if (idx == 2)
    {
        std::vector<std::pair<int, int> > cells = collectOpenCells();
        float bestD = -1.0f;
        glm::vec3 bp(0.0f);
        for (size_t p = 0; p < cells.size(); p++)
        {
            glm::vec3 c = cellCenter(cells[p].first, cells[p].second);
            float md = 1e9f;
            for (int k = 0; k < 16; k++)
            {
                float d = glm::distance(c, gLightPos[k]);
                if (d < md) md = d;
            }
            if (md > bestD) { bestD = md; bp = c; }
        }
        camera.Position = glm::vec3(bp.x, heightAtWorld(bp.x, bp.z) + EYE_H, bp.z);
        int di = 0, dj = 0, rr = 0, dd = 0;
        cellOf(bp, di, dj);
        bestRunAt(di, dj, rr, dd);
        camera.Yaw = yawForDir(dd);
        camera.Pitch = 0.0f;
        camera.ProcessMouseMovement(0.0f, 0.0f);
        return;
    }

    if (idx == 7)
    {
        glm::vec3 ip = gItems[0].pos;
        glm::vec3 eye = ip + glm::vec3(1.7f, 0.15f, 1.7f);
        eye.y = heightAtWorld(eye.x, eye.z) + EYE_H;
        lookAtFrom(eye, ip);
        return;
    }

    if (idx == 8)
    {
        int ci = 1, cj = 1;
        cellOf(gExitPos, ci, cj);
        glm::vec3 eye = openEyeNear(ci, cj, CELL * 2.6f);
        lookAtFrom(eye, gExitPos);
        phase = 4;
        return;
    }

    int want = 0;
    if (idx == 0)      want = 0;
    else if (idx == 3) want = 3;
    else if (idx == 4) want = 6;
    else if (idx == 5) want = 9;
    else if (idx == 6) want = 12;

    if (corr.empty())
    {
        glm::vec3 p = cellCenter(1, 1);
        camera.Position = glm::vec3(p.x, heightAtWorld(p.x, p.z) + EYE_H, p.z);
        camera.Yaw = 0.0f;
        camera.Pitch = 0.0f;
        camera.ProcessMouseMovement(0.0f, 0.0f);
        return;
    }
    if (want >= (int)corr.size()) want = (int)corr.size() - 1;

    CorrCell c = corr[want];
    glm::vec3 p = cellCenter(c.i, c.j);
    camera.Position = glm::vec3(p.x, heightAtWorld(p.x, p.z) + EYE_H, p.z);
    camera.Yaw = yawForDir(c.dir);
    camera.Pitch = 0.0f;

    if (idx == 3) camera.Pitch = -40.0f;
    if (idx == 4) { camera.Pitch = 13.0f; phase = 3; }
    if (idx == 5) { camera.Pitch = -1.0f; phase = 1; }
    if (idx == 6) { camera.Pitch = 2.0f;  phase = 2; }

    camera.ProcessMouseMovement(0.0f, 0.0f);
}

int main(int argc, char** argv)
{
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(SCR_W, SCR_H, "Backrooms", NULL, NULL);
    if (window == NULL)
    {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    HWND hwnd = glfwGetWin32Window(window);
    if (hwnd)
    {
        ImmAssociateContext(hwnd, NULL);
        SetFocus(hwnd);
    }

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    gRng.seed((unsigned)time(NULL) + (unsigned)clock());

    for (int a = 1; a < argc; a++)
        if (strcmp(argv[a], "--shots") == 0) gShotMode = true;

    generateMaze();
    buildHeights();
    buildGeometry();
    pickLights();
    placeItems();
    placeExit();
    initEntity();
    initDrops();

    {
        std::vector<std::pair<int, int> > cells = collectOpenCells();
        int   bestI = 1, bestJ = 1;
        int   bestRun = 0, bestDir = 0;
        float bestScore = -1e9f;

        for (size_t p = 0; p < cells.size(); p++)
        {
            int i = cells[p].first;
            int j = cells[p].second;

            int nb = 0;
            if (openCell[i - 1][j]) nb++;
            if (openCell[i + 1][j]) nb++;
            if (openCell[i][j - 1]) nb++;
            if (openCell[i][j + 1]) nb++;

                        float cx = (float)i - GRID_N / 2.0f;
            float cz = (float)j - GRID_N / 2.0f;

            int run = 0, dir = 0;
            int ds[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
            for (int q = 0; q < 4; q++)
            {
                int cnt = 0;
                for (int st = 1; st <= 5; st++)
                {
                    int ni = i + ds[q][0] * st;
                    int nj = j + ds[q][1] * st;
                    if (ni <= 0 || nj <= 0 || ni >= GRID_N || nj >= GRID_N) break;
                    if (!openCell[ni][nj]) break;
                    cnt++;
                }
                if (cnt > run) { run = cnt; dir = q; }
            }

            float score = (float)(run * 6 + nb * 2) + sqrtf(cx * cx + cz * cz) * 0.3f;
            if (score > bestScore) { bestScore = score; bestI = i; bestJ = j; bestRun = run; bestDir = dir; }
        }

        camera.Position = cellCenter(bestI, bestJ);
        camera.Position.y += EYE_H;

        camera.Pitch = 0.0f;
                if (bestDir == 0)      camera.Yaw = 0.0f;
        else if (bestDir == 1) camera.Yaw = 180.0f;
        else if (bestDir == 2) camera.Yaw = 90.0f;
        else                   camera.Yaw = -90.0f;

        camera.ProcessMouseMovement(0.0f, 0.0f);
        camera.MovementSpeed = 4.6f;

        std::cout << "spawn cell " << bestI << "," << bestJ << std::endl;
    }

    glGenVertexArrays(1, &gVAO);
    glGenBuffers(1, &gVBO);
    glBindVertexArray(gVAO);
    glBindBuffer(GL_ARRAY_BUFFER, gVBO);
    glBufferData(GL_ARRAY_BUFFER, (GLsizei)(gVerts.size() * sizeof(float)), gVerts.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);

    buildCube();

    Shader corridorShader("corridor.vert", "corridor.frag");
    Shader minimapShader("minimap.vert", "minimap.frag");

    int   vertexCount = (int)(gVerts.size() / 7);
    float halfWorld = (GRID_N / 2.0f) * CELL;

    int   frameCnt = 0;
    float fpsTimer = (float)glfwGetTime();

    std::cout << "scene vertices: " << vertexCount << std::endl;

    while (!glfwWindowShouldClose(window))
    {
        float now = (float)glfwGetTime();
        deltaTime = now - lastFrame;
        if (deltaTime > 0.15f) deltaTime = 0.15f;
        lastFrame = now;

        if (gShotMode && !gShotApplied)
        {
            setupShot(gShotIdx, gShotPhase);
            gBlockActive = false;
            gExitActive = false;
            gShotApplied = true;
            gShotTimer = now;
        }

        if (!gShotMode)
        {
            processInput(window, deltaTime);
        }
        updateGame(now, deltaTime);

        if (gShotMode)
        {
            glm::vec3 fwd = camera.GetFlatFront();

            if (gShotPhase == 1)
            {
                float px = camera.Position.x + fwd.x * CELL * 2.2f;
                float pz = camera.Position.z + fwd.z * CELL * 2.2f;
                int bi = (int)floor(px / CELL + GRID_N / 2.0f);
                int bj = (int)floor(pz / CELL + GRID_N / 2.0f);

                if (bi > 0 && bj > 0 && bi < GRID_N && bj < GRID_N)
                {
                    if (!openCell[bi][bj])
                    {
                        bi = (int)floor(camera.Position.x / CELL + GRID_N / 2.0f);
                        bj = (int)floor(camera.Position.z / CELL + GRID_N / 2.0f);
                    }
                    gBlockActive = true;
                    gBlockI = bi;
                    gBlockJ = bj;
                }
            }
            else if (gShotPhase == 2)
            {
                glm::vec3 ep = camera.Position + fwd * 9.5f;
                ep.y = heightAtWorld(ep.x, ep.z) + 1.1f;
                gEntityPos = ep;
                gEntityTarget = ep;
            }
            else if (gShotPhase == 3)
            {
                glm::vec3 dp = camera.Position + fwd * 1.5f;
                gDrops[0].pos = glm::vec3(dp.x, heightAtWorld(dp.x, dp.z) + 1.62f, dp.z);
                gDropScale = 1.15f;
                gDropTall = 3.4f;
                gDrops[0].wait = 0.0f;
                gDrops[0].vy = 0.0f;
            }
            else if (gShotPhase == 4)
            {
                gExitActive = true;
            }
        }

        glClearColor(gFogColor.r, gFogColor.g, gFogColor.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::mat4 proj = glm::perspective(glm::radians(camera.Zoom),
                                          (float)SCR_W / SCR_H, 0.05f, 160.0f);
        glm::mat4 view = camera.GetViewMatrix();

        gLightPos[16] = camera.Position + camera.GetFlatFront() * 1.2f + glm::vec3(0.0f, -0.15f, 0.0f);

        float flick[LIGHT_N];
        for (int k = 0; k < LIGHT_N; k++)
        {
            if (k == 16) { flick[k] = 1.0f; continue; }
            float ph = now * 2.4f + k * 1.9f;
            float spike = pow((std::max)(0.0f, sinf(ph)), 26.0f);
            flick[k] = 1.0f - 0.26f * spike + 0.05f * sinf(now * 0.8f + k * 2.0f);
            if (flick[k] < 0.6f) flick[k] = 0.6f;
        }

        corridorShader.use();
        corridorShader.setMat4("proj", proj);
        corridorShader.setMat4("view", view);
        corridorShader.setVec3("camPos", camera.Position);
        corridorShader.setVec3("lightColor", gLightColor);
        corridorShader.setFloat("fogStart", gFogStart);
        corridorShader.setFloat("fogEnd", gFogEnd);
        corridorShader.setVec3("fogColor", gFogColor);
        corridorShader.setFloat("timeSeed", now);

        for (int k = 0; k < LIGHT_N; k++)
        {
            char nm[32];
            sprintf_s(nm, sizeof(nm), "lightPos[%d]", k);
            corridorShader.setVec3(nm, gLightPos[k]);
            char nf[32];
            sprintf_s(nf, sizeof(nf), "lightFlicker[%d]", k);
            corridorShader.setFloat(nf, flick[k]);
        }

        glBindVertexArray(gVAO);
        corridorShader.setInt("uIsObject", 0);
        corridorShader.setFloat("uObjType", 0.0f);
        glm::mat4 identity(1.0f);
        corridorShader.setMat4("model", identity);
        glDrawArrays(GL_TRIANGLES, 0, vertexCount);

        glBindVertexArray(gCubeVAO);
        corridorShader.setInt("uIsObject", 1);

        for (int k = 0; k < 16; k++)
        {
            glm::mat4 lm = glm::translate(glm::mat4(1.0f), gLightPos[k]);
            lm = glm::scale(lm, glm::vec3(1.8f, 0.12f, 0.45f));
            corridorShader.setFloat("uObjType", 6.0f);
            corridorShader.setMat4("model", lm);
            glDrawArrays(GL_TRIANGLES, 0, 36);
        }

        for (int k = 0; k < ITEM_N; k++)
        {
            if (gItems[k].taken) continue;
            float bobY = sinf(now * 1.6f + k) * 0.22f;
            glm::vec3 p = gItems[k].pos;
            p.y += bobY;
            glm::mat4 m = glm::translate(glm::mat4(1.0f), p);
            m = glm::rotate(m, now * 1.4f + k, glm::vec3(0.0f, 1.0f, 0.0f));
            m = glm::scale(m, glm::vec3(0.42f, 0.42f, 0.42f));
            corridorShader.setFloat("uObjType", 3.0f);
            corridorShader.setMat4("model", m);
            glDrawArrays(GL_TRIANGLES, 0, 36);
        }

        {
            glm::mat4 m = glm::translate(glm::mat4(1.0f), gEntityPos);
            m = glm::scale(m, glm::vec3(0.75f, 2.2f, 0.75f));
            corridorShader.setFloat("uObjType", 4.0f);
            corridorShader.setMat4("model", m);
            glDrawArrays(GL_TRIANGLES, 0, 36);
        }
        for (int k = 0; k < 20; k++)
        {
            if (gDrops[k].wait > 0.0f) continue;
            glm::mat4 dm = glm::translate(glm::mat4(1.0f), gDrops[k].pos);
            dm = glm::scale(dm, glm::vec3(0.09f * gDropScale, 0.26f * gDropScale * gDropTall, 0.09f * gDropScale));
            corridorShader.setFloat("uObjType", 7.0f);
            corridorShader.setMat4("model", dm);
            glDrawArrays(GL_TRIANGLES, 0, 36);
        }

        if (gBlockActive)
        {
            glm::vec3 bc = cellCenter(gBlockI, gBlockJ);
            glm::mat4 bm = glm::translate(glm::mat4(1.0f), glm::vec3(bc.x, bc.y + CEIL_H * 0.5f, bc.z));
            bm = glm::scale(bm, glm::vec3(CELL * 0.96f, CEIL_H, 0.42f));
            corridorShader.setFloat("uObjType", 4.0f);
            corridorShader.setMat4("model", bm);
            glDrawArrays(GL_TRIANGLES, 0, 36);
        }

        if (gExitActive)
        {
            glm::mat4 m = glm::translate(glm::mat4(1.0f), gExitPos);
            m = glm::rotate(m, now * 0.6f, glm::vec3(0.0f, 1.0f, 0.0f));
            m = glm::scale(m, glm::vec3(1.1f, 2.2f, 1.1f));
            corridorShader.setFloat("uObjType", 5.0f);
            corridorShader.setMat4("model", m);
            glDrawArrays(GL_TRIANGLES, 0, 36);
        }

        glViewport(SCR_W - 202, SCR_H - 202, 190, 190);
        glDisable(GL_DEPTH_TEST);

        glm::mat4 mapProj = glm::ortho(-halfWorld, halfWorld, -halfWorld, halfWorld, 0.1f, 220.0f);
        glm::mat4 mapView = glm::lookAt(glm::vec3(camera.Position.x, 40.0f, camera.Position.z),
                                        glm::vec3(camera.Position.x, 0.0f, camera.Position.z),
                                        glm::vec3(0.0f, 0.0f, -1.0f));

        minimapShader.use();
        minimapShader.setMat4("proj", mapProj);
        minimapShader.setMat4("view", mapView);
        minimapShader.setMat4("model", identity);
        minimapShader.setVec3("playerPos", camera.Position);
        minimapShader.setVec3("playerColor", glm::vec3(0.95f, 0.25f, 0.20f));
        minimapShader.setVec3("exitPos", gExitPos);
        minimapShader.setInt("itemCount", ITEM_N);
        for (int k = 0; k < ITEM_N; k++)
        {
            char nm[32];
            sprintf_s(nm, sizeof(nm), "itemPos[%d]", k);
            glm::vec3 p = gItems[k].taken ? glm::vec3(100000.0f, 0.0f, 100000.0f) : gItems[k].pos;
            minimapShader.setVec3(nm, p);
        }

        glBindVertexArray(gVAO);
        glDrawArrays(GL_TRIANGLES, 0, vertexCount);

        glViewport(0, 0, SCR_W, SCR_H);
        glEnable(GL_DEPTH_TEST);

        frameCnt++;
        if (now - fpsTimer > 0.5f)
        {
            float fps = frameCnt / (now - fpsTimer);
            std::stringstream ss;
            ss.setf(std::ios::fixed);
            ss.precision(1);
            ss << "Backrooms  FPS " << fps
               << "  X " << camera.Position.x
               << "  Y " << camera.Position.y
               << "  Z " << camera.Position.z
               << "  notes " << gCollected << "/" << ITEM_N;
            if (gEscaped) ss << "  ESCAPED";
            glfwSetWindowTitle(window, ss.str().c_str());
            frameCnt = 0;
            fpsTimer = now;
        }

        glfwSwapBuffers(window);

        int fbw = 0, fbh = 0;
        glfwGetFramebufferSize(window, &fbw, &fbh);

        if (gShotMode)
        {
            if (now - gShotTimer > 1.1f)
            {
                char sp[64];
                sprintf_s(sp, sizeof(sp), "shots/shot_%02d.bmp", gShotIdx + 1);
                saveBMP(fbw, fbh, sp);

                gShotIdx++;
                gShotApplied = false;
                gF2Down = false;
                if (gShotIdx >= 9) glfwSetWindowShouldClose(window, true);
            }
            glfwPollEvents();
            continue;
        }

        if (!gShotDone && now > 3.0f)
        {
            saveBMP(fbw, fbh, "shot_auto.bmp");
            gShotDone = true;
        }
        if (keyDown(window, GLFW_KEY_F2, 0x71) && !gF2Down)
        {
            gF2Down = true;
            gShotCount++;
            char sp[64];
            sprintf_s(sp, sizeof(sp), "shot_%02d.bmp", gShotCount);
            saveBMP(fbw, fbh, sp);
        }
        if (!keyDown(window, GLFW_KEY_F2, 0x71)) gF2Down = false;

        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &gVAO);
    glDeleteBuffers(1, &gVBO);
    glDeleteVertexArrays(1, &gCubeVAO);
    glDeleteBuffers(1, &gCubeVBO);
    glfwTerminate();
    return 0;
}














