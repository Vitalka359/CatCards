#include "avatar_storage.h"
#include "diagnostics.h"
#include <shlobj.h>
#include <string>

namespace avatar {
namespace {
constexpr wchar_t registryKey[] = L"Software\\Vitalka359\\CatCards";
constexpr DWORD pictureSize = sizeof(Picture);

bool missing(LONG error) { return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND; }

std::wstring directory() {
    PWSTR root = nullptr;
    const HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &root);
    std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> folder(root, CoTaskMemFree);
    if (FAILED(result)) {
        diag::system(L"Поиск папки LocalAppData", result);
        return {};
    }
    return std::wstring(folder.get()) + L"\\CatCards";
}

bool removeRegistryPicture() {
    const LONG error = RegDeleteKeyValueW(HKEY_CURRENT_USER, registryKey, L"Avatar1");
    if (!error || missing(error))
        return true;
    diag::system(L"Удаление прежнего аватара из реестра", error);
    return false;
}

bool writePicture(const std::wstring &folder, const Picture &picture) {
    if (!CreateDirectoryW(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        diag::system(L"Создание папки для аватара");
        return false;
    }
    const auto path = folder + L"\\avatar.bin";
    const auto temp = path + L"." + std::to_wstring(GetCurrentProcessId()) + L"." +
                      std::to_wstring(GetTickCount64()) + L".tmp";
    HANDLE file =
        CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        diag::system(L"Создание временного файла аватара");
        return false;
    }
    DWORD written = 0;
    DWORD error = ERROR_SUCCESS;
    if (!WriteFile(file, &picture, pictureSize, &written, nullptr))
        error = GetLastError();
    else if (written != pictureSize)
        error = ERROR_WRITE_FAULT;
    else if (!FlushFileBuffers(file))
        error = GetLastError();
    if (!CloseHandle(file) && !error)
        error = GetLastError();
    if (!error && !MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        error = GetLastError();
    if (!error)
        return true;
    DeleteFileW(temp.c_str());
    diag::system(L"Запись файла аватара", error);
    return false;
}

std::unique_ptr<Picture> importPicture(const std::wstring &folder) {
    auto picture = std::make_unique<Picture>();
    DWORD size = pictureSize;
    const LONG error = RegGetValueW(HKEY_CURRENT_USER, registryKey, L"Avatar1", RRF_RT_REG_BINARY, nullptr,
                                    picture.get(), &size);
    if (missing(error))
        return {};
    if (error != ERROR_SUCCESS && error != ERROR_MORE_DATA) {
        diag::system(L"Чтение аватара из реестра", error);
        return {};
    }
    if (error == ERROR_MORE_DATA || !validPicture(*picture, size)) {
        diag::report(L"Старый аватар повреждён. Используется стандартное изображение.");
        removeRegistryPicture();
        return {};
    }
    if (writePicture(folder, *picture))
        removeRegistryPicture();
    return picture;
}
} // namespace

std::unique_ptr<Picture> loadPicture() {
    const auto folder = directory();
    if (folder.empty())
        return {};
    const auto path = folder + L"\\avatar.bin";
    auto picture = std::make_unique<Picture>();
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        if (missing(error))
            return importPicture(folder);
        diag::system(L"Открытие файла аватара", error);
        return {};
    }
    LARGE_INTEGER size{};
    DWORD count = 0, error = ERROR_SUCCESS;
    if (!GetFileSizeEx(file, &size))
        error = GetLastError();
    else if (size.QuadPart != pictureSize)
        error = ERROR_INVALID_DATA;
    else if (!ReadFile(file, picture.get(), pictureSize, &count, nullptr))
        error = GetLastError();
    else if (!validPicture(*picture, count))
        error = ERROR_INVALID_DATA;
    CloseHandle(file);
    if (error) {
        diag::system(L"Чтение файла аватара. Используется стандартное изображение.", error);
        return {};
    }
    return picture;
}

bool savePicture(const Picture *picture) {
    const auto folder = directory();
    if (folder.empty())
        return false;
    if (picture)
        return writePicture(folder, *picture);
    // A failed import must not bring the previous picture back after a reset.
    if (!removeRegistryPicture())
        return false;
    const auto path = folder + L"\\avatar.bin";
    if (DeleteFileW(path.c_str()))
        return true;
    const DWORD error = GetLastError();
    if (missing(error))
        return true;
    diag::system(L"Сброс аватара", error);
    return false;
}
} // namespace avatar
