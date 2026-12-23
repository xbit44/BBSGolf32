BBS Golf v3.0b   |   Windows x86   |   Public beta
Dec 22, 2026

1. Extract the entire ZIP to a dedicated directory such as
   C:\Doors\Golf. Keep the courses and licenses directories.
   Copying just the EXE will not work. Keep older games separate.

2. Use a Windows console. Run

   cd C:\Doors\Golf
   .\BBSGOLF32.exe --check
   .\BBSGOLF32.exe --local

   Start BBSGOLF32.exe alone for the local menu. M opens the editor,
   C checks the install, P plays locally and H lists commands.

   For a private BBS entry use the launch examples in SYSOP.txt.

3. Enter your name when prompted. G selects a course. Use T
   for practice. Enter starts all 18 holes by default. For a short
   round press L, then F for front nine or B for back nine. Press
   Enter to start. Use A in the length menu to select all 18.
   Aim with the arrows. Press Enter to ready the shot.
   Tap Space to start, tap to set power and tap as cyan reaches white.
   Putts use just the first two taps. Press Enter after the result.

4. Press S for your scorecard. Q opens the clubhouse. Press Enter
   to resume on any call. B in the clubhouse exits the game.
   Leaving or losing carrier keeps the last committed stroke.
   Check At 100% on the green. A 2-foot putt takes about 25% power.

5. Classic 16 is the default. Press M for XTerm 256 on a compatible
   terminal. Press M again to return to Classic 16.

   Unicode art is off by default. The setting is optional. Leave it
   off for regular BBS calls. See SYSOP.txt for private UTF-8 tests.


SQLite is built in and remains the default. For a shared PostgreSQL
game, read the first section of SYSOP.txt. The optional database client
is a separate dependency. --local always tests an isolated SQLite game.

For an SQLite upgrade stop all nodes, keep the old directory intact
and copy data/ and local/ (if present) to the new game. Review your
custom INI settings before launch. Never share SQLite across machines.
Report problems at https://github.com/xbit44/BBSGolf32/issues
Include your OS, BBS, terminal and steps to reproduce the issue.
Keep caller information, drop files and passwords out of reports.
