#include "GameImage.h"

#include <Psapi.h>
#include <algorithm>
#include <bit>
#include <cstring>
#include <limits>

namespace superjump {

bool ReadGameMemory(void*, std::uintptr_t address, void* output, std::size_t size) noexcept {
    constexpr std::uintptr_t limit = 0x800000000000ULL;
    if (address < 0x10000 || address >= limit || !size || size > limit - address || !output) return false;
    __try {
        std::memcpy(output, reinterpret_cast<const void*>(address), size);
        return true;
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ||
                GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ? EXCEPTION_EXECUTE_HANDLER :
                EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}

static ImageReadFault ImageRegionFault(std::uintptr_t base, std::uintptr_t address,
                                       std::size_t size, bool executable) noexcept {
    if (!size || size > UINTPTR_MAX - address) return ImageReadFault::InvalidLayout;
    const auto end = address + size;
    while (address < end) {
        MEMORY_BASIC_INFORMATION region{};
        if (VirtualQuery(reinterpret_cast<const void*>(address), &region, sizeof(region)) != sizeof(region))
            return ImageReadFault::QueryUnavailable;
        if (reinterpret_cast<std::uintptr_t>(region.AllocationBase) != base || region.Type != MEM_IMAGE)
            return ImageReadFault::ForeignRegion;
        if (region.State != MEM_COMMIT || (region.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
            return ImageReadFault::ProtectionUnavailable;
        const auto protection = region.Protect & 0xff;
        const bool exec = protection == PAGE_EXECUTE_READ || protection == PAGE_EXECUTE_READWRITE ||
                          protection == PAGE_EXECUTE_WRITECOPY;
        const bool read = protection == PAGE_READONLY || protection == PAGE_READWRITE ||
                          protection == PAGE_WRITECOPY;
        if (!exec && (executable || !read)) return ImageReadFault::ProtectionUnavailable;
        const auto start = reinterpret_cast<std::uintptr_t>(region.BaseAddress);
        if (start > address || region.RegionSize > UINTPTR_MAX - start ||
            start + region.RegionSize <= address) return ImageReadFault::InvalidLayout;
        address = start + region.RegionSize;
    }
    return ImageReadFault::None;
}

bool GameRegion(std::uintptr_t base, std::uintptr_t address, std::size_t size, bool executable) noexcept {
    return ImageRegionFault(base, address, size, executable) == ImageReadFault::None;
}

bool Witness::Matches() const noexcept {
    decltype(bytes) current{};
    return length && length <= bytes.size() && ReadGameMemory(nullptr, address, current.data(), length) &&
        std::equal(bytes.begin(), bytes.begin() + length, current.begin());
}

bool LoadedSites::DependenciesMatch() const noexcept {
    return std::ranges::all_of(dependencies, &Witness::Matches) &&
        (!sites.HasJumpCommit() || std::ranges::all_of(jumpCommitDependencies, &Witness::Matches));
}

static GameResolution ResolveGameImageOnce(HMODULE module) {
    const auto invalid = [](const char* stage, ImageReadFault fault = ImageReadFault::InvalidLayout) {
        return GameResolution{.imageFailure = {stage, fault}};
    };
    MODULEINFO info{};
    if (!module) return invalid("module_info");
    if (!K32GetModuleInformation(GetCurrentProcess(), module, &info, sizeof(info)))
        return invalid("module_info", ImageReadFault::QueryUnavailable);
    if (info.lpBaseOfDll != module) return invalid("module_info", ImageReadFault::ForeignRegion);
    const auto base = reinterpret_cast<std::uintptr_t>(module);
    const auto size = info.SizeOfImage;
    if (!size || size > UINTPTR_MAX - base) return invalid("module_info");

    ImageReadFault readFault{};
    const auto read = [&](std::size_t offset, void* to, std::size_t count, bool executable) {
        if (offset >= size || count > size - offset) {
            readFault = ImageReadFault::InvalidLayout;
            return false;
        }
        readFault = ImageRegionFault(base, base + offset, count, executable);
        if (readFault != ImageReadFault::None) return false;
        if (ReadGameMemory(nullptr, base + offset, to, count)) return true;
        readFault = ImageReadFault::ReadUnavailable;
        return false;
    };
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    if (!read(0, &dos, sizeof(dos), false)) return invalid("image_headers", readFault);
    if (dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < static_cast<LONG>(sizeof(dos)))
        return invalid("image_headers");
    if (!read(dos.e_lfanew, &nt, sizeof(nt), false)) return invalid("image_headers", readFault);
    if (nt.Signature != IMAGE_NT_SIGNATURE || nt.FileHeader.SizeOfOptionalHeader != sizeof(nt.OptionalHeader) ||
        nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
        nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        nt.OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_EXCEPTION) return invalid("image_headers");

    std::vector<std::vector<std::uint8_t>> snapshots;
    std::vector<CodeSection> code;
    for (unsigned i = 0; i < nt.FileHeader.NumberOfSections; ++i) {
        IMAGE_SECTION_HEADER section{};
        const auto offset = std::size_t(dos.e_lfanew) + sizeof(nt) + i * sizeof(section);
        if (!read(offset, &section, sizeof(section), false)) return invalid("section_table", readFault);
        const auto length = (std::min)(section.Misc.VirtualSize, section.SizeOfRawData);
        if (!(section.Characteristics & IMAGE_SCN_MEM_EXECUTE) || !length) continue;
        if (section.VirtualAddress >= size || length > size - section.VirtualAddress)
            return invalid("executable_section");
        auto& copy = snapshots.emplace_back(length);
        if (!read(section.VirtualAddress, copy.data(), copy.size(), true))
            return invalid("executable_section", readFault);
        code.push_back({section.VirtualAddress, copy});
    }
    std::ranges::sort(code, {}, &CodeSection::rva);
    const auto& dir = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    if (!dir.VirtualAddress || dir.VirtualAddress >= size || !dir.Size ||
        dir.Size > size - dir.VirtualAddress || dir.Size % sizeof(RUNTIME_FUNCTION)) return invalid("unwind_table");
    std::vector<RUNTIME_FUNCTION> rows(dir.Size / sizeof(RUNTIME_FUNCTION));
    if (!read(dir.VirtualAddress, rows.data(), dir.Size, false)) return invalid("unwind_table", readFault);
    std::vector<CodeOwner> owners;
    owners.reserve(rows.size());
    for (const auto& row : rows) {
        if (row.EndAddress > size) return invalid("unwind_table");
        owners.push_back({row.BeginAddress, row.EndAddress});
    }

    const auto result = ResolveNativeSites(code, owners);
    if (result.error == ResolveError::InvalidImage) return invalid("snapshot_layout");
    if (result.error != ResolveError::None) return {.error = result.error};
    LoadedSites live{};
    live.sites = result.sites;
    const auto capture = [&](Witness& span, std::uint32_t rva, std::size_t count) {
        if (!count || count > span.bytes.size()) return false;
        for (const auto& section : code) {
            if (rva < section.rva) break;
            const auto offset = rva - section.rva;
            if (offset >= section.bytes.size() || count > section.bytes.size() - offset) continue;
            span.address = base + rva;
            span.length = count;
            std::ranges::copy(section.bytes.subspan(offset, count), span.bytes.begin());
            return true;
        }
        return false;
    };
    const auto& sites = result.sites;
    const auto motion = sites.motion;
    const auto publisher = sites.palmPublisher;
    constexpr std::size_t publisherHookLength = 7;
    if (sites.publisherEntryLength <= publisherHookLength || !capture(live.original[0], motion, 5) ||
        !capture(live.original[1], publisher, publisherHookLength)) return invalid("hook_witness");
    const auto displacement = std::bit_cast<std::int8_t>(live.original[0].bytes[1]);
    const auto taken = static_cast<std::uint32_t>(std::int64_t(motion) + 2 + displacement);
    if (!capture(live.dependencies[0], motion - 9, 9) ||
        !capture(live.dependencies[1], taken, 13) ||
        !capture(live.dependencies[4], publisher + publisherHookLength,
                 sites.publisherEntryLength - publisherHookLength)) return invalid("hook_witness");
    for (std::size_t i = 0; i < sites.palmCallWitnesses.size(); ++i) {
        const auto& span = sites.palmCallWitnesses[i];
        if (!capture(live.dependencies[2 + i], span.rva, span.length)) return invalid("hook_witness");
    }
    const auto& jumpCommit = sites.jumpCommitWitnesses;
    if (result.sites.HasJumpCommit()) {
        for (std::size_t i = 0; i < jumpCommit.size(); ++i) {
            const auto& span = jumpCommit[i];
            if (!capture(live.jumpCommitDependencies[i], span.rva, span.length)) return invalid("hook_witness");
        }
    }
    return {.error = ResolveError::None, .live = live};
}

GameResolution ResolveGameImage(HMODULE module) {
    auto result = ResolveGameImageOnce(module);
    const auto firstFailure = result.imageFailure;
    unsigned attempts = 1;
    while (attempts < kImageSnapshotAttempts && result.imageFailure.Retryable()) {
        Sleep(75);
        result = ResolveGameImageOnce(module);
        ++attempts;
    }
    result.firstImageFailure = firstFailure;
    result.attempts = attempts;
    return result;
}

} // namespace superjump
