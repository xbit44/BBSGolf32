# BBS Golf v3.1 tests

January 1, 2027. Tests used the final executables from fresh ZIP extractions, disposable player data and scripted callers. No public scores or BBS registrations were sent.

| Package | Test environment | SQLite check | Local startup | Socket play |
| --- | --- | --- | --- | --- |
| Win32 x86 | Windows 11, build 26300 | 13/13 | Hidden console | 18 holes |
| Linux x86-64 | Ubuntu 22.04 under WSL 1 | 13/13 | Pseudoterminal | 18 holes |
| FreeBSD amd64 | GhostBSD, FreeBSD 15.1-RELEASE-p8 | 13/13 | Pseudoterminal | 18 holes |

All three builds finished a scorecard using deliberately short shots up to the 10-stroke cap. Each run checked saved progress, the completed 18-hole record and SQLite integrity. Separate shot simulations cover normal scoring and putting.

## What passed

- On all three platforms, automated checks exercised DOORDROP.INI, DOOR32.SYS and BBSDEV.DRP, profile selection, practice, full and nine-hole routes, duplicate login rejection, simultaneous callers, save and resume, rankings, maintenance, backups and recovery after interruption.
- An emulated terminal checked arrow navigation, shortcuts, redrawing and the APC (HD) clubhouse at 80×24 and 80×25 with UTF-8 and IBM437. A simulated cache answered the game’s image requests.
- A private loopback hub checked the Daily Challenge, resume, signed score submission, confirmed standings, rejection and pending uploads. This exercise did not contact A-Net. Existing local records were kept out of the submission queue.
- PostgreSQL 14.17 over TLS ran in an isolated test environment. A Linux caller started a round. Windows and FreeBSD resumed the same record and each saved another stroke. The database showed one open round at revision three. The optional client libraries are separate from the game.
- Windows EXE-only upgrade and rollback tests switched between RC10 and v3.1 with the same golfer, saved stroke and settings on both simulated hosts. Windows upgrade tests preserved the old INI and open round from v3.0b with the new executable and audio folder. The executable-only upgrade from v3.1 RC10 preserved the open round, wind, cash, color choice and volume settings. The editor verified a previous backup and canceled at the review screen.
- Six additional Linux C++ tests exercised all 72 holes, 434 green views, 1,512 RGB maps, 1,728 paired shots, 19 effects and 2,000 sound preference combinations. Twelve simulated rounds covered all lengths on every course with 477 stroke reloads. Recovery tests checked 468 commits and refused duplicate finishes.
- The three relink kits produced working version checks. The Windows package passed the x86 subsystem and known incompatible import checks. Synchronet JSexec 3.21e parsed the installer from each ZIP. The local install-xtrn.js program function ran with a mock Games section. With XTRN_DOORDROP defined as 14 it selected DOORDROP.INI. Without that definition it selected DOOR32.SYS. Both paths kept native multiuser and lowercase flags and declined a duplicate entry.
- Socket fixtures switched a saved round from BBSDEV.DRP to an SFX-style DOORDROP.INI and checked a DOOR32.SYS identity against a Synchronet-style file. They exercised both CP437 and UTF-8, environment and explicit paths, zero time, invalid data, duplicate sessions and return to the host. Both host profiles resumed a Daily Challenge across the switch.
- xbit reported a successful Spitfire-X launch and resume over SSH with the preceding Windows DOORDROP.INI test build.

## Coverage limits

The final Win32 build ran on Windows 11. Windows 7 SP1 and Windows 10 remain targets. Earlier builds had field testing on those systems. Import checks cannot establish gameplay or HTTPS behavior on a particular installation. Linux testing used WSL 1. FreeBSD testing used GhostBSD. Live Synchronet installation, the BBS file importer, physical terminal and sound output, live A-Net, real midnight rollover and prolonged outages were outside these tests.

## Try it on your BBS

Run `--check` and `--local` from a fresh install. Make a private door entry for a test account. Start a round, play two shots, check **S** for the scorecard and return to the BBS with **Q**, then **B**. Call back using the same account and verify your lie, wind, strokes and balance. Check **M**, help and redraw at 80×24 and 80×25. For terminal coverage, try SyncTERM 2.x and 1.x, Windows Terminal, Linux and FreeBSD terminals and a browser client where available. Confirm keyboard input, sound and graphics on the actual connection.

## Repeat a socket test

Use Python 3 with SQLite support and a fresh disposable extraction for each test. Keep networking disabled. Use a short writable directory for `GOLF_TEST_NODES`. Never point these scripts at live installations.

Run `python3 /path/to/test/courses.py ./bbsgolf32` or `py C:\src\BBSGolf32\test\courses.py .\BBSGOLF32.exe` from the extracted game folder. The same arguments work for `doordrop.py`, `test.py`, `club.py` and `stress.py`. For `nines.py`, `cold.py`, `hd_club.py` and `maintenance.py`, use an empty working directory and pass the platform ZIP path in place of the executable.
