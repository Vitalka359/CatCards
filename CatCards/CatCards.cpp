#include "application.h"

LRESULT CALLBACK Application::dispatch(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto app = reinterpret_cast<Application *>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        app = static_cast<Application *>(reinterpret_cast<CREATESTRUCTW *>(lp)->lpCreateParams);
        SetLastError(0);
        if (!SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app)) && GetLastError())
            return FALSE;
        if (!app->win)
            app->win = h;
    }
    if (!app)
        return DefWindowProcW(h, msg, wp, lp);
    try {
        return h == app->win ? app->proc(h, msg, wp, lp) : app->settingsProc(h, msg, wp, lp);
    } catch (const std::bad_alloc &) {
        MessageBoxW(nullptr, L"Не хватает памяти для обработки события. Игра будет закрыта.", L"CatCards",
                    MB_ICONERROR);
    } catch (...) {
        diag::fatal(L"Ошибка обработки сообщения окна " + std::to_wstring(msg) + L". Игра будет закрыта.");
    }
    PostQuitMessage(1);
    return 0;
}
int Application::run(HINSTANCE inst, int show) {
    pictures.load();
    state.game.start(rng);
    store.load(state);
    showingBack = state.game.choice != 0;
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.hIcon = appIcon(32);
    wc.hIconSm = appIcon(16);
    wc.hInstance = inst;
    wc.lpfnWndProc = dispatch;
    wc.lpszClassName = L"CatCards";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassExW(&wc)) {
        diag::fatal(diag::systemMessage(L"Регистрация главного окна", GetLastError()));
        return 3;
    }
    auto menu = wc;
    menu.lpszClassName = L"CatCardsSettings";
    menu.style = CS_DROPSHADOW;
    if (!RegisterClassExW(&menu)) {
        diag::fatal(diag::systemMessage(L"Регистрация окна настроек", GetLastError()));
        return 4;
    }
    RECT area{};
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0)) {
        diag::system(L"Чтение рабочей области. Используется размер экрана.");
        area = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    }
    int w = std::min<int>(area.right - area.left, MulDiv(1050, GetDpiForSystem(), 96));
    int h = std::min<int>(area.bottom - area.top, MulDiv(795, GetDpiForSystem(), 96));
    win = CreateWindowW(wc.lpszClassName, L"CatCards   ·   Стандарты C++",
                        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, (area.left + area.right - w) / 2,
                        (area.top + area.bottom - h) / 2, w, h, nullptr, nullptr, inst, this);
    if (!win) {
        diag::fatal(diag::systemMessage(L"Создание главного окна", GetLastError()));
        return 2;
    }
    diag::attach(win);
    windowIcons(win);
    ShowWindow(win, show);
    MSG m{};
    int result;
    while ((result = GetMessageW(&m, nullptr, 0, 0)) > 0) {
        if (edit && m.hwnd == edit && m.message == WM_KEYDOWN &&
            (m.wParam == VK_RETURN || m.wParam == VK_ESCAPE)) {
            act(Button::Save);
            continue;
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if (result < 0)
        diag::fatal(diag::systemMessage(L"Чтение сообщений Windows", GetLastError()));
    diag::attach(nullptr);
    if (IsWindow(win))
        DestroyWindow(win);
    UnregisterClassW(menu.lpszClassName, inst);
    UnregisterClassW(wc.lpszClassName, inst);
    return result < 0 ? 5 : int(m.wParam);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int show) {
    if (!SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) &&
        GetLastError() != ERROR_ACCESS_DENIED)
        diag::system(L"Включение масштабирования по мониторам");
    ULONG_PTR token{};
    Gdiplus::GdiplusStartupInput input;
    auto status = Gdiplus::GdiplusStartup(&token, &input, nullptr);
    if (status != Gdiplus::Ok) {
        diag::graphics(L"Не удалось запустить GDI+", status);
        return 1;
    }
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(com))
        diag::system(L"Инициализация COM. Импорт SVG может быть недоступен.", com);
    int code = 1;
    try {
        Application app;
        code = app.run(inst, show);
    } catch (const std::bad_alloc &) {
        MessageBoxW(nullptr, L"Недостаточно памяти для запуска игры.", L"CatCards", MB_ICONERROR);
    } catch (...) {
        diag::fatal(L"Непредвиденная ошибка приложения.");
    }
    if (SUCCEEDED(com))
        CoUninitialize();
    Gdiplus::GdiplusShutdown(token);
    return code;
}
