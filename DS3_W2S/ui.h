#pragma once
#include "includes.h"

namespace UI
{
    void Init(HWND window, ID3D11Device* device, ID3D11DeviceContext* context);
    void Shutdown();
    bool HandleWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
    void NewFrame(float dispW, float dispH);
    void Draw(float dispW, float dispH);
    void Render(ID3D11DeviceContext* context, ID3D11RenderTargetView* rtv);
}
