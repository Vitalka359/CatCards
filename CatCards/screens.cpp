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
    clientWidth = r.right / scale;
    clientHeight = r.bottom / scale;
    contentWidth = std::min(930.f, clientWidth - 64);
    contentLeft = (clientWidth - contentWidth) / 2;
    if (edit) {
        int height = int(std::lround(26 * scale));
        auto font = CreateFontW(-int(std::lround(18 * scale)), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_NATURAL_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        if (!font)
            diag::system(L"Создание шрифта поля имени");
        SendMessageW(edit, WM_SETFONT, (WPARAM)font, FALSE);
        if (!MoveWindow(edit, int((contentLeft + 143) * scale), int((clientHeight / 2 - 114) * scale),
                        int((contentWidth - 346) * scale), height, TRUE))
            diag::system(L"Изменение размеров поля имени");
        SendMessageW(edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
        if (editFont)
            DeleteObject(editFont);
        editFont = font;
    }
}
void Application::bar(float x, float y, float width, int completed, int total) {
    box({x, y, width, 7}, 4, palette.line);
    if (completed)
        box({x, y, width * completed / total, 7}, 4, palette.accent);
}
static std::wstring standard(int year) { return L"C++" + std::to_wstring(year); }
void Application::drawGame() {
    float mid = clientHeight / 2 + 17, h = std::min(410.f, clientHeight - 304), top = mid - h / 2 - 31;
    if (state.game.done()) {
        box({contentLeft, mid - 180, contentWidth, 360}, 26, palette.surface, palette.line);
        cat(clientWidth / 2, mid - 122, 64);
        label(state.game.review                         ? L"Ошибки разобраны!"
              : state.game.correct() == Game::cardCount ? L"Всё верно!"
                                                        : L"Круг завершён",
              {contentLeft, mid - 83, contentWidth, 48}, 32, palette.ink, true);
        label(L"С первой попытки   " + std::to_wstring(state.game.correct()) + L" из " +
                  std::to_wstring(Game::cardCount),
              {contentLeft, mid - 29, contentWidth, 40}, 21, palette.sub);
        if (!state.game.review && state.game.correct() < Game::cardCount)
            button(Button::Review, {clientWidth / 2 - 144, mid + 28, 288, 50},
                   L"Разобрать ошибки  ·  " + std::to_wstring(Game::cardCount - state.game.correct()), true);
        button(Button::NewRound, {clientWidth / 2 - 144, mid + 91, 288, 50}, L"Новый круг",
               state.game.review || state.game.correct() == Game::cardCount);
        return;
    }
    auto c = state.game.current();
    std::wstring count = state.game.review ? L"Разбор ошибок"
                                           : L"Карточка  " + std::to_wstring(state.game.pos + 1) + L" / " +
                                                 std::to_wstring(Game::cardCount);
    label(count, {contentLeft, top - 51, 210, 28}, 16, palette.ink, true, false, true);
    label(state.game.review ? L"Осталось  " + std::to_wstring(state.game.end - state.game.pos)
                            : L"Верно  " + std::to_wstring(state.game.correct()),
          {contentLeft + contentWidth - 150, top - 51, 150, 28}, 16, palette.good, true);
    bar(contentLeft, top - 17, contentWidth, state.game.review ? state.game.pos : state.game.answered(),
        state.game.review ? state.game.end : Game::cardCount);
    Gdiplus::RectF r(contentLeft, top, contentWidth, h);
    box({contentLeft + 14, top + 10, contentWidth - 28, h}, 23, palette.line);
    box({contentLeft + 7, top + 5, contentWidth - 14, h}, 23, palette.tint, palette.line);
    bounds(Button::Flip) = r;
    box(r, 24, palette.surface, hoveredButton == Button::Flip || draggingCard ? palette.accent : palette.line);
    if (!showingBack) {
        label(L"В каком стандарте появилось?", {contentLeft + 16, top + 22, contentWidth - 32, 32}, 18,
              palette.sub);
        label(c.term, {contentLeft + 24, top + 55, contentWidth - 48, h - 113}, 46, palette.ink, true,
              std::wstring(c.term).find(L"::") != std::wstring::npos);
    } else {
        label(c.term, {contentLeft + 22, top + 12, contentWidth - 44, 38}, 24, palette.accent, true);
        label(c.meaning, {contentLeft + 35, top + 51, contentWidth - 70, h - 151}, 20, palette.ink, false,
              false, false, true);
        box({contentLeft + 35, top + h - 94, contentWidth - 70, 44}, 11, palette.bg);
        label(c.example, {contentLeft + 43, top + h - 93, contentWidth - 86, 42}, 18, palette.ink, false, true);
    }
    label(showingBack ? L"Вернуть карточку   ·   Пробел" : L"Перевернуть   ·   Пробел",
          {contentLeft, top + h - 47, contentWidth, 37}, 15, palette.accent, true);
    float y = top + h + 56, bw = (contentWidth - 48) / 5;
    bool ok = state.game.choice == c.year;
    if (state.game.choice)
        label(ok ? L"Верно!   " + standard(c.year) : L"Правильный ответ — " + standard(c.year),
              {contentLeft, y - 44, contentWidth, 40}, 18, ok ? palette.good : palette.bad, true);
    else
        label(draggingCard ? L"Отпусти над нужным стандартом" : L"Перетащи карточку или выбери ответ",
              {contentLeft, y - 44, contentWidth, 40}, 15, palette.sub);
    for (std::size_t i = 0; i < answerButtons.size(); ++i) {
        int color = !state.game.choice                        ? -1
                    : Game::standards[i] == c.year            ? palette.good
                    : Game::standards[i] == state.game.choice ? palette.bad
                                                              : -1;
        button(answerButtons[i], {contentLeft + (bw + 12) * static_cast<float>(i), y, bw, 57},
               standard(Game::standards[i]), false, color, 21);
    }
    if (state.game.choice)
        button(Button::Next, {clientWidth / 2 - 115, y + 67, 230, 38},
               state.game.pos + 1 == state.game.end && (!state.game.review || ok) ? L"Итоги   ·   Enter"
                                                                                  : L"Дальше   ·   Enter",
               true);
    else
        label(L"Клавиши  1 – 5", {contentLeft, y + 64, contentWidth, 32}, 14, palette.sub);
    if (draggingCard) {
        POINT pt;
        GetCursorPos(&pt);
        ScreenToClient(win, &pt);
        Gdiplus::RectF tag(std::clamp(pt.x / scale - 120, 4.f, clientWidth - 244), pt.y / scale - 53, 240, 43);
        box(tag, 12, palette.tint, palette.accent);
        label(c.term, tag, 16, palette.accent, true);
    }
}
void Application::drawProfile() {
    float y = clientHeight / 2 - 183;
    box({contentLeft, y, contentWidth, 409}, 23, palette.surface, palette.line);
    drawAvatar(contentLeft + 71, y + 66, 40, Button::ChangeAvatar);
    label(L"Фамилия, имя, отчество", {contentLeft + 128, y + 17, contentWidth - 318, 32}, 16, palette.sub, true,
          false, true);
    bounds(Button::NameField) = {contentLeft + 128, y + 54, contentWidth - 318, 50};
    box(bounds(Button::NameField), 12, palette.bg,
        GetFocus() == edit || hoveredButton == Button::NameField ? palette.accent : palette.line);
    button(Button::UploadAvatar, {contentLeft + contentWidth - 176, y + 20, 143, 39}, L"Загрузить", false, -1,
           15);
    if (pictures.custom)
        button(Button::ResetAvatar, {contentLeft + contentWidth - 176, y + 67, 143, 39}, L"Вернуть кота", false,
               -1, 14);
    else
        label(L"PNG или SVG", {contentLeft + contentWidth - 176, y + 67, 143, 39}, 14, palette.sub);
    label(L"Верно с первой попытки", {contentLeft + 31, y + 126, contentWidth - 230, 36}, 21, palette.ink, true,
          false, true);
    label(std::to_wstring(state.game.correct()) + L" из " + std::to_wstring(Game::cardCount),
          {contentLeft + contentWidth - 177, y + 125, 149, 38}, 24, palette.accent, true);
    bar(contentLeft + 34, y + 175, contentWidth - 68, state.game.correct(), Game::cardCount);
    label(L"Отвечено   " + std::to_wstring(state.game.answered()) + L"     ·     Ошибок   " +
              std::to_wstring(state.game.answered() - state.game.correct()),
          {contentLeft + 31, y + 196, contentWidth - 62, 28}, 16, palette.sub, false, false, true);
    float w = (contentWidth - 68) / 5;
    for (std::size_t i = 0; i < answerButtons.size(); ++i) {
        float x = contentLeft + 34 + w * static_cast<float>(i);
        int n = 0;
        for (auto c : deck)
            if (c.year == Game::standards[i])
                ++n;
        box({x + 2, y + 242, w - 4, 74}, 12, palette.bg);
        label(standard(Game::standards[i]), {x, y + 250, w, 27}, 15, palette.sub, true);
        label(std::to_wstring(state.game.correct(Game::standards[i])) + L" / " + std::to_wstring(n),
              {x, y + 278, w, 30}, 19, palette.ink, true);
    }
    button(Button::Restart, {contentLeft + 34, y + 339, 194, 45}, L"Начать заново");
    button(Button::Save, {contentLeft + contentWidth - 226, y + 339, 192, 45}, L"Сохранить", true);
}
void Application::draw() {
    for (auto &r : zones)
        r = Gdiplus::RectF();
    palette = palettes[state.theme];
    graphics->Clear(col(palette.bg));
    graphics->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics->SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    graphics->ScaleTransform(scale, scale);
    float t = std::max(12.f, clientHeight / 2 - 343);
    if (page == Page::Profile)
        t = std::max(10.f, clientHeight / 2 - 248);
    cat(contentLeft + 23, t + 23, 46);
    label(page == Page::Profile ? L"Личный кабинет" : L"CatCards",
          {contentLeft + 66, t, contentWidth - 200, 46}, 24, palette.ink, true, false, true);
    if (page == Page::Profile)
        button(Button::BackToGame, {contentLeft + contentWidth - 117, t, 117, 46}, L"К игре");
    else {
        bounds(Button::Settings) = {contentLeft + contentWidth - 105, t, 46, 46};
        gear(contentLeft + contentWidth - 82, t + 23);
        drawAvatar(contentLeft + contentWidth - 24, t + 23, 23, Button::Profile);
    }
    if (page == Page::Profile)
        drawProfile();
    else
        drawGame();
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
    // Keep pasted parts of a full name separated, even when they came from a spreadsheet.
    for (int i = 0; i < count; ++i)
        if (text[i] < 32 || (text[i] >= 127 && text[i] <= 159))
            text[i] = L' ';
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
    hoveredButton = Button::None;
    layout();
}
