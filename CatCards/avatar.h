#pragma once
#include "avatar_storage.h"
#include "profile_avatar_svg.h"
#include "png_header.h"
#include <commdlg.h>
#include <shlwapi.h>
#include <memory>
#include <string>

namespace avatar {
inline bool openPng(const wchar_t *path, IStream **input) {
    HRESULT result = SHCreateStreamOnFileEx(path, STGM_READ | STGM_SHARE_DENY_WRITE, FILE_ATTRIBUTE_NORMAL,
                                            FALSE, nullptr, input);
    STATSTG info{};
    if (SUCCEEDED(result))
        result = (*input)->Stat(&info, STATFLAG_NONAME);
    if (FAILED(result)) {
        diag::system(L"Открытие PNG", result);
        return false;
    }
    if (info.cbSize.QuadPart > 20u * 1024 * 1024) {
        diag::report(L"Размер PNG превышает 20 МБ.");
        return false;
    }
    PngHeader header{};
    ULONG count = 0;
    result = (*input)->Read(header.data(), static_cast<ULONG>(header.size()), &count);
    if (FAILED(result)) {
        diag::system(L"Чтение заголовка PNG", result);
        return false;
    }
    if (count != header.size() || !validPngHeader(header)) {
        diag::report(
            L"Неверный заголовок PNG или размеры вне диапазона от 1 до 8192 пикселей по каждой стороне.");
        return false;
    }
    result = (*input)->Seek(LARGE_INTEGER{}, STREAM_SEEK_SET, nullptr);
    if (FAILED(result)) {
        diag::system(L"Возврат к началу PNG", result);
        return false;
    }
    return true;
}

struct Assets {
    Microsoft::WRL::ComPtr<IStream> stream;
    std::unique_ptr<Gdiplus::Bitmap> logo;
    std::unique_ptr<Picture> custom;

    void load() {
        loadLogo(GetModuleHandleW(nullptr));
        custom = loadPicture();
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
        if (savePicture(next.get()))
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
        if (!svg && lstrcmpiW(ext, L"png")) {
            MessageBoxW(owner, L"Выбери PNG до 20 МБ или SVG до 512 КБ.", L"Аватар", MB_ICONWARNING);
            return;
        }
        {
            Gdiplus::Bitmap image(side, side, side * 4, PixelFormat32bppARGB, next->pixels);
            if (svg) {
                if (!profile_avatar_svg::Render(path, image))
                    return;
            } else {
                Microsoft::WRL::ComPtr<IStream> input;
                if (!openPng(path, input.GetAddressOf()))
                    return;
                Gdiplus::Bitmap source(input.Get());
                auto loaded = source.GetLastStatus();
                if (loaded != Gdiplus::Ok) {
                    diag::graphics(L"Декодирование PNG", loaded);
                    return;
                }
                const UINT w = source.GetWidth(), h = source.GetHeight();
                GUID type{};
                if (!w || !h || w > maxPngSide || h > maxPngSide || source.GetRawFormat(&type) != Gdiplus::Ok ||
                    !IsEqualGUID(type, Gdiplus::ImageFormatPNG)) {
                    MessageBoxW(owner, L"Выбери корректный PNG размером до 8192 × 8192.", L"Аватар",
                                MB_ICONWARNING);
                    return;
                }
                Gdiplus::Graphics canvas(&image);
                canvas.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                canvas.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
                const int crop = static_cast<int>(std::min(w, h));
                auto drawn =
                    canvas.DrawImage(&source, Gdiplus::Rect(0, 0, side, side), (static_cast<int>(w) - crop) / 2,
                                     (static_cast<int>(h) - crop) / 2, crop, crop, Gdiplus::UnitPixel);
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
