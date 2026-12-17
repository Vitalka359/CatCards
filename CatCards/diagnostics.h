#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>

namespace diag {
constexpr UINT notification = WM_APP + 7;
void attach(HWND owner);
void displayPending();
std::wstring systemMessage(const wchar_t *operation, DWORD code);
void report(const std::wstring &text);
void system(const wchar_t *operation, DWORD code = GetLastError());
void graphics(const wchar_t *operation, int status);
void fatal(const std::wstring &text);
} // namespace diag
