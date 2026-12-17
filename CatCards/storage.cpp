#include "storage.h"
#include "diagnostics.h"

namespace {
using namespace session;
constexpr wchar_t path[] = L"Software\\Vitalka359\\CatCards";
constexpr const wchar_t *slots[] = {L"Session2A", L"Session2B"};
Read readSlot(const wchar_t *name, bool old = false) {
    Bytes bytes(2048);
    DWORD size = DWORD(bytes.size()), type{};
    LONG status =
        RegGetValueW(HKEY_CURRENT_USER, path, name, RRF_RT_ANY | RRF_NOEXPAND, &type, bytes.data(), &size);
    if (status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND)
        return {};
    if (status == ERROR_MORE_DATA)
        return {Result::incompatible, {}, L"Размер записи превышает поддерживаемый."};
    if (status) {
        diag::system((std::wstring(L"Не удалось прочитать ") + name).c_str(), status);
        return {Result::inaccessible, {}, L"Ошибка доступа к реестру."};
    }
    if (type != REG_BINARY)
        return {Result::corrupt, {}, L"Ожидалось двоичное значение реестра."};
    bytes.resize(size);
    return old ? legacy(bytes) : decode(bytes);
}
} // namespace
void SessionStore::load(State &target) {
    using namespace session;
    previous.clear();
    generation = 0;
    warned = false;
    Read data[] = {readSlot(slots[0]), readSlot(slots[1])};
    auto selected = select(data[0], data[1]);
    active = selected.source;
    writable = selected.writable;
    std::wstring problem;
    for (int i = 0; i < 2; i++)
        if (data[i].result != Result::valid && data[i].result != Result::missing)
            problem += std::wstring(slots[i]) + L": " + data[i].reason + L"\n";
    if (active >= 0) {
        auto &found = data[active].snapshot;
        target = found.state;
        generation = found.generation;
        if (problem.empty())
            previous = encode(found);
        if (!problem.empty())
            problem += L"Загружена исправная копия раунда. ";
    } else {
        auto old = readSlot(L"Session1", true);
        if (old.result == Result::valid) {
            target = old.snapshot.state;
            if (!problem.empty())
                problem += L"Восстановлено сохранение предыдущей версии. ";
        } else if (old.result != Result::missing) {
            problem += std::wstring(L"Session1: ") + old.reason + L"\n";
            if (old.result != Result::corrupt)
                writable = false;
        }
        if (!problem.empty() && old.result != Result::valid) {
            if (writable)
                writable =
                    MessageBoxW(
                        nullptr,
                        (problem +
                         L"Начать новый раунд с автосохранением? «Нет» оставит старые записи без изменений.")
                            .c_str(),
                        L"CatCards — восстановление", MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) == IDYES;
            if (writable)
                problem.clear();
        }
    }
    if (!writable)
        problem += L"Автосохранение отключено до перезапуска, чтобы не перезаписать данные.";
    if (!problem.empty())
        diag::report(problem);
}
bool SessionStore::save(const State &state) {
    using namespace session;
    if (!writable) {
        if (!warned)
            diag::report(L"Сохранение отключено для защиты недоступных данных. Изменения действуют только до "
                         L"закрытия игры.");
        warned = true;
        return false;
    }
    if (auto why = validate(state)) {
        diag::report(std::wstring(L"Раунд не сохранён. ") + why);
        return false;
    }
    if (generation == UINT64_MAX) {
        diag::report(L"Исчерпан счётчик сохранений. Предыдущая запись сохранена.");
        return false;
    }
    if (!warned && active >= 0 && encode({state, generation}) == previous)
        return true;
    auto bytes = encode({state, generation + 1});
    const int next = active == 0 ? 1 : 0;
    LONG status =
        RegSetKeyValueW(HKEY_CURRENT_USER, path, slots[next], REG_BINARY, bytes.data(), DWORD(bytes.size()));
    const bool verify = !status;
    if (!status) {
        Bytes check(bytes.size());
        DWORD count = DWORD(check.size());
        status = RegGetValueW(HKEY_CURRENT_USER, path, slots[next], RRF_RT_REG_BINARY, nullptr, check.data(),
                              &count);
        if (!status && (count != bytes.size() || bytes != check))
            status = ERROR_INVALID_DATA;
    }
    if (status) {
        diag::system(
            verify ? L"Проверка записанного раунда не удалась. Прошлая копия не изменена."
                   : L"Не удалось записать прогресс. Проверьте доступ к HKCU\\Software\\Vitalka359\\CatCards.",
            status);
        warned = true;
        return false;
    }
    warned = false;
    active = next;
    ++generation;
    previous = std::move(bytes);
    return true;
}
