#include "application.h"

int Application::answerYear(Button id) {
    const auto found = std::find(answerButtons.begin(), answerButtons.end(), id);
    return found == answerButtons.end() ? 0 : years[found - answerButtons.begin()];
}

void Application::act(Button id) {
    switch (id) {
    case Button::Settings:
        showSettings();
        return;
    case Button::Profile:
        switchPage(Page::Profile);
        break;
    case Button::Save:
    case Button::BackToGame:
        switchPage(Page::Game);
        break;
    case Button::ChangeAvatar:
    case Button::UploadAvatar:
    case Button::ResetAvatar:
        pictures.change(win, id == Button::ResetAvatar);
        SetFocus(edit);
        break;
    case Button::NameField:
        SetFocus(edit);
        break;
    case Button::Restart:
    case Button::Review:
    case Button::NewRound:
        if (id == Button::Restart &&
            MessageBoxW(win, L"Сбросить результат текущего круга и перемешать карточки?", L"Новый круг",
                        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
            return;
        game.start(rng, id == Button::Review);
        back = false;
        switchPage(Page::Game);
        break;
    case Button::Flip:
        back = !back;
        break;
    case Button::Next:
        if (game.choice) {
            game.advance();
            back = false;
        }
        break;
    default:
        if (const int year = answerYear(id); year && !game.choice && !game.done()) {
            game.pick(year);
            back = true;
        }
        break;
    }
    store.save(state);
    InvalidateRect(win, nullptr, FALSE);
}

Button Application::hit(LPARAM position) {
    const float x = short(LOWORD(position)) / scale;
    const float y = short(HIWORD(position)) / scale;
    for (std::size_t i = 0; i < zones.size(); ++i)
        if (zones[i].Contains(x, y))
            return static_cast<Button>(i);
    return Button::None;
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
            if (bounds(Button::Settings).Contains(pt.x / scale, pt.y / scale))
                return MA_ACTIVATEANDEAT;
        }
        break;
    case WM_LBUTTONDOWN:
        pressed = hover = hit(lp);
        if (pressed == Button::Save)
            RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        GetCursorPos(&origin);
        if (pressed != Button::None) {
            SetCapture(h);
            if (GetCapture() != h) {
                pressed = Button::None;
                diag::system(L"Захват мыши при нажатии");
            }
        }
        return 0;
    case WM_MOUSEMOVE: {
        POINT now;
        GetCursorPos(&now);
        if (pressed == Button::Flip && !game.choice && (abs(now.x - origin.x) + abs(now.y - origin.y) > 7))
            drag = true;
        auto id = hit(lp);
        if (hover != id || drag) {
            hover = id;
            InvalidateRect(h, nullptr, FALSE);
        }
        SetCursor(LoadCursorW(nullptr, drag                         ? IDC_SIZEALL
                                       : hover == Button::NameField ? IDC_IBEAM
                                       : hover != Button::None      ? IDC_HAND
                                                                    : IDC_ARROW));
        TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, h, 0};
        TrackMouseEvent(&track);
        return 0;
    }
    case WM_MOUSELEAVE:
        hover = Button::None;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_CAPTURECHANGED:
        pressed = Button::None;
        drag = false;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_LBUTTONUP: {
        auto id = hit(lp);
        bool trigger = drag ? answerYear(id) != 0 : id != Button::None && id == pressed;
        pressed = Button::None;
        drag = false;
        ReleaseCapture();
        if (trigger)
            act(id);
        return 0;
    }
    case WM_KEYDOWN:
        if (lp & (1L << 30))
            return 0;
        if (page == Page::Profile) {
            if (wp == VK_ESCAPE || wp == VK_RETURN)
                act(Button::Save);
        } else if (!game.done()) {
            if (wp == VK_SPACE)
                act(Button::Flip);
            if (wp == VK_RETURN && game.choice)
                act(Button::Next);
            if (wp >= '1' && wp <= '5')
                act(answerButtons[wp - '1']);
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
