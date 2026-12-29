#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <filesystem>
#include <iostream>
#include <string>

using StartFn = BOOL(WINAPI*)();
using StopFn = void(WINAPI*)();

static std::wstring GetDllPath(int argc, wchar_t** argv) {
    if (argc > 1 && argv[1] && *argv[1]) {
        return std::filesystem::absolute(argv[1]).wstring();
    }
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    return (std::filesystem::path(exe).parent_path() / L"MenuDLL.dll").wstring();
}

int wmain(int argc, wchar_t** argv) {
    SetConsoleTitleW(L"Silverware Test Host - isolated plugin host");
    const std::wstring dllPath = GetDllPath(argc, argv);

    std::wcout << L"Silverware isolated plugin host\n"
               << L"Host PID: " << GetCurrentProcessId() << L"\n"
               << L"DLL: " << dllPath << L"\n\n";

    if (!std::filesystem::exists(dllPath)) {
        std::wcerr << L"ERROR: DLL file does not exist.\n";
        return 2;
    }

    // Loads the DLL into THIS host process only. It does not open,
    // modify, or inject code into any other process.
    HMODULE module = LoadLibraryW(dllPath.c_str());
    if (!module) {
        const DWORD error = GetLastError();
        std::wcerr << L"ERROR: LoadLibraryW failed. Win32 error: " << error << L"\n";
        return 3;
    }

    std::wcout << L"LOAD SUCCESS: DLL is resident in this host process.\n";

    auto start = reinterpret_cast<StartFn>(GetProcAddress(module, "SilverwarePluginStart"));
    auto stop  = reinterpret_cast<StopFn>(GetProcAddress(module, "SilverwarePluginStop"));

    bool started = false;
    if (start) {
        std::wcout << L"Calling optional SilverwarePluginStart export...\n";
        started = (start() == TRUE);
        if (!started) std::wcerr << L"Plugin start export reported failure.\n";
        else std::wcout << L"Plugin start export succeeded.\n";
    } else {
        std::wcout << L"No SilverwarePluginStart export; DLL remains loaded.\n";
    }

    std::wcout << L"\nThe DLL will remain loaded until you press Q then Enter.\n";
    std::wcout << L"Close this host to end the isolated test.\n";

    std::wstring input;
    while (std::getline(std::wcin, input)) {
        if (input == L"q" || input == L"Q") break;
        std::wcout << L"Enter Q to stop the host.\n";
    }

    if (started && stop) {
        std::wcout << L"Calling optional SilverwarePluginStop export...\n";
        stop();
    }

    if (!FreeLibrary(module)) {
        std::wcerr << L"WARNING: FreeLibrary failed. Win32 error: " << GetLastError() << L"\n";
        return 4;
    }

    std::wcout << L"DLL unloaded. Test host exiting.\n";
    return 0;
}
