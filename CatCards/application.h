#pragma once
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
#include "diagnostics.h"
#include "storage.h"
#include "avatar.h"
#include <string>
#include <array>

struct Palette {
    const wchar_t *name;
    int bg, surface, ink, sub, accent, tint, line, good, bad;
};
inline constexpr Palette palettes[] = {
    {L"Базовая", 0xEFF2FB, 0xffffff, 0x202946, 0x586487, 0x5157CA, 0xE7E9FF, 0xD7DDF2, 0x087C60, 0xBF3C51},
    {L"Бежевая", 0xF5EFE5, 0xFFFCF6, 0x402F28, 0x776254, 0x97542B, 0xF8E6CF, 0xE6D8C8, 0x247658, 0xBC3843},
    {L"Розовая", 0xFCF0F6, 0xFFFCFD, 0x45273B, 0x815D76, 0xA53476, 0xFCE1F0, 0xEFD1E2, 0x08765C, 0xB42D3B},
    {L"Базовая", 0x121523, 0x20263B, 0xF3F5FF, 0xB0BAD7, 0xACADFF, 0x343962, 0x39425D, 0x67DFBD, 0xFF93A4},
    {L"Бежевая", 0x231E1B, 0x352D28, 0xFFF4E6, 0xD2BCA8, 0xFFC089, 0x573D2D, 0x55473C, 0x83DFBA, 0xFF928B},
    {L"Розовая", 0x241925, 0x392639, 0xFFF2FC, 0xDDBCD4, 0xFFACDC, 0x5C3450, 0x563A51, 0x71E4BD, 0xFF9898}};

enum class Button {
    None,
    Profile,
    Settings,
    Flip,
    Cpp98,
    Cpp11,
    Cpp14,
    Cpp17,
    Cpp20,
    Next,
    Review,
    NewRound,
    Restart,
    Save,
    BackToGame,
    ChangeAvatar,
    UploadAvatar,
    ResetAvatar,
    NameField,
    Count
};
enum class Page { Game, Profile };
enum class Setting { None, Base, Beige, Pink, Scale, Reset };

class Application {
  public:
    int run(HINSTANCE inst, int show);

  private:
    State state{};
    SessionStore store;
    std::mt19937 rng{GetTickCount()};
    avatar::Assets pictures;
    HWND win{}, edit{}, popup{};
    HBRUSH fieldBrush{};
    HFONT editFont{};
    Gdiplus::Graphics *graphics{};
    Palette palette{};
    float scale = 1, clientWidth = 0, clientHeight = 0, contentLeft = 0, contentWidth = 0;
    Page page = Page::Game;
    Button hoveredButton = Button::None, pressedButton = Button::None;
    bool showingBack = false, draggingCard = false;
    POINT origin{};
    inline static constexpr std::array answerButtons{Button::Cpp98, Button::Cpp11, Button::Cpp14, Button::Cpp17,
                                                     Button::Cpp20};
    static_assert(answerButtons.size() == std::size(Game::standards));
    std::array<Gdiplus::RectF, static_cast<std::size_t>(Button::Count)> zones{};
    Gdiplus::RectF &bounds(Button id) { return zones[static_cast<std::size_t>(id)]; }
    static int answerYear(Button id);
    float popupScale = 1;
    bool draggingScale = false;
    Setting hoveredSetting = Setting::None;
    int pendingScale = 100;
    struct IconCache {
        HICON handles[6][257]{};
        ~IconCache() {
            for (auto &row : handles)
                for (auto icon : row)
                    if (icon)
                        DestroyIcon(icon);
        }
    } icons{};

    static LRESULT CALLBACK dispatch(HWND, UINT, WPARAM, LPARAM);
    LRESULT proc(HWND, UINT, WPARAM, LPARAM);
    LRESULT settingsProc(HWND, UINT, WPARAM, LPARAM);
    void act(Button);
    Button hit(LPARAM);
    bool readName();
    void switchPage(Page);
    void layout();
    void drawFrame(HWND, bool);
    void draw();
    void drawGame();
    void drawProfile();
    void bar(float, float, float, int, int);
    static Gdiplus::Color col(int v);
    static COLORREF colorRef(int);
    COLORREF logoTint();
    HICON appIcon(int);
    void windowIcons(HWND);
    void cat(float, float, float);
    void gear(float, float);
    void drawAvatar(float, float, float, Button);
    void box(Gdiplus::RectF, float, int, int = -1);
    void dot(float, float, float, int);
    void label(std::wstring, Gdiplus::RectF, float, int, bool = false, bool = false, bool = false,
               bool = false);
    void button(Button, Gdiplus::RectF, std::wstring, bool = false, int = -1, float = 16);
    int currentZoom();
    void preview(Gdiplus::RectF, float, int, int, int, bool);
    void paintSettings();
    bool positionSettings();
    void applySettings();
    void showSettings();
};
