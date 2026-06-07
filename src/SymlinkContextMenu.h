#pragma once

#include "pch.h"

extern long g_moduleRefCount;

class SymlinkContextMenu final : public IShellExtInit, public IContextMenu {
public:
    SymlinkContextMenu() : refCount_(1) {}

    // IUnknown
    IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
    IFACEMETHODIMP_(ULONG) AddRef() override;
    IFACEMETHODIMP_(ULONG) Release() override;

    // IShellExtInit
    IFACEMETHODIMP Initialize(LPCITEMIDLIST pidlFolder, IDataObject*, HKEY) override;

    // IContextMenu
    IFACEMETHODIMP QueryContextMenu(HMENU hMenu, UINT indexMenu, UINT idCmdFirst, UINT idCmdLast, UINT uFlags) override;
    IFACEMETHODIMP InvokeCommand(LPCMINVOKECOMMANDINFO pici) override;
    IFACEMETHODIMP GetCommandString(UINT_PTR idCmd, UINT uType, UINT*, LPSTR pszName, UINT cchMax) override;

private:
    static bool HasClipboardFiles();
    static bool GetClipboardFileList(std::vector<std::wstring>& files);
    static bool IsRunAsAdmin();
    static bool GetHelperPath(std::wstring& helperPath);
    static bool CreateSymlinkAt(const std::wstring& linkPath, const std::wstring& targetPath, bool isDirectory);
    static bool LaunchElevatedHelper(const std::wstring& targetFolder, const std::vector<std::wstring>& sources);
    static bool BuildLinkPath(const std::wstring& folder, const std::wstring& sourcePath, std::wstring& linkPath);
    void ExecutePasteAsSymlink() const;

    long refCount_;
    wchar_t folderPath_[MAX_PATH] = {};
};
