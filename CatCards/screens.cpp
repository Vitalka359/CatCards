#include "application.h"

void Application::layout() {
    RECT r;
    if (!GetClientRect(win, &r)) {
        diag::system(L"Получение размеров окна");
        return;
    }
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
        if (!font)
            diag::system(L"Создание шрифта поля имени");
        SendMessageW(edit, WM_SETFONT, (WPARAM)font, FALSE);
        if (!MoveWindow(edit, int((X + 143) * scale), int((H / 2 - 114) * scale), int((B - 346) * scale),
                        height, TRUE))
            diag::system(L"Изменение размеров поля имени");
        SendMessageW(edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
        if (editFont)
            DeleteObject(editFont);
        editFont = font;
    }
}
void Application::bar(float x, float y, float w, int a, int n) {
    box({x, y, w, 7}, 4, p.line);
    if (a)
        box({x, y, w * a / n, 7}, 4, p.accent);
}
S standard(int y) { return L"C++" + to_wstring(y); }
void Application::play() {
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
            button(Button::Review, {W / 2 - 144, mid + 28, 288, 50},
                   L"Разобрать ошибки  ·  " + to_wstring(N - game.correct()), true);
        button(Button::NewRound, {W / 2 - 144, mid + 91, 288, 50}, L"Новый круг",
               game.review || game.correct() == N);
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
    bounds(Button::Flip) = r;
    box(r, 24, p.surface, hover == Button::Flip || drag ? p.accent : p.line);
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
        button(answerButtons[i], {X + (bw + 12) * i, y, bw, 57}, standard(years[i]), false, color, 21);
    }
    if (game.choice)
        button(Button::Next, {W / 2 - 115, y + 67, 230, 38},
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
void Application::panel() {
    float y = H / 2 - 183;
    box({X, y, B, 409}, 23, p.surface, p.line);
    drawAvatar(X + 71, y + 66, 40, Button::ChangeAvatar);
    label(L"Фамилия, имя, отчество", {X + 128, y + 17, B - 318, 32}, 16, p.sub, true, false, true);
    bounds(Button::NameField) = {X + 128, y + 54, B - 318, 50};
    box(bounds(Button::NameField), 12, p.bg,
        GetFocus() == edit || hover == Button::NameField ? p.accent : p.line);
    button(Button::UploadAvatar, {X + B - 176, y + 20, 143, 39}, L"Загрузить", false, -1, 15);
    if (pictures.custom)
        button(Button::ResetAvatar, {X + B - 176, y + 67, 143, 39}, L"Вернуть кота", false, -1, 14);
    else
        label(L"PNG или SVG", {X + B - 176, y + 67, 143, 39}, 14, p.sub);
    label(L"Верно с первой попытки", {X + 31, y + 126, B - 230, 36}, 21, p.ink, true, false, true);
    label(to_wstring(game.correct()) + L" из " + to_wstring(N), {X + B - 177, y + 125, 149, 38}, 24, p.accent,
          true);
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
    button(Button::Restart, {X + 34, y + 339, 194, 45}, L"Начать заново");
    button(Button::Save, {X + B - 226, y + 339, 192, 45}, L"Сохранить", true);
}
void Application::draw() {
    for (auto &r : zones)
        r = RectF();
    p = palettes[state.theme];
    g->Clear(col(p.bg));
    g->SetSmoothingMode(SmoothingModeAntiAlias);
    g->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g->ScaleTransform(scale, scale);
    float t = std::max(12.f, H / 2 - 343);
    if (page == Page::Profile)
        t = std::max(10.f, H / 2 - 248);
    cat(X + 23, t + 23, 46);
    label(page == Page::Profile ? L"Личный кабинет" : L"CatCards", {X + 66, t, B - 200, 46}, 24, p.ink, true,
          false, true);
    if (page == Page::Profile)
        button(Button::BackToGame, {X + B - 117, t, 117, 46}, L"К игре");
    else {
        bounds(Button::Settings) = {X + B - 105, t, 46, 46};
        gear(X + B - 82, t + 23);
        drawAvatar(X + B - 24, t + 23, 23, Button::Profile);
    }
    if (page == Page::Profile)
        panel();
    else
        play();
}
bool Application::readName() {
    if (!edit)
        return true;
    wchar_t text[101]{};
    SetLastError(ERROR_SUCCESS);
    int count = GetWindowTextW(edit, text, 101);
    if (!count && GetLastError() != ERROR_SUCCESS) {
        diag::system(L"Чтение имени профиля");
        return false;
    }
    auto candidate = state;
    std::copy_n(text, 101, candidate.name);
    if (auto reason = session::validate(candidate)) {
        diag::report(reason);
        return false;
    }
    std::copy_n(text, 101, state.name);
    return true;
}
void Application::switchPage(Page next) {
    if (edit) {
        if (!readName())
            return;
        if (!DestroyWindow(edit)) {
            diag::system(L"Закрытие поля ввода");
            return;
        }
        DeleteObject(fieldBrush);
        fieldBrush = nullptr;
        edit = nullptr;
        DeleteObject(editFont);
        editFont = nullptr;
    }
    page = next;
    if (page == Page::Profile) {
        edit = CreateWindowExW(0, L"EDIT", state.name, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, win,
                               nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!edit) {
            page = Page::Game;
            diag::system(L"Создание поля имени");
            return;
        }
        SendMessageW(edit, EM_SETLIMITTEXT, 100, 0);
        SetFocus(edit);
    } else
        SetFocus(win);
    hover = Button::None;
    layout();
}
