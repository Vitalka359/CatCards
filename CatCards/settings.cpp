#include "application.h"

// All coordinates below are logical pixels.
namespace {
constexpr int minimum = 80, maximum = 250, step = 5;
constexpr float width = 420, height = 302;
int scaleAt(float x) {
    float ratio = std::clamp((x - 54) / 312.f, 0.f, 1.f);
    return minimum + step * int(std::lround(ratio * ((maximum - minimum) / step)));
}
Gdiplus::RectF card(int i) { return {18.f + i * 132.f, 82, 124, 50}; }
Gdiplus::RectF track() { return {44, 193, 332, 32}; }
Gdiplus::RectF reset() { return {18, 241, 384, 42}; }
constexpr std::array themeButtons{Setting::Base, Setting::Beige, Setting::Pink};
Setting target(float x, float y) {
    for (int i = 0; i < 3; i++)
        if (card(i).Contains(x, y))
            return themeButtons[i];
    if (track().Contains(x, y))
        return Setting::Scale;
    return reset().Contains(x, y) ? Setting::Reset : Setting::None;
}
} // namespace
int Application::currentZoom() {
    return state.zoom ? state.zoom : std::clamp(MulDiv(GetDpiForWindow(win), 100, 96), minimum, maximum);
}
void Application::preview(Gdiplus::RectF r, float radius, int light, int dark, int border, bool selected) {
    float x = r.X + 1, y = r.Y + 1, w = r.Width - 2, h = r.Height - 2, d = std::min(radius * 2, h);
    Gdiplus::GraphicsPath shape;
    shape.AddArc(x, y, d, d, 180, 90);
    shape.AddArc(x + w - d, y, d, d, 270, 90);
    shape.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    shape.AddArc(x, y + h - d, d, d, 90, 90);
    shape.CloseFigure();
    auto old = graphics->Save();
    graphics->SetClip(&shape);
    Gdiplus::SolidBrush base(col(light)), second(col(dark));
    graphics->FillPath(&base, &shape);
    Gdiplus::PointF triangle[] = {{x + w, y}, {x + w, y + h}, {x, y + h}};
    graphics->FillPolygon(&second, triangle, 3);
    graphics->Restore(old);
    Gdiplus::Pen rim(col(border), selected ? 2.f : 1.f);
    graphics->DrawPath(&rim, &shape);
}
void Application::paintSettings() {
    graphics->Clear(col(palette.bg));
    graphics->ScaleTransform(popupScale, popupScale);
    graphics->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics->SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    box({1, 1, width - 2, height - 2}, 12, palette.bg, palette.line);
    label(L"Настройки", {20, 14, 380, 32}, 21, palette.ink, true, false, true);
    label(L"Тема", {20, 55, 380, 24}, 15, palette.sub, false, false, true);
    constexpr int swatches[][4] = {{0xF4F2FD, 0xA995E1, 0x8A76FA, 0x5C43D6},
                                   {0xF1E9E3, 0xBEA18E, 0xCEAD96, 0x9C7A62},
                                   {0xFFE7F0, 0xE88BB4, 0xFF3D95, 0xE20868}};
    for (int i = 0; i < 3; i++) {
        auto r = card(i);
        auto colors = swatches[i];
        bool selected = state.theme % 3 == i;
        int border = selected || hoveredSetting == themeButtons[i] ? palette.accent : palette.line;
        preview(r, 8, colors[0], colors[1], border, selected);
        preview({r.X + 9, r.Y + 15, 18, 18}, 9, colors[2], colors[3], border, selected);
        label(palettes[i].name, {r.X + 33, r.Y, 87, 50}, 15, palettes[i].ink, selected, false, true);
    }
    label(state.zoom || draggingScale ? L"Масштаб интерфейса · вручную" : L"Масштаб интерфейса · системный",
          {20, 153, 310, 27}, 15, palette.sub, false, false, true);
    label(std::to_wstring(pendingScale) + L"%", {340, 153, 64, 27}, 16, palette.ink, true);
    label(L"A", {18, 190, 32, 36}, 15, palette.sub);
    label(L"A", {369, 184, 36, 44}, 23, palette.sub, true);
    float x = 54 + 312.f * (pendingScale - minimum) / (maximum - minimum);
    box({54, 206, 312, 6}, 3, palette.line);
    if (x > 54)
        box({54, 206, x - 54, 6}, 3, palette.accent);
    dot(x, 209, draggingScale || hoveredSetting == Setting::Scale ? 8.f : 7.f, palette.accent);
    box(reset(), 8, hoveredSetting == Setting::Reset ? palette.tint : palette.surface,
        hoveredSetting == Setting::Reset ? palette.accent : palette.line);
    label(L"Вернуть вид по умолчанию", reset(), 15, palette.ink);
}
bool Application::positionSettings() {
    MONITORINFO mi{sizeof(mi)};
    if (!GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &mi)) {
        diag::system(L"Положение монитора");
        return false;
    }
    auto a = mi.rcWork;
    if (a.right - a.left <= 16 || a.bottom - a.top <= 16) {
        diag::report(L"Рабочая область недоступна для окна настроек.");
        return false;
    }
    popupScale =
        std::min({currentZoom() / 100.f, (a.right - a.left - 16) / width, (a.bottom - a.top - 16) / height});
    int w = int(std::lround(width * popupScale)), h = int(std::lround(height * popupScale));
    auto r = bounds(Button::Settings);
    POINT pt{LONG(r.GetRight() * scale), LONG(r.GetBottom() * scale)};
    if (!ClientToScreen(win, &pt)) {
        diag::system(L"Координаты настроек");
        return false;
    }
    int x = std::clamp<int>(pt.x - w, a.left + 8, a.right - w - 8);
    int y = pt.y + int(6 * popupScale);
    if (y + h > a.bottom - 8)
        y = pt.y - int(r.Height * scale + 6 * popupScale) - h;
    y = std::clamp<int>(y, a.top + 8, a.bottom - h - 8);
    if (!SetWindowPos(popup, HWND_TOP, x, y, w, h, SWP_NOACTIVATE | SWP_NOOWNERZORDER)) {
        diag::system(L"Размещение настроек");
        return false;
    }
    int d = int(24 * popupScale);
    HRGN region = CreateRoundRectRgn(0, 0, w + 1, h + 1, d, d);
    if (!region || !SetWindowRgn(popup, region, TRUE)) {
        diag::system(L"Скругление окна настроек");
        if (region)
            DeleteObject(region);
    }
    return true;
}
void Application::applySettings() {
    windowIcons(win);
    pendingScale = currentZoom();
    store.save(state);
    layout();
    RedrawWindow(win, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    if (!positionSettings()) {
        DestroyWindow(popup);
        return;
    }
    InvalidateRect(popup, nullptr, FALSE);
}
LRESULT Application::settingsProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        drawFrame(h, true);
        return 0;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP: {
        float x = short(LOWORD(lp)) / popupScale, y = short(HIWORD(lp)) / popupScale;
        auto item = target(x, y);
        if (msg == WM_MOUSEMOVE) {
            TRACKMOUSEEVENT trackLeave{sizeof(trackLeave), TME_LEAVE, h, 0};
            TrackMouseEvent(&trackLeave);
            SetCursor(LoadCursorW(nullptr, draggingScale || item == Setting::Scale ? IDC_SIZEWE
                                           : item != Setting::None                 ? IDC_HAND
                                                                                   : IDC_ARROW));
            if (hoveredSetting == item && !draggingScale)
                return 0;
            hoveredSetting = item;
        }
        if (msg == WM_LBUTTONDOWN) {
            const auto theme = std::find(themeButtons.begin(), themeButtons.end(), item);
            if (theme != themeButtons.end()) {
                const int index = static_cast<int>(theme - themeButtons.begin());
                state.theme = state.theme == index ? index + static_cast<int>(themeButtons.size()) : index;
                applySettings();
                return 0;
            }
            if (item == Setting::Reset) {
                state.zoom = state.theme = 0;
                applySettings();
                return 0;
            }
            if (item == Setting::Scale) {
                draggingScale = true;
                SetCapture(h);
                if (GetCapture() != h) {
                    draggingScale = false;
                    diag::system(L"Захват мыши для ползунка");
                    return 0;
                }
            }
        }
        if (draggingScale) {
            pendingScale = scaleAt(x);
            if (msg == WM_LBUTTONUP) {
                draggingScale = false;
                ReleaseCapture();
                state.zoom = pendingScale;
                applySettings();
            }
        }
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (draggingScale) {
            draggingScale = false;
            pendingScale = currentZoom();
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    case WM_MOUSELEAVE:
        hoveredSetting = Setting::None;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE)
            DestroyWindow(h);
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && popup == h)
            DestroyWindow(h);
        return 0;
    case WM_NCDESTROY:
        popup = nullptr;
        draggingScale = false;
        hoveredSetting = Setting::None;
        InvalidateRect(win, nullptr, FALSE);
        break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
void Application::showSettings() {
    if (popup) {
        DestroyWindow(popup);
        return;
    }
    pendingScale = currentZoom();
    popup = CreateWindowExW(WS_EX_TOOLWINDOW, L"CatCardsSettings", L"Настройки", WS_POPUP, 0, 0, 0, 0, win,
                            nullptr, GetModuleHandleW(nullptr), this);
    if (!popup) {
        diag::system(L"Открытие окна настроек");
        return;
    }
    if (!positionSettings()) {
        DestroyWindow(popup);
        return;
    }
    ShowWindow(popup, SW_SHOW);
    SetFocus(popup);
}
