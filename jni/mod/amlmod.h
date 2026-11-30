#pragma once
#include <stdint.h>
#include <stddef.h>

#ifndef __AML
#define __AML
typedef void* (*SymFunc)(void* handle, const char* sym);
typedef bool (*HookFunc)(void* handle, void* fnAddr, void* fnDetour, void** fnOrig);

struct IAML {
    void* (*GetSym)(void* handle, const char* sym);
    bool (*Hook)(void* handle, void* fnAddr, void* fnDetour, void** fnOrig);
    void (*HookPLT)(void* handle, void* fnAddr, void* fnDetour, void** fnOrig);
};
#endif

#define AML_PLUGIN_ID(id, name, ver, author) \
    extern "C" const char* GetID() { return id; } \
    extern "C" const char* GetName() { return name; } \
    extern "C" const char* GetVersion() { return ver; } \
    extern "C" const char* GetAuthor() { return author; }

#define ONMODLOAD() extern "C" void OnModLoad()

inline void* aml = nullptr;
