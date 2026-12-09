#include "resolve/AssetHookResolver.h"

#include "memory/PreloaderSymbols.h"

#include <dlfcn.h>

namespace noadservers::resolve {
namespace {

void* resolveAndroidSymbol(char const* name) {
    if (void* sym = dlsym(RTLD_DEFAULT, name)) {
        return sym;
    }
    if (void* lib = dlopen("libandroid.so", RTLD_NOW | RTLD_NOLOAD)) {
        return dlsym(lib, name);
    }
    if (void* lib = dlopen("libandroid.so", RTLD_NOW)) {
        return dlsym(lib, name);
    }
    return nullptr;
}

} // namespace

AssetApiTargets resolveAssetApiTargets() {
    AssetApiTargets out;
    out.assetManagerOpen = resolveAndroidSymbol("AAssetManager_open");
    out.assetGetLength   = resolveAndroidSymbol("AAsset_getLength");
    out.assetGetLength64 = resolveAndroidSymbol("AAsset_getLength64");
    out.assetRead        = resolveAndroidSymbol("AAsset_read");
    out.assetSeek64      = resolveAndroidSymbol("AAsset_seek64");
    out.assetOpenFd      = resolveAndroidSymbol("AAsset_openFileDescriptor");
    out.assetOpenFd64    = resolveAndroidSymbol("AAsset_openFileDescriptor64");
    out.assetClose       = resolveAndroidSymbol("AAsset_close");
    return out;
}

PreloaderHookApi resolvePreloaderHookApi() {
    PreloaderHookApi out;
    out.hook   = memory::resolvePreloaderSymbol<PreloaderHookApi::HookFn>("pl_hook");
    out.unhook = memory::resolvePreloaderSymbol<PreloaderHookApi::UnhookFn>("pl_unhook");
    return out;
}

} // namespace noadservers::resolve
