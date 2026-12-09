#pragma once

namespace noadservers::resolve {

struct AssetApiTargets {
    void* assetManagerOpen{nullptr};
    void* assetGetLength{nullptr};
    void* assetGetLength64{nullptr};
    void* assetRead{nullptr};
    void* assetSeek64{nullptr};
    void* assetOpenFd{nullptr};
    void* assetOpenFd64{nullptr};
    void* assetClose{nullptr};

    [[nodiscard]] bool valid() const {
        return assetManagerOpen && assetGetLength && assetGetLength64 && assetRead && assetSeek64 &&
               assetOpenFd64 && assetClose;
    }
};

struct PreloaderHookApi {
    using HookFn   = int (*)(void* target, void* detour, void** orig, int priority);
    using UnhookFn = bool (*)(void* target, void* detour);

    HookFn   hook{nullptr};
    UnhookFn unhook{nullptr};

    [[nodiscard]] bool valid() const { return hook && unhook; }
};

AssetApiTargets  resolveAssetApiTargets();
PreloaderHookApi resolvePreloaderHookApi();

} // namespace noadservers::resolve
