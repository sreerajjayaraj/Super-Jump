#include "../src/LayoutValidation.h"
#include "../src/SiteResolver.h"
#include "../src/PalmActionBinding.h"

#include <Windows.h>
#include <algorithm>
#include <cstring>
#include <iostream>
#include <string_view>
#include <vector>

namespace {
using superjump::boss::Reader;
namespace palm = superjump::palm;

class RecordFixture {
public:
    std::uintptr_t Allocate(std::size_t size) {
        auto& item = regions_.emplace_back(size);
        return reinterpret_cast<std::uintptr_t>(item.data());
    }
    template<class T> void Put(std::uintptr_t at, const T& value) {
        std::memcpy(reinterpret_cast<void*>(at), &value, sizeof(T));
    }
    static bool Read(void* context, std::uintptr_t at, void* out, std::size_t size) noexcept {
        for (const auto& region : static_cast<RecordFixture*>(context)->regions_) {
            const auto base = reinterpret_cast<std::uintptr_t>(region.data());
            if (at >= base && at - base < region.size() && size <= region.size() - (at - base)) {
                std::memcpy(out, region.data() + (at - base), size);
                return true;
            }
        }
        return false;
    }
private:
    std::vector<std::vector<std::uint8_t>> regions_;
};

bool VerifyCurrentRecords() {
    using namespace superjump;
    using namespace superjump::current_game;
    using namespace superjump::palm;
    for (const auto& profile : native::verified_records::kProfiles) {
        RecordFixture fixture;
        const Reader read{&fixture, RecordFixture::Read};
        const auto slot = fixture.Allocate(0x120);
        const auto package = fixture.Allocate(0x270);
        const auto metadata = fixture.Allocate(profile.metadata_count*288ULL);
        const auto selectedMetadata = metadata + profile.index*288ULL;
        const auto records = fixture.Allocate(profile.record_count*sizeof(std::uintptr_t));
        const auto names = fixture.Allocate(1024);
        const auto offsets = fixture.Allocate(profile.animation_count*sizeof(std::uint32_t));
        fixture.Put(slot, slot);
        fixture.Put(slot+8, package);
        fixture.Put(slot+0x10, selectedMetadata);
        fixture.Put(slot+0x118, slot);
        fixture.Put(package+kActionMetadata, metadata);
        fixture.Put(package+kActionMetadataCount, static_cast<std::uint16_t>(profile.metadata_count));
        fixture.Put(package+kActionRecords, records);
        fixture.Put(package+kActionRecordCount, profile.record_count);
        fixture.Put(package+0x38, names);
        fixture.Put(package+0x40, offsets);
        fixture.Put(package+0x48, profile.animation_count);
        std::memcpy(reinterpret_cast<void*>(selectedMetadata), profile.metadata, 288);
        std::uint32_t offset = 0;
        for (const auto& variant : profile.variants) {
            const auto record = fixture.Allocate(0x40);
            const auto header = fixture.Allocate(variant.size);
            fixture.Put(records+variant.index*sizeof(std::uintptr_t), record);
            fixture.Put(record+0x10, package);
            fixture.Put(record+0x28, header);
            fixture.Put(offsets+variant.clip*sizeof(std::uint32_t), offset);
            std::memcpy(reinterpret_cast<void*>(header), variant.bytes, variant.size);
            std::memcpy(reinterpret_cast<void*>(names+offset), variant.name, variant.name_size);
            offset += static_cast<std::uint32_t>(variant.name_size);
        }
        motiontrace::Snapshot snapshot{};
        snapshot.valid = true;
        snapshot.hero = motiontrace::Hero::Kliff;
        snapshot.hero_key = 1;
        auto& captured = profile.lane == native::Lane::Upper ? snapshot.upper : snapshot.lower;
        if (!motiontrace::ReadSlot(read, slot, captured)) return false;
        const auto result = binding::Classify(read, snapshot, true);
        if (!result.valid || result.action != profile.action) return false;
        // An unrelated package must never establish a valid palm or jump.
        fixture.Put(records+profile.variants.front().index*sizeof(std::uintptr_t), std::uintptr_t{});
        if (binding::Classify(read, snapshot, true).valid) return false;
    }
    return true;
}

struct FileHandle {
    HANDLE value{INVALID_HANDLE_VALUE};
    ~FileHandle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
};

struct ImageView {
    const std::uint8_t* data{};
    ~ImageView() { if (data) UnmapViewOfFile(data); }
};

struct FileImageReader {
    const std::uint8_t* data;
    std::size_t size;
    std::uintptr_t preferredBase;
    std::uintptr_t changedEntry{};
    std::uintptr_t changedWriter{};
    std::uintptr_t changedStepper{};

    static bool Read(void* opaque, std::uintptr_t at, void* out, std::size_t size) noexcept {
        const auto& self = *static_cast<const FileImageReader*>(opaque);
        if (at < self.preferredBase || at - self.preferredBase >= self.size ||
            size > self.size - (at - self.preferredBase)) return false;
        __try {
            std::memcpy(out, self.data + (at - self.preferredBase), size);
            // Model a foreign modification without mapping, writing or
            // executing any game instructions.
            for (const auto changed : {self.changedEntry, self.changedWriter, self.changedStepper})
                if (changed >= at && changed - at < size)
                    static_cast<std::uint8_t*>(out)[changed - at] ^= 1;
            return true;
        } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER :
                    EXCEPTION_CONTINUE_SEARCH) {
            return false;
        }
    }
};

struct MenuFixture {
    FileImageReader menu;
    std::uintptr_t targetSlot{}, originalSlot{};
    std::uintptr_t locomotionReadySlot{}, stepperReadySlot{};
    std::uint8_t locomotionReady{}, stepperReady{};
    std::uintptr_t gameBase = 0x140000000, bridgeAddress = 0x148000000;
    std::array<std::uint8_t, palm::menu_mode::kStockMode.size()> entry = palm::menu_mode::kStockMode;
    std::array<std::uint8_t, palm::menu_mode::kTypedBridgeSize> bridge{};

    std::uintptr_t ModeEntry() const { return gameBase + superjump::current_game::kModeSwitch; }

    static bool Read(void* context, std::uintptr_t at, void* out, std::size_t size) noexcept {
        using namespace superjump;
        auto& f = *static_cast<MenuFixture*>(context);
        for (const auto& [base, bytes] : {std::pair{f.ModeEntry(), std::span<const std::uint8_t>{f.entry}},
                                          std::pair{f.bridgeAddress, std::span<const std::uint8_t>{f.bridge}},
                                          std::pair{f.gameBase + current_game::kLocomotion,
                                                    std::span<const std::uint8_t>{menu60::kLocomotionPrefix}},
                                          std::pair{f.gameBase + current_game::kStepper,
                                                    std::span<const std::uint8_t>{menu60::kStepperPrefix}}}) {
            if (at >= base && at - base < bytes.size() && size <= bytes.size() - (at - base)) {
                std::memcpy(out, bytes.data() + (at - base), size);
                return true;
            }
        }
        if (size == sizeof(std::uintptr_t) && (at == f.targetSlot || at == f.originalSlot)) {
            const auto value = at == f.targetSlot ? f.ModeEntry() : f.bridgeAddress;
            std::memcpy(out, &value, size);
            return true;
        }
        if (size == 1 && (at == f.locomotionReadySlot || at == f.stepperReadySlot)) {
            *static_cast<std::uint8_t*>(out) = at == f.locomotionReadySlot ? f.locomotionReady : f.stepperReady;
            return true;
        }
        return FileImageReader::Read(&f.menu, at, out, size);
    }

    static bool Executable(void* context, std::uintptr_t address, std::size_t size) {
        const auto& f = *static_cast<const MenuFixture*>(context);
        return address == f.bridgeAddress && size == f.bridge.size();
    }
};

bool VerifyMenu(FileImageReader reader) {
    using namespace superjump;
    using namespace palm::menu_mode;
    MenuFixture fixture{reader};
    const boss::Reader read{&fixture, MenuFixture::Read};
    menu60::Profile movement{};
    menu60::AdaptiveLayout layout{};
    if (!menu60::adaptive::Discover(read, reader.preferredBase, movement, layout)) {
        std::cerr << "Adaptive discovery rejected the read-only Menu image.\n";
        return false;
    }
    const menu60::Provider movementOwner{reader.preferredBase, &movement};
    fixture.locomotionReadySlot = reader.preferredBase + movement.movementReady;
    fixture.stepperReadySlot = reader.preferredBase + layout.stepperReady;
    const auto movementReady = [&] {
        return menu60::LocomotionReadyAt(read, fixture.gameBase + current_game::kLocomotion,
                                       fixture.gameBase + current_game::kStepper, movementOwner);
    };
    if (!movementReady()) {
        std::cerr << "Menu movement readiness rejected both untouched native entries.\n";
        return false;
    }
    fixture.stepperReady = 1;
    if (movementReady()) return false;
    fixture.stepperReady = 0;
    fixture.locomotionReady = 1;
    if (movementReady()) return false;
    const auto* profile = BindAdaptiveMode(read, movementOwner);
    const auto* typed = TypedModeFor(profile);
    if (!typed) {
        std::cerr << "Menu movement found but typed Private Storage mode handler proof is missing.\n";
        return false;
    }

    View view(read, fixture.gameBase, {reader.preferredBase, profile},
              MenuFixture::Executable, &fixture, current_game::kModeSwitch);
    std::array<std::uint8_t, kStockMode.size()> bytes{};
    if (!view.Wrapped().Get(fixture.ModeEntry(), bytes) || bytes != kStockMode) {
        std::cerr << "Mode view rejected the stock entry.\n";
        return false;
    }

    // Model Private Storage activating after Third Palm accepted the stock entry.
    fixture.targetSlot = reader.preferredBase + typed->target_slot;
    fixture.originalSlot = reader.preferredBase + typed->original_slot;
    std::copy_n(kStockMode.begin(), kTypedStolen, fixture.bridge.begin());
    const auto putAbsolute = [&](std::size_t offset, std::uintptr_t target) {
        std::memcpy(fixture.bridge.data() + offset, menu60::kAbsoluteJump.data(), menu60::kAbsoluteJump.size());
        std::memcpy(fixture.bridge.data() + offset + menu60::kAbsoluteJump.size(), &target, sizeof(target));
    };
    putAbsolute(kTypedStolen, fixture.ModeEntry() + kTypedStolen);
    putAbsolute(kTypedRelay, reader.preferredBase + typed->handler_rva);
    fixture.entry[0] = 0xE9;
    const auto displacement = static_cast<std::int32_t>(fixture.bridgeAddress + kTypedRelay -
                                                       fixture.ModeEntry() - kTypedStolen);
    std::memcpy(fixture.entry.data() + 1, &displacement, sizeof(displacement));
    if (!view.Wrapped().Get(fixture.ModeEntry(), bytes) || bytes != kStockMode) {
        std::cerr << "Mode view rejected the modeled typed Private Storage detour.\n";
        return false;
    }

    fixture.bridge[kTypedRelay + menu60::kAbsoluteJump.size()] ^= 1;
    if (view.Wrapped().Get(fixture.ModeEntry(), bytes)) return false;
    std::cout << "Menu discovery accepted independent readiness slots and a late Private Storage detour. "
                 "An altered relay target was refused.\n";
    return true;
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    using namespace superjump;
    const bool menu = argc == 3 && std::wstring_view(argv[2]) == L"--menu";
    if (argc != 2 && !menu) return 2;
    const FileHandle file{CreateFileW(argv[1], GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr)};
    if (file.value == INVALID_HANDLE_VALUE) return 2;
    const FileHandle mapping{CreateFileMappingW(file.value, nullptr, PAGE_READONLY | SEC_IMAGE_NO_EXECUTE, 0, 0, nullptr)};
    if (!mapping.value) return 2;
    const ImageView image{static_cast<const std::uint8_t*>(MapViewOfFile(mapping.value, FILE_MAP_READ, 0, 0, 0))};
    if (!image.data) return 2;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image.data);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < static_cast<LONG>(sizeof(*dos)) ||
        dos->e_lfanew > 0x1000) return 2;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image.data + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
        nt->FileHeader.SizeOfOptionalHeader != sizeof(nt->OptionalHeader)) return 2;

    const auto imageSize = nt->OptionalHeader.SizeOfImage;
    auto source = FileImageReader{image.data, imageSize, nt->OptionalHeader.ImageBase};
    if (menu) return VerifyMenu(source) ? 0 : 1;
    const boss::Reader reader{&source, FileImageReader::Read};
    std::vector<CodeSection> sections;
    const auto* section = IMAGE_FIRST_SECTION(nt);
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        if (!(section->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        const auto size = (std::min)(section->Misc.VirtualSize, section->SizeOfRawData);
        if (section->VirtualAddress >= imageSize || size > imageSize - section->VirtualAddress) return 2;
        sections.push_back({section->VirtualAddress, {image.data + section->VirtualAddress, size}});
    }
    const auto& exceptions = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    if (exceptions.VirtualAddress >= imageSize || exceptions.Size > imageSize - exceptions.VirtualAddress ||
        exceptions.Size % sizeof(RUNTIME_FUNCTION)) return 2;
    const auto* rows = reinterpret_cast<const RUNTIME_FUNCTION*>(image.data + exceptions.VirtualAddress);
    std::vector<CodeOwner> owners;
    for (std::size_t i = 0; i < exceptions.Size / sizeof(RUNTIME_FUNCTION); ++i)
        owners.push_back({rows[i].BeginAddress, rows[i].EndAddress});

    const auto sites = ResolveNativeSites(sections, owners);
    if (sites.error != ResolveError::None) return 1;
    const auto profile = boss::ValidateProfile(reader, source.preferredBase);
    if (!profile.valid) {
        std::cerr << "Boss and actor profile rejected the mapped game image.\n";
        return 1;
    }
    if (profile.current_layout && sites.sites.motion != current_game::kMotion) {
        std::cerr << "Discovered motion and native gameplay contract disagree.\n";
        return 1;
    }
    const auto layout = ValidateGameLayout(reader, profile, {}, sites.sites.palm);
    if (layout != LayoutResult::Valid) {
        std::cerr << "Layout validation failed: " << static_cast<unsigned>(layout) << '\n';
        return 1;
    }
    std::cout << "Startup layout, movement and action-binding witnesses accepted in the read-only game image.\n";
    source.changedEntry = source.preferredBase + (profile.current_layout ? current_game::kLocomotion :
        profile.shifted_layout ? 0x4606D60 : menu60::kLocomotion);
    if (profile.current_layout) {
        if (!VerifyCurrentRecords()) {
            std::cerr << "Current PAAC positive or owner refusal fixture failed.\n";
            return 1;
        }
        std::cout << "All current initial jump and palm data records passed binding and owner refusal checks.\n";
        if (ResolveMovementPath(reader, profile, {}, true) != MovementPath::Unavailable) return 1;
        source.changedEntry = source.preferredBase + superjump::current_game::kActionPackageDecode;
        if (ValidateGameLayout(reader, profile, {}, sites.sites.palm) != LayoutResult::PalmMismatch) return 1;
        std::cout << "Current profile refuses foreign locomotion and changed action-package ownership.\n";
        for (const auto index : {0U, 3U, 6U}) {
            // Break the current consumer, vector helper, and final store separately.
            source.changedEntry = source.preferredBase + current_game::kPalmBlocks[index].rva;
            if (ValidateGameLayout(reader, profile, {}, sites.sites.palm) != LayoutResult::PalmMismatch) return 1;
        }
        std::cout << "Current native-jump gate, launch vector and final store are required.\n";
    } else {
        if (ResolveMovementPath(reader, profile, {}, true) != MovementPath::NativeContinuation ||
            ValidateGameLayout(reader, profile, {}, sites.sites.palm) != LayoutResult::Valid) {
            std::cerr << "A foreign entry change prevented validation of the independent native path.\n";
            return 1;
        }
    }
    source.changedEntry = 0;
    source.changedWriter = source.preferredBase + (profile.current_layout ? current_game::kDelta :
        profile.shifted_layout ? 0x4607B2F : menu60::kDeltaRva) + 8;
    if (ResolveMovementPath(reader, profile, {}, true) != MovementPath::Unavailable) return 1;
    source.changedWriter = 0;
    source.changedStepper = source.preferredBase + StepperRva(profile);
    if (ResolveMovementPath(reader, profile, {}, true) != MovementPath::Unavailable) return 1;
    std::cout << "The native path refuses an altered writer or stepper.\n";
}
