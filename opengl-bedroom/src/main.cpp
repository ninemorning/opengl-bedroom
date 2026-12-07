#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <vector>
#include <random>
#include <cmath>
#include <iostream>
#include <string>
#include <ctime>
#include "Shader.h"
#include "Camera.h"
#include "Model.h"

const float ROOM_W = 7.0f;
const float ROOM_H = 3.0f;
const float ROOM_D = 5.5f;
const float WALL_TILE = 0.5f;
const int SNOW_COUNT = 45000;
const int SPARK_COUNT = 400;
const float SNOW_HEIGHT = 10.0f;
const float FURNITURE_SCALE = 1.8f;

const float DOOR_X0 = -2.15f;
const float DOOR_X1 = -1.15f;
const float DOOR_H = 2.1f;
const float DOOR_Z = 2.72f;
const float PLAYER_R = 0.15f;
const float SNOWMAN_X = 0.5f;
const float SNOWMAN_Z = -5.5f;
const glm::vec3 BENCH_POS(2.8f, 0.0f, -5.8f);
const glm::vec3 ARMCHAIR_POS(0.5f, 0.0f, 1.45f);
const glm::vec3 SOFA_POS(-0.2f, 0.0f, -0.85f);
const glm::vec3 COFFEE_POS(1.2f, 0.0f, -1.0f);
const glm::vec3 DESK_POS(0.5f, 0.0f, 2.36f);
const int STAR_COUNT = 1500;
const float WALK_SPEED = 2.5f;
const float RUN_SPEED = 6.0f;
const float WALK_FOV = 60.0f;
const float RUN_FOV = 70.0f;

Camera camera(glm::vec3(-1.0f, 1.6f, 0.8f));
float lastX = 640.0f;
float lastY = 360.0f;
bool firstMouse = true;

bool lampOn = true;
bool ceilingOn = true;
bool lWasDown = false;
bool kWasDown = false;
bool fWasDown = false;
bool eWasDown = false;

bool inBed = false;
bool onSofa = false;
bool doorOpen = false;
float doorAngle = 0.0f;
bool snowmanHugged = false;
bool onBench = false;
bool onArmchair = false;

int weather = 0;
bool w1WasDown = false;
bool w2WasDown = false;
bool w3WasDown = false;
bool w4WasDown = false;
bool w5WasDown = false;

bool gWasDown = false;
bool qWasDown = false;

struct Exhibit
{
    const char* key;
    glm::vec3 pos;
    float radius;
};

const Exhibit EXHIBITS[] = {
    { "gate", glm::vec3(-31.0f, 1.6f, 7.0f), 5.0f },
    { "cabin", glm::vec3(-1.65f, 1.6f, 5.0f), 2.2f },
    { "fireplace", glm::vec3(2.45f, 0.8f, -1.0f), 2.4f },
    { "wreath", glm::vec3(2.66f, 1.95f, -1.0f), 2.4f },
    { "rug", glm::vec3(0.72f, 0.05f, -0.85f), 2.2f },
    { "clock", glm::vec3(-0.55f, 1.6f, 2.53f), 2.0f },
    { "window", glm::vec3(0.5f, 1.6f, -2.75f), 2.6f },
    { "tree", glm::vec3(2.5f, 1.2f, 1.9f), 2.2f },
    { "bed", glm::vec3(-2.6f, 0.7f, -1.7f), 2.2f },
    { "desk", glm::vec3(0.5f, 0.9f, 2.36f), 1.8f },
    { "backyard", glm::vec3(1.6f, 1.0f, -5.6f), 3.0f }
};
const int EXHIBIT_COUNT = sizeof(EXHIBITS) / sizeof(EXHIBITS[0]);
int nearExhibit = -1;
int openCard = -1;
float precip = 0.6f;
float fireLevel = 1.0f;
float sparkBurst = 0.0f;

bool moving = false;
bool running = false;

struct Surface
{
    glm::mat4 model;
    unsigned int texture;
    glm::vec2 uvScale = glm::vec2(1.0f);
    glm::vec3 emissive = glm::vec3(0.0f);
    glm::vec2 uvOffset = glm::vec2(0.0f);
};

struct Flame
{
    glm::vec3 center;
    glm::vec2 size;
    float seed;
};

struct Prop
{
    Model* model;
    glm::vec3 pos;
    float yaw;
    float scale = FURNITURE_SCALE;
};

struct Mat
{
    unsigned int tex;
    glm::vec3 color;
};

struct AABB
{
    glm::vec3 min;
    glm::vec3 max;

    bool check(glm::vec3 pos, float r = 0.3f) const
    {
        return (pos.x + r >= min.x && pos.x - r <= max.x &&
            pos.y + r >= min.y && pos.y - r <= max.y &&
            pos.z + r >= min.z && pos.z - r <= max.z);
    }
};

struct Frustum
{
    glm::vec4 p[6];

    void update(const glm::mat4& m)
    {
        for (int i = 0; i < 3; i++)
            for (int s = 0; s < 2; s++)
            {
                float sg = s ? -1.0f : 1.0f;
                glm::vec4 pl(m[0][3] + sg * m[0][i], m[1][3] + sg * m[1][i], m[2][3] + sg * m[2][i], m[3][3] + sg * m[3][i]);
                pl /= glm::length(glm::vec3(pl));
                p[i * 2 + s] = pl;
            }
    }

    bool sphere(const glm::vec3& c, float r) const
    {
        for (int i = 0; i < 6; i++)
            if (glm::dot(glm::vec3(p[i]), c) + p[i].w < -r) return false;
        return true;
    }
};

Frustum frustum;

// ================= 河流与山（碰撞要用，所以放在最前面） =================
struct RiverDef { float baseZ, amp1, freq1, amp2, freq2, phase, halfW; };

float riverCenter(const RiverDef& r, float x)
{
    return r.baseZ + r.amp1 * std::sin(x * r.freq1 + r.phase)
        + r.amp2 * std::sin(x * r.freq2 + r.phase * 2.3f);
}

float riverHalfW(const RiverDef& r, float x)
{
    return r.halfW * (1.0f + 0.25f * std::sin(x * 0.31f + r.phase));
}

struct Mountain
{
    glm::vec3 pos;
    float rx, rz, height, yaw, layer; // layer: 0=近, 1=远（越远越朦胧）
};

const RiverDef northRiver{ -15.0f, 2.2f, 0.11f, 0.8f, 0.27f, 0.6f, 1.9f };
const RiverDef southRiver{ 30.0f, 2.5f, 0.09f, 0.9f, 0.23f, 2.1f, 2.2f };
const float BRIDGE_X = 5.0f;
std::vector<Mountain> mountainList;

std::vector<AABB> colliders = {
    { glm::vec3(-ROOM_W / 2 - 0.3f, 0, -ROOM_D / 2 - 0.3f), glm::vec3(-ROOM_W / 2 + 0.2f, ROOM_H, ROOM_D / 2 + 0.3f) },
    { glm::vec3(ROOM_W / 2 - 0.2f, 0, -ROOM_D / 2 - 0.3f), glm::vec3(ROOM_W / 2 + 0.3f, ROOM_H, ROOM_D / 2 + 0.3f) },
    { glm::vec3(-ROOM_W / 2 - 0.3f, 0, -ROOM_D / 2 - 0.3f), glm::vec3(ROOM_W / 2 + 0.3f, ROOM_H, -ROOM_D / 2 + 0.2f) },
    { glm::vec3(-ROOM_W / 2 - 0.3f, 0, ROOM_D / 2 - 0.2f), glm::vec3(DOOR_X0, ROOM_H, ROOM_D / 2 + 0.3f) },
    { glm::vec3(DOOR_X1, 0, ROOM_D / 2 - 0.2f), glm::vec3(ROOM_W / 2 + 0.3f, ROOM_H, ROOM_D / 2 + 0.3f) },
    { glm::vec3(3.65f, 0, -1.45f), glm::vec3(4.3f, 6.0f, -0.55f) },
    { glm::vec3(-3.25f, 0, -2.6f), glm::vec3(-1.95f, 2.0f, -0.85f) },
    { glm::vec3(-0.6f, 0, -2.0f), glm::vec3(0.2f, 1.0f, 0.3f) },
    { glm::vec3(-0.07f, 0, 2.0f), glm::vec3(1.07f, 1.0f, 2.75f) },
    { glm::vec3(2.3f, 0, -1.8f), glm::vec3(3.5f, 3.0f, -0.2f) }
};

AABB doorGap = { glm::vec3(DOOR_X0, 0, ROOM_D / 2 - 0.2f), glm::vec3(DOOR_X1, ROOM_H, ROOM_D / 2) };

bool blockedAt(const glm::vec3& p)
{
    for (const auto& b : colliders)
        if (b.check(p, PLAYER_R)) return true;
    if (!doorOpen && doorGap.check(p, PLAYER_R)) return true;

    // 山：圆锥体，越往上越窄，贴着山坡走会被挡住，不会穿进山里
    for (const auto& m : mountainList)
    {
        float k = 1.0f - 1.6f / m.height;
        if (k <= 0.0f) continue;
        float dx = p.x - m.pos.x, dz = p.z - m.pos.z;
        float rr = 0.5f * (m.rx + m.rz) * 0.8f * k;
        if (dx * dx + dz * dz < rr * rr) return true;
    }

    // 北边的小河：只能从桥上过
    float dRiver = std::fabs(p.z - riverCenter(northRiver, p.x));
    if (dRiver < riverHalfW(northRiver, p.x) + 0.2f && std::fabs(p.x - BRIDGE_X) > 1.0f) return true;

    return false;
}

void framebufferSizeCallback(GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
}

void mouseCallback(GLFWwindow* window, double xpos, double ypos)
{
    float x = (float)xpos;
    float y = (float)ypos;
    if (firstMouse)
    {
        lastX = x;
        lastY = y;
        firstMouse = false;
    }
    camera.look(x - lastX, lastY - y);
    lastX = x;
    lastY = y;
}

bool keyPressedOnce(GLFWwindow* window, int key, bool& wasDown)
{
    bool down = glfwGetKey(window, key) == GLFW_PRESS;
    bool pressed = down && !wasDown;
    wasDown = down;
    return pressed;
}

void processInput(GLFWwindow* window, float dt)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    if (keyPressedOnce(window, GLFW_KEY_Q, qWasDown))
    {
        if (openCard >= 0) openCard = -1;
        else if (nearExhibit >= 0) openCard = nearExhibit;
    }

    if (keyPressedOnce(window, GLFW_KEY_1, w1WasDown)) weather = 0;
    if (keyPressedOnce(window, GLFW_KEY_2, w2WasDown)) weather = 1;
    if (keyPressedOnce(window, GLFW_KEY_3, w3WasDown)) weather = 2;
    if (keyPressedOnce(window, GLFW_KEY_4, w4WasDown)) weather = 3;
    if (keyPressedOnce(window, GLFW_KEY_5, w5WasDown)) weather = 4;

    if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) precip = glm::min(precip + dt * 0.4f, 1.0f);
    if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) precip = glm::max(precip - dt * 0.4f, 0.05f);

    if (keyPressedOnce(window, GLFW_KEY_G, gWasDown))
    {
        glm::vec3 fireplacePos(2.6f, 0.6f, -1.0f);
        if (glm::distance(camera.position, fireplacePos) < 3.0f)
        {
            fireLevel = glm::min(fireLevel + 0.6f, 2.5f);
            sparkBurst = 1.0f;
        }
    }

    if (keyPressedOnce(window, GLFW_KEY_E, eWasDown))
    {
        glm::vec3 doorPos(-1.65f, 1.05f, DOOR_Z);
        if (glm::distance(camera.position, doorPos) < 3.0f)
        {
            if (!(doorOpen && doorGap.check(camera.position, 0.45f)))
                doorOpen = !doorOpen;
        }
    }

    if (keyPressedOnce(window, GLFW_KEY_F, fWasDown))
    {
        glm::vec3 bedPos(-2.6f, 1.2f, -1.71f);
        glm::vec3 sofaPos = SOFA_POS + glm::vec3(0.0f, 1.0f, 0.0f);
        glm::vec3 snowmanPos(SNOWMAN_X, 1.0f, SNOWMAN_Z);
        glm::vec3 deskLampPos = DESK_POS + glm::vec3(0.35f, 1.2f, 0.12f);
        float distBench = glm::distance(camera.position, BENCH_POS + glm::vec3(0.0f, 1.0f, 0.0f));
        float distArmchair = glm::distance(camera.position, ARMCHAIR_POS + glm::vec3(0.0f, 1.0f, 0.0f));

        float distBed = glm::distance(camera.position, bedPos);
        float distSofa = glm::distance(camera.position, sofaPos);
        float distSnowman = glm::distance(camera.position, snowmanPos);
        float distLamp = glm::distance(camera.position, deskLampPos);

        if (onBench || (!inBed && !onSofa && !onArmchair && distBench < 2.0f))
        {
            onBench = !onBench;
            if (onBench)
            {
                camera.position = BENCH_POS + glm::vec3(0.0f, 1.1f, -0.05f);
                camera.yaw = -90.0f;
                camera.pitch = 0.0f;
                camera.look(0.0f, 0.0f);
            }
            else camera.position = BENCH_POS + glm::vec3(0.0f, 1.6f, -0.9f);
        }
        else if (onArmchair || (!inBed && !onSofa && distArmchair < 1.3f))
        {
            onArmchair = !onArmchair;
            if (onArmchair)
            {
                camera.position = ARMCHAIR_POS + glm::vec3(0.0f, 1.15f, 0.05f);
                camera.yaw = 90.0f;
                camera.pitch = -15.0f;
                camera.look(0.0f, 0.0f);
            }
            else camera.position = ARMCHAIR_POS + glm::vec3(0.0f, 1.6f, -0.8f);
        }
        else if (distLamp < 2.0f)
        {
            lampOn = !lampOn;
        }
        else if (distBed < 2.5f)
        {
            inBed = !inBed;
            onSofa = false;
            if (inBed) camera.position = glm::vec3(-2.6f, 1.0f, -1.9f);
            else camera.position = glm::vec3(-1.5f, 1.6f, -1.0f);
        }
        else if (distSofa < 2.2f)
        {
            onSofa = !onSofa;
            inBed = false;
            if (onSofa)
            {
                camera.position = SOFA_POS + glm::vec3(0.05f, 1.1f, 0.0f);
                camera.yaw = 0.0f;
                camera.pitch = -5.0f;
                camera.look(0.0f, 0.0f);
            }
            else camera.position = glm::vec3(0.4f, 1.6f, 0.8f);
        }
        else if (distSnowman < 2.0f)
        {
            snowmanHugged = !snowmanHugged;
        }
        else
        {
            lampOn = !lampOn;
        }
    }

    if (inBed || onSofa || onBench || onArmchair)
    {
        moving = false;
        running = false;
        return;
    }

    moving = glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS ||
        glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS;
    running = moving && (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS);
    camera.speed = running ? RUN_SPEED : WALK_SPEED;

    glm::vec3 oldPos = camera.position;
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) camera.move(Move::Forward, dt);
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) camera.move(Move::Backward, dt);
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) camera.move(Move::Left, dt);
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) camera.move(Move::Right, dt);

    glm::vec3 newPos = camera.position;
    if (blockedAt(newPos))
    {
        glm::vec3 tryX(newPos.x, newPos.y, oldPos.z);
        glm::vec3 tryZ(oldPos.x, newPos.y, newPos.z);
        if (!blockedAt(tryX)) camera.position = tryX;
        else if (!blockedAt(tryZ)) camera.position = tryZ;
        else camera.position = oldPos;
    }

    camera.position.x = glm::clamp(camera.position.x, -75.0f, 75.0f);
    camera.position.z = glm::clamp(camera.position.z, -75.0f, 85.0f);

    if (keyPressedOnce(window, GLFW_KEY_L, lWasDown)) lampOn = !lampOn;
    if (keyPressedOnce(window, GLFW_KEY_K, kWasDown)) ceilingOn = !ceilingOn;
}

unsigned int loadTexture(const char* path)
{
    unsigned int tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    int w, h, ch;
    unsigned char* data = stbi_load(path, &w, &h, &ch, 3);
    if (data)
    {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, data);
        stbi_image_free(data);
    }
    else
    {
        unsigned char gray[3] = { 180, 180, 180 };
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 1, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, gray);
    }
    glGenerateMipmap(GL_TEXTURE_2D);
    return tex;
}

unsigned int loadUiTexture(const std::string& path)
{
    unsigned int tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    int w, h, ch;
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &ch, 4);
    if (data)
    {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
        stbi_image_free(data);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    else
    {
        std::cout << "Failed to load UI texture: " << path << std::endl;
        unsigned char clear[4] = { 0, 0, 0, 0 };
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, clear);
    }
    return tex;
}

unsigned int makeFrostTexture(int size)
{
    std::vector<unsigned char> px(size * size * 4);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++)
        {
            float u = (x + 0.5f) / size, v = (y + 0.5f) / size;
            float d1 = (u + v * 0.5f - 0.45f) / 0.07f;
            float d2 = (u + v * 0.5f - 0.62f) / 0.025f;
            float sheen = 0.10f * std::exp(-d1 * d1) + 0.08f * std::exp(-d2 * d2);
            unsigned char* p = &px[(y * size + x) * 4];
            p[0] = 205;
            p[1] = 222;
            p[2] = 240;
            p[3] = (unsigned char)((0.07f + sheen) * 255.0f);
        }
    unsigned int tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    return tex;
}

unsigned int makeFurTexture(int size)
{
    std::mt19937 rng(42);
    std::uniform_real_distribution<float> d01(0.0f, 1.0f);
    std::vector<unsigned char> px(size * size * 4);
    const float corner = 0.08f;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++)
        {
            float u = (x + 0.5f) / size, v = (y + 0.5f) / size;
            float qx = glm::max(glm::abs(u - 0.5f) - (0.5f - corner - 0.02f), 0.0f);
            float qy = glm::max(glm::abs(v - 0.5f) - (0.5f - corner - 0.02f), 0.0f);
            float edge = corner - std::sqrt(qx * qx + qy * qy);
            float h = 0.15f + 0.85f * d01(rng);
            float fade = glm::clamp(edge / 0.03f + (d01(rng) - 0.5f) * 0.6f, 0.0f, 1.0f);
            float a = edge > 0.0f ? h * fade : 0.0f;
            float tone = 0.9f + 0.1f * d01(rng);
            unsigned char* p = &px[(y * size + x) * 4];
            p[0] = (unsigned char)(248 * tone);
            p[1] = (unsigned char)(245 * tone);
            p[2] = (unsigned char)(240 * tone);
            p[3] = (unsigned char)(a * 255.0f);
        }
    unsigned int tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    return tex;
}

unsigned int makeColorTexture(unsigned char r, unsigned char g, unsigned char b)
{
    unsigned int tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    unsigned char c[3] = { r, g, b };
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 1, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, c);
    return tex;
}

unsigned int createVAO(const float* vertices, size_t size)
{
    unsigned int vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, size, vertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
    return vao;
}

unsigned int createQuad()
{
    float vertices[] = {
        -0.5f, 0.0f, -0.5f,  0.0f, 1.0f, 0.0f,  0.0f, 0.0f,
         0.5f, 0.0f, -0.5f,  0.0f, 1.0f, 0.0f,  1.0f, 0.0f,
         0.5f, 0.0f,  0.5f,  0.0f, 1.0f, 0.0f,  1.0f, 1.0f,
         0.5f, 0.0f,  0.5f,  0.0f, 1.0f, 0.0f,  1.0f, 1.0f,
        -0.5f, 0.0f,  0.5f,  0.0f, 1.0f, 0.0f,  0.0f, 1.0f,
        -0.5f, 0.0f, -0.5f,  0.0f, 1.0f, 0.0f,  0.0f, 0.0f
    };
    return createVAO(vertices, sizeof(vertices));
}

unsigned int createCube()
{
    float vertices[] = {
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 0.0f,
         0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 0.0f,
         0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 1.0f,
         0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 1.0f,
        -0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 1.0f,
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 0.0f,

        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  0.0f, 0.0f,
         0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  1.0f, 1.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  1.0f, 1.0f,
        -0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  0.0f, 1.0f,
        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  0.0f, 0.0f,

        -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
        -0.5f,  0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 1.0f,
        -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
        -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
        -0.5f, -0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 0.0f,
        -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 0.0f,

         0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
         0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 1.0f,
         0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
         0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
         0.5f, -0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f,

        -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 1.0f,
         0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 1.0f,
         0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 0.0f,
         0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 0.0f,
        -0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 0.0f,
        -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 1.0f,

        -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 1.0f,
         0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 1.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 0.0f,
        -0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 0.0f,
        -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 1.0f
    };
    return createVAO(vertices, sizeof(vertices));
}

unsigned int createBillboard()
{
    float vertices[] = {
        -0.5f, 0.0f,
         0.5f, 0.0f,
         0.5f, 1.0f,
         0.5f, 1.0f,
        -0.5f, 1.0f,
        -0.5f, 0.0f
    };
    unsigned int vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);
    return vao;
}

unsigned int createSnow(int count)
{
    std::mt19937 rng(42);
    std::uniform_real_distribution<float> distX(-20.0f, 20.0f);
    std::uniform_real_distribution<float> distY(0.0f, SNOW_HEIGHT);
    std::uniform_real_distribution<float> distZ(-20.0f, 20.0f);
    std::uniform_real_distribution<float> distSpeed(0.4f, 1.0f);
    std::uniform_real_distribution<float> distPhase(0.0f, 6.2832f);

    std::vector<float> data;
    data.reserve(count * 5);
    for (int i = 0; i < count; i++)
    {
        data.push_back(distX(rng));
        data.push_back(distY(rng));
        data.push_back(distZ(rng));
        data.push_back(distSpeed(rng));
        data.push_back(distPhase(rng));
    }

    unsigned int vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), data.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
    return vao;
}

unsigned int createStars(int count)
{
    std::mt19937 rng(99);
    std::uniform_real_distribution<float> distY(0.04f, 1.0f);
    std::uniform_real_distribution<float> distA(0.0f, 6.2832f);
    std::uniform_real_distribution<float> dist01(0.0f, 1.0f);

    std::vector<float> data;
    data.reserve(count * 5);
    for (int i = 0; i < count; i++)
    {
        float y = distY(rng);
        float a = distA(rng);
        float r = std::sqrt(1.0f - y * y);
        data.push_back(r * std::cos(a));
        data.push_back(y);
        data.push_back(r * std::sin(a));
        data.push_back(dist01(rng) > 0.96f ? 4.0f : 1.5f + 1.5f * dist01(rng));
        data.push_back(dist01(rng));
    }

    unsigned int vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), data.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
    return vao;
}

unsigned int createSparks(int count)
{
    std::mt19937 rng(5);
    std::uniform_real_distribution<float> distX(2.52f, 2.72f);
    std::uniform_real_distribution<float> distZ(-1.3f, -0.7f);
    std::uniform_real_distribution<float> dist01(0.0f, 1.0f);

    std::vector<float> data;
    data.reserve(count * 5);
    for (int i = 0; i < count; i++)
    {
        data.push_back(distX(rng));
        data.push_back(dist01(rng));
        data.push_back(distZ(rng));
        data.push_back(0.35f + 0.5f * dist01(rng));
        data.push_back(dist01(rng));
    }

    unsigned int vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), data.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
    return vao;
}

glm::mat4 makeModel(glm::vec3 t, float angle, glm::vec3 axis, glm::vec3 s)
{
    glm::mat4 m(1.0f);
    m = glm::translate(m, t);
    m = glm::rotate(m, glm::radians(angle), axis);
    m = glm::scale(m, s);
    return m;
}

glm::mat4 boxModel(glm::vec3 center, glm::vec3 size)
{
    glm::mat4 m(1.0f);
    m = glm::translate(m, center);
    m = glm::scale(m, size);
    return m;
}

glm::mat4 placeModel(const Model& m, glm::vec3 pos, float yaw, float scale)
{
    glm::vec3 pivot((m.boundsMin.x + m.boundsMax.x) / 2, m.boundsMin.y, (m.boundsMin.z + m.boundsMax.z) / 2);
    glm::mat4 t(1.0f);
    t = glm::translate(t, pos);
    t = glm::rotate(t, glm::radians(yaw), glm::vec3(0, 1, 0));
    t = glm::scale(t, glm::vec3(scale));
    t = glm::translate(t, -pivot);
    return t;
}

Surface box(glm::vec3 center, glm::vec3 size, unsigned int tex)
{
    return Surface{ boxModel(center, size), tex };
}

Surface backWallPiece(float x0, float x1, float y0, float y1, unsigned int tex)
{
    glm::vec3 center((x0 + x1) / 2, (y0 + y1) / 2, -ROOM_D / 2);
    glm::vec3 size(x1 - x0, 1.0f, y1 - y0);
    Surface s{ makeModel(center, 90.0f, glm::vec3(1, 0, 0), size), tex };
    s.uvScale = glm::vec2(size.x, size.z) * WALL_TILE;
    s.uvOffset = glm::vec2(x0 + ROOM_W / 2, ROOM_H - y1) * WALL_TILE;
    return s;
}

Surface frontWallPiece(float x0, float x1, float y0, float y1, unsigned int tex)
{
    glm::vec3 center((x0 + x1) / 2, (y0 + y1) / 2, ROOM_D / 2);
    glm::vec3 size(x1 - x0, 1.0f, y1 - y0);
    Surface s{ makeModel(center, -90.0f, glm::vec3(1, 0, 0), size), tex };
    s.uvScale = glm::vec2(size.x, size.z) * WALL_TILE;
    s.uvOffset = glm::vec2(x0 + ROOM_W / 2, y0) * WALL_TILE;
    return s;
}

void drawSurfaces(const Shader& shader, unsigned int vao, int vertexCount, const std::vector<Surface>& surfaces, const Frustum* fr = nullptr)
{
    glBindVertexArray(vao);
    glm::vec2 lastScale(-1e9f), lastOffset(-1e9f);
    glm::vec3 lastEmi(-1e9f);
    unsigned int lastTex = 0;
    for (const Surface& s : surfaces)
    {
        if (fr)
        {
            float sx = glm::length(glm::vec3(s.model[0]));
            float sy = glm::length(glm::vec3(s.model[1]));
            float sz = glm::length(glm::vec3(s.model[2]));
            float r = 0.5f * std::sqrt(sx * sx + sy * sy + sz * sz);
            if (!fr->sphere(glm::vec3(s.model[3]), r)) continue;
        }
        shader.setMat4("model", s.model);
        if (s.uvScale != lastScale) { shader.setVec2("uvScale", s.uvScale); lastScale = s.uvScale; }
        if (s.uvOffset != lastOffset) { shader.setVec2("uvOffset", s.uvOffset); lastOffset = s.uvOffset; }
        if (s.emissive != lastEmi) { shader.setVec3("emissive", s.emissive); lastEmi = s.emissive; }
        if (s.texture != lastTex) { glBindTexture(GL_TEXTURE_2D, s.texture); lastTex = s.texture; }
        glDrawArrays(GL_TRIANGLES, 0, vertexCount);
    }
}

// ================= 河流 =================

struct Strip { unsigned int vao; int count; };

Strip createRiver(const RiverDef& r, float x0, float x1, float y, float extra, int segs)
{
    std::vector<float> v;
    v.reserve(segs * 6 * 8);
    auto push = [&](float x, float z, float u, float w)
        {
            float a[8] = { x, y, z, 0.0f, 1.0f, 0.0f, u, w };
            v.insert(v.end(), a, a + 8);
        };
    for (int i = 0; i < segs; i++)
    {
        float xa = x0 + (x1 - x0) * i / segs;
        float xb = x0 + (x1 - x0) * (i + 1) / segs;
        float ca = riverCenter(r, xa), cb = riverCenter(r, xb);
        float ha = riverHalfW(r, xa) + extra, hb = riverHalfW(r, xb) + extra;
        push(xa, ca - ha, 0, 0); push(xb, cb - hb, 1, 0); push(xb, cb + hb, 1, 1);
        push(xb, cb + hb, 1, 1); push(xa, ca + ha, 0, 1); push(xa, ca - ha, 0, 0);
    }
    return Strip{ createVAO(v.data(), v.size() * sizeof(float)), segs * 6 };
}

// ================= 山 =================
const int MTN_SEG = 7;


// 单位圆锥：底面半径1、高1，只有侧面
unsigned int createCone()
{
    std::vector<float> v;
    for (int k = 0; k < MTN_SEG; k++)
    {
        float a0 = k * 6.2831853f / MTN_SEG;
        float a1 = (k + 1) * 6.2831853f / MTN_SEG;
        float m = (a0 + a1) * 0.5f;
        glm::vec3 n = glm::normalize(glm::vec3(std::cos(m), 0.6f, std::sin(m)));
        float p[3][5] = {
            { std::cos(a0), 0.0f, std::sin(a0), 0.0f, 0.0f },
            { std::cos(a1), 0.0f, std::sin(a1), 1.0f, 0.0f },
            { 0.0f,         1.0f, 0.0f,         0.5f, 1.0f }
        };
        for (auto& q : p)
        {
            float a[8] = { q[0], q[1], q[2], n.x, n.y, n.z, q[3], q[4] };
            v.insert(v.end(), a, a + 8);
        }
    }
    return createVAO(v.data(), v.size() * sizeof(float));
}

// 每个山坡面单独设置亮度 -> 有棱角的低多边形光影；上部是雪顶
void drawMountains(const Shader& shader, unsigned int cone, unsigned int tex,
    const std::vector<Mountain>& ms,
    glm::vec3 bodyCol, glm::vec3 capCol, glm::vec3 haze)
{
    const float lightAng = std::atan2(0.6f, -0.7f);
    glBindVertexArray(cone);
    glBindTexture(GL_TEXTURE_2D, tex);
    shader.setVec2("uvScale", glm::vec2(1.0f));
    shader.setVec2("uvOffset", glm::vec2(0.0f));
    float shades[MTN_SEG];
    for (const Mountain& m : ms)
    {
        float rad = glm::max(glm::max(m.rx, m.rz), m.height);
        if (!frustum.sphere(m.pos + glm::vec3(0.0f, m.height * 0.5f, 0.0f), rad)) continue;

        for (int k = 0; k < MTN_SEG; k++)
        {
            float ang = (k + 0.5f) * 6.2831853f / MTN_SEG - m.yaw;
            shades[k] = 0.55f + 0.65f * (0.5f + 0.5f * std::cos(ang - lightAng));
        }

        for (int part = 0; part < 2; part++)
        {
            float s = part ? 0.43f : 1.0f;
            glm::mat4 mat(1.0f);
            mat = glm::translate(mat, m.pos + glm::vec3(0.0f, part ? m.height * 0.59f : 0.0f, 0.0f));
            mat = glm::rotate(mat, m.yaw, glm::vec3(0, 1, 0));
            mat = glm::scale(mat, glm::vec3(m.rx * s, m.height * s, m.rz * s));
            shader.setMat4("model", mat);

            glm::vec3 base = part ? capCol : bodyCol;
            for (int k = 0; k < MTN_SEG; k++)
            {
                glm::vec3 c = glm::mix(base * shades[k], haze, m.layer * 0.55f);
                shader.setVec3("emissive", c);
                glDrawArrays(GL_TRIANGLES, k * 3, 3);
            }
        }
    }
}

int main()
{
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "Snow Cabin - Advanced Edition", nullptr, nullptr);
    if (!window)
    {
        std::cout << "Failed to create window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_PROGRAM_POINT_SIZE);
    stbi_set_flip_vertically_on_load(true);

    Shader shader("shaders/basic.vert", "shaders/basic.frag");
    Shader flameShader("shaders/flame.vert", "shaders/flame.frag");
    Shader snowShader("shaders/snow.vert", "shaders/snow.frag");
    Shader rainShader("shaders/rain.vert", "shaders/rain.frag");
    Shader skyShader("shaders/sky.vert", "shaders/sky.frag");
    Shader starShader("shaders/star.vert", "shaders/star.frag");
    unsigned int stars = createStars(STAR_COUNT);
    Shader sparkShader("shaders/spark.vert", "shaders/spark.frag");
    Shader uiShader("shaders/ui.vert", "shaders/ui.frag");
    std::vector<unsigned int> cardTex, promptTex;
    for (int i = 0; i < EXHIBIT_COUNT; i++)
    {
        cardTex.push_back(loadUiTexture(std::string("assets/ui/card_") + EXHIBITS[i].key + ".png"));
        promptTex.push_back(loadUiTexture(std::string("assets/ui/prompt_") + EXHIBITS[i].key + ".png"));
    }
    unsigned int uiVAO, uiVBO;
    {
        float uiQuad[12] = { 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1 };
        glGenVertexArrays(1, &uiVAO);
        glGenBuffers(1, &uiVBO);
        glBindVertexArray(uiVAO);
        glBindBuffer(GL_ARRAY_BUFFER, uiVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(uiQuad), uiQuad, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glBindVertexArray(0);
    }
    float cardFade = 0.0f, promptFade = 0.0f;
    int shownCard = 0, shownPrompt = 0;
    unsigned int sparks = createSparks(SPARK_COUNT);
    unsigned int emptyVAO;
    glGenVertexArrays(1, &emptyVAO);
    unsigned int quad = createQuad();
    unsigned int cube = createCube();
    unsigned int billboard = createBillboard();
    unsigned int snow = createSnow(SNOW_COUNT);
    unsigned int cone = createCone();

    unsigned int floorTex = loadTexture("assets/textures/floor.jpg");
    unsigned int wallTex = loadTexture("assets/textures/wall.jpg");
    unsigned int stoneTex = loadTexture("assets/textures/stone.jpg");
    unsigned int creamTex = makeColorTexture(230, 220, 200);
    unsigned int darkTex = makeColorTexture(60, 60, 65);
    unsigned int sootTex = makeColorTexture(20, 15, 12);
    unsigned int blackTex = makeColorTexture(0, 0, 0);

    unsigned int giftRedTex = makeColorTexture(200, 35, 35);
    unsigned int giftGreenTex = makeColorTexture(25, 135, 55);
    unsigned int giftGoldTex = makeColorTexture(235, 185, 30);
    unsigned int giftBlueTex = makeColorTexture(30, 80, 210);
    unsigned int ribbonGold = makeColorTexture(255, 215, 0);
    unsigned int ribbonWhite = makeColorTexture(245, 245, 245);

    unsigned int curtainLight = makeColorTexture(238, 231, 216);
    unsigned int curtainShade = makeColorTexture(214, 205, 186);
    unsigned int ironTex = makeColorTexture(38, 36, 40);

    unsigned int woodDoorTex = makeColorTexture(110, 65, 35);
    unsigned int brassKnobTex = makeColorTexture(200, 175, 80);
    unsigned int paintingTex = makeColorTexture(180, 150, 110);

    auto mkMat = [](int r, int g, int b)
        {
            return Mat{ makeColorTexture((unsigned char)r, (unsigned char)g, (unsigned char)b), glm::vec3(r / 255.0f, g / 255.0f, b / 255.0f) };
        };

    Mat wallMats[4] = { mkMat(176, 122, 84), mkMat(150, 98, 70), mkMat(200, 170, 120), mkMat(120, 130, 150) };
    Mat matRoof = mkMat(70, 55, 60);
    Mat matSnow = mkMat(245, 245, 250);
    Mat matBrick = mkMat(140, 70, 55);
    Mat matDoor = mkMat(110, 65, 35);
    Mat matTrunk = mkMat(80, 55, 35);
    Mat matPine = mkMat(20, 60, 38);
    Mat matPole = mkMat(40, 40, 48);
    Mat matCoal = mkMat(20, 20, 20);
    Mat matCarrot = mkMat(230, 110, 20);
    Mat matScarf = mkMat(210, 40, 40);

    Model tree;
    Model streetLamp, sconce, ukulele, frame, wreath, alarmClock, grandClock, ironGate;
    Model hourHand, minuteHand, chessSet, gamepad, laptop, encyclopedia, armchair, bench;
    armchair.load("assets/models/furniture_hd/modern_arm_chair_01/modern_arm_chair_01.obj");
    bench.load("assets/models/furniture_hd/modular_street_seating/modular_street_seating.obj");
    const glm::mat4 benchMat = placeModel(bench, BENCH_POS, 180.0f, 1.0f);
    colliders.push_back(AABB{ BENCH_POS - glm::vec3(1.25f, 0.0f, 0.38f), BENCH_POS + glm::vec3(1.25f, 0.9f, 0.38f) });
    colliders.push_back(AABB{ ARMCHAIR_POS - glm::vec3(0.4f, 0.0f, 0.4f), ARMCHAIR_POS + glm::vec3(0.4f, 1.0f, 0.4f) });
    colliders.push_back(AABB{ glm::vec3(-ROOM_W / 2, 0.0f, 1.0f), glm::vec3(-ROOM_W / 2 + 0.6f, 2.0f, ROOM_D / 2) });
    hourHand.load("assets/models/furniture_hd/vintage_grandfather_clock_01/hour_hand.obj");
    minuteHand.load("assets/models/furniture_hd/vintage_grandfather_clock_01/minute_hand.obj");
    chessSet.load("assets/models/furniture_hd/chess_set/chess_set.obj");
    gamepad.load("assets/models/furniture_hd/gamepad/gamepad.obj");
    laptop.load("assets/models/furniture_hd/classic_laptop/classic_laptop.obj");
    encyclopedia.load("assets/models/furniture_hd/book_encyclopedia_set_01/book_encyclopedia_set_01.obj");
    laptop.setEmissive("classic_laptop_screen", glm::vec3(0.18f, 0.28f, 0.42f));
    unsigned int furTex = makeFurTexture(1024);
    unsigned int frostTex = makeFrostTexture(256);
    const int FUR_LAYERS = 24;
    alarmClock.load("assets/models/furniture_hd/alarm_clock_01/alarm_clock_01.obj");
    grandClock.load("assets/models/furniture_hd/vintage_grandfather_clock_01/vintage_grandfather_clock_01.obj");
    ironGate.load("assets/models/furniture_hd/large_iron_gate/large_iron_gate.obj");
    const glm::mat4 gateMat = placeModel(ironGate, glm::vec3(-32.0f, 0.0f, 7.0f), 90.0f, 1.0f);
    colliders.push_back(AABB{ glm::vec3(-32.1f, 0.0f, 5.5f), glm::vec3(-31.9f, 3.0f, 8.5f) });
    colliders.push_back(AABB{ glm::vec3(-0.87f, 0.0f, 2.3f), glm::vec3(-0.23f, 2.2f, 2.75f) });
    frame.load("assets/models/furniture_hd/fancy_picture_frame_01/fancy_picture_frame_01.obj");
    wreath.load("assets/models/furniture_hd/Wreath/Wreath.obj");
    streetLamp.load("assets/models/furniture_hd/street_lamp_01/street_lamp_01.obj");
    sconce.load("assets/models/furniture_hd/industrial_wall_sconce/industrial_wall_sconce.obj");
    ukulele.load("assets/models/furniture_hd/Ukulele_01/Ukulele_01.obj");
    streetLamp.setEmissive("street_lamp_01_glass", glm::vec3(2.0f, 1.5f, 0.7f));
    streetLamp.setEmissive("street_lamp_01_bulb", glm::vec3(2.4f, 1.8f, 0.9f));
    std::vector<glm::vec3> streetLamps;
    std::vector<glm::mat4> outSconces;
    std::vector<glm::mat4> inSconces;
    tree.load("assets/models/christmas_tree/obj.obj");
    tree.setEmissive("Mi_161", glm::vec3(1.2f, 0.9f, 0.4f));

    Model bed, nightstand, sofa, coffeeTable, ceilingLamp, desk, deskLamp, bookcase;
    bed.load("assets/models/furniture_hd/GothicBed_01/GothicBed_01.obj");
    nightstand.load("assets/models/furniture_hd/round_wooden_table_02/round_wooden_table_02.obj");
    sofa.load("assets/models/furniture_hd/sofa_03/sofa_03.obj");
    coffeeTable.load("assets/models/furniture_hd/gothic_coffee_table/gothic_coffee_table.obj");
    ceilingLamp.load("assets/models/furniture_hd/Chandelier_01/Chandelier_01.obj");
    desk.load("assets/models/furniture_hd/wooden_table_02/wooden_table_02.obj");
    deskLamp.load("assets/models/furniture_hd/industrial_pipe_lamp/industrial_pipe_lamp.obj");
    bookcase.load("assets/models/furniture_hd/vintage_cabinet_01/vintage_cabinet_01.obj");

    const float W = ROOM_W, H = ROOM_H, D = ROOM_D;
    const float K = FURNITURE_SCALE;
    const float coffeeScale = 0.85f;
    const float coffeeTop = coffeeTable.size().y * coffeeScale;
    const float deskTop = desk.size().y;
    const float standScale = 0.7f;
    const float standTop = nightstand.size().y * standScale;
    const glm::vec3 standPos(-1.44f, 0.0f, -2.42f);

    std::vector<Prop> props = {
        { &bed, glm::vec3(-2.6f, 0.0f, -1.71f), 0.0f, 1.0f },
        { &nightstand, standPos, 0.0f, standScale },
        { &alarmClock, glm::vec3(standPos.x - 0.13f, standTop, standPos.z + 0.08f), -35.0f, 1.3f },
        { &sofa, SOFA_POS, 90.0f, 0.85f },
        { &coffeeTable, COFFEE_POS, 0.0f, coffeeScale },
        { &chessSet, COFFEE_POS + glm::vec3(-0.15f, coffeeTop, -0.15f), 105.0f, 1.0f },
        { &gamepad, COFFEE_POS + glm::vec3(0.25f, coffeeTop, 0.35f), 65.0f, 1.0f },
        { &laptop, DESK_POS + glm::vec3(-0.15f, deskTop, -0.05f), 180.0f, 0.8f },
        { &encyclopedia, glm::vec3(1.75f, 0.9f, -2.7f), 0.0f, 1.0f },
        { &ceilingLamp, glm::vec3(COFFEE_POS.x, H - ceilingLamp.size().y, COFFEE_POS.z), 0.0f, 1.0f },
        { &desk, DESK_POS, 0.0f, 1.0f },
        { &deskLamp, DESK_POS + glm::vec3(0.35f, deskTop, 0.12f), 200.0f, 1.3f },
        { &bookcase, glm::vec3(-W / 2 + bookcase.size().z * 0.85f / 2 + 0.01f, 0.0f, 1.86f), 90.0f, 0.85f },
        { &armchair, ARMCHAIR_POS, 0.0f, 1.0f }
    };
    const glm::mat4 clockMat = placeModel(grandClock, glm::vec3(-0.55f, 0.0f, D / 2 - grandClock.size().z / 2 - 0.01f), 180.0f, 1.0f);
    const glm::vec3 clockPivot(0.0f, 1.7319f, 0.1255f);

    const float frameScale = 2.0f;
    const glm::mat4 frameMat = placeModel(frame, glm::vec3(-W / 2 + frame.size().z * frameScale / 2 + 0.005f, 1.8f - frame.size().y * frameScale / 2, 0.0f), 90.0f, frameScale);

    const float wreathScale = 0.6f / wreath.size().x;
    const glm::mat4 wreathMat = placeModel(wreath, glm::vec3(2.8f - wreath.size().z * wreathScale / 2 - 0.005f, 1.65f, -1.0f), -90.0f, wreathScale);

    glm::mat4 ukuleleMat;
    {
        const float s = 1.3f;
        const float tilt = glm::radians(15.0f);
        glm::vec3 pivot((ukulele.boundsMin.x + ukulele.boundsMax.x) / 2, ukulele.boundsMin.y, (ukulele.boundsMin.z + ukulele.boundsMax.z) / 2);
        float lean = ukulele.size().y * s * std::sin(tilt);
        ukuleleMat = glm::translate(glm::mat4(1.0f), glm::vec3(-0.85f, 0.0f, -D / 2 + lean + ukulele.size().z * s / 2 + 0.03f));
        ukuleleMat = glm::rotate(ukuleleMat, -tilt, glm::vec3(1, 0, 0));
        ukuleleMat = glm::scale(ukuleleMat, glm::vec3(s));
        ukuleleMat = glm::translate(ukuleleMat, -pivot);
    }

    const float winX0 = -1.3f, winX1 = 2.3f, winY0 = 0.9f, winY1 = 2.4f;

    Surface floorS{ makeModel(glm::vec3(0.0f, 0.0f, 0.0f), 0.0f, glm::vec3(1, 0, 0), glm::vec3(W, 1, D)), floorTex, glm::vec2(W, D) * 0.5f };
    Surface ceilS{ makeModel(glm::vec3(0.0f, H, 0.0f), 180.0f, glm::vec3(1, 0, 0), glm::vec3(W, 1, D)), wallTex, glm::vec2(W, D) * WALL_TILE };
    Surface leftS{ makeModel(glm::vec3(-W / 2, H / 2, 0.0f), -90.0f, glm::vec3(0, 0, 1), glm::vec3(H, 1, D)), wallTex, glm::vec2(H, D) * WALL_TILE };
    Surface rightS{ makeModel(glm::vec3(W / 2, H / 2, 0.0f), 90.0f, glm::vec3(0, 0, 1), glm::vec3(H, 1, D)), wallTex, glm::vec2(H, D) * WALL_TILE };

    std::vector<Surface> room = {
        floorS, ceilS, leftS, rightS,
        frontWallPiece(-W / 2, DOOR_X0, 0.0f, H, wallTex),
        frontWallPiece(DOOR_X1, W / 2, 0.0f, H, wallTex),
        frontWallPiece(DOOR_X0, DOOR_X1, DOOR_H, H, wallTex),
        backWallPiece(-W / 2, winX0, 0.0f, H, wallTex),
        backWallPiece(winX1, W / 2, 0.0f, H, wallTex),
        backWallPiece(winX0, winX1, 0.0f, winY0, wallTex),
        backWallPiece(winX0, winX1, winY1, H, wallTex)
    };

    std::vector<Surface> outsideQuads;
    // 地面铺大一点，远山脚下不会露出天空色
    outsideQuads.push_back(Surface{ makeModel(glm::vec3(0.0f, -0.02f, 0.0f), 0.0f, glm::vec3(1, 0, 0), glm::vec3(320.0f, 1.0f, 320.0f)), blackTex });
    outsideQuads.push_back(Surface{ makeModel(glm::vec3(0.0f, 0.004f, 7.0f), 0.0f, glm::vec3(1, 0, 0), glm::vec3(80.0f, 1.0f, 5.0f)), blackTex });
    outsideQuads.push_back(Surface{ makeModel(glm::vec3(-1.65f, 0.004f, 3.625f), 0.0f, glm::vec3(1, 0, 0), glm::vec3(1.0f, 1.0f, 1.75f)), blackTex });

    // ---------- 山脉 ----------
    {
        std::mt19937 mr(7);
        auto rnd = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(mr); };
        auto add = [&](float x, float z, float h, float layer)
            {
                // 北面：不挡住月亮 / 白天太阳的视线
                if (std::fabs(x - 10.0f) < 30.0f && z < 0.0f) h = glm::min(h, 0.33f * std::fabs(z));
                // 西面：不挡住黄昏的落日（5 号天气）
                if (x < -30.0f && std::fabs(z - 0.1f * std::fabs(x)) < 40.0f) h = glm::min(h, 0.17f * std::fabs(x));
                float r = h * rnd(0.95f, 1.35f);
                mountainList.push_back(Mountain{ glm::vec3(x, 0.0f, z), r, r * rnd(0.8f, 1.1f), h, rnd(0.0f, 6.28f), layer });
            };

        // 北面三层山脉（窗外主视野）
        const float backZ[3] = { -42.0f, -60.0f, -82.0f };
        const float backH[3] = { 14.0f, 22.0f, 32.0f };
        for (int L = 0; L < 3; L++)
            for (float x = -100.0f; x <= 100.0f; x += rnd(13.0f, 20.0f))
                add(x + rnd(-3.0f, 3.0f), backZ[L] + rnd(-5.0f, 5.0f), backH[L] * rnd(0.7f, 1.25f), L / 2.0f);

        // 东西两侧
        for (int side = -1; side <= 1; side += 2)
            for (float z = -50.0f; z <= 95.0f; z += rnd(14.0f, 20.0f))
                add(side * (78.0f + rnd(0.0f, 20.0f)), z + rnd(-4.0f, 4.0f), rnd(18.0f, 30.0f), 0.5f);

        // 南面远山
        for (float x = -100.0f; x <= 100.0f; x += rnd(15.0f, 22.0f))
            add(x, 92.0f + rnd(-4.0f, 6.0f), rnd(16.0f, 28.0f), 0.8f);
    }

    // ---------- 河流：北边流动的小河（窗外）、南边冰封的河 ----------
    Strip northIce = createRiver(northRiver, -150.0f, 150.0f, 0.012f, 0.7f, 300);
    Strip northWater = createRiver(northRiver, -150.0f, 150.0f, 0.024f, 0.0f, 300);
    Strip southIce = createRiver(southRiver, -150.0f, 150.0f, 0.012f, 0.9f, 300);
    Strip southFrozen = createRiver(southRiver, -150.0f, 150.0f, 0.024f, 0.0f, 300);
    std::vector<Surface> northIceL = { Surface{ glm::mat4(1.0f), blackTex } };
    std::vector<Surface> northWaterL = { Surface{ glm::mat4(1.0f), blackTex } };
    std::vector<Surface> southIceL = { Surface{ glm::mat4(1.0f), blackTex } };
    std::vector<Surface> southFrozenL = { Surface{ glm::mat4(1.0f), blackTex } };

    std::vector<Surface> town;
    std::vector<glm::vec3> townBase;
    std::vector<Surface> townLit;

    auto addTown = [&](glm::vec3 c, glm::vec3 s, const Mat& m)
        {
            Surface sf = box(c, s, m.tex);
            sf.emissive = m.color * 0.22f;
            town.push_back(sf);
            townBase.push_back(sf.emissive);
        };

    auto addLit = [&](glm::vec3 c, glm::vec3 s, glm::vec3 color)
        {
            Surface sf = box(c, s, blackTex);
            sf.emissive = color;
            townLit.push_back(sf);
        };

    auto addHouse = [&](float cx, float cz, float w, float d, float h, float facing, const Mat& wall, bool lit)
        {
            addTown(glm::vec3(cx, h / 2, cz), glm::vec3(w, h, d), wall);
            addTown(glm::vec3(cx, h + 0.12f, cz), glm::vec3(w + 0.5f, 0.24f, d + 0.5f), matRoof);
            addTown(glm::vec3(cx, h + 0.33f, cz), glm::vec3(w + 0.4f, 0.18f, d + 0.4f), matSnow);
            addTown(glm::vec3(cx, h + 0.62f, cz), glm::vec3(w * 0.6f, 0.4f, d + 0.2f), matRoof);
            addTown(glm::vec3(cx, h + 0.86f, cz), glm::vec3(w * 0.6f + 0.1f, 0.12f, d + 0.3f), matSnow);
            addTown(glm::vec3(cx + w * 0.3f, h + 0.8f, cz - facing * d * 0.2f), glm::vec3(0.45f, 1.2f, 0.45f), matBrick);
            addTown(glm::vec3(cx + w * 0.3f, h + 1.44f, cz - facing * d * 0.2f), glm::vec3(0.55f, 0.1f, 0.55f), matSnow);
            float fz = cz + facing * (d / 2.0f);
            addTown(glm::vec3(cx, 0.9f, fz + facing * 0.03f), glm::vec3(0.9f, 1.8f, 0.06f), matDoor);
            addTown(glm::vec3(cx, 0.06f, fz + facing * 0.5f), glm::vec3(1.4f, 0.12f, 0.8f), matSnow);
            glm::vec3 winCol = lit ? glm::vec3(1.6f, 1.1f, 0.5f) : glm::vec3(0.05f, 0.08f, 0.14f);
            addLit(glm::vec3(cx - w * 0.3f, 1.5f, fz + facing * 0.03f), glm::vec3(0.8f, 0.8f, 0.06f), winCol);
            addLit(glm::vec3(cx + w * 0.3f, 1.5f, fz + facing * 0.03f), glm::vec3(0.8f, 0.8f, 0.06f), winCol);
            addLit(glm::vec3(cx + 0.75f, 1.9f, fz + facing * 0.12f), glm::vec3(0.14f, 0.22f, 0.14f), glm::vec3(1.8f, 1.2f, 0.5f));
            colliders.push_back(AABB{ glm::vec3(cx - w / 2, 0.0f, cz - d / 2), glm::vec3(cx + w / 2, h, cz + d / 2) });
        };

    float northX[6] = { -24.0f, -17.0f, -10.0f, 10.0f, 17.0f, 24.0f };
    for (int i = 0; i < 6; i++)
        addHouse(northX[i], 0.25f, 5.5f, 5.0f, 2.8f + 0.3f * (i % 3), 1.0f, wallMats[i % 4], i % 2 == 0);

    for (int i = 0; i < 7; i++)
        addHouse(-24.0f + 8.0f * i, 14.5f, 5.5f, 5.0f, 2.8f + 0.3f * ((i + 1) % 3), -1.0f, wallMats[(i + 2) % 4], i % 2 == 1);

    for (int i = 0; i < 8; i++)
    {
        float lx = -28.0f + i * 8.0f;
        float lz = (i % 2 == 0) ? 4.2f : 9.8f;
        streetLamps.push_back(glm::vec3(lx, 0.0f, lz));
        colliders.push_back(AABB{ glm::vec3(lx - 0.15f, 0.0f, lz - 0.15f), glm::vec3(lx + 0.15f, 3.8f, lz + 0.15f) });
    }

    // 室外所有的树都用和屋里一样的圣诞树模型，这里只记录位置并加碰撞，绘制在主循环里
    std::vector<glm::vec3> xmasTrees;
    auto addPine = [&](float x, float z)
        {
            xmasTrees.push_back(glm::vec3(x, 0.0f, z));
            colliders.push_back(AABB{ glm::vec3(x - 0.5f, 0.0f, z - 0.5f), glm::vec3(x + 0.5f, 3.5f, z + 0.5f) });
        };

    float treeX[8] = { -20.0f, -4.0f, 12.0f, 28.0f, -28.0f, -14.0f, 14.0f, 28.0f };
    float treeZ[8] = { 11.0f, 11.0f, 11.0f, 11.0f, 3.5f, 3.5f, 3.5f, 3.5f };
    for (int i = 0; i < 8; i++) addPine(treeX[i], treeZ[i]);

    addPine(-6.0f, -6.0f);
    addPine(6.0f, -7.0f);
    addPine(-14.0f, -8.0f);
    addPine(16.0f, -9.0f);

    // ---------- 小河上的木桥（带灯笼） ----------
    auto addBridge = [&](const RiverDef& r, float x)
        {
            float cz = riverCenter(r, x);
            float len = (riverHalfW(r, x) + 0.9f) * 2.0f;
            addTown(glm::vec3(x, 0.30f, cz), glm::vec3(1.8f, 0.14f, len), matDoor);
            addTown(glm::vec3(x, 0.15f, cz - len / 2 - 0.3f), glm::vec3(1.8f, 0.3f, 0.6f), matDoor);
            addTown(glm::vec3(x, 0.15f, cz + len / 2 + 0.3f), glm::vec3(1.8f, 0.3f, 0.6f), matDoor);
            for (int s = -1; s <= 1; s += 2)
            {
                float rx = x + s * 0.85f;
                addTown(glm::vec3(rx, 0.95f, cz), glm::vec3(0.06f, 0.07f, len), matTrunk);
                for (int i = 0; i <= 4; i++)
                {
                    float pz = cz - len / 2 + len * i / 4.0f;
                    addTown(glm::vec3(rx, 0.62f, pz), glm::vec3(0.09f, 0.65f, 0.09f), matTrunk);
                    if (i % 2 == 0)
                        addLit(glm::vec3(rx, 1.07f, pz), glm::vec3(0.14f, 0.14f, 0.14f), glm::vec3(2.0f, 1.4f, 0.6f));
                }
            }
        };
    addBridge(northRiver, BRIDGE_X);

    // ---------- 河岸与山脚的松林 ----------
    {
        std::mt19937 fr(99);
        auto rnd = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(fr); };
        auto tryPine = [&](float x, float z)
            {
                if (std::fabs(z - riverCenter(northRiver, x)) < riverHalfW(northRiver, x) + 2.2f) return;
                if (std::fabs(z - riverCenter(southRiver, x)) < riverHalfW(southRiver, x) + 2.2f) return;
                if (z > -12.0f && z < -3.0f && std::fabs(x - 2.0f) < 11.0f) return; // 窗外视野通道
                if (z > -3.0f && z < 20.0f && std::fabs(x) < 40.0f) return;         // 镇区
                addPine(x, z);
            };
        for (int i = 0; i < 90; i++) tryPine(rnd(-60.0f, 60.0f), rnd(-24.0f, -4.0f));
        for (int i = 0; i < 50; i++) tryPine(rnd(-45.0f, 45.0f), rnd(20.0f, 55.0f));
        for (int i = 0; i < 50; i++) tryPine((rnd(0.0f, 1.0f) < 0.5f ? -1.0f : 1.0f) * rnd(32.0f, 60.0f), rnd(-10.0f, 30.0f));
    }

    addTown(glm::vec3(SNOWMAN_X, 0.35f, SNOWMAN_Z), glm::vec3(0.6f, 0.6f, 0.6f), matSnow);
    addTown(glm::vec3(SNOWMAN_X, 0.85f, SNOWMAN_Z), glm::vec3(0.45f, 0.45f, 0.45f), matSnow);
    addTown(glm::vec3(SNOWMAN_X, 1.25f, SNOWMAN_Z), glm::vec3(0.32f, 0.32f, 0.32f), matSnow);
    addTown(glm::vec3(SNOWMAN_X - 0.08f, 1.30f, SNOWMAN_Z + 0.17f), glm::vec3(0.05f, 0.05f, 0.05f), matCoal);
    addTown(glm::vec3(SNOWMAN_X + 0.08f, 1.30f, SNOWMAN_Z + 0.17f), glm::vec3(0.05f, 0.05f, 0.05f), matCoal);
    addTown(glm::vec3(SNOWMAN_X, 1.25f, SNOWMAN_Z + 0.22f), glm::vec3(0.06f, 0.06f, 0.15f), matCarrot);
    addTown(glm::vec3(SNOWMAN_X, 1.08f, SNOWMAN_Z), glm::vec3(0.48f, 0.1f, 0.48f), matScarf);
    addTown(glm::vec3(SNOWMAN_X, 1.50f, SNOWMAN_Z), glm::vec3(0.28f, 0.25f, 0.28f), matCoal);
    colliders.push_back(AABB{ glm::vec3(SNOWMAN_X - 0.35f, 0.0f, SNOWMAN_Z - 0.35f), glm::vec3(SNOWMAN_X + 0.35f, 1.8f, SNOWMAN_Z + 0.35f) });

    std::vector<Surface> cabinOut;
    {
        const float OX = ROOM_W / 2 + 0.15f;
        const float OZ = ROOM_D / 2 + 0.15f;
        const float T = 0.13f;
        const float pitch = glm::radians(35.0f);
        const float slope = std::tan(pitch);
        const float eaveY = ROOM_H + 0.05f;
        const float ridgeY = eaveY + OZ * slope;

        auto outWall = [&](glm::vec3 c, glm::vec3 sz, unsigned int tex)
            {
                Surface sf = box(c, sz, tex);
                sf.uvScale = glm::vec2(glm::max(sz.x, sz.z), sz.y) * WALL_TILE;
                cabinOut.push_back(sf);
            };
        auto addTownM = [&](const glm::mat4& m, const Mat& mt)
            {
                Surface sf{ m, mt.tex };
                sf.emissive = mt.color * 0.22f;
                town.push_back(sf);
                townBase.push_back(sf.emissive);
            };
        auto slab = [&](glm::vec3 c, float angle, glm::vec3 size)
            {
                glm::mat4 m(1.0f);
                m = glm::translate(m, c);
                m = glm::rotate(m, angle, glm::vec3(1, 0, 0));
                return glm::scale(m, size);
            };

        float wx = OX - T / 2;
        float wz = OZ - T / 2;
        outWall(glm::vec3(-wx, ROOM_H / 2, 0.0f), glm::vec3(T, ROOM_H, OZ * 2), wallTex);
        outWall(glm::vec3(wx, ROOM_H / 2, 0.0f), glm::vec3(T, ROOM_H, OZ * 2), wallTex);

        const float hx0 = winX0 - 0.02f, hx1 = winX1 + 0.02f, hy0 = winY0 - 0.02f, hy1 = winY1 + 0.02f;
        outWall(glm::vec3((-OX + hx0) / 2, ROOM_H / 2, -wz), glm::vec3(hx0 + OX, ROOM_H, T), wallTex);
        outWall(glm::vec3((hx1 + OX) / 2, ROOM_H / 2, -wz), glm::vec3(OX - hx1, ROOM_H, T), wallTex);
        outWall(glm::vec3((hx0 + hx1) / 2, hy0 / 2, -wz), glm::vec3(hx1 - hx0, hy0, T), wallTex);
        outWall(glm::vec3((hx0 + hx1) / 2, (hy1 + ROOM_H) / 2, -wz), glm::vec3(hx1 - hx0, ROOM_H - hy1, T), wallTex);

        const float dx0 = DOOR_X0 - 0.02f, dx1 = DOOR_X1 + 0.02f, dy1 = DOOR_H + 0.02f;
        outWall(glm::vec3((-OX + dx0) / 2, ROOM_H / 2, wz), glm::vec3(dx0 + OX, ROOM_H, T), wallTex);
        outWall(glm::vec3((dx1 + OX) / 2, ROOM_H / 2, wz), glm::vec3(OX - dx1, ROOM_H, T), wallTex);
        outWall(glm::vec3((dx0 + dx1) / 2, (dy1 + ROOM_H) / 2, wz), glm::vec3(dx1 - dx0, ROOM_H - dy1, T), wallTex);

        for (float y0 = ROOM_H; ; y0 += 0.18f)
        {
            float y1 = y0 + 0.18f;
            float halfZ = OZ - (y1 - eaveY) / slope;
            if (halfZ < 0.08f) break;
            outWall(glm::vec3(-wx, (y0 + y1) / 2, 0.0f), glm::vec3(T, 0.18f, halfZ * 2), wallTex);
            outWall(glm::vec3(wx, (y0 + y1) / 2, 0.0f), glm::vec3(T, 0.18f, halfZ * 2), wallTex);
        }

        outWall(glm::vec3(-OX - 0.03f, 0.2f, 0.0f), glm::vec3(0.06f, 0.4f, OZ * 2), stoneTex);
        outWall(glm::vec3(OX + 0.03f, 0.2f, 0.0f), glm::vec3(0.06f, 0.4f, OZ * 2), stoneTex);
        outWall(glm::vec3(0.0f, 0.2f, -OZ - 0.03f), glm::vec3(OX * 2, 0.4f, 0.06f), stoneTex);
        outWall(glm::vec3((-OX + dx0 - 0.12f) / 2, 0.2f, OZ + 0.03f), glm::vec3(dx0 - 0.12f + OX, 0.4f, 0.06f), stoneTex);
        outWall(glm::vec3((dx1 + 0.12f + OX) / 2, 0.2f, OZ + 0.03f), glm::vec3(OX - dx1 - 0.12f, 0.4f, 0.06f), stoneTex);

        for (int sx = -1; sx <= 1; sx += 2)
            for (int sz = -1; sz <= 1; sz += 2)
                addTown(glm::vec3(sx * OX, (ROOM_H + 0.1f) / 2, sz * OZ), glm::vec3(0.26f, ROOM_H + 0.1f, 0.26f), matTrunk);

        addTown(glm::vec3(dx0 - 0.06f, dy1 / 2, OZ + 0.02f), glm::vec3(0.12f, dy1, 0.06f), matDoor);
        addTown(glm::vec3(dx1 + 0.06f, dy1 / 2, OZ + 0.02f), glm::vec3(0.12f, dy1, 0.06f), matDoor);
        addTown(glm::vec3((dx0 + dx1) / 2, dy1 + 0.06f, OZ + 0.02f), glm::vec3(dx1 - dx0 + 0.24f, 0.12f, 0.06f), matDoor);

        addTown(glm::vec3(hx0 - 0.05f, (hy0 + hy1) / 2, -OZ - 0.02f), glm::vec3(0.1f, hy1 - hy0 + 0.2f, 0.06f), matDoor);
        addTown(glm::vec3(hx1 + 0.05f, (hy0 + hy1) / 2, -OZ - 0.02f), glm::vec3(0.1f, hy1 - hy0 + 0.2f, 0.06f), matDoor);
        addTown(glm::vec3((hx0 + hx1) / 2, hy1 + 0.05f, -OZ - 0.02f), glm::vec3(hx1 - hx0 + 0.2f, 0.1f, 0.06f), matDoor);
        addTown(glm::vec3((hx0 + hx1) / 2, hy0 - 0.04f, -OZ - 0.1f), glm::vec3(hx1 - hx0 + 0.3f, 0.08f, 0.22f), matDoor);
        addTown(glm::vec3((hx0 + hx1) / 2, hy0 + 0.02f, -OZ - 0.1f), glm::vec3(hx1 - hx0 + 0.2f, 0.05f, 0.2f), matSnow);

        const float overX = OX + 0.35f;
        const float overZ = OZ + 0.45f;
        const float thick = 0.14f;
        const float slopeLen = overZ / std::cos(pitch);
        for (int side = -1; side <= 1; side += 2)
        {
            glm::vec3 base(0.0f, eaveY + (OZ - overZ / 2) * slope, side * overZ / 2);
            glm::vec3 n(0.0f, std::cos(pitch), side * std::sin(pitch));
            addTownM(slab(base + n * (thick / 2), side * pitch, glm::vec3(overX * 2, thick, slopeLen)), matRoof);
            addTownM(slab(base + n * (thick + 0.05f), side * pitch, glm::vec3(overX * 2 - 0.1f, 0.1f, slopeLen - 0.08f)), matSnow);
        }
        addTown(glm::vec3(0.0f, ridgeY + 0.27f, 0.0f), glm::vec3(overX * 2 + 0.04f, 0.14f, 0.3f), matSnow);

        const glm::vec3 chim(OX + 0.29f, 0.0f, -1.0f);
        const float chimTop = ridgeY + 0.7f;
        outWall(glm::vec3(chim.x, chimTop / 2, chim.z), glm::vec3(0.6f, chimTop, 0.8f), stoneTex);
        addTown(glm::vec3(chim.x, chimTop + 0.05f, chim.z), glm::vec3(0.72f, 0.1f, 0.92f), matBrick);
        addTown(glm::vec3(chim.x, chimTop + 0.14f, chim.z), glm::vec3(0.66f, 0.08f, 0.86f), matSnow);

        float sd = sconce.size().z / 2 + 0.005f;
        outSconces.push_back(placeModel(sconce, glm::vec3(dx0 - 0.32f, 1.6f, OZ + sd), 0.0f, 1.0f));
        outSconces.push_back(placeModel(sconce, glm::vec3(dx1 + 0.32f, 1.6f, OZ + sd), 0.0f, 1.0f));
        inSconces.push_back(placeModel(sconce, glm::vec3(-ROOM_W / 2 + sd, 1.65f, -0.85f), 90.0f, 1.0f));
        inSconces.push_back(placeModel(sconce, glm::vec3(-ROOM_W / 2 + sd, 1.65f, 0.85f), 90.0f, 1.0f));
    }

    for (int i = -9; i <= 9; i++)
        addLit(glm::vec3(i * 4.0f, 0.012f, 7.0f), glm::vec3(1.5f, 0.01f, 0.12f), glm::vec3(0.5f, 0.45f, 0.25f));

    std::vector<Surface> furniture = {
        box(glm::vec3(standPos.x, standTop + 0.05f, standPos.z), glm::vec3(0.06f, 0.1f, 0.06f), creamTex),

        box(glm::vec3(winX0 / 2 + winX1 / 2, 0.875f, -2.75f), glm::vec3(3.9f, 0.05f, 0.36f), floorTex),


        box(glm::vec3(3.15f, 1.5f, -1.0f), glm::vec3(0.7f, 3.0f, 1.8f), stoneTex),
        box(glm::vec3(2.55f, 0.06f, -1.0f), glm::vec3(0.5f, 0.12f, 2.0f), stoneTex),
        box(glm::vec3(2.79f, 0.42f, -1.0f), glm::vec3(0.02f, 0.6f, 0.9f), sootTex),
        box(glm::vec3(2.62f, 1.2f, -1.0f), glm::vec3(0.35f, 0.08f, 2.0f), floorTex),
        box(glm::vec3(2.6f, 0.27f, -1.15f), glm::vec3(0.12f, 0.1f, 0.6f), floorTex),
        box(glm::vec3(2.6f, 0.27f, -0.85f), glm::vec3(0.12f, 0.1f, 0.6f), floorTex),

        box(glm::vec3(DOOR_X0 - 0.04f, DOOR_H / 2 + 0.04f, DOOR_Z), glm::vec3(0.08f, DOOR_H + 0.08f, 0.16f), woodDoorTex),
        box(glm::vec3(DOOR_X1 + 0.04f, DOOR_H / 2 + 0.04f, DOOR_Z), glm::vec3(0.08f, DOOR_H + 0.08f, 0.16f), woodDoorTex),
        box(glm::vec3((DOOR_X0 + DOOR_X1) / 2, DOOR_H + 0.04f, DOOR_Z), glm::vec3(DOOR_X1 - DOOR_X0 + 0.16f, 0.08f, 0.16f), woodDoorTex)
    };

    std::vector<Surface> giftBoxes = {
        box(glm::vec3(2.15f, 0.14f, 1.55f), glm::vec3(0.28f, 0.28f, 0.28f), giftRedTex),
        box(glm::vec3(2.15f, 0.142f, 1.55f), glm::vec3(0.29f, 0.29f, 0.05f), ribbonGold),
        box(glm::vec3(2.15f, 0.142f, 1.55f), glm::vec3(0.05f, 0.29f, 0.29f), ribbonGold),

        box(glm::vec3(2.75f, 0.12f, 1.85f), glm::vec3(0.35f, 0.24f, 0.28f), giftGreenTex),
        box(glm::vec3(2.75f, 0.122f, 1.85f), glm::vec3(0.36f, 0.25f, 0.05f), ribbonWhite),
        box(glm::vec3(2.75f, 0.122f, 1.85f), glm::vec3(0.05f, 0.25f, 0.29f), ribbonWhite),

        box(glm::vec3(2.45f, 0.15f, 1.45f), glm::vec3(0.30f, 0.30f, 0.30f), giftGoldTex),
        box(glm::vec3(2.45f, 0.152f, 1.45f), glm::vec3(0.31f, 0.31f, 0.05f), giftRedTex),
        box(glm::vec3(2.45f, 0.152f, 1.45f), glm::vec3(0.05f, 0.31f, 0.31f), giftRedTex),

        box(glm::vec3(2.20f, 0.11f, 2.10f), glm::vec3(0.26f, 0.22f, 0.26f), giftBlueTex),
        box(glm::vec3(2.20f, 0.112f, 2.10f), glm::vec3(0.27f, 0.23f, 0.04f), ribbonWhite),

        box(glm::vec3(2.15f, 0.34f, 1.55f), glm::vec3(0.18f, 0.18f, 0.18f), giftGoldTex),
        box(glm::vec3(2.15f, 0.342f, 1.55f), glm::vec3(0.19f, 0.19f, 0.03f), giftRedTex)
    };

    std::vector<Surface> glows = {
        box(glm::vec3(2.65f, 0.17f, -1.0f), glm::vec3(0.3f, 0.1f, 0.6f), blackTex),
        box(glm::vec3(standPos.x, standTop + 0.125f, standPos.z), glm::vec3(0.03f, 0.05f, 0.03f), blackTex)
    };
    glows[1].emissive = glm::vec3(2.0f, 1.3f, 0.5f);

    std::vector<Flame> flames = {
        { glm::vec3(2.62f, 0.3f, -1.2f), glm::vec2(0.28f, 0.45f), 0.0f },
        { glm::vec3(2.60f, 0.3f, -1.0f), glm::vec2(0.35f, 0.6f), 3.7f },
        { glm::vec3(2.62f, 0.3f, -0.82f), glm::vec2(0.28f, 0.5f), 7.1f },
        { glm::vec3(2.64f, 0.3f, -1.1f), glm::vec2(0.2f, 0.35f), 11.3f },
        { glm::vec3(2.64f, 0.3f, -0.9f), glm::vec2(0.2f, 0.38f), 15.9f }
    };

    std::vector<Surface> glassList;
    {
        const float jamb = 0.06f;
        const float paneZ = -D / 2 - 0.07f;
        auto trim = [&](glm::vec3 c, glm::vec3 sz) { furniture.push_back(box(c, sz, woodDoorTex)); };

        trim(glm::vec3(winX0 + jamb / 2, (winY0 + winY1) / 2, -D / 2 - 0.075f), glm::vec3(jamb, winY1 - winY0, 0.17f));
        trim(glm::vec3(winX1 - jamb / 2, (winY0 + winY1) / 2, -D / 2 - 0.075f), glm::vec3(jamb, winY1 - winY0, 0.17f));
        trim(glm::vec3((winX0 + winX1) / 2, winY1 - jamb / 2, -D / 2 - 0.075f), glm::vec3(winX1 - winX0, jamb, 0.17f));

        trim(glm::vec3(winX0 - 0.06f, (winY0 + winY1) / 2 + 0.07f, -D / 2 + 0.02f), glm::vec3(0.12f, winY1 - winY0 + 0.14f, 0.04f));
        trim(glm::vec3(winX1 + 0.06f, (winY0 + winY1) / 2 + 0.07f, -D / 2 + 0.02f), glm::vec3(0.12f, winY1 - winY0 + 0.14f, 0.04f));
        trim(glm::vec3((winX0 + winX1) / 2, winY1 + 0.07f, -D / 2 + 0.02f), glm::vec3(winX1 - winX0 + 0.24f, 0.14f, 0.04f));
        trim(glm::vec3((winX0 + winX1) / 2, winY1 + 0.16f, -D / 2 + 0.035f), glm::vec3(winX1 - winX0 + 0.34f, 0.04f, 0.07f));
        trim(glm::vec3((winX0 + winX1) / 2, 0.8f, -D / 2 + 0.015f), glm::vec3(winX1 - winX0 + 0.24f, 0.1f, 0.03f));

        const float ix0 = winX0 + jamb, ix1 = winX1 - jamb, iy0 = winY0, iy1 = winY1 - jamb;
        const float rail = 0.05f;
        trim(glm::vec3(ix0 + rail / 2, (iy0 + iy1) / 2, paneZ), glm::vec3(rail, iy1 - iy0, 0.05f));
        trim(glm::vec3(ix1 - rail / 2, (iy0 + iy1) / 2, paneZ), glm::vec3(rail, iy1 - iy0, 0.05f));
        trim(glm::vec3((ix0 + ix1) / 2, iy0 + rail / 2 + 0.02f, paneZ), glm::vec3(ix1 - ix0, rail + 0.04f, 0.05f));
        trim(glm::vec3((ix0 + ix1) / 2, iy1 - rail / 2, paneZ), glm::vec3(ix1 - ix0, rail, 0.05f));
        {
            glm::vec3 pc((ix0 + ix1) / 2, (iy0 + iy1) / 2 + 0.02f, paneZ);
            Surface g{ makeModel(pc, 90.0f, glm::vec3(1, 0, 0), glm::vec3(ix1 - ix0 - 2 * rail, 1.0f, iy1 - iy0 - 2 * rail - 0.04f)), frostTex };
            g.emissive = glm::vec3(0.02f, 0.03f, 0.06f);
            glassList.push_back(g);
        }

        const float rodY = 2.68f, rodZ = -D / 2 + 0.12f;
        const float rodX0 = winX0 - 0.45f, rodX1 = winX1 + 0.45f;
        furniture.push_back(box(glm::vec3((rodX0 + rodX1) / 2, rodY, rodZ), glm::vec3(rodX1 - rodX0, 0.025f, 0.025f), ironTex));
        for (float bx : { rodX0 + 0.08f, rodX1 - 0.08f })
            furniture.push_back(box(glm::vec3(bx, rodY, (rodZ - D / 2) / 2), glm::vec3(0.02f, 0.02f, rodZ + D / 2), ironTex));
        for (float fx : { rodX0, rodX1 })
            furniture.push_back(box(glm::vec3(fx, rodY, rodZ), glm::vec3(0.06f, 0.06f, 0.06f), ironTex));

        const int pleats = 7;
        const float pleatW = 0.08f, top = rodY - 0.04f, bottom = 0.93f;
        for (int side = 0; side < 2; side++)
        {
            float start = side == 0 ? rodX0 + 0.08f : rodX1 - 0.08f - pleats * pleatW;
            for (int i = 0; i < pleats; i++)
            {
                bool front = i % 2 == 0;
                float x = start + (i + 0.5f) * pleatW;
                furniture.push_back(box(glm::vec3(x, (top + bottom) / 2, rodZ + (front ? 0.02f : -0.015f)),
                    glm::vec3(pleatW + 0.012f, top - bottom, 0.025f), front ? curtainLight : curtainShade));
                furniture.push_back(box(glm::vec3(x, rodY, rodZ), glm::vec3(0.035f, 0.035f, 0.035f), ironTex));
            }
        }
    }

    glm::vec3 ceilingPos(COFFEE_POS.x, 2.3f, COFFEE_POS.z);
    glm::vec3 ceilingColor(1.0f, 0.88f, 0.7f);
    glm::vec3 lampPos = DESK_POS + glm::vec3(0.35f, deskTop + 0.4f, 0.12f);
    glm::vec3 lampColor(1.0f, 0.75f, 0.45f);
    glm::vec3 firePos(2.45f, 0.55f, -1.0f);
    glm::vec3 fireColor(1.0f, 0.5f, 0.18f);
    glm::vec3 shadeGlow(1.0f, 0.85f, 0.55f);

    std::string lpName[4], lcName[4], liName[4];
    for (int i = 0; i < 4; i++)
    {
        lpName[i] = "lightPos[" + std::to_string(3 + i) + "]";
        lcName[i] = "lightColor[" + std::to_string(3 + i) + "]";
        liName[i] = "lightIntensity[" + std::to_string(3 + i) + "]";
    }

    const int SHADOW_SIZE = 1024;
    const float SHADOW_FAR = 25.0f;
    Shader shadowShader("shaders/shadow.vert", "shaders/shadow.geom", "shaders/shadow.frag");
    unsigned int shadowCube[2], shadowFBO[2];
    {
        const glm::vec3 shadowLights[2] = { ceilingPos, firePos };
        glm::mat4 shadowProj = glm::perspective(glm::radians(90.0f), 1.0f, 0.05f, SHADOW_FAR);
        const glm::vec3 dirs[6] = { {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1} };
        const glm::vec3 ups[6] = { {0, -1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, -1, 0} };
        glGenTextures(2, shadowCube);
        glGenFramebuffers(2, shadowFBO);
        for (int k = 0; k < 2; k++)
        {
            glBindTexture(GL_TEXTURE_CUBE_MAP, shadowCube[k]);
            for (int f = 0; f < 6; f++)
                glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, 0, GL_DEPTH_COMPONENT, SHADOW_SIZE, SHADOW_SIZE, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
            glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO[k]);
            glFramebufferTexture(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, shadowCube[k], 0);
            glDrawBuffer(GL_NONE);
            glReadBuffer(GL_NONE);

            glViewport(0, 0, SHADOW_SIZE, SHADOW_SIZE);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            glClear(GL_DEPTH_BUFFER_BIT);
            glEnable(GL_DEPTH_TEST);
            shadowShader.use();
            shadowShader.setInt("tex", 0);
            shadowShader.setVec3("lightPos", shadowLights[k]);
            shadowShader.setFloat("farPlane", SHADOW_FAR);
            for (int f = 0; f < 6; f++)
            {
                std::string name = "shadowMatrices[" + std::to_string(f) + "]";
                shadowShader.setMat4(name.c_str(), shadowProj * glm::lookAt(shadowLights[k], shadowLights[k] + dirs[f], ups[f]));
            }
            glActiveTexture(GL_TEXTURE0);
            drawSurfaces(shadowShader, quad, 6, room);
            drawSurfaces(shadowShader, cube, 36, furniture);
            drawSurfaces(shadowShader, cube, 36, cabinOut);
            for (const Prop& p : props)
            {
                if (k == 0 && p.model == &ceilingLamp) continue;
                p.model->draw(shadowShader, placeModel(*p.model, p.pos, p.yaw, p.scale));
            }
            tree.draw(shadowShader, makeModel(glm::vec3(2.5f, 0.0f, 1.9f), 0.0f, glm::vec3(0, 1, 0), glm::vec3(0.22f)));
            frame.draw(shadowShader, frameMat);
            grandClock.draw(shadowShader, clockMat);
            ukulele.draw(shadowShader, ukuleleMat);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        glViewport(0, 0, w, h);

        shader.use();
        shader.setInt("shadowMap0", 1);
        shader.setInt("shadowMap1", 2);
        shader.setFloat("farPlane", SHADOW_FAR);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_CUBE_MAP, shadowCube[0]);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_CUBE_MAP, shadowCube[1]);
        glActiveTexture(GL_TEXTURE0);
    }

    float bobPhase = 0.0f;
    float bobAmp = 0.0f;
    float fallTime = 0.0f;
    glm::vec2 windOffset(0.0f);
    int shownPrecip = -1;
    int shownFire = -1;

    float lastFrame = 0.0f;
    while (!glfwWindowShouldClose(window))
    {
        float now = (float)glfwGetTime();
        float dt = glm::min(now - lastFrame, 0.05f);
        lastFrame = now;
        processInput(window, dt);

        float targetFov = running ? RUN_FOV : WALK_FOV;
        camera.fov += (targetFov - camera.fov) * glm::min(dt * 8.0f, 1.0f);
        float targetBob = !moving ? 0.0f : (running ? 0.07f : 0.03f);
        bobAmp += (targetBob - bobAmp) * glm::min(dt * 10.0f, 1.0f);
        if (moving) bobPhase += dt * (running ? 14.0f : 9.0f);

        float speedScale = 0.7f + 0.5f * precip;
        fallTime += dt * speedScale;
        float gust = 0.6f + 0.3f * std::sin(now * 0.35f) + 0.15f * std::sin(now * 1.7f + 0.8f);
        glm::vec2 wind = glm::vec2(1.0f, 0.35f) * (2.5f * precip * precip * gust);
        windOffset += wind * dt;
        float density = 0.15f + 0.85f * precip;
        float sizeScale = 0.6f + 0.65f * precip;

        fireLevel = glm::max(fireLevel - dt * 0.015f, 0.4f);
        sparkBurst = glm::max(sparkBurst - dt * 0.8f, 0.0f);

        int precipPct = (int)(precip * 100.0f + 0.5f);
        int firePct = (int)(fireLevel * 100.0f + 0.5f);
        if (precipPct != shownPrecip || firePct / 10 != shownFire / 10)
        {
            shownPrecip = precipPct;
            shownFire = firePct;
            std::string title = "Snow Cabin  |  Snow/Rain " + std::to_string(precipPct) + "%  |  Fire " + std::to_string(firePct) + "%";
            glfwSetWindowTitle(window, title.c_str());
        }

        float targetAngle = doorOpen ? 95.0f : 0.0f;
        doorAngle += (targetAngle - doorAngle) * glm::min(dt * 6.0f, 1.0f);

        int fbW, fbH;
        glfwGetFramebufferSize(window, &fbW, &fbH);
        if (fbH == 0)
        {
            glfwPollEvents();
            continue;
        }

        float flicker = 0.35f * std::sin(now * 7.3f) + 0.2f * std::sin(now * 13.1f + 1.3f) + 0.1f * std::sin(now * 23.7f);
        flicker *= 0.7f + 0.3f * fireLevel;
        glows[0].emissive = fireColor * (2.0f + 0.5f * flicker) * (0.5f + 0.5f * fireLevel);
        deskLamp.setEmissive("industrial_pipe_lamp_glass", lampOn ? shadeGlow * 1.5f : glm::vec3(0.0f));
        ceilingLamp.setEmissive("lamps_classic_chandelier_1", ceilingOn ? shadeGlow * 1.6f : glm::vec3(0.0f));

        glm::vec3 skyC, groundE, mtnE;
        float bright;
        if (weather == 0)
        {
            skyC = glm::vec3(0.03f, 0.05f, 0.13f);
            groundE = glm::vec3(0.38f, 0.45f, 0.60f);
            mtnE = glm::vec3(0.055f, 0.085f, 0.165f);
            bright = 1.0f;
        }
        else if (weather == 1)
        {
            skyC = glm::vec3(0.035f, 0.04f, 0.05f);
            groundE = glm::vec3(0.15f, 0.18f, 0.24f);
            mtnE = glm::vec3(0.03f, 0.04f, 0.07f);
            bright = 0.6f;
        }
        else if (weather == 3)
        {
            skyC = glm::vec3(0.01f, 0.015f, 0.05f);
            groundE = glm::vec3(0.26f, 0.32f, 0.48f);
            mtnE = glm::vec3(0.035f, 0.055f, 0.11f);
            bright = 0.8f;
        }
        else if (weather == 4)
        {
            skyC = glm::vec3(0.95f, 0.55f, 0.32f);
            groundE = glm::vec3(0.78f, 0.55f, 0.48f);
            mtnE = glm::vec3(0.16f, 0.10f, 0.16f);
            bright = 1.6f;
        }
        else
        {
            skyC = glm::vec3(0.70f, 0.85f, 1.0f);
            groundE = glm::vec3(0.80f, 0.86f, 0.95f);
            mtnE = glm::vec3(0.30f, 0.38f, 0.52f);
            bright = 2.3f;
        }
        outsideQuads[0].emissive = groundE;
        outsideQuads[1].emissive = groundE * 0.5f;
        outsideQuads[2].emissive = groundE * 0.9f;
        for (size_t i = 0; i < town.size(); i++) town[i].emissive = townBase[i] * bright;

        // 山：雪顶、远山雾色；河：冰边、水面、冰面
        glm::vec3 capE = groundE * 0.95f;
        glm::vec3 haze = glm::mix(skyC, groundE, 0.35f);
        glm::vec3 iceE, waterE;
        if (weather == 0) { iceE = glm::vec3(0.30f, 0.40f, 0.58f); waterE = glm::vec3(0.05f, 0.13f, 0.28f); }
        else if (weather == 1) { iceE = glm::vec3(0.12f, 0.16f, 0.22f); waterE = glm::vec3(0.03f, 0.06f, 0.10f); }
        else if (weather == 3) { iceE = glm::vec3(0.22f, 0.30f, 0.48f); waterE = glm::vec3(0.03f, 0.08f, 0.20f); }
        else if (weather == 4) { iceE = glm::vec3(0.75f, 0.55f, 0.50f); waterE = glm::vec3(0.58f, 0.32f, 0.28f); }
        else { iceE = glm::vec3(0.62f, 0.78f, 0.95f); waterE = glm::vec3(0.15f, 0.45f, 0.75f); }
        float shimmer = 1.0f + 0.12f * std::sin(now * 1.7f);
        northIceL[0].emissive = iceE;
        northWaterL[0].emissive = waterE * shimmer;
        southIceL[0].emissive = iceE;
        southFrozenL[0].emissive = iceE * glm::vec3(1.1f, 1.2f, 1.2f);

        glm::mat4 projection = glm::perspective(glm::radians(camera.fov), (float)fbW / fbH, 0.1f, 300.0f);
        glm::vec3 bob = glm::vec3(0.0f, 1.0f, 0.0f) * (std::sin(bobPhase) * bobAmp)
            + camera.right * (std::cos(bobPhase * 0.5f) * bobAmp * 0.6f);
        glm::vec3 eye = camera.position + bob;
        glm::mat4 view = glm::lookAt(eye, eye + camera.front, glm::vec3(0.0f, 1.0f, 0.0f));
        frustum.update(projection * view);

        glClearColor(skyC.r, skyC.g, skyC.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // 天空：3 号（白天）、4 号（月夜）、5 号（黄昏）都用天空着色器画出圆盘太阳 / 月亮
        if (weather == 2 || weather == 3 || weather == 4)
        {
            glm::mat4 viewNoMove = glm::lookAt(glm::vec3(0.0f), camera.front, glm::vec3(0.0f, 1.0f, 0.0f));
            glDisable(GL_DEPTH_TEST);
            glDepthMask(GL_FALSE);
            skyShader.use();
            skyShader.setMat4("invVP", glm::inverse(projection * viewNoMove));
            if (weather == 3)
            {
                skyShader.setVec3("horizon", glm::vec3(0.04f, 0.06f, 0.14f));
                skyShader.setVec3("zenith", glm::vec3(0.004f, 0.008f, 0.03f));
                skyShader.setVec3("discDir", glm::vec3(-0.3f, 0.55f, -1.0f));
                skyShader.setVec3("discColor", glm::vec3(0.92f, 0.94f, 1.0f));
                skyShader.setFloat("discCos", 0.99955f);
                skyShader.setVec3("glowColor", glm::vec3(0.10f, 0.13f, 0.2f));
                skyShader.setFloat("glowPow", 40.0f);
                skyShader.setVec3("hazeColor", glm::vec3(0.0f));
                skyShader.setFloat("moonMode", 1.0f);
            }
            else if (weather == 4)
            {
                skyShader.setVec3("horizon", glm::vec3(0.98f, 0.52f, 0.28f));
                skyShader.setVec3("zenith", glm::vec3(0.22f, 0.20f, 0.42f));
                skyShader.setVec3("discDir", glm::vec3(-1.0f, 0.25f, 0.1f));
                skyShader.setVec3("discColor", glm::vec3(1.0f, 0.88f, 0.6f));
                skyShader.setFloat("discCos", 0.99925f);
                skyShader.setVec3("glowColor", glm::vec3(1.0f, 0.55f, 0.2f));
                skyShader.setFloat("glowPow", 8.0f);
                skyShader.setVec3("hazeColor", glm::vec3(0.35f, 0.12f, 0.05f));
                skyShader.setFloat("moonMode", 0.0f);
            }
            else
            {
                // 白天：和黄昏同样的圆盘太阳，只是升到高空、天色换成蔚蓝
                skyShader.setVec3("horizon", glm::vec3(0.70f, 0.85f, 1.0f));
                skyShader.setVec3("zenith", glm::vec3(0.16f, 0.40f, 0.85f));
                skyShader.setVec3("discDir", glm::vec3(0.35f, 0.60f, -0.80f));
                skyShader.setVec3("discColor", glm::vec3(1.0f, 0.97f, 0.85f));
                skyShader.setFloat("discCos", 0.99925f);
                skyShader.setVec3("glowColor", glm::vec3(1.0f, 0.90f, 0.65f));
                skyShader.setFloat("glowPow", 10.0f);
                skyShader.setVec3("hazeColor", glm::vec3(0.12f, 0.18f, 0.26f));
                skyShader.setFloat("moonMode", 0.0f);
            }
            glBindVertexArray(emptyVAO);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glDepthMask(GL_TRUE);
            glEnable(GL_DEPTH_TEST);
        }

        shader.use();
        shader.setMat4("projection", projection);
        shader.setMat4("view", view);
        shader.setVec3("viewPos", eye);
        shader.setVec3("lightPos[0]", ceilingPos);
        shader.setVec3("lightColor[0]", ceilingColor);
        shader.setFloat("lightIntensity[0]", ceilingOn ? 1.0f : 0.0f);
        shader.setVec3("lightPos[1]", lampPos);
        shader.setVec3("lightColor[1]", lampColor);
        shader.setFloat("lightIntensity[1]", lampOn ? 1.2f : 0.0f);
        shader.setVec3("lightPos[2]", firePos);
        shader.setVec3("lightColor[2]", fireColor);
        shader.setFloat("lightIntensity[2]", (1.4f + flicker) * (0.4f + 0.6f * fireLevel));

        for (int i = 0; i < 4; i++)
        {
            float phase = now * 3.0f + i * 1.57f;
            glm::vec3 treeLightColor(
                0.5f + 0.5f * std::sin(phase),
                0.5f + 0.5f * std::sin(phase + 2.09f),
                0.5f + 0.5f * std::sin(phase + 4.18f));
            shader.setVec3(lpName[i].c_str(), glm::vec3(2.5f + (i % 2) * 0.4f - 0.2f, 1.0f + i * 0.3f, 1.9f + (i / 2) * 0.4f - 0.2f));
            shader.setVec3(lcName[i].c_str(), treeLightColor);
            shader.setFloat(liName[i].c_str(), 0.8f);
        }

        shader.setFloat("ambient", ceilingOn ? 0.15f : 0.04f);
        shader.setFloat("exposure", 1.1f);
        shader.setFloat("alpha", 1.0f);
        shader.setInt("tex", 0);
        glActiveTexture(GL_TEXTURE0);

        drawSurfaces(shader, quad, 6, outsideQuads);
        drawSurfaces(shader, northIce.vao, northIce.count, northIceL);
        drawSurfaces(shader, northWater.vao, northWater.count, northWaterL);
        drawSurfaces(shader, southIce.vao, southIce.count, southIceL);
        drawSurfaces(shader, southFrozen.vao, southFrozen.count, southFrozenL);
        drawMountains(shader, cone, blackTex, mountainList, mtnE, capE, haze);
        drawSurfaces(shader, cube, 36, town, &frustum);
        drawSurfaces(shader, cube, 36, townLit, &frustum);
        shader.setFloat("ambient", glm::clamp(0.3f + 0.12f * bright, 0.35f, 0.65f));
        drawSurfaces(shader, cube, 36, cabinOut);
        shader.setFloat("ambient", ceilingOn ? 0.15f : 0.04f);
        drawSurfaces(shader, quad, 6, room);
        drawSurfaces(shader, cube, 36, furniture);

        {
            glm::mat4 doorBase = glm::mat4(1.0f);
            doorBase = glm::translate(doorBase, glm::vec3(DOOR_X0, DOOR_H / 2, DOOR_Z));
            doorBase = glm::rotate(doorBase, glm::radians(doorAngle), glm::vec3(0, 1, 0));

            glm::mat4 doorMat = glm::translate(doorBase, glm::vec3((DOOR_X1 - DOOR_X0) / 2, 0.0f, 0.0f));
            doorMat = glm::scale(doorMat, glm::vec3(DOOR_X1 - DOOR_X0 - 0.02f, DOOR_H - 0.02f, 0.06f));
            shader.setMat4("model", doorMat);
            shader.setVec2("uvScale", glm::vec2(1.0f));
            shader.setVec2("uvOffset", glm::vec2(0.0f));
            shader.setVec3("emissive", glm::vec3(0.0f));
            glBindVertexArray(cube);
            glBindTexture(GL_TEXTURE_2D, woodDoorTex);
            glDrawArrays(GL_TRIANGLES, 0, 36);

            glm::mat4 knobMat = glm::translate(doorBase, glm::vec3(DOOR_X1 - DOOR_X0 - 0.12f, 0.0f, -0.07f));
            knobMat = glm::scale(knobMat, glm::vec3(0.08f, 0.08f, 0.1f));
            shader.setMat4("model", knobMat);
            glBindTexture(GL_TEXTURE_2D, brassKnobTex);
            glDrawArrays(GL_TRIANGLES, 0, 36);

            glm::mat4 knobMat2 = glm::translate(doorBase, glm::vec3(DOOR_X1 - DOOR_X0 - 0.12f, 0.0f, 0.07f));
            knobMat2 = glm::scale(knobMat2, glm::vec3(0.08f, 0.08f, 0.1f));
            shader.setMat4("model", knobMat2);
            glDrawArrays(GL_TRIANGLES, 0, 36);
        }

        for (const Prop& p : props)
            p.model->draw(shader, placeModel(*p.model, p.pos, p.yaw, p.scale));

        tree.draw(shader, makeModel(glm::vec3(2.5f, 0.0f, 1.9f), 0.0f, glm::vec3(0, 1, 0), glm::vec3(0.22f)));

        frame.draw(shader, frameMat);
        grandClock.draw(shader, clockMat);
        {
            std::time_t t = std::time(nullptr);
            std::tm lt{};
#ifdef _MSC_VER
            localtime_s(&lt, &t);
#else
            localtime_r(&t, &lt);
#endif
            float minuteAngle = (lt.tm_min + lt.tm_sec / 60.0f) * 6.0f;
            float hourAngle = (lt.tm_hour % 12 + lt.tm_min / 60.0f) * 30.0f;
            glm::mat4 hm = glm::translate(clockMat, clockPivot);
            hourHand.draw(shader, glm::rotate(hm, glm::radians(-hourAngle), glm::vec3(0, 0, 1)));
            glm::mat4 mm = glm::translate(clockMat, clockPivot + glm::vec3(0.0f, 0.0f, 0.002f));
            minuteHand.draw(shader, glm::rotate(mm, glm::radians(-minuteAngle), glm::vec3(0, 0, 1)));
        }

        glBindVertexArray(quad);
        glBindTexture(GL_TEXTURE_2D, furTex);
        shader.setVec2("uvScale", glm::vec2(1.0f));
        shader.setVec2("uvOffset", glm::vec2(0.0f));
        shader.setVec3("emissive", glm::vec3(0.0f));
        for (int i = 0; i < FUR_LAYERS; i++)
        {
            float f = (float)i / FUR_LAYERS;
            shader.setFloat("furLayer", 0.02f + 0.98f * f);
            shader.setMat4("model", makeModel(glm::vec3(0.725f, 0.003f + f * 0.035f, -0.85f), 0.0f, glm::vec3(1, 0, 0), glm::vec3(3.05f, 1.0f, 3.2f)));
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
        shader.setFloat("furLayer", 0.0f);
        ukulele.draw(shader, ukuleleMat);
        wreath.draw(shader, wreathMat);

        sconce.setEmissive("industrial_wall_sconce_bulb", ceilingOn ? shadeGlow * 1.4f : glm::vec3(0.0f));
        for (const glm::mat4& m : inSconces)
            sconce.draw(shader, m);

        {
            // 室外圣诞树：高度统一为 3.6 米；室外只有环境光，所以临时调亮，画完再恢复
            float outScale = 3.6f / tree.size().y;
            shader.setFloat("ambient", glm::clamp(0.3f + 0.12f * bright, 0.35f, 0.65f));
            for (const glm::vec3& lp : streetLamps)
            {
                if (!frustum.sphere(lp + glm::vec3(0.0f, 1.9f, 0.0f), 2.2f)) continue;
                streetLamp.draw(shader, placeModel(streetLamp, lp, 0.0f, 1.0f));
            }
            ironGate.draw(shader, gateMat);
            bench.draw(shader, benchMat);
            sconce.setEmissive("industrial_wall_sconce_bulb", glm::vec3(1.8f, 1.2f, 0.5f));
            for (const glm::mat4& m : outSconces)
                sconce.draw(shader, m);
            for (const glm::vec3& tp : xmasTrees)
            {
                if (glm::distance(camera.position, tp) > 110.0f) continue;
                if (!frustum.sphere(tp + glm::vec3(0.0f, 1.8f, 0.0f), 3.0f)) continue;
                tree.draw(shader, placeModel(tree, tp, 0.0f, outScale));
            }
            shader.setFloat("ambient", ceilingOn ? 0.15f : 0.04f);
        }
        drawSurfaces(shader, cube, 36, giftBoxes);
        drawSurfaces(shader, cube, 36, glows);

        glEnable(GL_BLEND);
        glDepthMask(GL_FALSE);

        if (weather == 3)
        {
            glBlendFunc(GL_ONE, GL_ONE);
            starShader.use();
            starShader.setMat4("projection", projection);
            starShader.setMat4("view", view);
            starShader.setVec3("camPos", eye);
            starShader.setFloat("time", now);
            glBindVertexArray(stars);
            glDrawArrays(GL_POINTS, 0, STAR_COUNT);
        }

        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        if (weather == 0 || weather == 1)
        {
            Shader& particleShader = (weather == 0) ? snowShader : rainShader;
            particleShader.use();
            particleShader.setMat4("projection", projection);
            particleShader.setMat4("view", view);
            particleShader.setFloat("time", now);
            particleShader.setFloat("fall", fallTime);
            particleShader.setVec2("windOffset", weather == 0 ? windOffset : windOffset * 2.0f);
            particleShader.setFloat("density", density);
            particleShader.setFloat("sizeScale", sizeScale);
            particleShader.setFloat("baseY", 0.0f);
            particleShader.setFloat("height", SNOW_HEIGHT);
            particleShader.setFloat("pointScale", projection[1][1] * fbH * 0.5f);
            particleShader.setVec3("camPos", camera.position);
            glBindVertexArray(snow);
            glDrawArrays(GL_POINTS, 0, SNOW_COUNT);
        }

        glBlendFunc(GL_ONE, GL_ONE);
        flameShader.use();
        flameShader.setMat4("projection", projection);
        flameShader.setMat4("view", view);
        flameShader.setFloat("time", now);
        flameShader.setFloat("intensity", (1.2f + 0.3f * flicker) * (0.6f + 0.4f * fireLevel));
        glm::vec2 flameScale(0.7f + 0.3f * fireLevel, 0.5f + 0.5f * fireLevel);
        glBindVertexArray(billboard);
        for (const Flame& f : flames)
        {
            flameShader.setVec3("center", f.center);
            flameShader.setVec2("size", f.size * flameScale);
            flameShader.setFloat("seed", f.seed);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }

        sparkShader.use();
        sparkShader.setMat4("projection", projection);
        sparkShader.setMat4("view", view);
        sparkShader.setFloat("time", now);
        sparkShader.setFloat("amount", glm::clamp(0.08f + 0.25f * (fireLevel - 0.4f) + 0.6f * sparkBurst, 0.0f, 1.0f));
        sparkShader.setFloat("rise", glm::min(0.45f + 0.2f * fireLevel, 0.85f));
        sparkShader.setFloat("pointScale", projection[1][1] * fbH * 0.5f);
        sparkShader.setFloat("brightness", 1.0f + sparkBurst);
        glBindVertexArray(sparks);
        glDrawArrays(GL_POINTS, 0, SPARK_COUNT);

        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        shader.use();
        shader.setFloat("alpha", 1.0f);
        shader.setFloat("glassMode", 1.0f);
        drawSurfaces(shader, quad, 6, glassList);
        shader.setFloat("glassMode", 0.0f);

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);

        {
            nearExhibit = -1;
            float best = 0.75f;
            for (int i = 0; i < EXHIBIT_COUNT; i++)
            {
                glm::vec3 to = EXHIBITS[i].pos - camera.position;
                float dist = glm::length(to);
                if (dist > EXHIBITS[i].radius) continue;
                float facing = dist < 0.6f ? 1.0f : glm::dot(camera.front, to / dist);
                if (facing > best)
                {
                    best = facing;
                    nearExhibit = i;
                }
            }
            if (openCard >= 0 && glm::distance(camera.position, EXHIBITS[openCard].pos) > EXHIBITS[openCard].radius + 0.8f)
                openCard = -1;

            if (openCard >= 0) shownCard = openCard;
            if (nearExhibit >= 0) shownPrompt = nearExhibit;
            float k = glm::min(dt * 10.0f, 1.0f);
            cardFade += ((openCard >= 0 ? 1.0f : 0.0f) - cardFade) * k;
            promptFade += ((openCard < 0 && nearExhibit >= 0 ? 1.0f : 0.0f) - promptFade) * k;

            glDisable(GL_DEPTH_TEST);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            uiShader.use();
            uiShader.setInt("tex", 0);
            glActiveTexture(GL_TEXTURE0);
            glBindVertexArray(uiVAO);
            if (cardFade > 0.01f)
            {
                float ch = 0.42f * fbH;
                float cw = ch * 1000.0f / 470.0f;
                if (cw > 0.62f * fbW) { cw = 0.62f * fbW; ch = cw * 470.0f / 1000.0f; }
                float x0 = fbW - cw - 0.03f * fbH;
                float y0 = 0.04f * fbH - (1.0f - cardFade) * 0.03f * fbH;
                uiShader.setVec2("rectPos", glm::vec2(x0 / fbW * 2.0f - 1.0f, y0 / fbH * 2.0f - 1.0f));
                uiShader.setVec2("rectSize", glm::vec2(cw / fbW * 2.0f, ch / fbH * 2.0f));
                uiShader.setFloat("opacity", cardFade);
                glBindTexture(GL_TEXTURE_2D, cardTex[shownCard]);
                glDrawArrays(GL_TRIANGLES, 0, 6);
            }
            if (promptFade > 0.01f)
            {
                float ph = 0.065f * fbH;
                float pw = ph * 640.0f / 72.0f;
                float x0 = (fbW - pw) / 2.0f;
                float y0 = 0.1f * fbH;
                uiShader.setVec2("rectPos", glm::vec2(x0 / fbW * 2.0f - 1.0f, y0 / fbH * 2.0f - 1.0f));
                uiShader.setVec2("rectSize", glm::vec2(pw / fbW * 2.0f, ph / fbH * 2.0f));
                uiShader.setFloat("opacity", promptFade);
                glBindTexture(GL_TEXTURE_2D, promptTex[shownPrompt]);
                glDrawArrays(GL_TRIANGLES, 0, 6);
            }
            glEnable(GL_DEPTH_TEST);
            glDisable(GL_BLEND);
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}