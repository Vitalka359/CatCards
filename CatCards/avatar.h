#pragma once
#include "profile_avatar_svg.h"
#include <commdlg.h>
#include <memory>
#include <string>

namespace avatar {
constexpr int side = 256;
constexpr wchar_t key[] = L"Software\\Vitalka359\\CatCards";
struct Picture {
    DWORD themed = 0;
    BYTE pixels[side * side * 4]{};
};
struct Assets {
    Microsoft::WRL::ComPtr<IStream> stream;
    std::unique_ptr<Gdiplus::Bitmap> logo;
    std::unique_ptr<Picture> custom;

    void load() {
        HMODULE module = GetModuleHandleW(nullptr);
        loadLogo(module);
        auto saved = std::make_unique<Picture>();
        DWORD size = sizeof(Picture);
        auto status =
            RegGetValueW(HKEY_CURRENT_USER, key, L"Avatar1", RRF_RT_REG_BINARY, nullptr, saved.get(), &size);
        if (status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND)
            return;
        if (status) {
            diag::system(L"Чтение аватара. Используется стандартное изображение.", status);
            return;
        }
        if (size != sizeof(Picture) || saved->themed > 1) {
            diag::report(L"Повреждена запись аватара. Используется стандартное изображение.");
            return;
        }
        custom = std::move(saved);
    }
    void loadLogo(HMODULE module) {
        auto resource = FindResourceW(module, MAKEINTRESOURCEW(102), RT_RCDATA);
        auto bytes = resource ? LockResource(LoadResource(module, resource)) : nullptr;
        if (!bytes) {
            diag::system(L"Загрузка встроенного логотипа");
            return;
        }
        ULONG size = SizeofResource(module, resource), written{};
        HRESULT hr = CreateStreamOnHGlobal(nullptr, TRUE, stream.GetAddressOf());
        if (SUCCEEDED(hr))
            hr = stream->Write(bytes, size, &written);
        if (SUCCEEDED(hr) && size != written)
            hr = STG_E_WRITEFAULT;
        if (SUCCEEDED(hr))
            hr = stream->Seek(LARGE_INTEGER{}, STREAM_SEEK_SET, nullptr);
        if (FAILED(hr)) {
            diag::system(L"Чтение встроенного логотипа", hr);
            return;
        }
        logo.reset(Gdiplus::Bitmap::FromStream(stream.Get()));
        auto status = logo ? logo->GetLastStatus() : Gdiplus::OutOfMemory;
        if (status != Gdiplus::Ok) {
            diag::graphics(L"Декодирование логотипа", status);
            logo.reset();
        }
    }
    void save(std::unique_ptr<Picture> next) {
        LONG status =
            next ? RegSetKeyValueW(HKEY_CURRENT_USER, key, L"Avatar1", REG_BINARY, next.get(), sizeof(Picture))
                 : RegDeleteKeyValueW(HKEY_CURRENT_USER, key, L"Avatar1");
        if (status && (next || status != ERROR_FILE_NOT_FOUND)) {
            diag::system(next ? L"Сохранение аватара" : L"Сброс аватара", status);
            return;
        }
        custom = std::move(next);
    }
    void render(Gdiplus::Graphics &canvas, const Gdiplus::Rect &dest, COLORREF tint, bool profile) const {
        auto old = canvas.Save();
        canvas.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        canvas.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        if (profile && custom) {
            Gdiplus::Bitmap image(side, side, side * 4, PixelFormat32bppARGB, custom->pixels);
            if (custom->themed)
                profile_avatar_svg::DrawTinted(canvas, image, dest, tint);
            else
                canvas.DrawImage(&image, dest, 0, 0, side, side, Gdiplus::UnitPixel);
        } else if (logo)
            profile_avatar_svg::DrawTinted(canvas, *logo, dest, tint);
        diag::graphics(L"Отрисовка аватара", canvas.GetLastStatus());
        canvas.Restore(old);
    }
    void change(HWND owner, bool reset) {
        if (reset) {
            save(nullptr);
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
        if (!GetOpenFileNameW(&dialog)) {
            if (auto error = CommDlgExtendedError())
                diag::report(L"Открытие диалога выбора аватара. Код CommDlgExtendedError: " +
                             std::to_wstring(error));
            return;
        }
        auto next = std::make_unique<Picture>();
        auto ext = path + dialog.nFileExtension;
        bool svg = lstrcmpiW(ext, L"svg") == 0;
        next->themed = svg;
        WIN32_FILE_ATTRIBUTE_DATA attr{};
        if (!GetFileAttributesExW(path, GetFileExInfoStandard, &attr)) {
            diag::system(L"Чтение атрибутов аватара");
            return;
        }
        if (attr.nFileSizeHigh || attr.nFileSizeLow > (svg ? 512u * 1024 : 20u * 1024 * 1024) ||
            (!svg && lstrcmpiW(ext, L"png"))) {
            MessageBoxW(owner, L"Выбери PNG до 20 МБ или SVG до 512 КБ.", L"Аватар", MB_ICONWARNING);
            return;
        }
        {
            Gdiplus::Bitmap image(side, side, side * 4, PixelFormat32bppARGB, next->pixels);
            if (svg) {
                if (!profile_avatar_svg::Render(path, image))
                    return;
            } else {
                Gdiplus::Bitmap source(path);
                auto loaded = source.GetLastStatus();
                if (loaded != Gdiplus::Ok) {
                    diag::graphics(L"Декодирование PNG", loaded);
                    return;
                }
                int w = source.GetWidth(), h = source.GetHeight();
                GUID type{};
                if (w <= 0 || h <= 0 || w > 8192 || h > 8192 || source.GetRawFormat(&type) != Gdiplus::Ok ||
                    !IsEqualGUID(type, Gdiplus::ImageFormatPNG)) {
                    MessageBoxW(owner, L"Выбери корректный PNG размером до 8192 × 8192.", L"Аватар",
                                MB_ICONWARNING);
                    return;
                }
                Gdiplus::Graphics canvas(&image);
                canvas.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                canvas.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
                int crop = std::min(w, h);
                auto drawn = canvas.DrawImage(&source, Gdiplus::Rect(0, 0, side, side), (w - crop) / 2,
                                              (h - crop) / 2, crop, crop, Gdiplus::UnitPixel);
                if (drawn != Gdiplus::Ok) {
                    diag::graphics(L"Масштабирование PNG", drawn);
                    return;
                }
            }
        }
        save(std::move(next));
    }
};
} // namespace avatar
