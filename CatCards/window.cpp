#include "application.h"

void Application::act(int id) {
    if (id == 2) {
        showSettings();
        return;
    }
    if (id == 1)
        switchPage(1);
    else if (id == 21 || id == 22)
        switchPage(0);
    else if (id == 23 || id == 24 || id == 25) {
        pictures.change(win, id == 25);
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
    store.save(state);
    InvalidateRect(win, nullptr, FALSE);
}
int Application::hit(LPARAM l) {
    for (int i = 1; i < 64; i++)
        if (zones[i].Contains(short(LOWORD(l)) / scale, short(HIWORD(l)) / scale))
            return i;
    return 0;
}
LRESULT Application::proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CTLCOLOREDIT:
        if (edit && (HWND)lp == edit) {
            HDC dc = (HDC)wp;
            auto &colors = palettes[state.theme];
            SetTextColor(dc, colorRef(colors.ink));
            SetBkColor(dc, colorRef(colors.bg));
            if (!fieldBrush)
                fieldBrush = CreateSolidBrush(colorRef(colors.bg));
            if (!fieldBrush) {
                diag::system(L"Фон поля ввода");
                break;
            }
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
        if (!SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER))
            diag::system(L"Смена масштаба окна");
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
    case WM_PAINT:
        drawFrame(h, false);
        return 0;
    case diag::notification:
        diag::displayPending();
        return 0;
    case WM_MOUSEACTIVATE:
        if (popup && HIWORD(lp) == WM_LBUTTONDOWN) {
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
        if (pressed) {
            SetCapture(h);
            if (GetCapture() != h) {
                pressed = 0;
                diag::system(L"Захват мыши при нажатии");
            }
        }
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
        if (!readName())
            return 0;
        if (!store.save(state)) {
            diag::displayPending();
            if (MessageBoxW(h, L"Последние изменения не сохранены. Закрыть игру без сохранения?", L"CatCards",
                            MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2) != IDYES)
                return 0;
        }
        if (!DestroyWindow(h))
            diag::system(L"Закрытие главного окна");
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
