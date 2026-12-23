# BBS Golf · v3.0b

A native BBS door for Windows, Linux and FreeBSD. Play nine holes before you log off, or spend the evening chasing the course record. Every stroke saves, even if you lose carrier halfway through a hole.

**[Download the public beta](https://github.com/xbit44/BBSGolf32/releases/tag/v3.0b)** · [Player guide](package/PLAYER.txt) · [More screenshots](screenshots/README.md) · [Report a bug](https://github.com/xbit44/BBSGolf32/issues)

![Golden Pines hole 18 in XTerm 256 with the wind compass, power meter and keyboard controls](screenshots/golden-pines-18.png)

*Golden Pines C.C. · Hole 18 · Par 4 · 409 yards · XTerm 256*

## From a DOS door to the first native beta

Chris “Catty” Neubauer of Neubauer Applications Uncorp. wrote the original BBS Golf. The game goes back at least as far as 1992. One of the best things about Catty’s game was calling back the next day and finding your ball right where you left it.

Catty shared her archive with xbit of X-Bit BBS. Inside were the Pascal source for v2.45 and the course files. A separate copy of DOS v2.56 became the reference for how the game played. The native C++20 game reads all 12 original course files, including the putting greens. Each one matches the copy in Catty’s archive byte for byte. You can run it directly on a modern board without a DOS emulator.

We kept the arrow-key aiming, the club keys and the three-tap swing. We spent the most time on what happens when you miss. On Golden Pines 18, a drive at 109% power with a late snap kept finding the fairway in early testing. Now a three-tick miss turns a 100% drive 8 degrees, but the same miss at 109% turns it 26 degrees. There’s a reason to leave a little power in the bag.

## Play a round

| Course | Par | Yards | Preview |
| --- | ---: | ---: | --- |
| Golden Pines C.C. | 72 | 7,451 | [Hole 14](screenshots/golden-pines-14.png) |
| Grand Rapids C.C. | 72 | 7,035 | [Hole 8](screenshots/grand-rapids-08.png) · [Hole 12](screenshots/grand-rapids-12.png) |
| Angel City C.C. | 72 | 7,073 | Try hole 6 in practice |
| Oso Municipal | 70 | 6,223 | The shortest of the four |

From the [clubhouse](screenshots/clubhouse.png), press **Enter** to play all 18 or **G** to choose a course. Before starting a new round, press **L** for the front nine, back nine or all 18. When you already have a round open, **Enter** resumes it.

| Key | On the course |
| --- | --- |
| Arrow keys · **0** | Move the white marker anywhere on the map, or aim back at the pin. |
| **9** · **3** | Choose a longer or shorter club. Check the distance shown for your lie. |
| **Enter** · **Space** | Ready the shot. Tap Space to start, again to set power, then once more as cyan meets white. |
| **S** · **H** · **R** | Open your scorecard, get help or redraw the screen. |
| **Q** | Return to the clubhouse with your round saved. Press **B** there to return to the BBS. |

**Read the compass.** Wind is named for where it comes from. In the picture above, an 18 mph wind from the east pushes the ball west. The yellow pointer shows the push. Short shots drift less.

**Watch the lie.** Rough, sand and trees cut your range. A drive can catch a tree in flight. Water costs a stroke, and the result shows the landing before you continue to the drop.

**Ease up on the green.** The view zooms in and the putter adjusts its range. Putting takes two taps with no wind or snap. Two feet from the cup with an eight-foot meter? Try 25% power.

**Take a few practice swings.** Press **T** in the clubhouse, then **T** to switch between Golden Pines 18 and Angel City 6. Try **W** for wind direction, **+** or **−** for 5, 10, 14 or 18 mph, **C** for calm, **V** for random wind or **G** for the practice green. Your regular round stays where you left it.

**Play for the board record.** Each round length has its own course top ten and personal bests. Check **Y** for your status, **C** for course records, **P** for prizes and **R** for cash rankings. All money is fictional.

## Classic 16, XTerm 256 and Unicode

**Classic 16** is the default. Press **M** in the clubhouse or between shots to switch to **XTerm 256**. Look for striped fairways, shaded water and multicolored trees on dark green. The game remembers your choice. Both modes use the same terrain and shot calculations.

**Unicode art** is optional and off by default. For a UTF-8 connection that passes bytes unchanged, use `BBSDEV.DRP` and set `AllowUnicode=Yes` under `[Display]`. Press **U** in the clubhouse for this call and **F** to switch between simple and detailed shapes. A second **U** restores your saved colors. The game cannot switch a CP437 terminal to UTF-8 mid-call. XTerm 256 works without Unicode.

## Put it on your board

Download the archive for your system and extract **all files into a dedicated, writable game directory**. Keep the `courses/` and `licenses/` folders. Run the install check, then try a local game. Use an ANSI terminal at 80×25 or 80×24.

| Download | Install check | Local play | Sysop guide |
| --- | --- | --- | --- |
| [Windows x86 ZIP](https://github.com/xbit44/BBSGolf32/releases/download/v3.0b/BBSGolf32-v3.0b-windows-x86.zip) | `.\BBSGOLF32.exe --check` | `.\BBSGOLF32.exe --local` | [Windows](guides/Windows/SYSOP.txt) |
| [Linux x64 TAR.GZ](https://github.com/xbit44/BBSGolf32/releases/download/v3.0b/BBSGolf32-v3.0b-linux-x64.tar.gz) | `./bbsgolf32 --check` | `./bbsgolf32 --local` | [Linux](guides/Linux/SYSOP.txt) |
| [FreeBSD amd64 TAR.GZ](https://github.com/xbit44/BBSGolf32/releases/download/v3.0b/BBSGolf32-v3.0b-freebsd-amd64.tar.gz) | `./bbsgolf32 --check` | `./bbsgolf32 --local` | [FreeBSD](package/SYSOP.txt) |

- **Door setup.** Use a native socket door with a fresh `BBSDEV.DRP` or type 2 `DOOR32.SYS` for each node. The BBS must pass a live socket. Point `--drop` at the node’s file. Test on a private menu entry first.
- **One machine.** SQLite is built in. Multiple nodes on the same machine can play at once. Local test golfers stay separate from board golfers.
- **Several machines.** Optional PostgreSQL lets Windows, Linux and FreeBSD share a board. Install the matching libpq client and follow the Sysop guide before switching. Use stable caller IDs and the same drop format across hosts. Never share a SQLite file across machines. There is no automatic import.
- **Board rules.** The [commented INI](package/BBSGOLF32.ini) covers swing speed, available courses, daily limits, fictional fees and prizes, optional wagers, rankings and backup retention.
- **Maintenance.** Daily work runs automatically by default. For scheduled maintenance, set `AutoMaint=No` and run `--maint`. Use `--editor` locally to manage golfers, create a backup or restore one. Both tools need an idle board.
- **Upgrades.** Stop all nodes and make a complete backup first. Keep the old game intact and follow the README in your platform archive. There is no DOS player import.

## Beta testing and source

[Read the test results](TESTING.md) · [Verify downloads](https://github.com/xbit44/BBSGolf32/releases/download/v3.0b/SHA256SUMS.txt) · [Download the full source ZIP](https://github.com/xbit44/BBSGolf32/releases/download/v3.0b/BBSGolf32-v3.0b-source.zip)

Found a bad lie or an odd bounce? Include the course, hole, club, power, snap, aim and wind in your report. For display problems, include your terminal, color mode, OS and BBS software. Please remove personal information from screenshots and keep caller records, drop files and passwords private.

Build and relink instructions cover [Windows](BUILD-Windows.txt), [Linux](BUILD-Linux.txt) and [FreeBSD](BUILD-FreeBSD.txt). The source includes SQLite and the exact OpenDoors source snapshot with the Windows patch.

## Credits

Original BBS Golf © 1993 Chris Neubauer, Neubauer Applications Uncorp. Thanks to Catty for sharing the game and to Brian Pirie, Deuce and the [OpenDoors contributors](https://github.com/RealDeuce/OpenDoors) for the door library.

```
       Native Modernization
          xbit - X-Bit BBS
       Co-Authored-By: codex
              2026
```

OpenAI Codex assisted with development, testing and documentation. BBS Golf is free to play and host. See [credits and terms](LICENSE.txt), [OpenDoors](licenses/OpenDoors.txt) and [Trio](licenses/Trio.txt).
