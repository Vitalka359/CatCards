#include "application.h"

Gdiplus::Color Application::col(int v) { return Gdiplus::Color(0xff000000u | v); }
void Application::box(Gdiplus::RectF r, float radius, int fill, int border) {
    float d = std::min({radius * 2, r.Width, r.Height});
    Gdiplus::GraphicsPath path;
    path.AddArc(r.X, r.Y, d, d, 180, 90);
    path.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
    path.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
    path.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
    path.CloseFigure();
    Gdiplus::SolidBrush b(col(fill));
    diag::graphics(L"Заливка элемента", graphics->FillPath(&b, &path));
    if (border >= 0) {
        Gdiplus::Pen pen(col(border), 1.3f);
        graphics->DrawPath(&pen, &path);
    }
}
void Application::dot(float x, float y, float r, int c) {
    Gdiplus::SolidBrush brush(col(c));
    graphics->FillEllipse(&brush, x - r, y - r, r * 2, r * 2);
}
void Application::label(std::wstring s, Gdiplus::RectF r, float size, int color, bool bold, bool mono,
                        bool left, bool wrap) {
    Gdiplus::StringFormat f;
    f.SetAlignment(left ? Gdiplus::StringAlignmentNear : Gdiplus::StringAlignmentCenter);
    f.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    if (!wrap)
        f.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    Gdiplus::SolidBrush brush(col(color));
    Gdiplus::FontFamily family(mono ? L"Consolas" : L"Segoe UI");
    auto fam = family.IsAvailable() ? &family : Gdiplus::FontFamily::GenericSansSerif();
    for (; size >= 9; size -= 1) {
        Gdiplus::Font font(fam, size, bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular,
                           Gdiplus::UnitPixel);
        Gdiplus::RectF m;
        auto measured = graphics->MeasureString(s.c_str(), -1, &font,
                                                Gdiplus::RectF(0, 0, wrap ? r.Width : 4000.f, 3000.f), &f, &m);
        if (measured != Gdiplus::Ok) {
            diag::graphics(L"Измерение текста", measured);
            return;
        }
        if (size > 9 && (m.Width > r.Width || m.Height > r.Height))
            continue;
        diag::graphics(L"Вывод текста", graphics->DrawString(s.c_str(), -1, &font, r, &f, &brush));
        break;
    }
}
void Application::button(Button id, Gdiplus::RectF r, std::wstring s, bool active, int status, float fs) {
    assert(id != Button::None && id < Button::Count && bounds(id).Width == 0 && "Duplicate button hit region");
    bounds(id) = r;
    bool highlighted = hoveredButton == id || pressedButton == id;
    int bg = active ? palette.accent : highlighted ? palette.tint : palette.surface;
    int ink = active ? (state.theme >= 3 ? palette.bg : 0xffffff) : highlighted ? palette.accent : palette.ink;
    int border = status >= 0 ? status : highlighted || active ? palette.accent : palette.line;
    if (id == Button::Save) {
        if (hoveredButton == id) {
            auto dim = [](int channel) { return (channel & 255) * 84 / 100; };
            bg = (dim(bg >> 16) << 16) | (dim(bg >> 8) << 8) | dim(bg);
            if (pressedButton == id)
                r.Y += 2.f; // Keep the hit region fixed while moving the face and label.
        }
        border = -1;
    }
    box(r, 14, bg, border);
    if (!s.empty())
        label(s, r, fs, status >= 0 ? status : ink, true);
}
COLORREF Application::colorRef(int rgb) { return RGB((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255); }
COLORREF Application::logoTint() { return colorRef(palettes[state.theme].accent); }
HICON Application::appIcon(int size) {
    size = std::clamp(size, 1, 256);
    HICON &icon = icons.handles[state.theme][size];
    if (!icon && pictures.logo) {
        Gdiplus::Bitmap frame(size, size, PixelFormat32bppARGB);
        {
            Gdiplus::Graphics canvas(&frame);
            canvas.Clear(Gdiplus::Color(0, 0, 0, 0));
            pictures.render(canvas, {0, 0, size, size}, logoTint(), false);
        }
        diag::graphics(L"Создание значка окна", frame.GetHICON(&icon));
    }
    if (!icon)
        icon = static_cast<HICON>(
            LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), IMAGE_ICON, size, size, 0));
    if (!icon)
        diag::system(L"Загрузка значка приложения");
    return icon;
}
void Application::windowIcons(HWND h) {
    UINT dpi = GetDpiForWindow(h);
    SendMessageW(h, WM_SETICON, ICON_BIG, (LPARAM)appIcon(GetSystemMetricsForDpi(SM_CXICON, dpi)));
    SendMessageW(h, WM_SETICON, ICON_SMALL, (LPARAM)appIcon(GetSystemMetricsForDpi(SM_CXSMICON, dpi)));
}
Gdiplus::Rect centered(float x, float y, float side) {
    int n = int(std::lround(side));
    return {int(std::lround(x - side / 2)), int(std::lround(y - side / 2)), n, n};
}
void Application::cat(float x, float y, float side) {
    pictures.render(*graphics, centered(x, y, side), logoTint(), false);
}
void Application::drawAvatar(float cx, float cy, float radius, Button id) {
    bounds(id) = {cx - radius, cy - radius, radius * 2, radius * 2};
    bool highlighted = hoveredButton == id || pressedButton == id;
    auto old = graphics->Save();
    float inner = radius - 2;
    Gdiplus::GraphicsPath circle;
    circle.AddEllipse(cx - inner, cy - inner, inner * 2, inner * 2);
    Gdiplus::SolidBrush fill(col(highlighted ? palette.tint : palette.surface));
    graphics->FillPath(&fill, &circle);
    graphics->SetClip(&circle);
    pictures.render(*graphics, centered(cx, cy, pictures.custom ? radius * 2 : radius * 1.72f), logoTint(),
                    true);
    graphics->Restore(old);
    Gdiplus::Pen rim(col(palette.accent), highlighted ? 3.f : 2.35f);
    graphics->DrawEllipse(&rim, cx - radius + 1.5f, cy - radius + 1.5f, 2 * radius - 3, 2 * radius - 3);
}
void Application::gear(float x, float y) {
    bool active = hoveredButton == Button::Settings || pressedButton == Button::Settings;
    const int background = palette.bg;
    const float radius = 42.f * 0.33f;
    dot(x, y, radius, active ? palette.accent : palette.sub);
    for (int i = 0; i < 6; i++) {
        float angle = i * 1.04719755f;
        dot(x + cosf(angle) * radius * 0.96f, y + sinf(angle) * radius * 0.96f, radius * 0.32f, background);
    }
    dot(x, y, radius * 0.38f, background);
}

namespace {
struct PaintScope {
    HWND window;
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(window, &ps);
    ~PaintScope() { EndPaint(window, &ps); }
};
struct BackBuffer {
    HDC dc{};
    HBITMAP bitmap{};
    HGDIOBJ original{};
    bool create(HDC target, int w, int h) {
        dc = CreateCompatibleDC(target);
        if (!dc)
            return false;
        bitmap = CreateCompatibleBitmap(target, w, h);
        if (!bitmap)
            return false;
        original = SelectObject(dc, bitmap);
        return original != nullptr && original != HGDI_ERROR;
    }
    ~BackBuffer() {
        if (original && original != HGDI_ERROR)
            SelectObject(dc, original);
        if (bitmap)
            DeleteObject(bitmap);
        if (dc)
            DeleteDC(dc);
    }
};
} // namespace
void Application::drawFrame(HWND h, bool settings) {
    PaintScope paint{h};
    if (!paint.dc) {
        diag::system(L"Начало отрисовки");
        return;
    }
    RECT r{};
    if (!GetClientRect(h, &r)) {
        diag::system(L"Размер области рисования");
        return;
    }
    if (!r.right || !r.bottom)
        return;
    auto render = [&](HDC dc) {
        Gdiplus::Graphics canvas(dc);
        auto status = canvas.GetLastStatus();
        if (status != Gdiplus::Ok) {
            diag::graphics(L"Создание контекста рисования", status);
            return false;
        }
        auto previous = graphics;
        graphics = &canvas;
        if (settings)
            paintSettings();
        else
            draw();
        diag::graphics(L"Завершение отрисовки", canvas.GetLastStatus());
        graphics = previous;
        return true;
    };
    BackBuffer buffer;
    if (!buffer.create(paint.dc, r.right, r.bottom))
        diag::system(L"Создание графического буфера. Используется прямой вывод.");
    else if (render(buffer.dc)) {
        if (BitBlt(paint.dc, 0, 0, r.right, r.bottom, buffer.dc, 0, 0, SRCCOPY))
            return;
        diag::system(L"Копирование кадра. Используется прямой вывод.");
    }
    render(paint.dc);
}
