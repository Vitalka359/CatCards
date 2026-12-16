#pragma once
#include "profile_avatar_svg.h"
#include <commdlg.h>
#include <memory>
#include <string>

namespace avatar {
using namespace Gdiplus;
constexpr int side = 256;
constexpr wchar_t key[] = L"Software\\Vitalka359\\CatCards";
struct Picture {
    DWORD themed = 0;
    BYTE pixels[side * side * 4]{};
};
struct Assets {
    Microsoft::WRL::ComPtr<IStream> stream;
    std::unique_ptr<Bitmap> logo;
    std::unique_ptr<Picture> custom;

    void load() {
        HMODULE module = GetModuleHandleW(nullptr);
        auto resource = FindResourceW(module, MAKEINTRESOURCEW(102), RT_RCDATA);
        auto bytes = resource ? LockResource(LoadResource(module, resource)) : nullptr;
        if (bytes && SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, stream.GetAddressOf()))) {
            ULONG size = SizeofResource(module, resource), written{};
            if (SUCCEEDED(stream->Write(bytes, size, &written)) && written == size &&
                SUCCEEDED(stream->Seek(LARGE_INTEGER{}, STREAM_SEEK_SET, nullptr))) {
                logo.reset(Bitmap::FromStream(stream.Get()));
                if (logo && logo->GetLastStatus() != Ok)
                    logo.reset();
            }
        }
        auto saved = std::make_unique<Picture>();
        DWORD size = sizeof(Picture);
        if (RegGetValueW(HKEY_CURRENT_USER, key, L"Avatar1", RRF_RT_REG_BINARY, nullptr, saved.get(), &size) ==
                ERROR_SUCCESS &&
            size == sizeof(Picture) && saved->themed <= 1)
            custom = std::move(saved);
    }
    bool save(std::unique_ptr<Picture> next) {
        HKEY k{};
        if (RegCreateKeyExW(HKEY_CURRENT_USER, key, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr))
            return false;
        LONG status = next ? RegSetValueExW(k, L"Avatar1", 0, REG_BINARY,
                                            reinterpret_cast<const BYTE *>(next.get()), sizeof(Picture))
                           : RegDeleteValueW(k, L"Avatar1");
        RegCloseKey(k);
        if (status != ERROR_SUCCESS && (next || status != ERROR_FILE_NOT_FOUND))
            return false;
        custom = std::move(next);
        return true;
    }
    void render(Graphics &canvas, const Rect &dest, COLORREF tint, bool profile) const {
        auto old = canvas.Save();
        canvas.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        canvas.SetPixelOffsetMode(PixelOffsetModeHalf);
        if (profile && custom) {
            Bitmap image(side, side, side * 4, PixelFormat32bppARGB, custom->pixels);
            if (custom->themed)
                profile_avatar_svg::DrawTinted(canvas, image, dest, tint);
            else
                canvas.DrawImage(&image, dest, 0, 0, side, side, UnitPixel);
        } else if (logo)
            profile_avatar_svg::DrawTinted(canvas, *logo, dest, tint);
        canvas.Restore(old);
    }
    void change(HWND owner, bool reset) {
        if (reset) {
            if (!save(nullptr))
                MessageBoxW(owner, L"Не удалось сбросить аватар.", L"Профиль", MB_ICONWARNING);
            return;
        }
        wchar_t path[32768]{};
        OPENFILENAMEW dialog{sizeof(dialog)};
        dialog.hwndOwner = owner;
        dialog.lpstrFilter = L"Изображения PNG и SVG\0*.png;*.svg\0PNG\0*.png\0SVG\0*.svg\0";
        dialog.lpstrTitle = L"Выбери аватар";
        dialog.lpstrFile = path;
        dialog.nMaxFile = 32768;
        dialog.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
        if (!GetOpenFileNameW(&dialog))
            return;
        auto next = std::make_unique<Picture>();
        auto ext = path + dialog.nFileExtension;
        bool svg = lstrcmpiW(ext, L"svg") == 0;
        next->themed = svg;
        WIN32_FILE_ATTRIBUTE_DATA attr{};
        if (!GetFileAttributesExW(path, GetFileExInfoStandard, &attr) || attr.nFileSizeHigh ||
            attr.nFileSizeLow > (svg ? 512u * 1024 : 20u * 1024 * 1024) || (!svg && lstrcmpiW(ext, L"png"))) {
            MessageBoxW(owner, L"Выбери PNG до 20 МБ или SVG до 512 КБ.", L"Аватар", MB_ICONWARNING);
            return;
        }
        {
            Bitmap image(side, side, side * 4, PixelFormat32bppARGB, next->pixels);
            if (svg) {
                if (!profile_avatar_svg::Render(path, image)) {
                    MessageBoxW(owner, L"Не удалось прочитать SVG. Подойдёт статичный SVG с контурами или PNG.",
                                L"Аватар", MB_ICONWARNING);
                    return;
                }
            } else {
                Bitmap source(path);
                int w = source.GetWidth(), h = source.GetHeight();
                GUID type{};
                if (w <= 0 || h <= 0 || w > 8192 || h > 8192 || source.GetRawFormat(&type) != Ok ||
                    !IsEqualGUID(type, ImageFormatPNG)) {
                    MessageBoxW(owner, L"Выбери корректный PNG размером до 8192 × 8192.", L"Аватар",
                                MB_ICONWARNING);
                    return;
                }
                Graphics canvas(&image);
                canvas.SetInterpolationMode(InterpolationModeHighQualityBicubic);
                canvas.SetPixelOffsetMode(PixelOffsetModeHalf);
                int crop = std::min(w, h);
                if (canvas.DrawImage(&source, Rect(0, 0, side, side), (w - crop) / 2, (h - crop) / 2, crop,
                                     crop, UnitPixel) != Ok) {
                    MessageBoxW(owner, L"Не удалось загрузить PNG.", L"Аватар", MB_ICONWARNING);
                    return;
                }
            }
        }
        if (!save(std::move(next)))
            MessageBoxW(owner, L"Не удалось сохранить аватар.", L"Аватар", MB_ICONWARNING);
    }
};
} // namespace avatar
