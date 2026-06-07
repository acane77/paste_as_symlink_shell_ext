#include "pch.h"

#include <shellapi.h>

namespace {

bool PathIsDirectory(const std::wstring& path) {
    const DWORD attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::wstring UnquoteArg(const std::wstring& value) {
    if (value.size() >= 2 && value.front() == L'"' && value.back() == L'"') {
        return value.substr(1, value.size() - 2);
    }
    return value;
}

bool ParseCommandLine(int argc, wchar_t* argv[], std::wstring& targetFolder, std::vector<std::wstring>& sources) {
    if (argc < 3) {
        return false;
    }

    targetFolder = UnquoteArg(argv[1]);
    for (int i = 2; i < argc; ++i) {
        sources.push_back(UnquoteArg(argv[i]));
    }

    return !targetFolder.empty() && !sources.empty();
}

bool BuildLinkPath(const std::wstring& folder, const std::wstring& sourcePath, std::wstring& linkPath) {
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

bool CreateSymlinkAt(const std::wstring& linkPath, const std::wstring& targetPath, bool isDirectory) {
    const DWORD flags = isDirectory ? SYMBOLIC_LINK_FLAG_DIRECTORY : 0;
    if (CreateSymbolicLinkW(linkPath.c_str(), targetPath.c_str(), flags)) {
        return true;
    }

    return GetLastError() == ERROR_ALREADY_EXISTS;
}

void ShowError(const std::wstring& message) {
    MessageBoxW(nullptr, message.c_str(), L"Paste as Symlink", MB_OK | MB_ICONERROR);
}

} // namespace

int wmain(int argc, wchar_t* argv[]) {
    std::wstring targetFolder;
    std::vector<std::wstring> sources;
    if (!ParseCommandLine(argc, argv, targetFolder, sources)) {
        ShowError(L"Usage: SymlinkHelper.exe \"<target folder>\" \"<source path>\" [more sources...]");
        return 1;
    }

    if (!PathIsDirectory(targetFolder)) {
        ShowError(L"The target folder does not exist.");
        return 1;
    }

    int failureCount = 0;
    for (const auto& source : sources) {
        if (!PathFileExistsW(source.c_str())) {
            ++failureCount;
            continue;
        }

        std::wstring linkPath;
        if (!BuildLinkPath(targetFolder, source, linkPath)) {
            ++failureCount;
            continue;
        }

        if (PathFileExistsW(linkPath.c_str())) {
            continue;
        }

        const bool isDirectory = PathIsDirectory(source);
        if (!CreateSymlinkAt(linkPath, source, isDirectory)) {
            ++failureCount;
        }
    }

    if (failureCount > 0) {
        ShowError(L"One or more symbolic links could not be created.");
        return 1;
    }

    return 0;
}
