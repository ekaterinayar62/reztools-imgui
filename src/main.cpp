#include "menu.hpp"
#include "resources.h"

#include <windows.h>
#include <d3d11.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#include <array>
#include <cstddef>
#include <span>
#include <vector>

using Microsoft::WRL::ComPtr;

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace {

struct Renderer {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<IDXGISwapChain> swapChain;
    ComPtr<ID3D11RenderTargetView> target;
    UINT resizeWidth{}, resizeHeight{};

    bool MakeTarget() {
        ComPtr<ID3D11Texture2D> buffer;
        return SUCCEEDED(swapChain->GetBuffer(0, IID_PPV_ARGS(&buffer))) &&
            SUCCEEDED(device->CreateRenderTargetView(buffer.Get(), nullptr, &target));
    }

    bool Initialize(HWND window) {
        DXGI_SWAP_CHAIN_DESC desc{};
        desc.BufferCount = 2;
        desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.OutputWindow = window;
        desc.SampleDesc.Count = 1;
        desc.Windowed = TRUE;
        desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        for (const auto driver : {D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP}) {
            if (SUCCEEDED(D3D11CreateDeviceAndSwapChain(nullptr, driver, nullptr, 0, nullptr, 0,
                    D3D11_SDK_VERSION, &desc, &swapChain, &device, nullptr, &context))) {
                return MakeTarget();
            }
        }
        return false;
    }

    bool Resize() {
        if (!resizeWidth || !resizeHeight)
            return true;
        context->OMSetRenderTargets(0, nullptr, nullptr);
        target.Reset();
        const HRESULT resized = swapChain->ResizeBuffers(0, resizeWidth, resizeHeight, DXGI_FORMAT_UNKNOWN, 0);
        resizeWidth = resizeHeight = 0;
        return SUCCEEDED(resized) && MakeTarget();
    }
};

Renderer renderer;

void ToggleFullscreen(HWND window) {
    static WINDOWPLACEMENT placement{sizeof(WINDOWPLACEMENT)};
    constexpr DWORD windowed = WS_OVERLAPPEDWINDOW;
    if ((GetWindowLongPtrW(window, GWL_STYLE) & windowed) != 0) {
        MONITORINFO monitor{sizeof(MONITORINFO)};
        if (!GetWindowPlacement(window, &placement) ||
            !GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor))
            return;
        SetWindowLongPtrW(window, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        const RECT& rect = monitor.rcMonitor;
        SetWindowPos(window, HWND_TOP, rect.left, rect.top, rect.right - rect.left,
                     rect.bottom - rect.top, SWP_FRAMECHANGED);
    } else {
        SetWindowLongPtrW(window, GWL_STYLE, windowed | WS_VISIBLE);
        SetWindowPlacement(window, &placement);
        SetWindowPos(window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE |
                     SWP_NOZORDER | SWP_FRAMECHANGED);
    }
}

std::span<const std::byte> Resource(WORD id) {
    const auto instance = GetModuleHandleW(nullptr);
    const auto resource = FindResourceW(instance, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!resource)
        return {};
    auto* bytes = static_cast<const std::byte*>(LockResource(LoadResource(instance, resource)));
    return bytes ? std::span(bytes, SizeofResource(instance, resource)) : std::span<const std::byte>{};
}

ComPtr<ID3D11ShaderResourceView> LoadSpriteAtlas() {
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    const auto bytes = Resource(IDR_SPRITES);
    if (bytes.empty() ||
        FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<std::byte*>(bytes.data())),
                                            static_cast<DWORD>(bytes.size()))) ||
        FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
                                     nullptr, 0, WICBitmapPaletteTypeCustom))) return {};

    UINT width{}, height{};
    if (FAILED(converter->GetSize(&width, &height)) || width != 640 || height != 320) return {};
    const UINT stride = width * 4;
    std::vector<BYTE> pixels(stride * height);
    if (FAILED(converter->CopyPixels(nullptr, stride, static_cast<UINT>(pixels.size()), pixels.data()))) return {};

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA data{pixels.data(), stride, 0};
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> view;
    if (SUCCEEDED(renderer.device->CreateTexture2D(&desc, &data, &texture)))
        renderer.device->CreateShaderResourceView(texture.Get(), nullptr, &view);
    return view;
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(window, message, wParam, lParam))
        return 1;
    switch (message) {
    case WM_SIZE:
        if (wParam != SIZE_MINIMIZED) {
            renderer.resizeWidth = LOWORD(lParam);
            renderer.resizeHeight = HIWORD(lParam);
        }
        return 0;
    case WM_GETMINMAXINFO: {
        auto& limits = *reinterpret_cast<MINMAXINFO*>(lParam);
        limits.ptMinTrackSize = {660, 455};
        return 0;
    }
    case WM_DPICHANGED: {
        const auto& rect = *reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(window, nullptr, rect.left, rect.top, rect.right - rect.left,
                     rect.bottom - rect.top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_KEYDOWN:
        if (wParam == VK_F11 && (lParam & (1ll << 30)) == 0) {
            ToggleFullscreen(window);
            return 0;
        }
        break;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU)
            return 0;
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    ImGui_ImplWin32_EnableDpiAwareness();

    const WNDCLASSEXW windowClass{sizeof(WNDCLASSEXW), CS_OWNDC, WindowProc, 0, 0, instance,
                                  nullptr, LoadCursorW(nullptr, IDC_ARROW), nullptr, nullptr,
                                  L"RezToolsUI", nullptr};
    if (!RegisterClassExW(&windowClass))
        return 1;

    RECT workArea{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    const int width = (workArea.right - workArea.left) * 9 / 10;
    const int height = (workArea.bottom - workArea.top) * 9 / 10;
    const auto window = CreateWindowExW(0, windowClass.lpszClassName, L"RezTools",
        WS_OVERLAPPEDWINDOW, workArea.left + (workArea.right - workArea.left - width) / 2,
        workArea.top + (workArea.bottom - workArea.top - height) / 2, width, height,
        nullptr, nullptr, instance, nullptr);
    if (!window || !renderer.Initialize(window)) {
        MessageBoxW(window, L"Direct3D 11 could not be initialized.", L"RezTools", MB_ICONERROR);
        return 1;
    }

    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    static constexpr ImWchar textRanges[] = {0x0020, 0x00ff, 0x0400, 0x052f, 0x2010, 0x2026, 0x2192, 0x2192, 0x2212, 0x2212, 0};
    static constexpr ImWchar iconRanges[] = {0xf000, 0xf8ff, 0};
    const auto loadFont = [&](WORD resource, float pixels, const ImWchar* ranges) {
        auto bytes = Resource(resource);
        ImFontConfig config;
        config.FontDataOwnedByAtlas = false;
        config.OversampleH = 2;
        config.OversampleV = 2;
        return io.Fonts->AddFontFromMemoryTTF(const_cast<std::byte*>(bytes.data()),
            static_cast<int>(bytes.size()), pixels, &config, ranges);
    };
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const auto sprites = LoadSpriteAtlas();
    if (SUCCEEDED(com)) CoUninitialize();
    if (!sprites) {
        MessageBoxW(window, L"The embedded sprite atlas could not be loaded.", L"RezTools", MB_ICONERROR);
        ImGui::DestroyContext();
        DestroyWindow(window);
        return 1;
    }

    rez::Fonts fonts{};
    constexpr std::array<WORD, 4> fontResources{IDR_INTER, IDR_SEMIBOLD, IDR_DISPLAY, IDR_ICONS};
    constexpr std::array fontSizes{7.f, 8.f, 9.f, 10.f, 11.f, 12.f, 14.f, 16.f, 19.f, 24.f, 32.f};
    for (std::size_t style = 0; style < fonts.raster.size(); ++style) {
        for (std::size_t size = 0; size < fontSizes.size(); ++size)
            fonts.raster[style][size] = loadFont(fontResources[style], fontSizes[size], style == 3 ? iconRanges : textRanges);
    }
    fonts.regular = fonts.raster[0][6];
    fonts.semibold = fonts.raster[1][6];
    fonts.display = fonts.raster[2][6];
    fonts.icons = fonts.raster[3][6];
    fonts.sprites = reinterpret_cast<ImTextureID>(sprites.Get());
    io.FontDefault = fonts.regular;
    ImGui::StyleColorsLight();
    ImGui_ImplWin32_Init(window);
    ImGui_ImplDX11_Init(renderer.device.Get(), renderer.context.Get());

    ShowWindow(window, show);
    UpdateWindow(window);
    bool running = true;
    while (running) {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT)
                running = false;
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (!running || !renderer.Resize())
            break;
        if (IsIconic(window)) {
            WaitMessage();
            continue;
        }
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        rez::Draw(fonts);
        ImGui::Render();

        constexpr float clear[]{0.86f, 0.86f, 0.86f, 1.0f};
        renderer.context->OMSetRenderTargets(1, renderer.target.GetAddressOf(), nullptr);
        renderer.context->ClearRenderTargetView(renderer.target.Get(), clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        const auto result = renderer.swapChain->Present(1, 0);
        if (result == DXGI_STATUS_OCCLUDED)
            Sleep(16);
        else if (FAILED(result))
            break;
    }
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    if (IsWindow(window))
        DestroyWindow(window);
    UnregisterClassW(windowClass.lpszClassName, instance);
    return 0;
}

