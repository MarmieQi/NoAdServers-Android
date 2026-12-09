#include "resolve/NetworkMonitorResolver.h"

#include <algorithm>
#include <cstdint>
#include <link.h>
#include <string_view>
#include <vector>

namespace noadservers::resolve {
namespace {

struct MemRange {
    std::uintptr_t start{0};
    std::uintptr_t end{0};
    bool           exec{false};
    bool           read{false};
};

struct LibScan {
    std::vector<MemRange> ranges;
    bool                  found{false};
};

bool endsWith(char const* s, std::string_view suffix) {
    if (!s) return false;
    std::string_view sv{s};
    return sv.size() >= suffix.size() && sv.substr(sv.size() - suffix.size()) == suffix;
}

int collectLibPhdr(dl_phdr_info* info, size_t, void* data) {
    if (!endsWith(info->dlpi_name, "libminecraftpe.so")) {
        return 0;
    }
    auto* scan = static_cast<LibScan*>(data);
    scan->found = true;
    for (ElfW(Half) i = 0; i < info->dlpi_phnum; ++i) {
        auto const& ph = info->dlpi_phdr[i];
        if (ph.p_type != PT_LOAD || ph.p_memsz == 0) continue;
        std::uintptr_t const segStart = static_cast<std::uintptr_t>(info->dlpi_addr + ph.p_vaddr);
        std::uintptr_t const segEnd   = segStart + static_cast<std::uintptr_t>(ph.p_memsz);
        scan->ranges.push_back({
            segStart,
            segEnd,
            (ph.p_flags & PF_X) != 0,
            (ph.p_flags & PF_R) != 0,
        });
    }
    return 1;
}

std::uintptr_t findStringInRanges(std::vector<MemRange> const& ranges, std::string_view needle) {
    // Search non-exec readable segments first (.rodata), then any readable segment.
    for (int pass = 0; pass < 2; ++pass) {
        for (auto const& r : ranges) {
            if (!r.read) continue;
            if (pass == 0 && r.exec) continue;
            auto const* begin = reinterpret_cast<char const*>(r.start);
            auto const* end   = reinterpret_cast<char const*>(r.end);
            auto const* it    = std::search(begin, end, needle.begin(), needle.end());
            while (it != end) {
                // Require exact C-string boundaries.
                bool const startOk = (it == begin || *(it - 1) == '\0');
                bool const endOk   = (it + needle.size() < end && *(it + needle.size()) == '\0');
                if (startOk && endOk) {
                    return reinterpret_cast<std::uintptr_t>(it);
                }
                it = std::search(it + 1, end, needle.begin(), needle.end());
            }
        }
    }
    return 0;
}

bool decodeAdrpAdd(std::uintptr_t pc, std::uint32_t insn0, std::uint32_t insn1, std::uintptr_t& outTarget) {
    if ((insn0 & 0x9F000000u) != 0x90000000u) return false;
    if ((insn1 & 0xFFC00000u) != 0x91000000u) return false; // ADD immediate, shift == 0

    std::uint32_t const rd0 = insn0 & 0x1Fu;
    std::uint32_t const rn1 = (insn1 >> 5) & 0x1Fu;
    if (rd0 != rn1) return false;

    std::uint64_t const immlo = (insn0 >> 29) & 0x3u;
    std::uint64_t const immhi = (insn0 >> 5) & 0x7FFFFu;
    std::int64_t        imm21 = static_cast<std::int64_t>((immhi << 2) | immlo);
    if (imm21 & (1LL << 20)) {
        imm21 |= ~((1LL << 21) - 1);
    }
    std::uintptr_t const page  = (pc & ~0xFFFULL) + static_cast<std::uintptr_t>(imm21 << 12);
    std::uintptr_t const imm12 = (insn1 >> 10) & 0xFFFu;
    outTarget                  = page + imm12;
    return true;
}

bool isSubSpImm(std::uint32_t insn) {
    return (insn & 0xFF8003FFu) == 0xD10003FFu;
}

bool isPacOrBti(std::uint32_t insn) {
    return insn == 0xD503233Fu || insn == 0xD503245Fu || insn == 0xD503249Fu || insn == 0xD50324DFu;
}

std::uintptr_t findFunctionPrologue(std::uintptr_t pc, std::uintptr_t minAddr) {
    std::uintptr_t const floorAddr = pc > minAddr + 0x100 ? pc - 0x100 : minAddr;
    for (std::uintptr_t cur = pc; cur >= floorAddr + 4; cur -= 4) {
        std::uint32_t const insn = *reinterpret_cast<std::uint32_t const*>(cur);
        if (isSubSpImm(insn)) {
            if (cur - 4 >= minAddr && isPacOrBti(*reinterpret_cast<std::uint32_t const*>(cur - 4))) {
                return cur - 4;
            }
            return cur;
        }
    }
    return 0;
}

bool extractMonitorCall(std::uintptr_t onlyCellPc, std::uintptr_t maxAddr, std::size_t& outMonitorOff, std::size_t& outVtableOff) {
    std::uintptr_t const scanEnd = std::min(maxAddr, onlyCellPc + 0x60);
    for (std::uintptr_t pc = onlyCellPc; pc + 20 <= scanEnd; pc += 4) {
        std::uint32_t const i0 = *reinterpret_cast<std::uint32_t const*>(pc);
        // LDR X0, [Xn, #monitorOff]
        if ((i0 & 0xFFC0001Fu) != 0xF9400000u) continue;
        std::size_t const monOff = ((i0 >> 10) & 0xFFFu) * 8;
        if (monOff == 0) continue;

        std::uint32_t const i1 = *reinterpret_cast<std::uint32_t const*>(pc + 4);
        // LDR Xr, [X0]
        if ((i1 & 0xFFFFFC00u) != 0xF9400000u) continue;
        std::uint32_t const vtReg = i1 & 0x1Fu;

        std::uint32_t const i2 = *reinterpret_cast<std::uint32_t const*>(pc + 8);
        // LDR Xf, [XvtReg, #vtableOff]
        if ((i2 & 0xFFC00000u) != 0xF9400000u) continue;
        if (((i2 >> 5) & 0x1Fu) != vtReg) continue;
        std::size_t const vtOff = ((i2 >> 10) & 0xFFFu) * 8;
        std::uint32_t const fnReg = i2 & 0x1Fu;
        if (vtOff == 0) continue;

        // Check for BLR XfnReg within next 4 instructions
        for (std::uintptr_t k = pc + 12; k <= std::min(scanEnd - 4, pc + 28); k += 4) {
            std::uint32_t const ik = *reinterpret_cast<std::uint32_t const*>(k);
            if ((ik & 0xFFFFFC1Fu) == 0xD63F0000u && ((ik >> 5) & 0x1Fu) == fnReg) {
                outMonitorOff = monOff;
                outVtableOff  = vtOff;
                return true;
            }
        }
    }
    return false;
}

} // namespace

NetworkMonitorTarget resolveNetworkMonitorTarget() {
    LibScan scan;
    dl_iterate_phdr(&collectLibPhdr, &scan);
    if (!scan.found) return {};

    std::uintptr_t const strCoreNet  = findStringInRanges(scan.ranges, "core.device.network");
    std::uintptr_t const strOnlyCell = findStringInRanges(scan.ranges, "onlyCellularAvailable");
    if (!strCoreNet || !strOnlyCell) return {};

    for (auto const& r : scan.ranges) {
        if (!r.exec) continue;
        for (std::uintptr_t pc = r.start; pc + 8 <= r.end; pc += 4) {
            std::uint32_t const i0 = *reinterpret_cast<std::uint32_t const*>(pc);
            std::uint32_t const i1 = *reinterpret_cast<std::uint32_t const*>(pc + 4);
            std::uintptr_t      target = 0;
            if (!decodeAdrpAdd(pc, i0, i1, target) || target != strCoreNet) continue;

            std::uintptr_t const prologue = findFunctionPrologue(pc, r.start);
            if (!prologue) continue;

            std::uintptr_t const searchEnd = std::min(r.end, pc + 0x500);
            for (std::uintptr_t p2 = pc + 8; p2 + 8 <= searchEnd; p2 += 4) {
                std::uint32_t const j0 = *reinterpret_cast<std::uint32_t const*>(p2);
                std::uint32_t const j1 = *reinterpret_cast<std::uint32_t const*>(p2 + 4);
                std::uintptr_t      t2 = 0;
                if (!decodeAdrpAdd(p2, j0, j1, t2) || t2 != strOnlyCell) continue;

                std::size_t monOff = 0;
                std::size_t vtOff  = 0;
                if (extractMonitorCall(p2 + 8, searchEnd, monOff, vtOff)) {
                    return NetworkMonitorTarget{
                        reinterpret_cast<void*>(prologue),
                        monOff,
                        vtOff,
                    };
                }
            }
        }
    }
    return {};
}

} // namespace noadservers::resolve
