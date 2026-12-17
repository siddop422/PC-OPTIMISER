# PC Optimiser

A lightweight native Windows utility for system inspection, safe maintenance, gaming settings, and restoration.

**Version:** v0.4.0  
**Target:** Windows 10 and Windows 11, x64.  
**Dependencies:** Windows APIs only; no bundled browser, third-party runtime, telemetry, or normal-operation internet requirement.

## Features

### Dashboard
- Live system-wide CPU utilization and memory-use percentage.
- Rolling 60-sample CPU and RAM history graphs (about one minute at the default refresh interval).
- C: drive free-space reading.
- CPU name and logical processor count.
- Windows build and display version, uptime, available/total RAM, battery/AC state, and active built-in power plan where Windows exposes them.
- Graph samples are kept in memory for the current app session; they are not presented as benchmark scores or saved across restarts.

### Gaming
- Applyable Gaming Profile: backs up the current power plan, selects the built-in High Performance plan when available, and reduces selected Windows interface animations.
- Individual High Performance, Balanced, and Power Saver plan controls.
- Reduce or restore selected Windows UI effects.
- No process killing, service disabling, network modification, driver changes, or guaranteed FPS claims.

### Safe cleanup
- Scan the current Windows user's TEMP folder and offer to delete only regular files older than 7 days.
- Recheck file type, age, and path before deletion. Symbolic links, folders, newer files, locked files, and inaccessible files are skipped.
- Empty the Recycle Bin only after a separate permanent-deletion warning.
- The cleanup result reports the number of files removed and the sum of their previous file sizes as an approximate reclaimed amount.

### Process monitor
- Read-only process listing, sorted by working-set memory.
- Shows up to the eight largest readable processes with their PIDs.
- Protected or inaccessible processes are skipped. This page does not terminate or modify processes.

### Storage
- Read-only capacity overview of fixed local drives, showing used, available, and total space.
- No files are changed on this page.

### Startup Analyzer
- Read-only inspection of common current-user and all-user Run/RunOnce registry locations.
- Inspects current-user and common Startup folders.
- Shows entry names, launch source, and available command/path information.
- This page does not disable startup items, modify registry values, or claim to measure startup impact. Entries are displayed for user review only.

### Advanced tweaks
- Built-in Windows power-plan selection.
- Reduce/restore selected Windows interface animations.
- Experimental mouse acceleration disable option with a saved original pointer-settings backup.

### Restore Center
- Before the first app-managed power-plan change, saves the current active power-plan GUID.
- Before changing supported Windows UI animation/effect settings, saves their original values.
- Offers individual restore actions for the saved power plan and original UI effects.
- Mouse settings have a separate backup/restore path.
- Backups are stored locally under %LOCALAPPDATA%\PCOptimiser.
- A restore is reported as complete only after Windows accepts the requested API operation.

## Safety boundaries

PC Optimiser does **not**:
- edit the registry directly (the Startup Analyzer only reads documented startup locations);
- change network adapters, DNS, TCP/IP, firewall, or network settings;
- disable Windows services, Defender, Windows Update, or scheduled tasks;
- kill processes, force-close applications, or automatically uninstall preinstalled apps;
- change the page file, boot configuration, timer resolution, CPU core parking, or GPU driver settings;
- delete browser profiles, Downloads, personal documents, or Windows system files;
- promise or guarantee a specific FPS increase.

Every setting-changing action requires a confirmation. Cancelling the prompt leaves the requested action unapplied. Some Windows operations can partially succeed; the app reports those cases rather than treating them as a complete success.

## Build from source

Install Visual Studio 2022 Build Tools with the **Desktop development with C++** workload and CMake.

Run in PowerShell from the repository folder:

    cmake -S . -B build -A x64
    cmake --build build --config Release

The executable is produced at build/Release/PCOptimiser.exe.

The app uses a native Win32 interface and does not require administrator privileges for its normal features.

## Size target

The release workflow builds the x64 executable and portable ZIP, then fails if either reaches 40 MB.

## Limitations

- Process readings are best-effort and currently show memory, not per-process CPU utilization.
- The process page displays the eight largest readable entries and does not include interactive search/filter controls yet.
- Startup entries are enumerated from common Windows locations; this is not a complete inventory of every possible autostart mechanism.
- CPU and RAM charts are session-only samples, not a persistent history database.
- GPU utilization and per-game FPS are not measured by this version.
- Power-plan availability depends on Windows edition and device configuration.
- Some Windows visual-effect settings may be controlled by policy or device-specific behavior.

## License

MIT. See LICENSE.
