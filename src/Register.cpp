#include "Register.h"

#include "guid.h"

#include <objbase.h>

namespace {

constexpr wchar_t kHandlerName[] = L"SymlinkContextMenu";
constexpr wchar_t kProductKey[] = L"Software\\SymlinkContextMenu";

HRESULT SetRegistryString(HKEY root, const wchar_t* subKey, const wchar_t* valueName, const wchar_t* data) {
    HKEY key = nullptr;
    LONG result = RegCreateKeyExW(
        root,
        subKey,
        0,
        nullptr,
        REG_OPTION_NON_VOLATILE,
        KEY_WRITE,
        nullptr,
        &key,
        nullptr);
    if (result != ERROR_SUCCESS) {
        return HRESULT_FROM_WIN32(result);
    }

    const DWORD byteCount = static_cast<DWORD>((wcslen(data) + 1) * sizeof(wchar_t));
    result = RegSetValueExW(key, valueName, 0, REG_SZ, reinterpret_cast<const BYTE*>(data), byteCount);
    RegCloseKey(key);
    return HRESULT_FROM_WIN32(result);
}

HRESULT DeleteRegistryTree(HKEY root, const wchar_t* subKey) {
    const LONG result = RegDeleteTreeW(root, subKey);
    if (result == ERROR_FILE_NOT_FOUND) {
        return S_OK;
    }
    return HRESULT_FROM_WIN32(result);
}

HRESULT DeleteRegistryValue(HKEY root, const wchar_t* subKey, const wchar_t* valueName) {
    HKEY key = nullptr;
    LONG result = RegOpenKeyExW(root, subKey, 0, KEY_WRITE, &key);
    if (result == ERROR_FILE_NOT_FOUND) {
        return S_OK;
    }
    if (result != ERROR_SUCCESS) {
        return HRESULT_FROM_WIN32(result);
    }

    result = RegDeleteValueW(key, valueName);
    RegCloseKey(key);
    if (result == ERROR_FILE_NOT_FOUND) {
        return S_OK;
    }
    return HRESULT_FROM_WIN32(result);
}

HRESULT RegisterComServer(const wchar_t* modulePath) {
    wchar_t clsidString[64] = {};
    if (StringFromGUID2(CLSID_SymlinkContextMenu, clsidString, ARRAYSIZE(clsidString)) == 0) {
        return E_FAIL;
    }

    std::wstring clsidKey = L"CLSID\\";
    clsidKey += clsidString;

    HRESULT hr = SetRegistryString(HKEY_CLASSES_ROOT, clsidKey.c_str(), nullptr, kHandlerName);
    if (FAILED(hr)) {
        return hr;
    }

    std::wstring inprocKey = clsidKey + L"\\InprocServer32";
    hr = SetRegistryString(HKEY_CLASSES_ROOT, inprocKey.c_str(), nullptr, modulePath);
    if (FAILED(hr)) {
        return hr;
    }

    hr = SetRegistryString(HKEY_CLASSES_ROOT, inprocKey.c_str(), L"ThreadingModel", L"Apartment");
    if (FAILED(hr)) {
        return hr;
    }

    return S_OK;
}

HRESULT RegisterContextMenuHandler() {
    wchar_t clsidString[64] = {};
    if (StringFromGUID2(CLSID_SymlinkContextMenu, clsidString, ARRAYSIZE(clsidString)) == 0) {
        return E_FAIL;
    }

    const std::wstring backgroundHandlerKey =
        L"Directory\\Background\\shellex\\ContextMenuHandlers\\" + std::wstring(kHandlerName);
    HRESULT hr = SetRegistryString(HKEY_CLASSES_ROOT, backgroundHandlerKey.c_str(), nullptr, clsidString);
    if (FAILED(hr)) {
        return hr;
    }

    const std::wstring directoryHandlerKey =
        L"Directory\\shellex\\ContextMenuHandlers\\" + std::wstring(kHandlerName);
    return SetRegistryString(HKEY_CLASSES_ROOT, directoryHandlerKey.c_str(), nullptr, clsidString);
}

HRESULT UnregisterComServer() {
    wchar_t clsidString[64] = {};
    if (StringFromGUID2(CLSID_SymlinkContextMenu, clsidString, ARRAYSIZE(clsidString)) == 0) {
        return E_FAIL;
    }

    std::wstring clsidKey = L"CLSID\\";
    clsidKey += clsidString;
    return DeleteRegistryTree(HKEY_CLASSES_ROOT, clsidKey.c_str());
}

HRESULT UnregisterContextMenuHandler() {
    const std::wstring backgroundHandlerKey =
        L"Directory\\Background\\shellex\\ContextMenuHandlers\\" + std::wstring(kHandlerName);
    const std::wstring directoryHandlerKey =
        L"Directory\\shellex\\ContextMenuHandlers\\" + std::wstring(kHandlerName);

    const HRESULT backgroundHr = DeleteRegistryTree(HKEY_CLASSES_ROOT, backgroundHandlerKey.c_str());
    const HRESULT directoryHr = DeleteRegistryTree(HKEY_CLASSES_ROOT, directoryHandlerKey.c_str());
    return FAILED(backgroundHr) ? backgroundHr : directoryHr;
}

} // namespace

HRESULT RegisterShellExtension(const wchar_t* modulePath) {
    if (!modulePath || modulePath[0] == L'\0') {
        return E_INVALIDARG;
    }

    HRESULT hr = RegisterComServer(modulePath);
    if (FAILED(hr)) {
        return hr;
    }

    hr = RegisterContextMenuHandler();
    if (FAILED(hr)) {
        UnregisterComServer();
        return hr;
    }

    return SetRegistryString(HKEY_LOCAL_MACHINE, kProductKey, L"InstallPath", modulePath);
}

HRESULT UnregisterShellExtension() {
    const HRESULT handlerHr = UnregisterContextMenuHandler();
    const HRESULT comHr = UnregisterComServer();
    DeleteRegistryTree(HKEY_LOCAL_MACHINE, kProductKey);

    return FAILED(handlerHr) ? handlerHr : comHr;
}
