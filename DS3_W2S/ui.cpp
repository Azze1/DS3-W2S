#include "ui.h"
#include "w2s.h"
#include <cstdio>

extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace
{
    struct Options
    {
        bool enabled = true;
        bool players = true;
        bool labels = true;
        bool debug = true;
        float height = 1.60f;
    };

    Options s_Options;

    void DrawEntities(ImDrawList* draw, float dispW, float dispH)
    {
        if (!s_Options.enabled || !draw) return;
        draw->PushClipRect(ImVec2(0.0f, 0.0f), ImVec2(dispW, dispH), false);
        for (const Entity& entity : W2S::Entities())
        {
            if (!s_Options.players || !entity.onScreen) continue;
            Vec3 head{ entity.pos.x, entity.pos.y + s_Options.height, entity.pos.z };
            float headX = 0.0f, headY = 0.0f, headW = 0.0f;
            if (!W2S::Project(head, headX, headY, headW)) continue;
            ImU32 color = IM_COL32(195, 145, 255, 255);
            draw->AddLine(ImVec2(entity.sx, entity.sy), ImVec2(headX, headY), color, 2.0f);
            draw->AddCircleFilled(ImVec2(entity.sx, entity.sy), 3.5f, color, 10);
            if (s_Options.labels)
            {
                char label[96];
                snprintf(label, sizeof(label), "%s  %.1fm", entity.name, entity.distance);
                draw->AddText(ImVec2(headX + 6.0f, headY - 8.0f), color, label);
            }
        }
        draw->PopClipRect();
    }

    void ShowMatrix(const char* title, const float m[16])
    {
        if (!ImGui::CollapsingHeader(title)) return;
        char line[160];
        for (int r = 0; r < 4; ++r)
        {
            snprintf(line, sizeof(line), "[ %9.4f %9.4f %9.4f %9.4f ]",
                m[r * 4 + 0], m[r * 4 + 1], m[r * 4 + 2], m[r * 4 + 3]);
            ImGui::TextUnformatted(line);
        }
    }

    void DrawWindow(float dispW, float dispH)
    {
        ImGui::Begin("DS3 W2S By Azzekill&CBO Master", nullptr, ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::Checkbox("Enabled", &s_Options.enabled);
        ImGui::Checkbox("Players", &s_Options.players);
        ImGui::Checkbox("Labels", &s_Options.labels);
        ImGui::Checkbox("Debug", &s_Options.debug);
        ImGui::SliderFloat("Line Height", &s_Options.height, 0.8f, 2.5f, "%.2f m");
        ImGui::Separator();

        const auto& entities = W2S::Entities();
        ImGui::Text("Detected: %d", static_cast<int>(entities.size()));
        if (ImGui::BeginChild("##entities", ImVec2(540.0f, 220.0f), false))
        {
            char line[220];
            for (const Entity& entity : entities)
            {
                if (!s_Options.players) continue;
                snprintf(line, sizeof(line), "%-12s (%5.0f,%5.0f) d=%6.1fm w=%7.2f %p pos=(%.2f,%.2f,%.2f) %s",
                    entity.name, entity.sx, entity.sy, entity.distance, entity.w,
                    reinterpret_cast<void*>(entity.address), entity.pos.x, entity.pos.y, entity.pos.z,
                    entity.onScreen ? "ON" : "OFF");
                ImGui::TextUnformatted(line);
            }
            ImGui::EndChild();
        }

        if (s_Options.debug)
        {
            const CameraDebug& d = W2S::Debug();
            char line[256];
            snprintf(line, sizeof(line), "valid=%d lockTgtMan=%p holder=%p baseB=%p",
                static_cast<int>(d.valid), reinterpret_cast<void*>(d.lockTgtMan),
                reinterpret_cast<void*>(d.holder), reinterpret_cast<void*>(d.baseB));
            ImGui::TextUnformatted(line);
            snprintf(line, sizeof(line), "fov=%.5f rad (%.1f deg) aspect=%.4f near=%.3f far=%.1f screen=%.0fx%.0f",
                d.fov, d.fov * 57.29578f, d.aspect, d.nearZ, d.farZ, dispW, dispH);
            ImGui::TextUnformatted(line);
            snprintf(line, sizeof(line), "camera=(%.3f, %.3f, %.3f)", d.origin.x, d.origin.y, d.origin.z);
            ImGui::TextUnformatted(line);
            ShowMatrix("CamWorld", d.camWorld);
            ShowMatrix("View = inverse(CamWorld)", d.view);
            ShowMatrix("P (w=z)", d.proj);
            ShowMatrix("View * P", d.viewProj);
        }
        ImGui::End();
    }
}

namespace UI
{
    void Init(HWND window, ID3D11Device* device, ID3D11DeviceContext* context)
    {
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags = ImGuiConfigFlags_NoMouseCursorChange;
        ImGui_ImplWin32_Init(window);
        ImGui_ImplDX11_Init(device, context);
    }

    void Shutdown()
    {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
    }

    bool HandleWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        return ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam) != 0;
    }

    void NewFrame(float dispW, float dispH)
    {
        ImGuiIO& io = ImGui::GetIO();
        io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        io.DisplaySize = ImVec2(dispW, dispH);
        ImGui::NewFrame();
    }

    void Draw(float dispW, float dispH)
    {
        W2S::Refresh(dispW, dispH);
        DrawEntities(ImGui::GetForegroundDrawList(), dispW, dispH);
        DrawWindow(dispW, dispH);
    }

    void Render(ID3D11DeviceContext* context, ID3D11RenderTargetView* rtv)
    {
        ImGui::Render();
        context->OMSetRenderTargets(1, &rtv, nullptr);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    }
}
