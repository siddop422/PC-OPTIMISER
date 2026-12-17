# PC Optimiser

A lightweight native Windows utility for transparent maintenance, gaming settings, and system inspection.

**Version:** v0.3.0  
**Target:** Windows 10 and Windows 11, x64.  
**Dependencies:** Windows APIs only; no bundled runtime, browser engine, telemetry, or network access.

## Features

### Dashboard and gaming
- Live CPU activity, memory use, and C: drive free-space readings.
- Apply Gaming Profile: selects the built-in High Performance plan when available and reduces selected Windows UI animations.
- Reduce or restore selected Windows UI animations directly in the app.
- Select High Performance, Balanced, or Power Saver power plans directly in the app.

### New system tools
- **Processes:** read-only process memory monitor, ranked by working-set memory. Refreshes only while its page is open. It never terminates processes; protected processes may not be readable.
- **Storage:** read-only overview of fixed local drives, showing used, available, and total capacity.
- **Experimental mouse option:** disable Windows pointer acceleration after saving the current pointer thresholds and acceleration values to a small INI backup under LocalAppData. Restore uses that saved backup. This changes mouse feel and may not suit every game or mouse.

### Cleanup
- Scan the current Windows user's TEMP folder and offer to delete only regular files older than 7 days.
- Recheck file type, age, and path before deletion. Symbolic links, folders, newer files, locked files, and inaccessible files are skipped.
- Empty the Recycle Bin after a separate permanent-deletion warning.

Every setting change requires confirmation. Cancel leaves the setting unchanged.

## Safety boundaries

PC Optimiser does **not**:
- edit the registry directly;
- change network adapters, DNS, TCP/IP, firewall, or network settings;
- disable Windows services, Defender, Windows Update, or scheduled tasks;
- kill processes, force-close applications, or automatically uninstall preinstalled apps;
- change the page file, boot configuration, timer resolution, CPU core parking, or GPU driver settings;
- delete browser profiles, Downloads, personal documents, or Windows system files;
- promise or guarantee a specific FPS increase.

**TEMP cleanup:** restricted to regular files older than 7 days in the current user's TEMP folder. The app checks file type and age again before deletion.

**Recycle Bin:** emptying permanently deletes all items in the Recycle Bin on all drives. Review the separate warning before proceeding.

**Mouse acceleration:** marked **Experimental** because pointer response is personal. PC Optimiser saves the original Windows mouse parameters before changing them. Restore is available in the Advanced page. This option does not change hardware DPI.

**Power plans:** use Windows' built-in Balanced, Power Saver, and High Performance plans. High Performance can increase heat, fan noise, and battery drain. Power Saver can reduce performance.

**UI animations:** these change desktop interface effects, not 3D rendering or GPU settings. FPS gains are not guaranteed.

## Build from source

Install Visual Studio 2022 Build Tools with the **Desktop development with C++** workload and CMake.

Run in PowerShell from the repository folder:

    cmake -S . -B build -A x64
    cmake --build build --config Release

The executable is produced at build\Release\PCOptimiser.exe.

The app uses a native Win32 interface and does not require administrator privileges for its normal features.

## Size target

There are no third-party runtime or asset dependencies. The release workflow builds the executable and portable ZIP, then fails if either reaches 40 MB.

## Notes

- Process and drive pages are read-only; no process termination or disk modification is performed there.
- Process memory readings are best-effort. Access to protected processes is restricted by Windows and those processes are skipped.
- Power-plan availability depends on device and Windows configuration.
- Some UI settings take effect immediately; Windows may manage their resulting visual behaviour.
- Changes are only applied after explicit confirmation.

## License

MIT. See LICENSE.
