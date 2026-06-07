#pragma once

#include "pch.h"

extern HMODULE g_hModule;

HRESULT RegisterShellExtension(const wchar_t* modulePath);
HRESULT UnregisterShellExtension();
