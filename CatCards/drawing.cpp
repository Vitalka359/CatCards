#include "application.h"

Color Application::col(int v) { return Color(0xff000000u | v); }
void Application::box(RectF r, float radius, int fill, int border) {
    float d = std::min({radius * 2, r.Width, r.Height});
    GraphicsPath path;
    path.AddArc(r.X, r.Y, d, d, 180, 90);
    path.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
    path.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
    path.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
    path.CloseFigure();
    SolidBrush b(col(fill));
    diag::graphics(L"Заливка элемента", g->FillPath(&b, &path));
    if (border >= 0) {
        Pen pen(col(border), 1.3f);
        g->DrawPath(&pen, &path);
    }
}
void Application::dot(float x, float y, float r, int c) {
    SolidBrush brush(col(c));
    g->FillEllipse(&brush, x - r, y - r, r * 2, r * 2);
}
void Application::label(S s, RectF r, float size, int color, bool bold, bool mono, bool left, bool wrap) {
    StringFormat f;
    f.SetAlignment(left ? StringAlignmentNear : StringAlignmentCenter);
    f.SetLineAlignment(StringAlignmentCenter);
    if (!wrap)
        f.SetFormatFlags(StringFormatFlagsNoWrap);
    SolidBrush brush(col(color));
    FontFamily family(mono ? L"Consolas" : L"Segoe UI");
    auto fam = family.IsAvailable() ? &family : FontFamily::GenericSansSerif();
    for (; size >= 9; size -= 1) {
        Font font(fam, size, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
        RectF m;
        auto measured =
            g->MeasureString(s.c_str(), -1, &font, RectF(0, 0, wrap ? r.Width : 4000.f, 3000.f), &f, &m);
        if (measured != Ok) {
            diag::graphics(L"Измерение текста", measured);
            return;
        }
        if (size > 9 && (m.Width > r.Width || m.Height > r.Height))
            continue;
        diag::graphics(L"Вывод текста", g->DrawString(s.c_str(), -1, &font, r, &f, &brush));
        break;
    }
}
void Application::button(Button id, RectF r, S s, bool active, int status, float fs) {
    assert(id != Button::None && id < Button::Count && bounds(id).Width == 0 && "Duplicate button hit region");
    bounds(id) = r;
    bool hot = hover == id || pressed == id;
    int bg = active ? p.accent : hot ? p.tint : p.surface;
    int ink = active ? (state.theme >= 3 ? p.bg : 0xffffff) : hot ? p.accent : p.ink;
    int border = status >= 0 ? status : hot || active ? p.accent : p.line;
    if (id == Button::Save) {
        if (hover == id) {
            auto dim = [](int channel) { return (channel & 255) * 84 / 100; };
            bg = (dim(bg >> 16) << 16) | (dim(bg >> 8) << 8) | dim(bg);
            if (pressed == id)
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
        Bitmap frame(size, size, PixelFormat32bppARGB);
        {
            Graphics canvas(&frame);
            canvas.Clear(Color(0, 0, 0, 0));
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
Rect centered(float x, float y, float side) {
    int n = int(std::lround(side));
    return {int(std::lround(x - side / 2)), int(std::lround(y - side / 2)), n, n};
}
void Application::cat(float x, float y, float side) {
    pictures.render(*g, centered(x, y, side), logoTint(), false);
}
void Application::drawAvatar(float cx, float cy, float radius, Button id) {
    bounds(id) = {cx - radius, cy - radius, radius * 2, radius * 2};
    bool hot = hover == id || pressed == id;
    auto old = g->Save();
    float inner = radius - 2;
    GraphicsPath circle;
    circle.AddEllipse(cx - inner, cy - inner, inner * 2, inner * 2);
    SolidBrush fill(col(hot ? p.tint : p.surface));
    g->FillPath(&fill, &circle);
    g->SetClip(&circle);
    pictures.render(*g, centered(cx, cy, pictures.custom ? radius * 2 : radius * 1.72f), logoTint(), true);
    g->Restore(old);
    Pen rim(col(p.accent), hot ? 3.f : 2.35f);
    g->DrawEllipse(&rim, cx - radius + 1.5f, cy - radius + 1.5f, 2 * radius - 3, 2 * radius - 3);
}
void Application::gear(float x, float y) {
    bool active = hover == Button::Settings || pressed == Button::Settings;
    const int background = p.bg;
    const float radius = 42.f * 0.33f;
    dot(x, y, radius, active ? p.accent : p.sub);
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
        Graphics canvas(dc);
        auto status = canvas.GetLastStatus();
        if (status != Ok) {
            diag::graphics(L"Создание контекста рисования", status);
            return false;
        }
        auto previous = g;
        g = &canvas;
        if (settings)
            paintSettings();
        else
            draw();
        diag::graphics(L"Завершение отрисовки", canvas.GetLastStatus());
        g = previous;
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
