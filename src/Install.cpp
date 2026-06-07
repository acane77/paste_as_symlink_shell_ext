#include "pch.h"

#include "guid.h"

#include <objbase.h>
#include <shellapi.h>

namespace {

constexpr wchar_t kProductName[] = L"SymlinkContextMenu";
constexpr wchar_t kProductKey[] = L"Software\\SymlinkContextMenu";
constexpr wchar_t kDllName[] = L"SymlinkContextMenu.dll";
constexpr wchar_t kHelperName[] = L"SymlinkHelper.exe";

bool IsRunAsAdmin() {
    BOOL isAdmin = FALSE;
    PSID adminGroup = nullptr;
    SID_IDENTIFIER_AUTHORITY ntAuthority = SECURITY_NT_AUTHORITY;
    if (!AllocateAndInitializeSid(
            &ntAuthority,
            2,
            SECURITY_BUILTIN_DOMAIN_RID,
            DOMAIN_ALIAS_RID_ADMINS,
            0, 0, 0, 0, 0, 0,
            &adminGroup)) {
        return false;
    }

    CheckTokenMembership(nullptr, adminGroup, &isAdmin);
    FreeSid(adminGroup);
    return isAdmin != FALSE;
}

bool RelaunchElevated(int argc, wchar_t* argv[]) {
    wchar_t selfPath[MAX_PATH] = {};
    if (!GetModuleFileNameW(nullptr, selfPath, MAX_PATH)) {
        return false;
    }

    std::wstring params;
    for (int i = 1; i < argc; ++i) {
        if (i > 1) {
            params += L" ";
        }
        params += L"\"";
        params += argv[i];
        params += L"\"";
    }

    SHELLEXECUTEINFOW sei = {};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"runas";
    sei.lpFile = selfPath;
    sei.lpParameters = params.c_str();
    sei.nShow = SW_SHOWDEFAULT;

    if (!ShellExecuteExW(&sei)) {
        return false;
    }

    if (sei.hProcess) {
        WaitForSingleObject(sei.hProcess, INFINITE);
        CloseHandle(sei.hProcess);
    }

    return true;
}

bool GetSourceDirectory(wchar_t* buffer, DWORD bufferLength) {
    if (!GetModuleFileNameW(nullptr, buffer, bufferLength)) {
        return false;
    }
    return PathRemoveFileSpecW(buffer) != FALSE;
}

bool CopyFileIfNeeded(const std::wstring& source, const std::wstring& destination) {
    if (PathFileExistsW(destination.c_str())) {
        return true;
    }

    return CopyFileW(source.c_str(), destination.c_str(), FALSE) != FALSE;
}

bool CreateDirectoryRecursive(const std::wstring& path) {
    if (PathFileExistsW(path.c_str())) {
        return true;
    }

    return SHCreateDirectoryExW(nullptr, path.c_str(), nullptr) == ERROR_SUCCESS;
}

std::wstring GetInstallDirectory() {
    wchar_t programFiles[MAX_PATH] = {};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILES, nullptr, SHGFP_TYPE_CURRENT, programFiles))) {
        return {};
    }

    std::wstring installDir = programFiles;
    installDir += L"\\";
    installDir += kProductName;
    return installDir;
}

bool InstallFiles(const std::wstring& installDir) {
    wchar_t sourceDir[MAX_PATH] = {};
    if (!GetSourceDirectory(sourceDir, MAX_PATH)) {
        return false;
    }

    if (!CreateDirectoryRecursive(installDir)) {
        return false;
    }

    const std::wstring sourceDll = std::wstring(sourceDir) + L"\\" + kDllName;
    const std::wstring sourceHelper = std::wstring(sourceDir) + L"\\" + kHelperName;
    const std::wstring targetDll = installDir + L"\\" + kDllName;
    const std::wstring targetHelper = installDir + L"\\" + kHelperName;

    if (!CopyFileIfNeeded(sourceDll, targetDll)) {
        return false;
    }
    if (!CopyFileIfNeeded(sourceHelper, targetHelper)) {
        return false;
    }

    return true;
}

HRESULT RegisterInstalledDll(const std::wstring& installDir) {
    const std::wstring dllPath = installDir + L"\\" + kDllName;

    HMODULE module = LoadLibraryW(dllPath.c_str());
    if (!module) {
        return HRESULT_FROM_WIN32(GetLastError());
    }

    using DllRegisterServerFn = HRESULT(WINAPI*)();
    auto registerServer = reinterpret_cast<DllRegisterServerFn>(GetProcAddress(module, "DllRegisterServer"));
    if (!registerServer) {
        FreeLibrary(module);
        return HRESULT_FROM_WIN32(GetLastError());
    }

    const HRESULT hr = registerServer();
    FreeLibrary(module);
    return hr;
}

HRESULT UnregisterInstalledDll() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kProductKey, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return S_OK;
    }

    wchar_t installPath[MAX_PATH] = {};
    DWORD type = 0;
    DWORD size = sizeof(installPath);
    const LONG queryResult = RegQueryValueExW(key, L"InstallPath", nullptr, &type, reinterpret_cast<BYTE*>(installPath), &size);
    RegCloseKey(key);

    if (queryResult != ERROR_SUCCESS || type != REG_SZ) {
        return S_OK;
    }

    HMODULE module = LoadLibraryW(installPath);
    if (!module) {
        return S_OK;
    }

    using DllUnregisterServerFn = HRESULT(WINAPI*)();
    auto unregisterServer = reinterpret_cast<DllUnregisterServerFn>(GetProcAddress(module, "DllUnregisterServer"));
    HRESULT hr = S_OK;
    if (unregisterServer) {
        hr = unregisterServer();
    }

    FreeLibrary(module);
    return hr;
}

bool RemoveInstalledFiles() {
    const std::wstring installDir = GetInstallDirectory();
    if (installDir.empty()) {
        return false;
    }

    const std::wstring dllPath = installDir + L"\\" + kDllName;
    const std::wstring helperPath = installDir + L"\\" + kHelperName;

    DeleteFileW(dllPath.c_str());
    DeleteFileW(helperPath.c_str());
    RemoveDirectoryW(installDir.c_str());
    return true;
}

void PrintUsage() {
    MessageBoxW(
        nullptr,
        L"SymlinkContextMenu Installer\n\n"
        L"Install.exe install   Install the shell extension\n"
        L"Install.exe uninstall Remove the shell extension",
        L"Paste as Symlink",
        MB_OK | MB_ICONINFORMATION);
}

} // namespace

int wmain(int argc, wchar_t* argv[]) {
    if (argc < 2) {
        PrintUsage();
        return 1;
    }

    const std::wstring command = argv[1];
    if (_wcsicmp(command.c_str(), L"install") == 0) {
        if (!IsRunAsAdmin()) {
            if (!RelaunchElevated(argc, argv)) {
                MessageBoxW(nullptr, L"Administrator approval is required to install.", L"Paste as Symlink", MB_OK | MB_ICONERROR);
                return 1;
            }
            return 0;
        }

        const std::wstring installDir = GetInstallDirectory();
        if (installDir.empty() || !InstallFiles(installDir)) {
            MessageBoxW(nullptr, L"Failed to copy program files.", L"Paste as Symlink", MB_OK | MB_ICONERROR);
            return 1;
        }

        if (FAILED(RegisterInstalledDll(installDir))) {
            MessageBoxW(nullptr, L"Failed to register the shell extension.", L"Paste as Symlink", MB_OK | MB_ICONERROR);
            return 1;
        }

        MessageBoxW(
            nullptr,
            L"Installation completed.\n\n"
            L"Restart File Explorer or sign out and back in, then copy a file or folder and right-click inside a destination folder.",
            L"Paste as Symlink",
            MB_OK | MB_ICONINFORMATION);
        return 0;
    }

    if (_wcsicmp(command.c_str(), L"uninstall") == 0) {
        if (!IsRunAsAdmin()) {
            if (!RelaunchElevated(argc, argv)) {
                MessageBoxW(nullptr, L"Administrator approval is required to uninstall.", L"Paste as Symlink", MB_OK | MB_ICONERROR);
                return 1;
            }
            return 0;
        }

        UnregisterInstalledDll();
        RemoveInstalledFiles();
        MessageBoxW(nullptr, L"Uninstallation completed.", L"Paste as Symlink", MB_OK | MB_ICONINFORMATION);
        return 0;
    }

    PrintUsage();
    return 1;
}
