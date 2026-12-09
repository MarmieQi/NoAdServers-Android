#include "oreui/BundlePatcher.h"
#include "oreui/BundleSymbolResolver.h"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            std::cerr << "CHECK FAILED at line " << __LINE__ << ": " #cond "\n";                                       \
            std::exit(1);                                                                                              \
        }                                                                                                              \
    } while (false)

using namespace noadservers;

namespace {

void testSyntheticBundle() {
    std::string bundle =
        R"(const nv=Symbol.for("NoValue");function unwrapFacet(e,n=eq){const a=(0,R.useMemo)(()=>isFacet(e)?e.observe(()=>{}):()=>{},[e]);return a(),e.get()})"
        R"(const extFacet=oi("vanilla.externalServerWorldList"),netFacet=oi("vanilla.networkWorldDetails");)"
        R"(function KH(){return useFM((e,t,n)=>e&&t&&!n.useMobileDataOnce,[],[ctx.onlyCellularAvailable,ctx.showCellularDataFee,useSF(optFacet)])})"
        R"(function Soe(){return()=>c.isCancelled()?l:s||e&&!a?S():(u.push(`/online-play-warning/${jU(n)}/${t}`),hoe.Warning);})"
        R"(function Sidebar({loading:e,routePrefix:n="/play",showFeaturedServers:a=!0,showCreatorServers:r=!0}){const h=useHist();h.push(`${n}/servers/add`);return R.createElement("div",null);})"
        R"(function OrigTab({routePrefix:e="/play",showFeaturedServers:n=!0,showCreatorServers:a=!0}){const r=useSF(netFacet),o=useSF(extFacet),v=useFM(e=>e.externalServerWorlds,[],[o]),u=fmt(ST.External);return R.createElement(Sidebar,{loading:!1,routePrefix:e,showFeaturedServers:n,showCreatorServers:a});})"
        R"(function PingBanner(e,r){switch(e){case"high-ping":return R.createElement(R.Fragment,null,R.createElement(Sp,{size:r}),R.createElement(Notice,null,e(".highPingWarning")));default:return null;}})"
        R"(const Sw=()=>{const e=ff("mc-servers-tab-v2");return R.createElement(Gate,{data:e},e=>e?R.createElement(V2Tab,null):R.createElement(ClassicTab,null))};)"
        R"((function(e,t){if(null===t)return()=>{};root(t).render(e)})(R.createElement(App,null),document.getElementById("root"));)";

    auto const sym = oreui::resolveBundleSymbols(bundle);
    if (!sym.hasCompleteRuntime()) {
        std::string tmp = bundle;
        auto const r = oreui::patchBundleJs(tmp, config::ServerUiPolicy{}, "");
        std::cerr << "missing: " << r.missingSymbols << "\n";
    }
    CHECK(sym.serversV2Switch.has_value());
    CHECK(sym.serversV2Switch->classicComponent == "ClassicTab");
    CHECK(sym.hasCompleteRuntime());
    CHECK(sym.reactVar == "R");
    CHECK(sym.useSharedFacet == "useSF");
    CHECK(sym.useFacetMap == "useFM");
    CHECK(sym.useFacetUnwrap == "unwrapFacet");
    CHECK(sym.noValue == "nv");
    CHECK(sym.externalServersFacet == "extFacet");
    CHECK(sym.networkDetailsFacet == "netFacet");
    CHECK(sym.mobileDataCheckExpr.has_value());
    CHECK(sym.onlinePlayWarningGuardExpr.has_value());
    CHECK(sym.serverTypeEnum == "ST");
    CHECK(sym.useHistory == "useHist");
    CHECK(sym.formatRouteType == "fmt");

    config::ServerUiPolicy const policy{};
    auto const report = oreui::patchBundleJs(bundle, policy, "window.__NoAdServersPage=()=>null");
    CHECK(report.bypassedServersV2);
    CHECK(report.wrappedServersTab);
    CHECK(report.patchedHighPingWarning);
    CHECK(report.patchedMobileDataWarning);
    CHECK(report.injectedRuntime);
    CHECK(bundle.find("Sw=()=>R.createElement(ClassicTab,null)") != std::string::npos);
    CHECK(bundle.find("window.__NAS_POLICY__={hideFeaturedServers:true") != std::string::npos);
    CHECK(bundle.find("window.__NoAdServersRuntime={React:R,Facet:{useSharedFacet:useSF,useFacetMap:useFM,useFacetUnwrap:unwrapFacet,NO_VALUE:nv}") != std::string::npos);
    CHECK(bundle.find("window.__NAS_POLICY__&&window.__NAS_POLICY__.hideConnectionWarning?null:R.createElement") != std::string::npos);
    std::cout << "[PASS] synthetic bundle dynamic resolution & patch\n";
}

void testReal12660BundleIfPresent() {
#ifdef CSUI_REAL_BUNDLE_PATH
    std::ifstream ifs(CSUI_REAL_BUNDLE_PATH, std::ios::binary);
    if (!ifs.is_open()) return;
    std::ostringstream ss;
    ss << ifs.rdbuf();
    std::string bundle = ss.str();

    auto const sym = oreui::resolveBundleSymbols(bundle);
    if (!sym.hasCompleteRuntime()) {
        std::string tmp = bundle;
        auto const r = oreui::patchBundleJs(tmp, config::ServerUiPolicy{}, "");
        std::cerr << "missing: " << r.missingSymbols << "\n";
    }
    CHECK(sym.serversV2Switch.has_value());
    CHECK(sym.serversV2Switch->classicComponent == "Noe");
    CHECK(sym.thirdPartyDoneExpr.has_value());
    CHECK(sym.serversLoadingDefaultExpr.has_value());
    CHECK(sym.noServiceContentReturnExpr.has_value());
    CHECK(sym.loadThirdPartyDetailsCall.has_value());
    CHECK(!sym.thirdPartyWorldListFacet.empty());
    CHECK(!sym.thirdPartyDoneValue.empty());
    CHECK(sym.hasCompleteRuntime());
    CHECK(sym.reactVar == "t");
    CHECK(sym.useSharedFacet == "Fo");
    CHECK(sym.useFacetMap == "k");
    CHECK(sym.useFacetUnwrap == "p");
    CHECK(sym.noValue == "l");
    CHECK(sym.externalServersFacet == "vM");
    CHECK(sym.networkDetailsFacet == "VM");
    CHECK(sym.mobileDataCheckExpr.has_value());
    CHECK(sym.onlinePlayWarningGuardExpr.has_value());
    CHECK(sym.serverTypeEnum == "kD");
    CHECK(sym.useHistory == "_");
    CHECK(sym.formatRouteType == "jU");

    auto const report = oreui::patchBundleJs(bundle, config::ServerUiPolicy{}, "window.__NoAdServersPage=()=>null");
    CHECK(report.bypassedServersV2);
    CHECK(report.wrappedServersTab);
    CHECK(report.patchedHighPingWarning);
    CHECK(report.patchedMobileDataWarning);
    CHECK(report.injectedRuntime);
    std::cout << "[PASS] real 1.26.60.05 bundle dynamic resolution & patch\n";
#endif
}

} // namespace

int main() {
    testSyntheticBundle();
    testReal12660BundleIfPresent();
    return 0;
}
