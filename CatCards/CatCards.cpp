#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>

#include "game.h"
#include <cmath>
#include <cassert>
// Some Windows SDK versions use unqualified min and max in GDI+ headers.
namespace Gdiplus {
using std::max;
using std::min;
} // namespace Gdiplus
#include <gdiplus.h>
#include "avatar.h"
#include <string>
using namespace Gdiplus;
using S = std::wstring;
using std::to_wstring;
struct Palette {
    const wchar_t *name;
    int bg, surface, ink, sub, accent, tint, line, good, bad;
};
constexpr Palette palettes[] = {
    {L"Базовая", 0xEFF2FB, 0xffffff, 0x202946, 0x586487, 0x5157CA, 0xE7E9FF, 0xD7DDF2, 0x087C60, 0xBF3C51},
    {L"Бежевая", 0xF5EFE5, 0xFFFCF6, 0x402F28, 0x776254, 0x97542B, 0xF8E6CF, 0xE6D8C8, 0x247658, 0xBC3843},
    {L"Розовая", 0xFCF0F6, 0xFFFCFD, 0x45273B, 0x815D76, 0xA53476, 0xFCE1F0, 0xEFD1E2, 0x08765C, 0xB42D3B},
    {L"Базовая", 0x121523, 0x20263B, 0xF3F5FF, 0xB0BAD7, 0xACADFF, 0x343962, 0x39425D, 0x67DFBD, 0xFF93A4},
    {L"Бежевая", 0x231E1B, 0x352D28, 0xFFF4E6, 0xD2BCA8, 0xFFC089, 0x573D2D, 0x55473C, 0x83DFBA, 0xFF928B},
    {L"Розовая", 0x241925, 0x392639, 0xFFF2FC, 0xDDBCD4, 0xFFACDC, 0x5C3450, 0x563A51, 0x71E4BD, 0xFF9898}};
struct State {
    unsigned version = 1;
    Game game;
    int theme = 0, zoom = 0;
    wchar_t name[101]{};
} state;
auto &game = state.game;
std::mt19937 rng(GetTickCount());
void persist(bool load = false) {
    HKEY key;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Vitalka359\\CatCards", 0, nullptr, 0,
                        KEY_READ | KEY_WRITE, nullptr, &key, nullptr))
        return;
    if (load) {
        State copy;
        DWORD bytes = sizeof copy, type;
        if (!RegQueryValueExW(key, L"Session1", nullptr, &type, (BYTE *)&copy, &bytes) && type == REG_BINARY &&
            bytes == sizeof copy && copy.version == 1 && copy.theme >= 0 && copy.theme < 6 &&
            (copy.zoom == 0 || copy.zoom >= 80) && copy.zoom <= 250 && copy.game.valid() && !copy.name[100])
            state = copy;
    } else
        RegSetValueExW(key, L"Session1", 0, REG_BINARY, (BYTE *)&state, sizeof state);
    RegCloseKey(key);
}
HWND win, edit;
HBRUSH fieldBrush = nullptr;
HFONT editFont;
Graphics *g;
Palette p;
float scale, W, H, X, B;
int page = 0, hover = 0, pressed = 0;
bool back = false, drag = false;
RectF zones[64];
Color col(int v) { return Color(0xff000000u | v); }
void box(RectF r, float radius, int fill, int border = -1) {
    float d = std::min({radius * 2, r.Width, r.Height});
    GraphicsPath path;
    path.AddArc(r.X, r.Y, d, d, 180, 90);
    path.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
    path.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
    path.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
    path.CloseFigure();
    SolidBrush b(col(fill));
    g->FillPath(&b, &path);
    if (border >= 0) {
        Pen pen(col(border), 1.3f);
        g->DrawPath(&pen, &path);
    }
}
void dot(float x, float y, float r, int c) {
    SolidBrush brush(col(c));
    g->FillEllipse(&brush, x - r, y - r, r * 2, r * 2);
}
void label(S s, RectF r, float size, int color, bool bold = false, bool mono = false, bool left = false,
           bool wrap = false) {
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
        g->MeasureString(s.c_str(), -1, &font, RectF(0, 0, wrap ? r.Width : 4000.f, 3000.f), &f, &m);
        if (size > 9 && (m.Width > r.Width || m.Height > r.Height))
            continue;
        g->DrawString(s.c_str(), -1, &font, r, &f, &brush);
        break;
    }
}
void button(int id, RectF r, S s, bool active = false, int status = -1, float fs = 16) {
    assert(id > 0 && id < 64 && zones[id].Width == 0 && "Duplicate button hit region");
    zones[id] = r;
    bool hot = hover == id || pressed == id;
    int bg = active ? p.accent : hot ? p.tint : p.surface;
    int ink = active ? (state.theme >= 3 ? p.bg : 0xffffff) : hot ? p.accent : p.ink;
    int border = status >= 0 ? status : hot || active ? p.accent : p.line;
    if (id == 21) {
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
avatar::Assets *pictures;
COLORREF colorRef(int rgb) { return RGB((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255); }
COLORREF logoTint() { return colorRef(palettes[state.theme].accent); }
struct IconCache {
    HICON handles[6][257]{};
    ~IconCache() {
        for (auto &row : handles)
            for (auto icon : row)
                if (icon)
                    DestroyIcon(icon);
    }
} icons;
HICON appIcon(int size) {
    size = std::clamp(size, 1, 256);
    HICON &icon = icons.handles[state.theme][size];
    if (!icon && pictures->logo) {
        Bitmap frame(size, size, PixelFormat32bppARGB);
        {
            Graphics canvas(&frame);
            canvas.Clear(Color(0, 0, 0, 0));
            pictures->render(canvas, {0, 0, size, size}, logoTint(), false);
        }
        frame.GetHICON(&icon);
    }
    if (!icon)
        icon = static_cast<HICON>(
            LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), IMAGE_ICON, size, size, 0));
    return icon;
}
void windowIcons(HWND h) {
    UINT dpi = GetDpiForWindow(h);
    SendMessageW(h, WM_SETICON, ICON_BIG, (LPARAM)appIcon(GetSystemMetricsForDpi(SM_CXICON, dpi)));
    SendMessageW(h, WM_SETICON, ICON_SMALL, (LPARAM)appIcon(GetSystemMetricsForDpi(SM_CXSMICON, dpi)));
}
Rect centered(float x, float y, float side) {
    int n = int(std::lround(side));
    return {int(std::lround(x - side / 2)), int(std::lround(y - side / 2)), n, n};
}
void cat(float x, float y, float side) { pictures->render(*g, centered(x, y, side), logoTint(), false); }
void drawAvatar(float cx, float cy, float radius, int id) {
    zones[id] = {cx - radius, cy - radius, radius * 2, radius * 2};
    bool hot = hover == id || pressed == id;
    auto old = g->Save();
    float inner = radius - 2;
    GraphicsPath circle;
    circle.AddEllipse(cx - inner, cy - inner, inner * 2, inner * 2);
    SolidBrush fill(col(hot ? p.tint : p.surface));
    g->FillPath(&fill, &circle);
    g->SetClip(&circle);
    pictures->render(*g, centered(cx, cy, pictures->custom ? radius * 2 : radius * 1.72f), logoTint(), true);
    g->Restore(old);
    Pen rim(col(p.accent), hot ? 3.f : 2.35f);
    g->DrawEllipse(&rim, cx - radius + 1.5f, cy - radius + 1.5f, 2 * radius - 3, 2 * radius - 3);
}
// DB-ESKD DrawGearGlyph: six circular cutouts and the central hole.
void gear(float x, float y) {
    bool active = hover == 2 || pressed == 2;
    const int background = p.bg;
    const float radius = 42.f * 0.33f;
    dot(x, y, radius, active ? p.accent : p.sub);
    for (int i = 0; i < 6; i++) {
        float angle = i * 1.04719755f;
        dot(x + cosf(angle) * radius * 0.96f, y + sinf(angle) * radius * 0.96f, radius * 0.32f, background);
    }
    dot(x, y, radius * 0.38f, background);
}
void layout() {
    RECT r;
    GetClientRect(win, &r);
    float dpi = GetDpiForWindow(win) / 96.f;
    scale = std::min({(state.zoom ? state.zoom / 100.f : dpi), r.right / 680.f, r.bottom / 530.f});
    if (scale <= 0)
        scale = 1;
    W = r.right / scale;
    H = r.bottom / scale;
    B = std::min(930.f, W - 64);
    X = (W - B) / 2;
    if (edit) {
        int height = int(std::lround(26 * scale));
        auto font = CreateFontW(-int(std::lround(18 * scale)), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_NATURAL_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        SendMessageW(edit, WM_SETFONT, (WPARAM)font, FALSE);
        MoveWindow(edit, int((X + 143) * scale), int((H / 2 - 114) * scale), int((B - 346) * scale), height,
                   TRUE);
        SendMessageW(edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
        if (editFont)
            DeleteObject(editFont);
        editFont = font;
    }
}
void bar(float x, float y, float w, int a, int n) {
    box({x, y, w, 7}, 4, p.line);
    if (a)
        box({x, y, w * a / n, 7}, 4, p.accent);
}
S standard(int y) { return L"C++" + to_wstring(y); }
void play() {
    float mid = H / 2 + 17, h = std::min(410.f, H - 304), top = mid - h / 2 - 31;
    if (game.done()) {
        box({X, mid - 180, B, 360}, 26, p.surface, p.line);
        cat(W / 2, mid - 122, 64);
        label(game.review           ? L"Ошибки разобраны!"
              : game.correct() == N ? L"Всё верно!"
                                    : L"Круг завершён",
              {X, mid - 83, B, 48}, 32, p.ink, true);
        label(L"С первой попытки   " + to_wstring(game.correct()) + L" из " + to_wstring(N),
              {X, mid - 29, B, 40}, 21, p.sub);
        if (!game.review && game.correct() < N)
            button(18, {W / 2 - 144, mid + 28, 288, 50},
                   L"Разобрать ошибки  ·  " + to_wstring(N - game.correct()), true);
        button(19, {W / 2 - 144, mid + 91, 288, 50}, L"Новый круг", game.review || game.correct() == N);
        return;
    }
    auto c = game.current();
    S count =
        game.review ? L"Разбор ошибок" : L"Карточка  " + to_wstring(game.pos + 1) + L" / " + to_wstring(N);
    label(count, {X, top - 51, 210, 28}, 16, p.ink, true, false, true);
    label(game.review ? L"Осталось  " + to_wstring(game.end - game.pos)
                      : L"Верно  " + to_wstring(game.correct()),
          {X + B - 150, top - 51, 150, 28}, 16, p.good, true);
    bar(X, top - 17, B, game.review ? game.pos : game.answered(), game.review ? game.end : N);
    RectF r(X, top, B, h);
    box({X + 14, top + 10, B - 28, h}, 23, p.line);
    box({X + 7, top + 5, B - 14, h}, 23, p.tint, p.line);
    zones[3] = r;
    box(r, 24, p.surface, hover == 3 || drag ? p.accent : p.line);
    if (!back) {
        label(L"В каком стандарте появилось?", {X + 16, top + 22, B - 32, 32}, 18, p.sub);
        label(c.term, {X + 24, top + 55, B - 48, h - 113}, 46, p.ink, true, S(c.term).find(L"::") != S::npos);
    } else {
        label(c.term, {X + 22, top + 12, B - 44, 38}, 24, p.accent, true);
        label(c.meaning, {X + 35, top + 51, B - 70, h - 151}, 20, p.ink, false, false, false, true);
        box({X + 35, top + h - 94, B - 70, 44}, 11, p.bg);
        label(c.example, {X + 43, top + h - 93, B - 86, 42}, 18, p.ink, false, true);
    }
    label(back ? L"Вернуть карточку   ·   Пробел" : L"Перевернуть   ·   Пробел", {X, top + h - 47, B, 37}, 15,
          p.accent, true);
    float y = top + h + 56, bw = (B - 48) / 5;
    bool ok = game.choice == c.year;
    if (game.choice)
        label(ok ? L"Верно!   " + standard(c.year) : L"Правильный ответ — " + standard(c.year),
              {X, y - 44, B, 40}, 18, ok ? p.good : p.bad, true);
    else
        label(drag ? L"Отпусти над нужным стандартом" : L"Перетащи карточку или выбери ответ",
              {X, y - 44, B, 40}, 15, p.sub);
    for (int i = 0; i < 5; i++) {
        int color = !game.choice ? -1 : years[i] == c.year ? p.good : years[i] == game.choice ? p.bad : -1;
        button(10 + i, {X + (bw + 12) * i, y, bw, 57}, standard(years[i]), false, color, 21);
    }
    if (game.choice)
        button(17, {W / 2 - 115, y + 67, 230, 38},
               game.pos + 1 == game.end && (!game.review || ok) ? L"Итоги   ·   Enter" : L"Дальше   ·   Enter",
               true);
    else
        label(L"Клавиши  1 – 5", {X, y + 64, B, 32}, 14, p.sub);
    if (drag) {
        POINT pt;
        GetCursorPos(&pt);
        ScreenToClient(win, &pt);
        RectF tag(std::clamp(pt.x / scale - 120, 4.f, W - 244), pt.y / scale - 53, 240, 43);
        box(tag, 12, p.tint, p.accent);
        label(c.term, tag, 16, p.accent, true);
    }
}
void panel() {
    float y = H / 2 - 183;
    box({X, y, B, 409}, 23, p.surface, p.line);
    if (page == 1) {
        drawAvatar(X + 71, y + 66, 40, 23);
        label(L"Фамилия, имя, отчество", {X + 128, y + 17, B - 318, 32}, 16, p.sub, true, false, true);
        zones[26] = {X + 128, y + 54, B - 318, 50};
        box(zones[26], 12, p.bg, GetFocus() == edit || hover == 26 ? p.accent : p.line);
        button(24, {X + B - 176, y + 20, 143, 39}, L"Загрузить", false, -1, 15);
        if (pictures->custom)
            button(25, {X + B - 176, y + 67, 143, 39}, L"Вернуть кота", false, -1, 14);
        else
            label(L"PNG или SVG", {X + B - 176, y + 67, 143, 39}, 14, p.sub);
        label(L"Верно с первой попытки", {X + 31, y + 126, B - 230, 36}, 21, p.ink, true, false, true);
        label(to_wstring(game.correct()) + L" из " + to_wstring(N), {X + B - 177, y + 125, 149, 38}, 24,
              p.accent, true);
        bar(X + 34, y + 175, B - 68, game.correct(), N);
        label(L"Отвечено   " + to_wstring(game.answered()) + L"     ·     Ошибок   " +
                  to_wstring(game.answered() - game.correct()),
              {X + 31, y + 196, B - 62, 28}, 16, p.sub, false, false, true);
        float w = (B - 68) / 5;
        for (int i = 0; i < 5; i++) {
            float x = X + 34 + w * i;
            int n = 0;
            for (auto c : deck)
                if (c.year == years[i])
                    ++n;
            box({x + 2, y + 242, w - 4, 74}, 12, p.bg);
            label(standard(years[i]), {x, y + 250, w, 27}, 15, p.sub, true);
            label(to_wstring(game.correct(years[i])) + L" / " + to_wstring(n), {x, y + 278, w, 30}, 19, p.ink,
                  true);
        }
        button(20, {X + 34, y + 339, 194, 45}, L"Начать заново");
        button(21, {X + B - 226, y + 339, 192, 45}, L"Сохранить", true);
    }
}
void draw() {
    for (auto &r : zones)
        r = RectF();
    p = palettes[state.theme];
    g->Clear(col(p.bg));
    g->SetSmoothingMode(SmoothingModeAntiAlias);
    g->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g->ScaleTransform(scale, scale);
    float t = std::max(12.f, H / 2 - 343);
    if (page)
        t = std::max(10.f, H / 2 - 248);
    cat(X + 23, t + 23, 46);
    label(page == 1 ? L"Личный кабинет" : L"CatCards", {X + 66, t, B - 200, 46}, 24, p.ink, true, false, true);
    if (page)
        button(22, {X + B - 117, t, 117, 46}, L"К игре");
    else {
        zones[2] = {X + B - 105, t, 46, 46};
        gear(X + B - 82, t + 23);
        drawAvatar(X + B - 24, t + 23, 23, 1);
    }
    if (page)
        panel();
    else
        play();
}
void switchPage(int next) {
    if (edit) {
        GetWindowTextW(edit, state.name, 101);
        DestroyWindow(edit);
        DeleteObject(fieldBrush);
        fieldBrush = nullptr;
        edit = nullptr;
        DeleteObject(editFont);
        editFont = nullptr;
    }
    page = next;
    if (page == 1) {
        edit = CreateWindowExW(0, L"EDIT", state.name, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, win,
                               nullptr, GetModuleHandleW(nullptr), nullptr);
        SendMessageW(edit, EM_SETLIMITTEXT, 100, 0);
        SetFocus(edit);
    } else
        SetFocus(win);
    hover = 0;
    layout();
}
// Port of DB-ESKD's settings popup. All coordinates below are logical pixels.
namespace settings {
HWND popup = nullptr;
float factor = 1;
bool dragging = false;
int hot = -1, pending = 100;
constexpr int minimum = 80, maximum = 250, step = 5;
constexpr float width = 420, height = 302;
int current() {
    return state.zoom ? state.zoom : std::clamp(MulDiv(GetDpiForWindow(win), 100, 96), minimum, maximum);
}
int scaleAt(float x) {
    float ratio = std::clamp((x - 54) / 312.f, 0.f, 1.f);
    return minimum + step * int(std::lround(ratio * ((maximum - minimum) / step)));
}
RectF card(int i) { return {18.f + i * 132.f, 82, 124, 50}; }
RectF track() { return {44, 193, 332, 32}; }
RectF reset() { return {18, 241, 384, 42}; }
int target(float x, float y) {
    for (int i = 0; i < 3; i++)
        if (card(i).Contains(x, y))
            return i;
    if (track().Contains(x, y))
        return 3;
    return reset().Contains(x, y) ? 4 : -1;
}
void preview(RectF r, float radius, int light, int dark, int border, bool selected) {
    float x = r.X + 1, y = r.Y + 1, w = r.Width - 2, h = r.Height - 2, d = std::min(radius * 2, h);
    GraphicsPath shape;
    shape.AddArc(x, y, d, d, 180, 90);
    shape.AddArc(x + w - d, y, d, d, 270, 90);
    shape.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    shape.AddArc(x, y + h - d, d, d, 90, 90);
    shape.CloseFigure();
    auto old = g->Save();
    g->SetClip(&shape);
    SolidBrush base(col(light)), second(col(dark));
    g->FillPath(&base, &shape);
    PointF triangle[] = {{x + w, y}, {x + w, y + h}, {x, y + h}};
    g->FillPolygon(&second, triangle, 3);
    g->Restore(old);
    Pen rim(col(border), selected ? 2.f : 1.f);
    g->DrawPath(&rim, &shape);
}
void paint() {
    g->Clear(col(p.bg));
    g->ScaleTransform(factor, factor);
    g->SetSmoothingMode(SmoothingModeAntiAlias);
    g->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    box({1, 1, width - 2, height - 2}, 12, p.bg, p.line);
    label(L"Настройки", {20, 14, 380, 32}, 21, p.ink, true, false, true);
    label(L"Тема", {20, 55, 380, 24}, 15, p.sub, false, false, true);
    constexpr int swatches[][4] = {{0xF4F2FD, 0xA995E1, 0x8A76FA, 0x5C43D6},
                                   {0xF1E9E3, 0xBEA18E, 0xCEAD96, 0x9C7A62},
                                   {0xFFE7F0, 0xE88BB4, 0xFF3D95, 0xE20868}};
    for (int i = 0; i < 3; i++) {
        auto r = card(i);
        auto colors = swatches[i];
        bool selected = state.theme % 3 == i;
        int border = selected || hot == i ? p.accent : p.line;
        preview(r, 8, colors[0], colors[1], border, selected);
        preview({r.X + 9, r.Y + 15, 18, 18}, 9, colors[2], colors[3], border, selected);
        label(palettes[i].name, {r.X + 33, r.Y, 87, 50}, 15, palettes[i].ink, selected, false, true);
    }
    label(state.zoom || dragging ? L"Масштаб интерфейса · вручную" : L"Масштаб интерфейса · системный",
          {20, 153, 310, 27}, 15, p.sub, false, false, true);
    label(to_wstring(pending) + L"%", {340, 153, 64, 27}, 16, p.ink, true);
    label(L"A", {18, 190, 32, 36}, 15, p.sub);
    label(L"A", {369, 184, 36, 44}, 23, p.sub, true);
    float x = 54 + 312.f * (pending - minimum) / (maximum - minimum);
    box({54, 206, 312, 6}, 3, p.line);
    if (x > 54)
        box({54, 206, x - 54, 6}, 3, p.accent);
    dot(x, 209, dragging || hot == 3 ? 8.f : 7.f, p.accent);
    box(reset(), 8, hot == 4 ? p.tint : p.surface, hot == 4 ? p.accent : p.line);
    label(L"Вернуть вид по умолчанию", reset(), 15, p.ink);
}
void position() {
    MONITORINFO mi{sizeof(mi)};
    GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &mi);
    auto a = mi.rcWork;
    factor = std::min({current() / 100.f, (a.right - a.left - 16) / width, (a.bottom - a.top - 16) / height});
    int w = int(std::lround(width * factor)), h = int(std::lround(height * factor));
    auto r = zones[2];
    POINT pt{LONG(r.GetRight() * scale), LONG(r.GetBottom() * scale)};
    ClientToScreen(win, &pt);
    int x = std::clamp<int>(pt.x - w, a.left + 8, a.right - w - 8);
    int y = pt.y + int(6 * factor);
    if (y + h > a.bottom - 8)
        y = pt.y - int(r.Height * scale + 6 * factor) - h;
    y = std::clamp<int>(y, a.top + 8, a.bottom - h - 8);
    SetWindowPos(popup, HWND_TOP, x, y, w, h, SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    int d = int(24 * factor);
    HRGN region = CreateRoundRectRgn(0, 0, w + 1, h + 1, d, d);
    if (!SetWindowRgn(popup, region, TRUE))
        DeleteObject(region);
}
void apply() {
    windowIcons(win);
    pending = current();
    persist();
    layout();
    RedrawWindow(win, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    position();
    InvalidateRect(popup, nullptr, FALSE);
}
LRESULT CALLBACK procedure(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        auto dc = BeginPaint(h, &ps);
        RECT r;
        GetClientRect(h, &r);
        if (r.right && r.bottom) {
            Bitmap buffer(r.right, r.bottom, PixelFormat32bppPARGB);
            {
                Graphics canvas(&buffer);
                auto previous = g;
                g = &canvas;
                paint();
                g = previous;
            }
            Graphics output(dc);
            output.DrawImage(&buffer, 0, 0, int(r.right), int(r.bottom));
        }
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP: {
        float x = short(LOWORD(lp)) / factor, y = short(HIWORD(lp)) / factor;
        int item = target(x, y);
        if (msg == WM_MOUSEMOVE) {
            TRACKMOUSEEVENT trackLeave{sizeof(trackLeave), TME_LEAVE, h, 0};
            TrackMouseEvent(&trackLeave);
            SetCursor(LoadCursorW(nullptr, dragging || item == 3 ? IDC_SIZEWE
                                           : item >= 0           ? IDC_HAND
                                                                 : IDC_ARROW));
            if (hot == item && !dragging)
                return 0;
            hot = item;
        }
        if (msg == WM_LBUTTONDOWN) {
            if (item >= 0 && item < 3) {
                state.theme = state.theme == item ? item + 3 : item;
                apply();
                return 0;
            }
            if (item == 4) {
                state.zoom = state.theme = 0;
                apply();
                return 0;
            }
            if (item == 3) {
                dragging = true;
                SetCapture(h);
            }
        }
        if (dragging) {
            pending = scaleAt(x);
            if (msg == WM_LBUTTONUP) {
                dragging = false;
                ReleaseCapture();
                state.zoom = pending;
                apply();
            }
        }
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (dragging) {
            dragging = false;
            pending = current();
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    case WM_MOUSELEAVE:
        hot = -1;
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
        dragging = false;
        hot = -1;
        InvalidateRect(win, nullptr, FALSE);
        break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
void show() {
    if (popup) {
        DestroyWindow(popup);
        return;
    }
    pending = current();
    popup = CreateWindowExW(WS_EX_TOOLWINDOW, L"CatCardsSettings", L"Настройки", WS_POPUP, 0, 0, 0, 0, win,
                            nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!popup)
        return;
    position();
    ShowWindow(popup, SW_SHOW);
    SetFocus(popup);
}
} // namespace settings

void act(int id) {
    if (id == 2) {
        settings::show();
        return;
    }
    if (id == 1)
        switchPage(1);
    else if (id == 21 || id == 22)
        switchPage(0);
    else if (id == 23 || id == 24 || id == 25) {
        pictures->change(win, id == 25);
        SetFocus(edit);
    } else if (id == 26)
        SetFocus(edit);
    else if (id == 20 || id == 18 || id == 19) {
        if (id == 20 && MessageBoxW(win, L"Сбросить результат текущего круга и перемешать карточки?",
                                    L"Новый круг", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
            return;
        game.start(rng, id == 18);
        back = false;
        switchPage(0);
    } else if (id == 3)
        back = !back;
    else if (id >= 10 && id <= 14 && !game.choice && !game.done()) {
        game.pick(years[id - 10]);
        back = true;
    } else if (id == 17 && game.choice) {
        game.advance();
        back = false;
    }
    persist();
    InvalidateRect(win, nullptr, FALSE);
}
int hit(LPARAM l) {
    for (int i = 1; i < 64; i++)
        if (zones[i].Contains(short(LOWORD(l)) / scale, short(HIWORD(l)) / scale))
            return i;
    return 0;
}
POINT origin;
LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CTLCOLOREDIT:
        if (edit && (HWND)lp == edit) {
            HDC dc = (HDC)wp;
            auto &colors = palettes[state.theme];
            SetTextColor(dc, colorRef(colors.ink));
            SetBkColor(dc, colorRef(colors.bg));
            if (!fieldBrush)
                fieldBrush = CreateSolidBrush(colorRef(colors.bg));
            return (LRESULT)fieldBrush;
        }
        break;
    case WM_COMMAND:
        if (edit && (HWND)lp == edit && (HIWORD(wp) == EN_SETFOCUS || HIWORD(wp) == EN_KILLFOCUS))
            InvalidateRect(h, nullptr, FALSE);
        break;
    case WM_CREATE:
        win = h;
        layout();
        return 0;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)lp)->ptMinTrackSize = {640, 540};
        return 0;
    case WM_DPICHANGED: {
        windowIcons(h);
        auto r = (RECT *)lp;
        SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER);
        layout();
        return 0;
    }
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) {
            layout();
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT r;
        GetClientRect(h, &r);
        if (r.right && r.bottom) {
            HDC mem = CreateCompatibleDC(dc);
            HBITMAP bmp = CreateCompatibleBitmap(dc, r.right, r.bottom);
            auto old = SelectObject(mem, bmp);
            {
                Graphics canvas(mem);
                g = &canvas;
                draw();
                g = nullptr;
            }
            BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteObject(bmp);
            DeleteDC(mem);
        }
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MOUSEACTIVATE:
        if (settings::popup && HIWORD(lp) == WM_LBUTTONDOWN) {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(h, &pt);
            if (zones[2].Contains(pt.x / scale, pt.y / scale))
                return MA_ACTIVATEANDEAT;
        }
        break;
    case WM_LBUTTONDOWN:
        pressed = hover = hit(lp);
        if (pressed == 21)
            RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        GetCursorPos(&origin);
        if (pressed)
            SetCapture(h);
        return 0;
    case WM_MOUSEMOVE: {
        POINT now;
        GetCursorPos(&now);
        if (pressed == 3 && !game.choice && (abs(now.x - origin.x) + abs(now.y - origin.y) > 7))
            drag = true;
        int id = hit(lp);
        if (hover != id || drag) {
            hover = id;
            InvalidateRect(h, nullptr, FALSE);
        }
        SetCursor(LoadCursorW(nullptr, drag          ? IDC_SIZEALL
                                       : hover == 26 ? IDC_IBEAM
                                       : hover       ? IDC_HAND
                                                     : IDC_ARROW));
        TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, h, 0};
        TrackMouseEvent(&track);
        return 0;
    }
    case WM_MOUSELEAVE:
        hover = 0;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_CAPTURECHANGED:
        pressed = 0;
        drag = false;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_LBUTTONUP: {
        int id = hit(lp);
        bool trigger = drag ? id >= 10 && id <= 14 : id && id == pressed;
        pressed = 0;
        drag = false;
        ReleaseCapture();
        if (trigger)
            act(id);
        return 0;
    }
    case WM_KEYDOWN:
        if (lp & (1L << 30))
            return 0;
        if (page) {
            if (wp == VK_ESCAPE || wp == VK_RETURN)
                act(21);
        } else if (!game.done()) {
            if (wp == VK_SPACE)
                act(3);
            if (wp == VK_RETURN && game.choice)
                act(17);
            if (wp >= '1' && wp <= '5')
                act(10 + int(wp - '1'));
        }
        return 0;
    case WM_CLOSE:
        if (edit)
            GetWindowTextW(edit, state.name, 101);
        persist();
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        if (fieldBrush)
            DeleteObject(fieldBrush);
        if (editFont)
            DeleteObject(editFont);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    ULONG_PTR token;
    GdiplusStartupInput input;
    if (GdiplusStartup(&token, &input, nullptr) != Ok)
        return 1;
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    avatar::Assets assets;
    pictures = &assets;
    assets.load();
    game.start(rng);
    persist(true);
    back = game.choice != 0;
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.hIcon = appIcon(32);
    wc.hIconSm = appIcon(16);
    wc.hInstance = inst;
    wc.lpfnWndProc = proc;
    wc.lpszClassName = L"CatCards";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassExW(&wc))
        return 3;
    auto menu = wc;
    menu.lpszClassName = L"CatCardsSettings";
    menu.lpfnWndProc = settings::procedure;
    menu.style = CS_DROPSHADOW;
    if (!RegisterClassExW(&menu))
        return 4;
    RECT area;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    int w = std::min<int>(area.right - area.left, MulDiv(1050, GetDpiForSystem(), 96));
    int h = std::min<int>(area.bottom - area.top, MulDiv(795, GetDpiForSystem(), 96));
    win = CreateWindowW(wc.lpszClassName, L"CatCards   ·   Стандарты C++",
                        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, (area.left + area.right - w) / 2,
                        (area.top + area.bottom - h) / 2, w, h, nullptr, nullptr, inst, nullptr);
    if (!win)
        return 2;
    windowIcons(win);
    ShowWindow(win, show);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (edit && m.hwnd == edit && m.message == WM_KEYDOWN &&
            (m.wParam == VK_RETURN || m.wParam == VK_ESCAPE)) {
            act(21);
            continue;
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }

    UnregisterClassW(menu.lpszClassName, inst);
    UnregisterClassW(wc.lpszClassName, inst);
    assets.logo.reset();
    assets.stream.Reset();
    if (SUCCEEDED(com))
        CoUninitialize();
    GdiplusShutdown(token);
    return 0;
}
