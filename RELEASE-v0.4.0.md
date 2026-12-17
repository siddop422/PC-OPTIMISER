# PC Optimiser v0.4.0

## Added
- Startup Analyzer reads common current-user and all-user Run/RunOnce locations plus Startup folders. It is read-only and does not disable entries.
- Restore Center saves the active power-plan GUID before the first app-managed power-plan change.
- Restore Center saves five selected Windows UI animation/effect values before the first app-managed visual-effects change.
- Individual restore actions for the previous power plan and saved Windows visual-effect settings.
- Dashboard hardware details: CPU model, logical processor count, Windows build/display version, uptime, available/total RAM, battery/AC state, and active power plan where available.
- Rolling in-session CPU and RAM history graphs.
- Button hover visual feedback.

## Safety and behavior
- Startup analysis never modifies registry values or startup folders.
- Power-plan and visual-effect backups are stored under %LOCALAPPDATA%\PCOptimiser.
- Restore actions require confirmation and are marked successful only when Windows accepts the operation.
- Existing TEMP cleanup, Recycle Bin confirmation, read-only process and storage pages, and mouse-settings backup remain.

## Known limitations
- Process monitor currently shows the eight largest readable process memory footprints; it does not provide per-process CPU usage or interactive filtering.
- Startup analysis covers common Run/RunOnce keys and Startup folders, not every autostart mechanism.
- Dashboard graphs are session-only and are not saved between launches.
- GPU utilization and per-game FPS are not measured.
- Build and packaging CI verifies compilation and the 40 MB package limit; it does not replace testing on physical Windows 10/11 hardware.

## Build verification
- GitHub Actions Windows x64 build and portable-package staging completed successfully on the corrected v0.4.0 source (run 23).
- The combined uploaded workflow artifact was 258,615 bytes. CI enforces that the standalone executable and portable ZIP are each below 40 MB.
- This CI result confirms compilation and packaging; it does not replace testing on physical Windows 10/11 hardware.
