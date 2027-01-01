# BBS Golf · v3.1

A native BBS door for Windows, Linux and FreeBSD. Play nine holes before you log off, or spend the evening chasing the course record. Every stroke saves, even if you lose carrier halfway through a hole.

**[Download v3.1](https://github.com/xbit44/BBSGolf32/releases/tag/v3.1)** · [Player guide](package/PLAYER.txt) · [More screenshots](screenshots/README.md) · [Report a bug](https://github.com/xbit44/BBSGolf32/issues)

![Golden Pines hole 18 in XTerm 256 with the wind compass, power meter and keyboard controls](screenshots/golden-pines-18.png)

*Golden Pines C.C. · Hole 18 · Par 4 · 409 yards · XTerm 256*

## About BBS Golf

**Owner:** xbit @ [x-bit.org](https://x-bit.org/info)<br>
**Co-Authored-By:** `OpenAI Codex (GPT-6.3 Astra)`

BBS Golf was born out of a love for the original DOS door game written by Chris “Catty” Neubauer of Neubauer Applications Uncorp.

Our goal was to preserve the gameplay, charm and simplicity that made the original BBS Golf so enjoyable, while bringing it into the modern era with improved graphics, sound, networking and native cross-platform support.

**A special thank you to Catty** for creating such a memorable door game and for sharing her original source code and course files with us. Without her generosity, this project would not have been possible.

We hope calling back tomorrow and finding your golf ball right where you left it brings back some great memories.

## New in v3.1

- **Clubhouse and Network Golf** support arrow keys, Enter and the familiar shortcuts.
- **TrueColor 24-bit and SyncTERM APC (HD)** bring more detail to all four courses, practice and the putting green. Auto checks what the terminal supports.
- **Sound** adds 19 effects and the clubhouse theme *Morning Tee*. Both channels start off.
- **A-Net** brings a one-hole Daily Challenge and all-time course records to participating boards. Network play is optional.
- **DOORDROP.INI** joins DOOR32.SYS and BBSDEV.DRP for native socket doors. See the [Sysop guide](package/SYSOP.txt) for Spitfire-X settings.
- **Synchronet** can use the included [install-xtrn.ini](install-xtrn.ini) to set up a new door.

## Play a round

| Course | Par | Yards | Preview |
| --- | ---: | ---: | --- |
| Golden Pines C.C. | 72 | 7,451 | [Hole 14](screenshots/golden-pines-14.png) |
| Grand Rapids C.C. | 72 | 7,035 | [Hole 8](screenshots/grand-rapids-08.png) · [Hole 12](screenshots/grand-rapids-12.png) |
| Angel City C.C. | 72 | 7,073 | Try hole 6 in practice |
| Oso Municipal | 70 | 6,223 | The shortest of the four |

Move the [clubhouse](screenshots/clubhouse.png) highlight with the arrows and press **Enter** to select. Letter shortcuts still work. With Play highlighted, press **Enter** to play all 18 or **G** to choose a course. Before starting a new round, press **L** for the front nine, back nine or all 18. Select **Resume round** to pick up where you left off.

| Key | On the course |
| --- | --- |
| Arrow keys · **0** | Move the white marker anywhere on the map, or aim back at the pin. |
| **9** · **3** | Choose a longer or shorter club. Check the distance shown for your lie. |
| **Enter** · **Space** | Ready the shot. Tap Space to start, again to set power, then once more as cyan meets white. |
| **S** · **H** · **R** | Open your scorecard, get help or redraw the screen. |
| **Q** | Return to the clubhouse with your round saved. Press **B** there to return to the BBS. |

**Read the compass.** Wind is named for where it comes from. In the picture above, an 18 mph wind from the east pushes the ball west. In APC (HD), the red needle shows the push. Short shots drift less.

**Watch the lie.** Rough, sand and trees cut your range. A drive can catch a tree in flight. Water costs a stroke, and the result shows the landing before you continue to the drop.

**Ease up on the green.** The view zooms in and the putter adjusts its range. Putting takes two taps with no wind or snap. Two feet from the cup with an eight-foot meter? Try 25% power.

**Take a few practice swings.** Press **T** in the clubhouse, then **T** to switch between Golden Pines 18 and Angel City 6. Try **W** for wind direction, **+** or **−** for 5, 10, 14 or 18 mph, **C** for calm, **V** for random wind or **G** for the practice green. Your regular round stays where you left it.

**Play for the board record.** Each round length has its own course top ten and personal bests. Check **Y** for your status, **C** for course records, **P** for prizes and **R** for cash rankings. All money is fictional.

## Display and sound

Press **M** in the clubhouse. **1** cycles the color modes, including Classic 16 and XTerm 256. **2** previews Unicode on supported UTF-8 calls. **3** and **4** switch effects and music off or back to their previous volume. Use Left and Right to adjust volume in 10% steps. **T** lets you audition effects. **S** saves and **Esc** cancels. Between shots, **M** cycles colors.

Auto selects APC (HD) when the terminal confirms the required graphics support. The same course data and shot calculations apply across modes. If the display looks wrong, choose Classic 16. See the [player guide](package/PLAYER.txt) for controls and terminal requirements.

## Network Golf

On a participating BBS, press **N**, then **D** to play or resume today’s hole. It’s free. Every golfer gets one attempt per BBS with the same wind and a 100% swing meter. All 72 holes come up once per shuffle. Each stroke saves separately from your regular round. Finish before midnight UTC.

**T** shows today’s standings, **Y** shows yesterday’s results and **1** through **4** open the four course boards. Each BBS can hold one best 18-hole record per course. Fewer strokes win and ties share a rank. Press **H** for the rules.

A-Net starts off. Enabling it shares the BBS name, caller aliases and new qualifying scores with the hub. Existing records stay local. Network play requires SQLite, a socket caller and a stable account ID. See the A-Net guide for your platform before enabling it.

## Put it on your board

Extract the entire ZIP into a **dedicated, writable game directory**. Keep the supplied folders together. Use an ANSI terminal at 80×25 or 80×24. On Unix, run `chmod +x bbsgolf32` if your extractor lost the execute bit.

| Download | Install check | Local play | Guides |
| --- | --- | --- | --- |
| [Windows 7 SP1, 10 and 11 · Win32 x86 ZIP](https://github.com/xbit44/BBSGolf32/releases/download/v3.1/BBSGolf32-v3.1-Win32.zip) | `.\BBSGOLF32.exe --check` | `.\BBSGOLF32.exe --local` | [Setup](guides/Windows/README.txt) · [Sysop](guides/Windows/SYSOP.txt) · [A-Net](guides/Windows/NETWORK.txt) |
| [Linux x86-64 ZIP](https://github.com/xbit44/BBSGolf32/releases/download/v3.1/BBSGolf32-v3.1-Linux-x64.zip) | `./bbsgolf32 --check` | `./bbsgolf32 --local` | [Setup](guides/Linux/README.txt) · [Sysop](guides/Linux/SYSOP.txt) · [A-Net](guides/Linux/NETWORK.txt) |
| [FreeBSD 15 amd64 ZIP](https://github.com/xbit44/BBSGolf32/releases/download/v3.1/BBSGolf32-v3.1-FreeBSD-amd64.zip) | `./bbsgolf32 --check` | `./bbsgolf32 --local` | [Setup](guides/FreeBSD/README.txt) · [Sysop](guides/FreeBSD/SYSOP.txt) · [A-Net](guides/FreeBSD/NETWORK.txt) |

### Synchronet installation

For a new **Synchronet** installation, extract to `xtrn/bbsgolf32` and run `jsexec install-xtrn.js ../xtrn/bbsgolf32` from Synchronet’s exec directory. Use `./jsexec` on Unix. Select the games section and check the entry with a test account.

New entries use [DOORDROP.INI](https://github.com/SynchronetBBS/sbbs/blob/master/docs/doordrop_ini.md) if the host defines XTRN_DOORDROP and DOOR32.SYS otherwise. Keep an existing door entry when upgrading.

### Changing drop files

Spitfire-X matches BBSDEV.DRP by user key. Synchronet matches DOOR32.SYS by positive user number. Avoid recycling numbers and check a saved round before switching formats.

### Hosting and upgrades

- **Door setup.** Use a native socket door with a fresh `DOORDROP.INI`, `BBSDEV.DRP` or type 2 `DOOR32.SYS` for each node. The BBS must pass a live socket. Point `--drop` at the node’s file. Test on a private menu entry first.
- **One machine.** SQLite is built in. Multiple nodes on the same machine can play at once. Local test golfers stay separate from board golfers.
- **Several machines.** Optional PostgreSQL lets Windows, Linux and FreeBSD share a board. Install the matching libpq client and follow the Sysop guide before switching. Use stable caller IDs and the same drop format across hosts. Never share a SQLite file across machines. There is no automatic import.
- **Board rules.** The [commented INI](package/BBSGOLF32.ini) covers swing speed, available courses, daily limits, fictional fees and prizes, optional wagers, rankings and backup retention.
- **Maintenance.** Daily work runs automatically by default. For scheduled maintenance, set `AutoMaint=No` and run `--maint`. Use `--editor` locally to manage golfers, create a backup or restore one. Both tools need an idle board.
- **Upgrades.** Stop Golf and its sync workers. Back up the full installation and any external data and backup paths. Extract separately. From v3.0b copy the program and complete `audio/` directory. From v3.1 RC10 only the executable is required. Preserve your INI, courses, saves and registration. Update the guides and run `--check` before reopening.

## Source and testing

[Test results](TESTING.md) · [Checksums](https://github.com/xbit44/BBSGolf32/releases/download/v3.1/SHA256SUMS.txt) · [Source ZIP](https://github.com/xbit44/BBSGolf32/releases/download/v3.1/BBSGolf32-v3.1-Source.zip) · [What changed](package/WHATSNEW.txt)

Found a bad lie or an odd bounce? Include the course, hole, club, power, snap, aim and wind in your report. For display problems, include your terminal, color mode, OS and BBS software. Please remove personal information from screenshots and keep caller records, drop files and passwords private.

Build and relink instructions cover [Windows](BUILD-Windows.txt), [Linux](BUILD-Linux.txt) and [FreeBSD](BUILD-FreeBSD.txt). The source includes SQLite and the exact OpenDoors source snapshot with the Windows queue patch and the in-memory session patch.

## Credits

Original BBS Golf © 1993 Chris Neubauer, Neubauer Applications Uncorp. Catty shared the original Pascal source and course data. The native C++20 game reads the 12 course files directly.

Thanks to Jerry Reed (StingRay) of A-Net Online for hosting the leaderboards, sharing his integration notes and providing Game Hub 1.0 and Score Hub 2.1.0 for testing. Thanks to Brian Pirie, Deuce and the [OpenDoors contributors](https://github.com/RealDeuce/OpenDoors) for the door library.

BBS Golf is free to play and host. See the [credits and terms](LICENSE.txt), [OpenDoors](licenses/OpenDoors.txt), [Trio](licenses/Trio.txt), [libmd](licenses/libmd.txt) and [curl](licenses/curl.txt).
