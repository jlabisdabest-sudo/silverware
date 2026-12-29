# Silverware isolated test host

This is a small, standalone Windows plugin host for testing a DLL in a process you own.

## Build
1. Open **x64 Native Tools Command Prompt for VS 2022**.
2. Run build.bat.
3. Put the DLL beside SilverwareTestHost.exe as MenuDLL.dll, or pass a full DLL path.

## Run
SilverwareTestHost.exe
or
SilverwareTestHost.exe "C:\full\path\to\your-test.dll"

The host loads the DLL into its own process with LoadLibraryW, keeps it resident while the host is running, and unloads it when you enter Q and press Enter. It does not open or inject into another process.

Optional plugin exports:
- extern "C" __declspec(dllexport) BOOL WINAPI SilverwarePluginStart();
- extern "C" __declspec(dllexport) void WINAPI SilverwarePluginStop();

If these exports are absent, the host simply keeps the module loaded until shutdown.
