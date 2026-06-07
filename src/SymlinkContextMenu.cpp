#include "SymlinkContextMenu.h"

#include <shellapi.h>

extern HMODULE g_hModule;

namespace {

constexpr UINT kCmdPasteAsSymlink = 0;
constexpr wchar_t kMenuText[] = L"Paste as Symlink";
constexpr wchar_t kHelperExeName[] = L"SymlinkHelper.exe";

bool PathIsDirectory(const std::wstring& path) {
    const DWORD attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::wstring QuoteArg(const std::wstring& value) {
    return L"\"" + value + L"\"";
}

} // namespace

IFACEMETHODIMP SymlinkContextMenu::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv) {
        return E_POINTER;
    }

    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IContextMenu)) {
        *ppv = static_cast<IContextMenu*>(this);
        AddRef();
        return S_OK;
    }
    if (IsEqualIID(riid, IID_IShellExtInit)) {
        *ppv = static_cast<IShellExtInit*>(this);
        AddRef();
        return S_OK;
    }

    return E_NOINTERFACE;
}

IFACEMETHODIMP_(ULONG) SymlinkContextMenu::AddRef() {
    return InterlockedIncrement(&refCount_);
}

IFACEMETHODIMP_(ULONG) SymlinkContextMenu::Release() {
    const long count = InterlockedDecrement(&refCount_);
    if (count == 0) {
        delete this;
    }
    return count;
}

IFACEMETHODIMP SymlinkContextMenu::Initialize(LPCITEMIDLIST pidlFolder, IDataObject*, HKEY) {
    folderPath_[0] = L'\0';
    if (pidlFolder && SHGetPathFromIDListW(pidlFolder, folderPath_)) {
        return S_OK;
    }
    return E_FAIL;
}

bool SymlinkContextMenu::HasClipboardFiles() {
    std::vector<std::wstring> files;
    return GetClipboardFileList(files);
}

bool SymlinkContextMenu::GetClipboardFileList(std::vector<std::wstring>& files) {
    files.clear();
    if (!OpenClipboard(nullptr)) {
        return false;
    }

    const HDROP drop = static_cast<HDROP>(GetClipboardData(CF_HDROP));
    if (!drop) {
        CloseClipboard();
        return false;
    }

    const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
    files.reserve(count);
    for (UINT i = 0; i < count; ++i) {
        wchar_t path[MAX_PATH] = {};
        if (DragQueryFileW(drop, i, path, MAX_PATH) == 0) {
            continue;
        }
        files.emplace_back(path);
    }

    CloseClipboard();
    return !files.empty();
}

IFACEMETHODIMP SymlinkContextMenu::QueryContextMenu(
    HMENU hMenu,
    UINT indexMenu,
    UINT idCmdFirst,
    UINT,
    UINT uFlags) {
    if (uFlags & CMF_DEFAULTONLY) {
        return MAKE_HRESULT(SEVERITY_SUCCESS, FACILITY_NULL, 0);
    }

    if (folderPath_[0] == L'\0' || !HasClipboardFiles()) {
        return MAKE_HRESULT(SEVERITY_SUCCESS, FACILITY_NULL, 0);
    }

    InsertMenuW(
        hMenu,
        indexMenu,
        MF_STRING | MF_BYPOSITION,
        idCmdFirst + kCmdPasteAsSymlink,
        kMenuText);

    return MAKE_HRESULT(SEVERITY_SUCCESS, FACILITY_NULL, 1);
}

IFACEMETHODIMP SymlinkContextMenu::InvokeCommand(LPCMINVOKECOMMANDINFO pici) {
    if (!pici) {
        return E_INVALIDARG;
    }

    if (HIWORD(pici->lpVerb)) {
        if (lstrcmpiA(pici->lpVerb, "PasteAsSymlink") != 0) {
            return E_INVALIDARG;
        }
    } else if (LOWORD(pici->lpVerb) != kCmdPasteAsSymlink) {
        return E_INVALIDARG;
    }

    ExecutePasteAsSymlink();
    return S_OK;
}

IFACEMETHODIMP SymlinkContextMenu::GetCommandString(UINT_PTR idCmd, UINT uType, UINT*, LPSTR pszName, UINT cchMax) {
    if (idCmd != kCmdPasteAsSymlink) {
        return E_INVALIDARG;
    }

    switch (uType) {
    case GCS_HELPTEXTA:
        if (!pszName || cchMax == 0) {
            return E_INVALIDARG;
        }
        StringCchCopyA(pszName, cchMax, "Create symbolic links to the copied items in this folder");
        return S_OK;
    case GCS_HELPTEXTW:
        if (!pszName || cchMax == 0) {
            return E_INVALIDARG;
        }
        StringCchCopyW(reinterpret_cast<PWSTR>(pszName), cchMax, L"Create symbolic links to the copied items in this folder");
        return S_OK;
    case GCS_VERBA:
        if (!pszName || cchMax == 0) {
            return E_INVALIDARG;
        }
        StringCchCopyA(pszName, cchMax, "PasteAsSymlink");
        return S_OK;
    case GCS_VERBW:
        if (!pszName || cchMax == 0) {
            return E_INVALIDARG;
        }
        StringCchCopyW(reinterpret_cast<PWSTR>(pszName), cchMax, L"PasteAsSymlink");
        return S_OK;
    default:
        return E_NOTIMPL;
    }
}

bool SymlinkContextMenu::IsRunAsAdmin() {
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

bool SymlinkContextMenu::GetHelperPath(std::wstring& helperPath) {
    wchar_t modulePath[MAX_PATH] = {};
    if (!GetModuleFileNameW(g_hModule, modulePath, MAX_PATH)) {
        return false;
    }

    if (!PathRemoveFileSpecW(modulePath)) {
        return false;
    }

    helperPath = modulePath;
    helperPath += L"\\";
    helperPath += kHelperExeName;
    return PathFileExistsW(helperPath.c_str()) != FALSE;
}

bool SymlinkContextMenu::CreateSymlinkAt(
    const std::wstring& linkPath,
    const std::wstring& targetPath,
    bool isDirectory) {
    const DWORD flags = isDirectory ? SYMBOLIC_LINK_FLAG_DIRECTORY : 0;
    if (CreateSymbolicLinkW(linkPath.c_str(), targetPath.c_str(), flags)) {
        return true;
    }

    const DWORD error = GetLastError();
    return error == ERROR_ALREADY_EXISTS;
}

bool SymlinkContextMenu::BuildLinkPath(
    const std::wstring& folder,
    const std::wstring& sourcePath,
    std::wstring& linkPath) {
    const wchar_t* fileName = PathFindFileNameW(sourcePath.c_str());
    if (!fileName || fileName[0] == L'\0') {
        return false;
    }

    wchar_t combined[MAX_PATH] = {};
    if (FAILED(StringCchCopyW(combined, MAX_PATH, folder.c_str()))) {
        return false;
    }
    if (!PathAppendW(combined, fileName)) {
        return false;
    }

    linkPath = combined;
    return true;
}

bool SymlinkContextMenu::LaunchElevatedHelper(
    const std::wstring& targetFolder,
    const std::vector<std::wstring>& sources) {
    std::wstring helperPath;
    if (!GetHelperPath(helperPath)) {
        return false;
    }

    std::wstring params = QuoteArg(targetFolder);
    for (const auto& source : sources) {
        params += L" ";
        params += QuoteArg(source);
    }

    SHELLEXECUTEINFOW sei = {};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    sei.lpVerb = L"runas";
    sei.lpFile = helperPath.c_str();
    sei.lpParameters = params.c_str();
    sei.nShow = SW_HIDE;

    if (!ShellExecuteExW(&sei)) {
        return false;
    }

    if (sei.hProcess) {
        WaitForSingleObject(sei.hProcess, INFINITE);
        CloseHandle(sei.hProcess);
    }

    return true;
}

void SymlinkContextMenu::ExecutePasteAsSymlink() const {
    std::vector<std::wstring> sources;
    if (!GetClipboardFileList(sources) || folderPath_[0] == L'\0') {
        return;
    }

    const std::wstring targetFolder = folderPath_;

    if (!IsRunAsAdmin()) {
        LaunchElevatedHelper(targetFolder, sources);
        return;
    }

    std::vector<std::wstring> failedSources;
    for (const auto& source : sources) {
        std::wstring linkPath;
        if (!BuildLinkPath(targetFolder, source, linkPath)) {
            continue;
        }

        if (PathFileExistsW(linkPath.c_str())) {
            continue;
        }

        const bool isDirectory = PathIsDirectory(source);
        if (!CreateSymlinkAt(linkPath, source, isDirectory)) {
            failedSources.push_back(source);
        }
    }

    if (!failedSources.empty()) {
        LaunchElevatedHelper(targetFolder, failedSources);
    }
}
