# PC Optimiser

A small, native Windows utility focused on safe, transparent maintenance and gaming settings.

**Status:** initial development build (0.1.0).  
**Target:** Windows 10 and Windows 11, x64.  
**Dependencies:** Windows APIs only; no bundled runtime, browser engine, telemetry, or network access.

## Features

- Live CPU activity, memory use, and C: drive free-space readings.
- Opens the supported Windows pages for Startup Apps, Game Mode, Graphics preferences, and power settings.
- Scans the current Windows user's TEMP folder and offers to delete only regular files older than 7 days.
- Rechecks file type, age, and path before deletion. Symbolic links, folders, newer files, locked files, and inaccessible files are skipped.
- Optional High Performance and Balanced Windows power-plan controls in the **Advanced** page. High Performance requires an explicit warning acknowledgement.

## Safety boundaries

PC Optimiser does **not**:
- edit the registry;
- change network adapters, DNS, TCP/IP, firewall, or network settings;
- disable Windows services, Defender, Windows Update, or scheduled tasks;
- kill processes or force-close applications;
- change the page file, boot configuration, timer resolution, CPU core parking, or GPU driver settings;
- delete browser profiles, Downloads, personal documents, or Windows system files;
- claim or guarantee a specific FPS increase.

The cleanup feature is deliberately limited to the current user's TEMP directory. It requires confirmation before deleting anything. Some files may be in use and will be left alone.

The power-plan controls are marked **Advanced** because performance plans can increase heat, fan noise, and battery drain. The app does not create a new plan; it asks Windows to activate the built-in plan and reports an error if it is unavailable.

## Build from source

Install Visual Studio 2022 Build Tools with the **Desktop development with C++** workload and CMake.

Run these commands in PowerShell from the repository folder:

    cmake -S . -B build -A x64
    cmake --build build --config Release

The executable is produced at build\Release\PCOptimiser.exe.

The application is a native Win32 executable and does not require administrator privileges for its normal features.

## Size target

The project has no third-party runtime or asset dependencies. Release builds are expected to be comfortably below 40 MB. The release workflow packages the executable and this README into a ZIP; the actual artifact size is reported by GitHub Actions.

## Notes

- This tool reports current system readings; it is not a synthetic benchmark.
- Game Mode and per-game GPU preferences are managed by Windows. Their availability depends on the Windows version and hardware.
- The High Performance power plan may not exist on every PC.
- Review the confirmation dialog before cleanup. Deletion from TEMP cannot be undone.

## License

MIT. See LICENSE.
