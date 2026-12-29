# Silverware Launcher — Clean Native Edition

A native Windows launcher for Counter-Strike 2, built with Win32 and GDI+.

## Included

- Black, graphite and violet visual theme.
- Overview, Profiles, Settings and About pages.
- 24-hour access-key activation screen.
- Lifetime account sign-in screen.
- Device-bound authentication using the existing Silverware Worker API.
- Normal Counter-Strike 2 launch through Steam (`steam://rungameid/730`).
- Local INI profile opening and timestamped backups.
- Creator credit: **Made by Evan and Tested by Zloux**.

## Deliberately not included

This clean launcher has no process enumeration/browser, no DLL file picker, no remote DLL downloader, and no DLL injection or manual-mapping code. It is a normal Steam launcher and local profile manager.

## Build on Windows

1. Install Visual Studio 2022 with **Desktop development with C++** and a Windows 10/11 SDK.
2. Open **x64 Native Tools Command Prompt for VS 2022**.
3. Change directory to this folder.
4. Run `build.bat`.
5. Run `Silverware_Launcher.exe`.

The build script compiles only `main.cpp`; no injector backend or resource file is required.

## Authentication endpoints

The launcher uses the existing Worker host `silverware-auth.jlabisdabest.workers.dev`:

- 24-hour key validation: `POST /api/validate` with `expect: free24` and this PC's device identifier.
- Lifetime sign-in: `POST /api/login` with username, password and this PC's device identifier.

The password is not written to the launcher preferences file. The username and selected login tab may be remembered. Network requests use HTTPS through WinHTTP.

The website links point to `https://jlabisdabest-sudo.github.io/silverware-website`.

## Profile storage

Local profiles are read from `%APPDATA%\Silverware\default.ini`, `profile1.ini` and `profile2.ini`. Backups are written under `%APPDATA%\Silverware\backups\<timestamp>`.

## Verification note

This source was edited and checked for stale injector/process symbols and basic structural consistency in the available Linux workspace. A Windows MSVC build and an on-device login/Steam-launch test have **not** been run here; build and runtime verification must be completed on Windows.
