#pragma once

#include <windows.h>
#include <cstdio>
#include <new>

namespace Unreal {

template <class T>
T Symbol(HMODULE module, const char* name) {
    return module ? reinterpret_cast<T>(GetProcAddress(module, name)) : nullptr;
}

inline HMODULE Module(const wchar_t* part) {
    wchar_t name[128]{};
    swprintf_s(name, L"FactoryGameSteam-%ls-Win64-Shipping.dll", part);
    return GetModuleHandleW(name);
}

using Allocate = void* (*)(size_t, uint32_t);
using FreeMemory = void (*)(void*);
inline FreeMemory Free{};

// IModuleInterface vtable for the supported modular Win64 game build.
class ModuleInterface {
public:
    virtual ~ModuleInterface() = default;
    virtual void StartupModule() = 0;
    virtual void PreUnloadCallback() {}
    virtual void PostLoadCallback() {}
    virtual void ShutdownModule() = 0;
    virtual bool SupportsDynamicReloading() { return false; }
    virtual bool SupportsAutomaticShutdown() { return true; }
    virtual bool IsGameModule() const { return false; }

    static void operator delete(void* memory) noexcept { Free(memory); }
};

template <class ModuleType>
ModuleInterface* Initialize() {
    const auto core = Module(L"Core");
    const auto allocate = Symbol<Allocate>(core, "?Malloc@FMemory@@SAPEAX_KI@Z");
    Free = Symbol<FreeMemory>(core, "?Free@FMemory@@SAXPEAX@Z");
    if (!allocate || !Free) return nullptr;
    return ::new (allocate(sizeof(ModuleType), alignof(ModuleType))) ModuleType;
}
}
