# CDAL verification · 16 December 2026

Steam Crimson Desert 2.07.01 (1.0.0.4014), Windows x64. CDAL 0.9.1 with the 16 December Super Jump data. The release build used MSVC 19.52.37032, Windows SDK 10.0.26100.0, CMake 4.3.1-msvc1 and Ninja 1.13.2 in Release mode with the static MSVC runtime and /Brepro.

## Reproduction targets

| Edition | Version | ASI SHA-256 |
| --- | --- | --- |
| Double Jump | 1.5.98.9-cdal-preview6 | `64AD2FDB56EF0D5078C924B6774566C5628BC5A2F575E18031F9CFDEAA48EF69` |
| Keypress | 1.5.99.9-cdal-preview6 | `AC63546290AAFCD769CCAE242A789CFF40C4A303BCE6BD5B3FB40F7FE75B88A8` |
| Third Palm | 2.07.01.07-cdal-preview3 | `DAF94C0BF597A25DD8676BE84F8393CF82BBD00E837D901C7B2C48D52DAE63AE` |

## Reference inputs

| Input | SHA-256 |
| --- | --- |
| cdal.lib | `E4B88D59545F6A68884F874C525D28B6F1D7FBE854058749E1F040E9ACC64921` |
| cdal.dll | `2373DC8C921D36B36938F6735D765861CF29815F27FA3F854B1248F006BF8379` |
| cdal-1.0.0.4014.cdal | `EB5306C3E1778B67410B8712344B61FD9B8C7599CCB36454196CE667001FE36E` |
| cdal.h | `3285DE490E8FA8EB4ACB58C74CA774BB7ADF7A1B88796ABD7888CCCB98769D4F` |
| cdal.hpp | `69CEDED72575226E807AC3CE0AC2405BA613A7CCD5C5ED66167C1986F74D6713` |
| hooks.h | `34D0DE8C9534F1B50380FA21D7CC97D2159D40B174BDDAE4C36B8B0AD6BA466B` |
| hooks.hpp | `C081CE61832563670D30629DAA048C957F76F3BAAF12DF92E0133211021F69E8` |
| ids.h | `6AC607CF965054BFB41EB500F29486DD6EA02001CEBF8D0E4F3ABC30BB466D98` |
| ids.hpp | `D12F64B56DF2B0533EDEF517BD360301BD7F1CCD6B4715671033CE457959FBF8` |
| CrimsonDesert.exe | `99663EEDD467A04B4C79DC1BD250003C9BE49E39043EBA853052EFDB0C4ADA8B` |

## Scope

The [full test suite](README.md#full-offline-suite) passed all 55 checks. All three ASIs rebuilt from this layout match the tested release binaries. Each INI and modinfo template comes from the corresponding release archive. The ASIs are unsigned previews.

- Double Jump registered five controller launches and delivered 25 of 25 frames. Keyboard double presses and an exact apex press still need live confirmation.
- Keypress registered three keyboard launches and three controller launches, delivering 30 of 30 frames.
- Third Palm recorded four Kliff boost starts at BoostY=5.0. Its log cannot count the completed frames. The clean preset uses 40.0. Damiane and Oongka still need live confirmation.

The gameplay counts come from the matching builds before source publication. They do not measure jump height.
