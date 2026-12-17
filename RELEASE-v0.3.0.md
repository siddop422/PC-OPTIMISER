# PC Optimiser v0.3.0

## Added
- Read-only Processes page: top readable processes ranked by working-set memory.
- Read-only Storage page: fixed local drive used, available, and total space.
- Experimental mouse acceleration toggle with original mouse parameters saved for restore.
- In-app restore for saved mouse parameters.
- Process and storage refresh timers run only while their pages are visible to reduce background work on low-end PCs.

## Safety
- Process monitor never terminates or modifies processes.
- Storage overview is read-only.
- Mouse acceleration is marked Experimental and requires confirmation. Original settings are backed up before changing them, with a restore action in Advanced.
- All other applied settings continue to require confirmation.
- No direct registry edits, network adapter changes, service disabling, security changes, or automatic bloatware removal.

## Notes
- Mouse response is personal and the experimental option may not suit every game or device.
- Process readings are best-effort; protected processes may not be readable.
- No specific FPS improvement is guaranteed.
