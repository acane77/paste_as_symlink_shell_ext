#include "ClassFactory.h"
#include "SymlinkContextMenu.h"

IFACEMETHODIMP ClassFactory::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv) {
        return E_POINTER;
    }

    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IClassFactory)) {
        *ppv = static_cast<IClassFactory*>(this);
        AddRef();
        return S_OK;
    }

    return E_NOINTERFACE;
}

IFACEMETHODIMP_(ULONG) ClassFactory::AddRef() {
    return InterlockedIncrement(&refCount_);
}

IFACEMETHODIMP_(ULONG) ClassFactory::Release() {
    const long count = InterlockedDecrement(&refCount_);
    if (count == 0) {
        delete this;
    }
    return count;
}

IFACEMETHODIMP ClassFactory::CreateInstance(IUnknown* outer, REFIID riid, void** ppv) {
    if (!ppv) {
        return E_POINTER;
    }

    *ppv = nullptr;
    if (outer) {
        return CLASS_E_NOAGGREGATION;
    }

    auto* menu = new (std::nothrow) SymlinkContextMenu();
    if (!menu) {
        return E_OUTOFMEMORY;
    }

    const HRESULT hr = menu->QueryInterface(riid, ppv);
    menu->Release();
    return hr;
}

IFACEMETHODIMP ClassFactory::LockServer(BOOL lock) {
    if (lock) {
        InterlockedIncrement(&g_moduleRefCount);
    } else {
        InterlockedDecrement(&g_moduleRefCount);
    }
    return S_OK;
}
