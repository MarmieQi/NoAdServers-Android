#include "platform/android/AssetHook.h"

#include "oreui/BundlePatcher.h"
#include "platform/android/Log.h"
#include "platform/android/NetworkHook.h"
#include "resolve/AssetHookResolver.h"

#include <android/asset_manager.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>

extern "C" {
extern unsigned char const noadservers_frontend_js[];
extern unsigned int const  noadservers_frontend_js_len;
}

namespace noadservers::platform {
namespace {

constexpr int kPlHookPriorityNormal = 200;

using OpenFn       = AAsset* (*)(AAssetManager* mgr, char const* filename, int mode);
using GetLengthFn  = off_t (*)(AAsset* asset);
using GetLength64Fn = off64_t (*)(AAsset* asset);
using ReadFn       = int (*)(AAsset* asset, void* buf, size_t count);
using Seek64Fn     = off64_t (*)(AAsset* asset, off64_t offset, int whence);
using OpenFdFn     = int (*)(AAsset* asset, off_t* outStart, off_t* outLength);
using OpenFd64Fn   = int (*)(AAsset* asset, off64_t* outStart, off64_t* outLength);
using CloseFn      = void (*)(AAsset* asset);

struct SyntheticAsset {
    std::string data;
    std::size_t cursor{0};
};

resolve::AssetApiTargets  gTargets{};
resolve::PreloaderHookApi gHookApi{};
config::ServerUiPolicy    gPolicy{};
bool                      gInstalled{false};

OpenFn        gOriginOpen{nullptr};
GetLengthFn   gOriginGetLength{nullptr};
GetLength64Fn gOriginGetLength64{nullptr};
ReadFn        gOriginRead{nullptr};
Seek64Fn      gOriginSeek64{nullptr};
OpenFdFn      gOriginOpenFd{nullptr};
OpenFd64Fn    gOriginOpenFd64{nullptr};
CloseFn       gOriginClose{nullptr};

std::mutex                                               gAssetMutex;
std::unordered_map<AAsset*, std::unique_ptr<SyntheticAsset>> gSyntheticAssets;

bool isTargetHbuiBundle(char const* filename) {
    if (!filename) return false;
    std::string_view const name{filename};
    return (name.starts_with("gui/dist/hbui/index-") || name.find("/hbui/index-") != std::string_view::npos) &&
           name.ends_with(".js");
}

std::string readWholeAsset(AAsset* asset) {
    auto const len = gOriginGetLength64 ? gOriginGetLength64(asset) : static_cast<off64_t>(gOriginGetLength(asset));
    std::string out;
    if (len > 0) {
        out.resize(static_cast<std::size_t>(len));
        std::size_t total = 0;
        while (total < out.size()) {
            int const n = gOriginRead(asset, out.data() + total, out.size() - total);
            if (n <= 0) break;
            total += static_cast<std::size_t>(n);
        }
        out.resize(total);
        return out;
    }

    char chunk[16384];
    while (true) {
        int const n = gOriginRead(asset, chunk, sizeof(chunk));
        if (n <= 0) break;
        out.append(chunk, static_cast<std::size_t>(n));
    }
    return out;
}

AAsset* detourAssetManagerOpen(AAssetManager* mgr, char const* filename, int mode) {
    AAsset* realAsset = gOriginOpen ? gOriginOpen(mgr, filename, mode) : nullptr;
    if (!realAsset || !isTargetHbuiBundle(filename)) {
        return realAsset;
    }

    installNetworkHook(gPolicy);

    std::string bundle = readWholeAsset(realAsset);
    gOriginClose(realAsset);

    std::string_view const frontendJs{
        reinterpret_cast<char const*>(noadservers_frontend_js),
        static_cast<std::size_t>(noadservers_frontend_js_len),
    };
    auto const report = oreui::patchBundleJs(bundle, gPolicy, frontendJs);
    logInfo(
        "Patched %s (size=%zu v2=%d wrap=%d ping=%d mob=%d runtime=%d missing=[%s])",
        filename,
        bundle.size(),
        report.bypassedServersV2 ? 1 : 0,
        report.wrappedServersTab ? 1 : 0,
        report.patchedHighPingWarning ? 1 : 0,
        report.patchedMobileDataWarning ? 1 : 0,
        report.injectedRuntime ? 1 : 0,
        report.missingSymbols.c_str()
    );

    auto synth = std::make_unique<SyntheticAsset>();
    synth->data = std::move(bundle);
    auto* handle = reinterpret_cast<AAsset*>(synth.get());
    {
        std::lock_guard lock(gAssetMutex);
        gSyntheticAssets.emplace(handle, std::move(synth));
    }
    return handle;
}

off_t detourAssetGetLength(AAsset* asset) {
    {
        std::lock_guard lock(gAssetMutex);
        if (auto it = gSyntheticAssets.find(asset); it != gSyntheticAssets.end()) {
            return static_cast<off_t>(it->second->data.size());
        }
    }
    return gOriginGetLength(asset);
}

off64_t detourAssetGetLength64(AAsset* asset) {
    {
        std::lock_guard lock(gAssetMutex);
        if (auto it = gSyntheticAssets.find(asset); it != gSyntheticAssets.end()) {
            return static_cast<off64_t>(it->second->data.size());
        }
    }
    return gOriginGetLength64(asset);
}

int detourAssetRead(AAsset* asset, void* buf, size_t count) {
    {
        std::lock_guard lock(gAssetMutex);
        if (auto it = gSyntheticAssets.find(asset); it != gSyntheticAssets.end()) {
            auto&      s         = *it->second;
            auto const remaining = s.cursor < s.data.size() ? s.data.size() - s.cursor : 0;
            auto const toCopy    = std::min(remaining, count);
            if (toCopy > 0 && buf) {
                std::memcpy(buf, s.data.data() + s.cursor, toCopy);
                s.cursor += toCopy;
            }
            return static_cast<int>(toCopy);
        }
    }
    return gOriginRead(asset, buf, count);
}

off64_t detourAssetSeek64(AAsset* asset, off64_t offset, int whence) {
    {
        std::lock_guard lock(gAssetMutex);
        if (auto it = gSyntheticAssets.find(asset); it != gSyntheticAssets.end()) {
            auto&         s   = *it->second;
            std::int64_t  pos = 0;
            if (whence == SEEK_SET) {
                pos = offset;
            } else if (whence == SEEK_CUR) {
                pos = static_cast<std::int64_t>(s.cursor) + offset;
            } else if (whence == SEEK_END) {
                pos = static_cast<std::int64_t>(s.data.size()) + offset;
            } else {
                return -1;
            }
            if (pos < 0 || static_cast<std::size_t>(pos) > s.data.size()) {
                return -1;
            }
            s.cursor = static_cast<std::size_t>(pos);
            return static_cast<off64_t>(s.cursor);
        }
    }
    return gOriginSeek64(asset, offset, whence);
}

int detourAssetOpenFd(AAsset* asset, off_t* outStart, off_t* outLength) {
    {
        std::lock_guard lock(gAssetMutex);
        if (gSyntheticAssets.contains(asset)) {
            return -1;
        }
    }
    return gOriginOpenFd(asset, outStart, outLength);
}

int detourAssetOpenFd64(AAsset* asset, off64_t* outStart, off64_t* outLength) {
    {
        std::lock_guard lock(gAssetMutex);
        if (gSyntheticAssets.contains(asset)) {
            return -1;
        }
    }
    return gOriginOpenFd64(asset, outStart, outLength);
}

void detourAssetClose(AAsset* asset) {
    {
        std::lock_guard lock(gAssetMutex);
        if (auto it = gSyntheticAssets.find(asset); it != gSyntheticAssets.end()) {
            gSyntheticAssets.erase(it);
            return;
        }
    }
    gOriginClose(asset);
}

template <class Fn>
bool hookOne(void* target, Fn detour, Fn& origin) {
    void* origVoid = nullptr;
    if (gHookApi.hook(target, reinterpret_cast<void*>(detour), &origVoid, kPlHookPriorityNormal) != 0) {
        return false;
    }
    origin = reinterpret_cast<Fn>(origVoid);
    return true;
}

} // namespace

bool installAssetHook(config::ServerUiPolicy const& policy) {
    gPolicy = policy;
    if (gInstalled) return true;

    gTargets = resolve::resolveAssetApiTargets();
    gHookApi = resolve::resolvePreloaderHookApi();
    if (!gTargets.valid() || !gHookApi.valid()) {
        logError("Failed to resolve Android asset or preloader hook symbols");
        return false;
    }

    if (!hookOne(gTargets.assetManagerOpen, &detourAssetManagerOpen, gOriginOpen) ||
        !hookOne(gTargets.assetGetLength, &detourAssetGetLength, gOriginGetLength) ||
        !hookOne(gTargets.assetGetLength64, &detourAssetGetLength64, gOriginGetLength64) ||
        !hookOne(gTargets.assetRead, &detourAssetRead, gOriginRead) ||
        !hookOne(gTargets.assetSeek64, &detourAssetSeek64, gOriginSeek64) ||
        (gTargets.assetOpenFd && !hookOne(gTargets.assetOpenFd, &detourAssetOpenFd, gOriginOpenFd)) ||
        !hookOne(gTargets.assetOpenFd64, &detourAssetOpenFd64, gOriginOpenFd64) ||
        !hookOne(gTargets.assetClose, &detourAssetClose, gOriginClose)) {
        logError("Failed to hook one or more AAsset functions");
        uninstallAssetHook();
        return false;
    }

    gInstalled = true;
    logInfo("NoAdServers Android asset hook installed");
    return true;
}

void uninstallAssetHook() {
    if (!gHookApi.valid()) return;
    if (gTargets.assetClose && gOriginClose) gHookApi.unhook(gTargets.assetClose, reinterpret_cast<void*>(&detourAssetClose));
    if (gTargets.assetOpenFd64 && gOriginOpenFd64) gHookApi.unhook(gTargets.assetOpenFd64, reinterpret_cast<void*>(&detourAssetOpenFd64));
    if (gTargets.assetOpenFd && gOriginOpenFd) gHookApi.unhook(gTargets.assetOpenFd, reinterpret_cast<void*>(&detourAssetOpenFd));
    if (gTargets.assetSeek64 && gOriginSeek64) gHookApi.unhook(gTargets.assetSeek64, reinterpret_cast<void*>(&detourAssetSeek64));
    if (gTargets.assetRead && gOriginRead) gHookApi.unhook(gTargets.assetRead, reinterpret_cast<void*>(&detourAssetRead));
    if (gTargets.assetGetLength64 && gOriginGetLength64) gHookApi.unhook(gTargets.assetGetLength64, reinterpret_cast<void*>(&detourAssetGetLength64));
    if (gTargets.assetGetLength && gOriginGetLength) gHookApi.unhook(gTargets.assetGetLength, reinterpret_cast<void*>(&detourAssetGetLength));
    if (gTargets.assetManagerOpen && gOriginOpen) gHookApi.unhook(gTargets.assetManagerOpen, reinterpret_cast<void*>(&detourAssetManagerOpen));
    gInstalled = false;
}

} // namespace noadservers::platform
