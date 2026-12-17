# PC Optimiser

A small, native Windows utility focused on safe, transparent maintenance and gaming settings.

**Status:** v0.2.0.  
**Target:** Windows 10 and Windows 11, x64.  
**Dependencies:** Windows APIs only; no bundled runtime, browser engine, telemetry, or network access.

## Features

- Live CPU activity, memory use, and C: drive free-space readings.
- **Apply Gaming Profile:** switches to the built-in High Performance power plan (when available) and reduces selected Windows UI animations.
- Reduce or restore Windows UI animations directly inside the app using the documented SystemParametersInfo API.
- Select High Performance, Balanced, or Power Saver power plans directly inside the app.
- Scan the current Windows user's TEMP folder and offer to delete only regular files older than 7 days.
- Empty the Recycle Bin directly from the app after a separate permanent-deletion warning.
- Every system change asks for confirmation first. Cancel leaves the setting unchanged.
- Power-plan operations report an error if a plan is unavailable on the device.

## Safety boundaries

PC Optimiser does **not**:
- edit the registry directly;
- change network adapters, DNS, TCP/IP, firewall, or network settings;
- disable Windows services, Defender, Windows Update, or scheduled tasks;
- kill processes, force-close applications, or remove preinstalled applications;
- change the page file, boot configuration, timer resolution, CPU core parking, or GPU driver settings;
- delete browser profiles, Downloads, personal documents, or Windows system files;
- promise or guarantee a specific FPS increase.

The TEMP cleanup feature is limited to the current user's TEMP directory. It considers regular files older than 7 days, rechecks their type and age before deletion, and skips symbolic links, folders, newer files, locked files, and inaccessible files. Cleanup requires confirmation.

**Recycle Bin emptying is destructive:** it permanently deletes all items in the Recycle Bin on all drives. The app shows a separate warning before doing this.

The animation controls change Windows user-interface effects and animations. They do not change 3D rendering, game graphics settings, or GPU drivers; FPS improvements are not guaranteed. The restore button enables those UI effects again.

Power-plan controls use Windows' built-in Balanced, Power Saver, and High Performance plans. High Performance can increase heat, fan noise, and battery drain; Power Saver can reduce performance. These options are visibly identified and require confirmation.

## Build from source

Install Visual Studio 2022 Build Tools with the **Desktop development with C++** workload and CMake.

Run these commands in PowerShell from the repository folder:

    cmake -S . -B build -A x64
    cmake --build build --config Release

The executable is produced at build\Release\PCOptimiser.exe.

The application is a native Win32 executable and does not require administrator privileges for its normal features.

## Size target

The project has no third-party runtime or asset dependencies. The release workflow builds a portable executable and ZIP, then enforces the 40 MB size limit for both.

## Notes

- Live system readings are informational, not synthetic benchmark scores.
- Power-plan availability depends on the PC and Windows configuration.
- Changes are applied only after an explicit confirmation dialog.
- Some changes take effect immediately; Windows may manage the resulting visual behaviour.

## License

MIT. See LICENSE.
