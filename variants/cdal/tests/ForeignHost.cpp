#include <Windows.h>
#include <filesystem>
int wmain(int argc,wchar_t**argv) {
    if (argc!=4) return 1;
    for (int i=1;i<argc;i++) {
        auto file=std::filesystem::path(argv[i]);
        auto log=file; log.replace_extension(L".log");
        HMODULE loaded=LoadLibraryExW(file.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!loaded) return 2;
        Sleep(120);
        if (std::filesystem::exists(log) || std::filesystem::exists(log.parent_path()/"logs"/log.filename())) return 3;
        auto name=std::wstring(L"Local\\CrimsonDesert.SuperJump.NormalVariants.")+std::to_wstring(GetCurrentProcessId());
        if (OpenMutexW(SYNCHRONIZE,FALSE,name.c_str())) return 4;
        if (!FreeLibrary(loaded) || GetModuleHandleW(file.filename().c_str())) return 5;
    }
}
