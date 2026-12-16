#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <d3d11.h>
// The app targets older Windows releases; only this header needs the RS2
// interface declarations. Runtime detection keeps SVG optional.
#pragma push_macro("NTDDI_VERSION")
#undef NTDDI_VERSION
#define NTDDI_VERSION NTDDI_WIN10_RS2
#include <d2d1_3.h>
#pragma pop_macro("NTDDI_VERSION")
#include <wrl/client.h>
#include <cstddef>
#include <vector>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "ole32.lib")

namespace profile_avatar_svg {
// Store a bounded, static alpha mask. Recoloring later never reparses SVG.
inline bool Render(const wchar_t *path, Gdiplus::Bitmap &image) {
    using Microsoft::WRL::ComPtr;
    constexpr DWORD maxBytes = 512 * 1024;
    std::vector<BYTE> bytes(maxBytes + 1);
    const HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    DWORD read{};
    const BOOL loaded = ReadFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr);
    CloseHandle(file);
    if (!loaded || read == 0 || read > maxBytes)
        return false;

    ComPtr<IStream> stream;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, stream.GetAddressOf())))
        return false;
    ULONG written{};
    if (FAILED(stream->Write(bytes.data(), read, &written)) || written != read ||
        FAILED(stream->Seek(LARGE_INTEGER{}, STREAM_SEEK_SET, nullptr)))
        return false;

    // Direct2D SVG is optional on older installations. Resolve its entry
    // point at import time so the rest of the client can still start.
    struct Module {
        HMODULE handle = LoadLibraryExW(L"d2d1.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        ~Module() {
            if (handle)
                FreeLibrary(handle);
        }
    } d2d;
    using CreateDevice = HRESULT(WINAPI *)(IDXGIDevice *, const D2D1_CREATION_PROPERTIES *, ID2D1Device **);
    const auto create =
        d2d.handle ? reinterpret_cast<CreateDevice>(GetProcAddress(d2d.handle, "D2D1CreateDevice")) : nullptr;
    if (!create)
        return false;

    ComPtr<ID3D11Device> d3d;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                 nullptr, 0, D3D11_SDK_VERSION, d3d.GetAddressOf(), nullptr, nullptr)))
        return false;
    ComPtr<IDXGIDevice> dxgi;
    ComPtr<ID2D1Device> device;
    ComPtr<ID2D1DeviceContext> context;
    ComPtr<ID2D1DeviceContext5> svgContext;
    if (FAILED(d3d.As(&dxgi)) || FAILED(create(dxgi.Get(), nullptr, device.GetAddressOf())) ||
        FAILED(device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, context.GetAddressOf())) ||
        FAILED(context.As(&svgContext)))
        return false;

    constexpr UINT side = 256;
    ComPtr<ID2D1SvgDocument> svg;
    if (FAILED(svgContext->CreateSvgDocument(stream.Get(), D2D1_SIZE_F{float(side), float(side)},
                                             svg.GetAddressOf())))
        return false;

    // Common SVGs without a viewBox use width/height as their intrinsic size.
    ComPtr<ID2D1SvgElement> root;
    svg->GetRoot(root.GetAddressOf());
    if (!root)
        return false;
    if (!root->IsAttributeSpecified(L"viewBox", nullptr)) {
        D2D1_SVG_LENGTH width{}, height{};
        if (SUCCEEDED(
                root->GetAttributeValue(L"width", D2D1_SVG_ATTRIBUTE_POD_TYPE_LENGTH, &width, sizeof(width))) &&
            SUCCEEDED(root->GetAttributeValue(L"height", D2D1_SVG_ATTRIBUTE_POD_TYPE_LENGTH, &height,
                                              sizeof(height))) &&
            width.units == D2D1_SVG_LENGTH_UNITS_NUMBER && height.units == D2D1_SVG_LENGTH_UNITS_NUMBER &&
            width.value > 0 && height.value > 0) {
            const D2D1_SVG_VIEWBOX viewBox{0, 0, width.value, height.value};
            if (FAILED(root->SetAttributeValue(L"viewBox", D2D1_SVG_ATTRIBUTE_POD_TYPE_VIEWBOX, &viewBox,
                                               sizeof(viewBox))))
                return false;
        }
    }

    const D2D1_SVG_LENGTH viewport{float(side), D2D1_SVG_LENGTH_UNITS_NUMBER};
    if (FAILED(root->SetAttributeValue(L"width", D2D1_SVG_ATTRIBUTE_POD_TYPE_LENGTH, &viewport,
                                       sizeof(viewport))) ||
        FAILED(root->SetAttributeValue(L"height", D2D1_SVG_ATTRIBUTE_POD_TYPE_LENGTH, &viewport,
                                       sizeof(viewport))))
        return false;

    D2D1_BITMAP_PROPERTIES1 properties{};
    properties.pixelFormat = {DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED};
    properties.dpiX = properties.dpiY = 96;
    properties.bitmapOptions = D2D1_BITMAP_OPTIONS_TARGET;
    const D2D1_SIZE_U size{side, side};
    ComPtr<ID2D1Bitmap1> target, readback;
    if (FAILED(context->CreateBitmap(size, nullptr, 0, &properties, target.GetAddressOf())))
        return false;
    context->SetTarget(target.Get());
    context->SetDpi(96, 96);
    context->BeginDraw();
    const D2D1_COLOR_F transparent{};
    context->Clear(&transparent);
    svgContext->DrawSvgDocument(svg.Get());
    const HRESULT rendered = context->EndDraw();
    context->SetTarget(nullptr);
    if (FAILED(rendered))
        return false;

    properties.bitmapOptions = D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW;
    if (FAILED(context->CreateBitmap(size, nullptr, 0, &properties, readback.GetAddressOf())) ||
        FAILED(readback->CopyFromBitmap(nullptr, target.Get(), nullptr)))
        return false;
    D2D1_MAPPED_RECT pixels{};
    if (FAILED(readback->Map(D2D1_MAP_OPTIONS_READ, &pixels)))
        return false;
    Gdiplus::Rect rect(0, 0, side, side);
    Gdiplus::BitmapData mask{};
    bool visible = false;
    if (image.LockBits(&rect, Gdiplus::ImageLockModeWrite, PixelFormat32bppARGB, &mask) == Gdiplus::Ok) {
        for (UINT y = 0; y < side; ++y) {
            const BYTE *src = pixels.bits + y * pixels.pitch;
            auto *dest = static_cast<BYTE *>(mask.Scan0) + static_cast<std::ptrdiff_t>(y) * mask.Stride;
            for (UINT x = 0; x < side; ++x) {
                dest[4 * x] = dest[4 * x + 1] = dest[4 * x + 2] = 255;
                dest[4 * x + 3] = src[4 * x + 3];
                visible |= src[4 * x + 3] != 0;
            }
        }
        image.UnlockBits(&mask);
    }
    readback->Unmap();
    return visible;
}

inline void DrawTinted(Gdiplus::Graphics &graphics, Gdiplus::Image &source, const Gdiplus::Rect &dest,
                       COLORREF tint) {
    Gdiplus::ColorMatrix colors{};
    colors.m[3][3] = colors.m[4][4] = 1.0f;
    colors.m[4][0] = GetRValue(tint) / 255.0f;
    colors.m[4][1] = GetGValue(tint) / 255.0f;
    colors.m[4][2] = GetBValue(tint) / 255.0f;
    Gdiplus::ImageAttributes attributes;
    attributes.SetColorMatrix(&colors);
    graphics.DrawImage(&source, dest, 0, 0, static_cast<INT>(source.GetWidth()),
                       static_cast<INT>(source.GetHeight()), Gdiplus::UnitPixel, &attributes);
}
} // namespace profile_avatar_svg
