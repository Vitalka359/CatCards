#include "diagnostics.h"
#include <cstdio>
#include <vector>
namespace diag {
namespace {
HWND owner{};
std::wstring pending;
struct RecentError {
    std::wstring message;
    ULONGLONG time = 0;
};
RecentError recent[16];
unsigned cursor = 0;
bool displaying = false;
std::wstring logError(const std::wstring &text) {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    wchar_t when[48]{};
    swprintf(when, 48, L"%04d-%02d-%02d %02d:%02d:%02d ", now.wYear, now.wMonth, now.wDay, now.wHour,
             now.wMinute, now.wSecond);
    auto line = when + text + L"\r\n";
    OutputDebugStringW(line.c_str());
    wchar_t base[MAX_PATH]{};
    auto n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return {};
    std::wstring folder = std::wstring(base) + L"\\CatCards";
    if (!CreateDirectoryW(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        return {};
    auto path = folder + L"\\errors.log";
    WIN32_FILE_ATTRIBUTE_DATA info{};
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &info) &&
        (info.nFileSizeHigh || info.nFileSizeLow >= 1024 * 1024))
        MoveFileExW(path.c_str(), (path + L".1").c_str(), MOVEFILE_REPLACE_EXISTING);
    int bytes = WideCharToMultiByte(CP_UTF8, 0, line.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (bytes <= 1)
        return {};
    std::vector<char> utf8(bytes);
    if (!WideCharToMultiByte(CP_UTF8, 0, line.c_str(), -1, utf8.data(), bytes, nullptr, nullptr))
        return {};
    HANDLE file = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return {};
    DWORD written{};
    bool ok = WriteFile(file, utf8.data(), bytes - 1, &written, nullptr) && written == DWORD(bytes - 1);
    CloseHandle(file);
    return ok ? L"%LOCALAPPDATA%\\CatCards\\errors.log" : L"";
}
std::wstring withLog(const std::wstring &text) {
    auto path = logError(text);
    return text + (path.empty() ? L"\n\nЖурнал недоступен." : L"\n\nЖурнал: " + path);
}
} // namespace
void attach(HWND h) { owner = h; }
std::wstring systemMessage(const wchar_t *operation, DWORD code) {
    wchar_t msg[768]{}, number[48]{};
    if (code)
        FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0, msg, 768,
                       nullptr);
    swprintf(number, 48, L" (0x%08lX)", code);
    return std::wstring(operation) + L"\n" + (*msg ? msg : L"Система не предоставила описание ошибки.") +
           number;
}
void fatal(const std::wstring &text) {
    MessageBoxW(owner, withLog(text).c_str(), L"CatCards — ошибка", MB_OK | MB_ICONERROR);
}
void displayPending() {
    if (pending.empty() || displaying)
        return;
    displaying = true;
    std::wstring message;
    message.swap(pending);
    MessageBoxW(owner, message.c_str(), L"CatCards — предупреждение", MB_OK | MB_ICONWARNING);
    displaying = false;
}
void report(const std::wstring &text) {
    auto tick = GetTickCount64();
    for (auto &entry : recent)
        if (entry.message == text && tick - entry.time < 15000)
            return;
    recent[cursor++ % 16] = {text, tick};
    auto message = withLog(text);
    if (displaying)
        return;
    if (!pending.empty()) {
        if (pending.size() < 1500)
            pending += L"\n\n" + text;
        return;
    }
    pending = message;
    // Never enter a modal loop in the middle of painting or resizing.
    if (!owner || !PostMessageW(owner, notification, 0, 0))
        displayPending();
}
void system(const wchar_t *op, DWORD code) { report(systemMessage(op, code)); }
void graphics(const wchar_t *op, int status) {
    if (!status)
        return;
    constexpr const wchar_t *reasons[] = {L"",
                                          L"Ошибка графической подсистемы",
                                          L"Неверный параметр",
                                          L"Недостаточно памяти",
                                          L"Объект занят",
                                          L"Недостаточный буфер",
                                          L"Операция не реализована",
                                          L"Ошибка Windows",
                                          L"Некорректное состояние",
                                          L"Отменено",
                                          L"Файл не найден",
                                          L"Переполнение",
                                          L"Нет доступа",
                                          L"Неизвестный формат изображения"};
    report(std::wstring(op) + L"\nGDI+ (" + std::to_wstring(status) + L"): " +
           (status > 0 && status < 14 ? reasons[status] : L"Сбой графической операции"));
}
} // namespace diag
