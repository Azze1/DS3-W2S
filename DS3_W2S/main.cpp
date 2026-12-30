#include "includes.h"
#include "ui.h"

namespace
{
    Present oPresent = nullptr;
    HWND window = nullptr;
    WNDPROC oWndProc = nullptr;
    ID3D11Device* pDevice = nullptr;
    ID3D11DeviceContext* pContext = nullptr;
    ID3D11RenderTargetView* mainRenderTargetView = nullptr;
    UINT s_LastW = 0;
    UINT s_LastH = 0;
    bool s_Init = false;

    LRESULT __stdcall WndProc(const HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        if (!s_Init) return CallWindowProc(oWndProc, hWnd, uMsg, wParam, lParam);
        if (UI::HandleWndProc(hWnd, uMsg, wParam, lParam)) return true;
        return CallWindowProc(oWndProc, hWnd, uMsg, wParam, lParam);
    }

    bool EnsureRenderTarget(IDXGISwapChain* swapChain, UINT width, UINT height)
    {
        if (mainRenderTargetView && s_LastW == width && s_LastH == height) return true;
        if (mainRenderTargetView) { mainRenderTargetView->Release(); mainRenderTargetView = nullptr; }
        ID3D11Texture2D* backBuffer = nullptr;
        if (FAILED(swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<LPVOID*>(&backBuffer))))
            return false;
        HRESULT hr = pDevice->CreateRenderTargetView(backBuffer, nullptr, &mainRenderTargetView);
        backBuffer->Release();
        if (FAILED(hr) || !mainRenderTargetView) return false;
        s_LastW = width;
        s_LastH = height;
        if (s_Init)
        {
            ImGui_ImplDX11_InvalidateDeviceObjects();
            ImGui_ImplDX11_CreateDeviceObjects();
        }
        return true;
    }

    bool InitDX11(IDXGISwapChain* swapChain)
    {
        if (!pDevice)
        {
            if (FAILED(swapChain->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&pDevice))))
                return false;
            pDevice->GetImmediateContext(&pContext);
        }
        if (!pDevice || !pContext) return false;
        DXGI_SWAP_CHAIN_DESC sd;
        if (FAILED(swapChain->GetDesc(&sd)) || sd.BufferDesc.Width <= 1 || sd.BufferDesc.Height <= 1)
            return false;
        if (!EnsureRenderTarget(swapChain, sd.BufferDesc.Width, sd.BufferDesc.Height)) return false;
        if (!s_Init)
        {
            window = sd.OutputWindow;
            oWndProc = reinterpret_cast<WNDPROC>(SetWindowLongPtr(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WndProc)));
            UI::Init(window, pDevice, pContext);
            s_Init = true;
        }
        return true;
    }

    void ShutdownImGui()
    {
        if (s_Init)
        {
            if (window && oWndProc) SetWindowLongPtr(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(oWndProc));
            UI::Shutdown();
            s_Init = false;
        }
        if (mainRenderTargetView) { mainRenderTargetView->Release(); mainRenderTargetView = nullptr; }
        if (pContext) { pContext->Release(); pContext = nullptr; }
        if (pDevice) { pDevice->Release(); pDevice = nullptr; }
        s_LastW = 0;
        s_LastH = 0;
    }

    HRESULT __stdcall hkPresent(IDXGISwapChain* pSwapChain, UINT SyncInterval, UINT Flags)
    {
        DXGI_SWAP_CHAIN_DESC sd;
        bool hasDesc = SUCCEEDED(pSwapChain->GetDesc(&sd)) &&
            sd.BufferDesc.Width > 1 && sd.BufferDesc.Height > 1;

        if (s_Init && hasDesc && window && sd.OutputWindow != window)
            ShutdownImGui();

        if (!hasDesc || !InitDX11(pSwapChain))
            return oPresent(pSwapChain, SyncInterval, Flags);

        const float dispW = static_cast<float>(sd.BufferDesc.Width);
        const float dispH = static_cast<float>(sd.BufferDesc.Height);
        UI::NewFrame(dispW, dispH);
        UI::Draw(dispW, dispH);
        UI::Render(pContext, mainRenderTargetView);
        return oPresent(pSwapChain, SyncInterval, Flags);
    }

    DWORD WINAPI MainThread(LPVOID)
    {
        while (kiero::init(kiero::RenderType::D3D11) != kiero::Status::Success) Sleep(50);
        kiero::bind(8, reinterpret_cast<void**>(&oPresent), hkPresent);
        return TRUE;
    }
}

BOOL WINAPI DllMain(HMODULE hMod, DWORD dwReason, LPVOID)
{
    if (dwReason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(hMod);
        CreateThread(nullptr, 0, MainThread, hMod, 0, nullptr);
    }
    else if (dwReason == DLL_PROCESS_DETACH)
    {
        ShutdownImGui();
        kiero::shutdown();
    }
    return TRUE;
}
