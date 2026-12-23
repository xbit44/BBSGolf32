# BBS Golf v3.0b beta tests

December 22, 2026. The release archives were extracted and tested on each platform. Socket callers were automated and used disposable golfer records. No live board was involved.

| Target | Host | SQLite checks | PostgreSQL checks | Stroke reloads per engine |
| --- | --- | ---: | ---: | ---: |
| Windows x86 | Windows | 13/13 | 14/14 | 479 |
| Linux x64 | Pop!_OS 22.04 | 13/13 | 14/14 | 477 |
| FreeBSD amd64 | GhostBSD 26.3, FreeBSD 15.1 | 13/13 | 14/14 | 501 |

All three installation checks completed without warnings on both configurations. Each host ran 12 simulated rounds per engine, covering both nines and all 18 holes on each course. The SQLite and PostgreSQL results matched on each host. Different C++ runtimes can generate different sequences for a new round.

## What passed

- Seven SQLite test groups on each platform covered socket play, course menus, clubhouse colors, simultaneous callers, nine-hole rounds, cold starts and maintenance.
- The Windows editor restored a legacy backup and a copy carrying the RC27 version marker. The saved golfer resumed mid-hole. Damaged data and an unsupported database schema were rejected.
- The course renderer checked 1,008 Classic 16 and XTerm 256 maps. A separate pass checked simple and detailed Unicode on 504 course views and four practice views. These are automated checks of cells, colors and game state.
- Against one PostgreSQL test database, golfers resumed in all six directions between platforms. Five waves of eight callers produced 40 first-stroke saves with the expected charges. Duplicate logins and exclusive tools were refused during play.
- One shared round started on Windows, continued on Linux and finished on GhostBSD. Six interruptions during putting left the saved position intact. All three systems read the same 66-stroke card, balance and single entry charge. This test combined socket play with a C++ driver using the game’s shot and save functions.
- A killed game process, a lost connection and a database restart preserved committed progress. With PostgreSQL stopped, each host reported the outage.

## Try it on your BBS

Run `--check` and `--local` from a fresh install. Make a private door entry for a test account. Start a round, play two shots, check **S** for the scorecard and return to the BBS with **Q**, then **B**. Call back with the same account and verify your lie, wind, strokes and balance. Try **M** on a terminal that supports 256 colors. Check help and redraw at both 80×24 and 80×25.

Live launcher compatibility, terminal fonts, a real midnight rollover and long network outages still need field testing. An outage at the exact moment of commit was not simulated. [Send a report](https://github.com/xbit44/BBSGolf32/issues) with steps and platform details.

## Repeat a socket test

Use Python 3 and an **empty disposable installation for each test**. These scripts create test golfers, balances and rounds. Keep the working path short for DOOR32.SYS. Never point tests at live data. From the extracted game directory run `python3 /path/to/test/courses.py ./bbsgolf32` or `py C:\src\BBSGolf32\test\courses.py .\BBSGOLF32.exe`. The same arguments work for `test.py`, `club.py` and `stress.py`. For `nines.py`, `cold.py` and `maintenance.py`, run in an empty test directory and supply the platform archive path in place of the executable.
