#include "w2s.h"
#include <Windows.h>
#include <cmath>
#include <cstdio>

namespace
{
    constexpr uintptr_t kLockTgtMan = 0x477DBE0u;
    constexpr uintptr_t kBaseB = 0x477FDB8u;
    constexpr uintptr_t kHolderOffset = 0x2828u;

    CameraDebug s_Debug;
    std::vector<Entity> s_Entities;
    float s_DispW = 0.0f;
    float s_DispH = 0.0f;

    bool Read(uintptr_t address, void* buffer, size_t size)
    {
        SIZE_T read = 0;
        return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
            buffer, size, &read) && read == size;
    }

    template <typename T>
    bool ReadValue(uintptr_t address, T& value)
    {
        return Read(address, &value, sizeof(T));
    }

    bool ReadPointer(uintptr_t address, uintptr_t& value)
    {
        return ReadValue(address, value) && value >= 0x10000u;
    }

    // Full 4x4 inverse via Gauss-Jordan. CamWorld is camera->world; View must be world->camera.
    // Buffer is 4x8 (matrix + identity), not 4x5.
    bool Invert4(const float m[16], float inv[16])
    {
        float a[4][8];
        for (int r = 0; r < 4; ++r)
        {
            for (int c = 0; c < 4; ++c) a[r][c] = m[r * 4 + c];
            for (int c = 0; c < 4; ++c) a[r][c + 4] = (r == c) ? 1.0f : 0.0f;
        }
        for (int i = 0; i < 4; ++i)
        {
            int pivot = i;
            for (int r = i + 1; r < 4; ++r)
                if (std::fabs(a[r][i]) > std::fabs(a[pivot][i])) pivot = r;
            if (std::fabs(a[pivot][i]) < 1e-8f) return false;
            if (pivot != i)
                for (int c = 0; c < 8; ++c)
                {
                    float temp = a[i][c];
                    a[i][c] = a[pivot][c];
                    a[pivot][c] = temp;
                }
            float divisor = a[i][i];
            for (int c = 0; c < 8; ++c) a[i][c] /= divisor;
            for (int r = 0; r < 4; ++r)
            {
                if (r == i) continue;
                float factor = a[r][i];
                for (int c = 0; c < 8; ++c) a[r][c] -= factor * a[i][c];
            }
        }
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c) inv[r * 4 + c] = a[r][c + 4];
        return true;
    }

    void Multiply4(const float a[16], const float b[16], float out[16])
    {
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c)
            {
                float sum = 0.0f;
                for (int k = 0; k < 4; ++k) sum += a[r * 4 + k] * b[k * 4 + c];
                out[r * 4 + c] = sum;
            }
    }

    bool ValidVec(const Vec3& v)
    {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) &&
            std::fabs(v.x) < 1e6f && std::fabs(v.y) < 1e6f && std::fabs(v.z) < 1e6f;
    }
    // Local Player Coards
    bool ReadCoords(uintptr_t holder, Vec3& out)
    {
        return holder >= 0x10000u &&
            ReadValue(holder + 0x80, out.x) &&
            ReadValue(holder + 0x84, out.y) &&
            ReadValue(holder + 0x88, out.z) &&
            ValidVec(out);
    }

    void AddEntity(const char* name, uintptr_t address, const Vec3& pos)
    {
        Entity e;
        e.name = name;
        e.address = address;
        e.pos = pos;
        float dx = pos.x - s_Debug.origin.x;
        float dy = pos.y - s_Debug.origin.y;
        float dz = pos.z - s_Debug.origin.z;
        e.distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        e.onScreen = W2S::Project(pos, e.sx, e.sy, e.w) &&
            e.sx >= 0.0f && e.sx <= s_DispW && e.sy >= 0.0f && e.sy <= s_DispH;
        s_Entities.push_back(e);
    }

}


//     Row-vector convention: we do (x,y,z,1) * View * P, NOT the usual
//     P * V * v column-vector order. Easy to get backwards, don't.
//
//     View comes from inverse(CamWorld) - a full 4x4 inverse, not a transpose.
//     (Transpose works for pure rotation, but CamWorld has translation baked in,
//     so we actually need the real inverse here.)
//
//     DS3's projection puts +z into clip.w (not -z like you'd expect), so the
//     behind-camera cull is clip.w <= 0. Yes, it's weird.

//     IDA:
//
//     1406C6170 -> sub_1406C6170: calls 1406C73B0, pulls the FOV / camera params.
//     14004BA40 -> sub_14004BA40: builds the actual perspective P matrix.
//     This is where the w = z weirdness comes from.
//     14004B3B0 -> sub_14004B3B0: the neighboring perspective builder (sibling of the above).
//     14006EB60 -> sub_14006EB60: does View * Proj, result lands at [CamView+0xD0].
//     1408FAA20 -> sub_1408FAA20: top-level caller.
//
//     Camera global: 14477DBE0 (LockTgtMan, DarkSoulsIII.exe 477DBE0) -> [+0x2828] -> holder:
//     [+0x10..+0x40] CamWorld
//     [+0x50] FOV
//     [+0x54] aspect
//     [+0x58] near
//     [+0x5C] far

namespace W2S
{
    const CameraDebug& Debug() { return s_Debug; }
    const std::vector<Entity>& Entities() { return s_Entities; }

    bool Project(const Vec3& world, float& sx, float& sy, float& w)
    {
        if (!s_Debug.valid) return false;
        const float v[4] = { world.x, world.y, world.z, 1.0f };
        const float* m = s_Debug.viewProj;
        const float clip[4] = {
            v[0] * m[0]  + v[1] * m[4]  + v[2] * m[8]  + v[3] * m[12],
            v[0] * m[1]  + v[1] * m[5]  + v[2] * m[9]  + v[3] * m[13],
            v[0] * m[2]  + v[1] * m[6]  + v[2] * m[10] + v[3] * m[14],
            v[0] * m[3]  + v[1] * m[7]  + v[2] * m[11] + v[3] * m[15]
        };
        w = clip[3];
        if (w <= 0.0f) return false;
        sx = (clip[0] / w * 0.5f + 0.5f) * s_DispW;
        sy = (0.5f - clip[1] / w * 0.5f) * s_DispH;
        return true;
    }

    bool Refresh(float dispW, float dispH)
    {
        s_Debug = CameraDebug{};
        s_Entities.clear();
        s_DispW = dispW;
        s_DispH = dispH;

        __try
        {
            uintptr_t exe = reinterpret_cast<uintptr_t>(GetModuleHandle(nullptr));
            if (!exe) return false;
            s_Debug.lockTgtMan = exe + kLockTgtMan;
            s_Debug.baseB = exe + kBaseB;

            uintptr_t lockMan = 0;
            uintptr_t baseB = 0;
            if (!ReadPointer(s_Debug.lockTgtMan, lockMan) || !ReadPointer(s_Debug.baseB, baseB))
                return false;
            uintptr_t holder = 0;
            if (!ReadPointer(lockMan + kHolderOffset, holder)) return false;
            s_Debug.holder = holder;
            if (!Read(holder + 0x10, s_Debug.camWorld, sizeof(s_Debug.camWorld))) return false;
            if (!ReadValue(holder + 0x50, s_Debug.fov) ||
                !ReadValue(holder + 0x54, s_Debug.aspect) ||
                !ReadValue(holder + 0x58, s_Debug.nearZ) ||
                !ReadValue(holder + 0x5C, s_Debug.farZ)) return false;
            if (!std::isfinite(s_Debug.fov) || s_Debug.fov <= 0.01f || s_Debug.fov > 3.0f) return false;
            if (!std::isfinite(s_Debug.aspect) || s_Debug.aspect <= 0.1f) return false;
            if (!Invert4(s_Debug.camWorld, s_Debug.view)) return false;

            float cot = 1.0f / std::tan(s_Debug.fov * 0.5f);
            s_Debug.proj[0] = cot / s_Debug.aspect;
            s_Debug.proj[5] = cot;
            s_Debug.proj[10] = 1.0f;
            s_Debug.proj[11] = 1.0f;
            s_Debug.proj[14] = -(s_Debug.nearZ * s_Debug.farZ) / (s_Debug.farZ - s_Debug.nearZ);
            Multiply4(s_Debug.view, s_Debug.proj, s_Debug.viewProj);

            s_Debug.origin.x = s_Debug.camWorld[12];
            s_Debug.origin.y = s_Debug.camWorld[13];
            s_Debug.origin.z = s_Debug.camWorld[14];
            s_Debug.valid = true;

            uintptr_t list = 0;
            if (!ReadPointer(baseB + 0x40, list)) return true;

            Vec3 pos;
            uintptr_t holderPos = 0;
            if (ReadPointer(list + 0x28, holderPos) && ReadCoords(holderPos, pos))
                AddEntity("LOCAL", holderPos, pos);

            for (int i = 0; i < 5; ++i)
            {
                char name[16];
                snprintf(name, sizeof(name), "PLAYER %d", i + 1);
                if (ReadPointer(list + 0x38 + static_cast<uintptr_t>(i) * 0x38, holderPos) &&
                    ReadCoords(holderPos, pos))
                    AddEntity(name, holderPos, pos);
            }

        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            s_Debug.valid = false;
        }
        return s_Debug.valid;
    }
}
