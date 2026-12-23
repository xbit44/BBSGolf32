BBS Golf v3.0b   |   Public beta   |   FreeBSD amd64
Dec 22, 2026

Use a separate, writable directory on a local FreeBSD filesystem.
Use the same unprivileged account for the BBS door, maintenance and
editor. Use a UTF-8 ANSI terminal of at least 80 columns by 24 rows.
This build targets FreeBSD 15.1 amd64. SQLite is built in.

From the directory containing the archive, start with a new folder.

  mkdir -m 700 "$HOME/golf"
  tar -xzf BBSGolf32-v3.0b-freebsd-amd64.tar.gz -C "$HOME/golf"
  cd "$HOME/golf"
  ./bbsgolf32 --check
  ./bbsgolf32 --local

Run ./bbsgolf32 alone for the local menu. M opens the editor. C checks
the install. P plays locally. Read SYSOP.txt for remote socket setup.
Use the exact filename bbsgolf32.ini alongside the executable. Keep
the course filenames as supplied. No system SQLite server is needed.

Enter plays 18 holes by default or resumes your round. Before starting,
press L and choose F for holes 1-9, B for 10-18 or A for 18. Then Enter.
T opens practice. Use arrows to aim and 9 or 3 to change clubs.
Enter readies a shot. Press Space to start, again for power and once
more for snap. Putting uses only the first two presses. S shows the
scorecard. Q returns to the clubhouse. B exits from the clubhouse.
Classic 16 is the default. M selects XTerm 256. Unicode is optional
and off by default. See PLAYER.txt for the full controls and rules.

SQLite is built in and remains the default. For a shared PostgreSQL
game, read the first section of SYSOP.txt. The optional database client
is a separate dependency. --local always tests an isolated SQLite game.

For an SQLite upgrade stop all nodes, keep the old directory intact
and copy data/ and local/ (if present) to the new game. Review your
custom INI settings before launch. Never share SQLite across machines.
Report problems at https://github.com/xbit44/BBSGolf32/issues
Include your OS, BBS, terminal and steps to reproduce the issue.
Keep caller information, drop files and passwords out of reports.
