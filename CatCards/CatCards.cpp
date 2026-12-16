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
// Some Windows SDK versions use unqualified min and max in GDI+ headers.
namespace Gdiplus {
using std::max;
using std::min;
}
#include <gdiplus.h>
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
            bytes == sizeof copy && copy.version == 1 && copy.theme >= 0 && copy.theme < 6 && copy.zoom >= 0 &&
            copy.zoom <= 175 && copy.game.valid() && !copy.name[100])
            state = copy;
    } else
        RegSetValueExW(key, L"Session1", 0, REG_BINARY, (BYTE *)&state, sizeof state);
    RegCloseKey(key);
}
HWND win, edit;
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
void line(float a, float b, float x, float y, int c, float width = 2) {
    Pen pen(col(c), width);
    pen.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
    g->DrawLine(&pen, a, b, x, y);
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
    zones[id] = r;
    bool hot = hover == id || pressed == id;
    int bg = active ? p.accent : hot ? p.tint : p.surface;
    int ink = active ? (state.theme >= 3 ? p.bg : 0xffffff) : hot ? p.accent : p.ink;
    box(r, 14, bg, status >= 0 ? status : hot || active ? p.accent : p.line);
    if (!s.empty())
        label(s, r, fs, status >= 0 ? status : ink, true);
}
void cat(float x, float y, float k) {
    auto save = g->Save();
    g->TranslateTransform(x, y);
    g->ScaleTransform(k, k);
    PointF ears[] = {{-14, 2}, {-13, -13}, {-5, -8}, {5, -8}, {13, -13}, {14, 2}};
    SolidBrush fur(col(p.accent));
    g->FillPolygon(&fur, ears, 6);
    g->FillEllipse(&fur, -14, -8, 28, 20);
    int c = state.theme >= 3 ? p.bg : 0xffffff;
    for (int i : {-1, 1}) {
        dot(5.f * i, 1, 1.6f, c);
        line(0, 4, 2.f * i, 5.5f, c, 1.4f);
    }
    g->Restore(save);
}
void gear(float x, float y) {
    int c = hover == 2 ? p.accent : p.ink;
    for (int i = 0; i < 8; i++) {
        float a = i * 0.785398f;
        line(x + 9 * cosf(a), y + 9 * sinf(a), x + 12 * cosf(a), y + 12 * sinf(a), c, 4);
    }
    dot(x, y, 10, c);
    dot(x, y, 6, hover == 2 ? p.tint : p.surface);
    dot(x, y, 3, c);
}
void layout() {
    RECT r;
    GetClientRect(win, &r);
    float dpi = GetDpiForWindow(win) / 96.f;
    scale = std::min({(state.zoom ? state.zoom / 100.f : 1.f) * dpi, r.right / 680.f, r.bottom / 530.f});
    if (scale <= 0)
        scale = 1;
    W = r.right / scale;
    H = r.bottom / scale;
    B = std::min(930.f, W - 64);
    X = (W - B) / 2;
    if (edit) {
        MoveWindow(edit, int((X + 34) * scale), int((H / 2 - 107) * scale), int((B - 68) * scale),
                   int(37 * scale), TRUE);
        auto font = CreateFontW(-int(19 * scale), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                                CLEARTYPE_QUALITY, 0, L"Segoe UI");
        SendMessageW(edit, WM_SETFONT, (WPARAM)font, TRUE);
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
        cat(W / 2, mid - 121, 1.9f);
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
        label(L"Фамилия, имя, отчество", {X + 31, y + 24, B - 62, 32}, 17, p.sub, true, false, true);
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
    } else {
        float w = (B - 184) / 3;
        label(L"Тема оформления", {X + 30, y + 18, B - 60, 34}, 21, p.ink, true, false, true);
        for (int j = 0; j < 2; j++) {
            float t = y + 67 + 63 * j;
            label(j ? L"Тёмная" : L"Светлая", {X + 30, t, 112, 50}, 16, p.sub, true, false, true);
            for (int i = 0; i < 3; i++) {
                int k = j * 3 + i;
                float x = X + 149 + i * w;
                auto sample = palettes[k];
                RectF r(x, t, w - 8, 50);
                zones[30 + k] = r;
                box(r, 12, sample.bg, k == state.theme || hover == 30 + k ? p.accent : p.line);
                dot(x + 20, t + 25, 8, sample.accent);
                if (k == state.theme)
                    dot(x + 20, t + 25, 3, sample.bg);
                label(sample.name, {x + 32, t, w - 46, 50}, 16, sample.ink, true);
            }
        }
        label(L"Масштаб интерфейса", {X + 30, y + 199, B - 60, 34}, 20, p.ink, true, false, true);
        int sizes[] = {0, 85, 100, 110, 125, 150, 175};
        w = (B - 60) / 7;
        for (int i = 0; i < 7; i++)
            button(40 + i, {X + 30 + i * w, y + 246, w - 5, 44}, i ? to_wstring(sizes[i]) + L"%" : L"Авто",
                   state.zoom == sizes[i], -1, 15);
        label(L"Авто учитывает масштаб Windows. В маленьком окне игра подстраивается под его размер.",
              {X + 30, y + 296, B - 60, 43}, 14, p.sub, false, false, true, true);
        button(22, {X + 30, y + 345, 206, 43}, L"По умолчанию");
        button(21, {X + B - 208, y + 345, 178, 43}, L"Готово", true);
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
    box({X, t, 55, 46}, 14, p.accent);
    label(L"C++", {X, t, 55, 46}, 19, state.theme >= 3 ? p.bg : 0xffffff, true, true);
    label(page == 1   ? L"Личный кабинет"
          : page == 2 ? L"Настройки"
                      : L"CatCards",
          {X + 66, t, B - 200, 46}, 24, p.ink, true, false, true);
    if (page)
        button(21, {X + B - 117, t, 117, 46}, L"К игре");
    else {
        button(2, {X + B - 105, t, 46, 46}, L"");
        gear(X + B - 82, t + 23);
        button(1, {X + B - 48, t, 48, 46}, L"");
        cat(X + B - 24, t + 24, 1.07f);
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
        edit = nullptr;
        DeleteObject(editFont);
        editFont = nullptr;
    }
    page = next;
    if (page == 1) {
        edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", state.name, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0,
                               0, 0, 0, win, nullptr, GetModuleHandleW(nullptr), nullptr);
        SendMessageW(edit, EM_SETLIMITTEXT, 100, 0);
        SetFocus(edit);
    } else
        SetFocus(win);
    hover = 0;
    layout();
}
void act(int id) {
    if (id == 1 || id == 2)
        switchPage(id);
    else if (id == 21)
        switchPage(0);
    else if (id == 22) {
        state.theme = 0;
        state.zoom = 0;
        layout();
    } else if (id >= 30 && id <= 35)
        state.theme = id - 30;
    else if (id >= 40 && id <= 46) {
        int sizes[] = {0, 85, 100, 110, 125, 150, 175};
        state.zoom = sizes[id - 40];
        layout();
    } else if (id == 20 || id == 18 || id == 19) {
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
    case WM_CREATE:
        win = h;
        layout();
        return 0;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)lp)->ptMinTrackSize = {640, 540};
        return 0;
    case WM_DPICHANGED: {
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
    case WM_LBUTTONDOWN:
        pressed = hit(lp);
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
        SetCursor(LoadCursorW(nullptr, drag ? IDC_SIZEALL : hover ? IDC_HAND : IDC_ARROW));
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
        if (editFont)
            DeleteObject(editFont);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
HICON makeIcon() {
    Bitmap image(64, 64, PixelFormat32bppARGB);
    {
        Graphics canvas(&image);
        g = &canvas;
        p = palettes[0];
        g->SetSmoothingMode(SmoothingModeAntiAlias);
        g->Clear(Color(0, 0, 0, 0));
        box({0, 0, 64, 64}, 15, p.tint);
        cat(32, 33, 1.75f);
        g = nullptr;
    }
    HICON icon = nullptr;
    image.GetHICON(&icon);
    return icon;
}
int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    ULONG_PTR token;
    GdiplusStartupInput input;
    if (GdiplusStartup(&token, &input, nullptr) != Ok)
        return 1;
    game.start(rng);
    persist(true);
    back = game.choice != 0;
    WNDCLASSW wc{};
    wc.hIcon = makeIcon();
    wc.hInstance = inst;
    wc.lpfnWndProc = proc;
    wc.lpszClassName = L"CatCards";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    RECT area;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    int w = std::min<int>(area.right - area.left, MulDiv(1050, GetDpiForSystem(), 96));
    int h = std::min<int>(area.bottom - area.top, MulDiv(795, GetDpiForSystem(), 96));
    win = CreateWindowW(wc.lpszClassName, L"CatCards   ·   Стандарты C++",
                        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, (area.left + area.right - w) / 2,
                        (area.top + area.bottom - h) / 2, w, h, nullptr, nullptr, inst, nullptr);
    if (!win)
        return 2;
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
    if (wc.hIcon)
        DestroyIcon(wc.hIcon);
    GdiplusShutdown(token);
    return 0;
}
