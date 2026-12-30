#pragma once
#include <cstdint>
#include <vector>

struct Vec3
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct Entity
{
    const char* name = "";
    uintptr_t address = 0;
    Vec3 pos;
    float sx = 0.0f;
    float sy = 0.0f;
    float w = 0.0f;
    float distance = 0.0f;
    bool onScreen = false;
};

struct CameraDebug
{
    bool valid = false;
    uintptr_t lockTgtMan = 0;
    uintptr_t holder = 0;
    uintptr_t baseB = 0;
    float camWorld[16] = {};
    float view[16] = {};
    float proj[16] = {};
    float viewProj[16] = {};
    float fov = 0.0f;
    float aspect = 0.0f;
    float nearZ = 0.0f;
    float farZ = 0.0f;
    Vec3 origin;
};

namespace W2S
{
    bool Refresh(float dispW, float dispH);
    bool Project(const Vec3& world, float& sx, float& sy, float& w);
    const std::vector<Entity>& Entities();
    const CameraDebug& Debug();
}
