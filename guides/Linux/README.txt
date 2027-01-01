BBS Golf v3.1  |  Linux x86-64  |  January 1, 2027

Built on Ubuntu 22.04 x86-64. Requires glibc 2.35 or compatible,
libstdc++ (GLIBCXX 3.4.29), libcurl.so.4 and libcrypto.so.3 even
for offline play. Run ldd ./bbsgolf32 to check for missing libraries.
Use an unprivileged BBS account and a local filesystem. Install the
system CA certificates for A-Net. Local Unix play is silent.

FRESH INSTALL
1. Extract the entire ZIP into a new, dedicated game folder. Keep the
   courses, audio and licenses folders intact. Run these commands from
   the game folder. Substitute your own path.

   cd /srv/bbs/golf31
   chmod 755 bbsgolf32
   ./bbsgolf32 --version
   ./bbsgolf32 --check
   ./bbsgolf32 --local

2. Enter a test name if prompted. Use the arrow keys to move the
   clubhouse highlight. Enter selects. Try T for practice, Q to return,
   M for display and sound, and B to exit. Letter shortcuts still work.
   Local play keeps separate data and stays offline.

3. Set up the door as a native socket program with a fresh drop file.
   Use the actual filename for the caller's node. For example

   ./bbsgolf32 --drop "/srv/bbs/node1/doordrop.ini"

   See SYSOP.txt for DOOR32.SYS, BBSDEV.DRP, socket inheritance and
   limits. Try a named SyncTERM connection at 80x25 or 80x24. Auto
   chooses APC (HD) on compatible terminals. Sound starts off.

NETWORK GOLF
The default is offline. Read NETWORK.txt before enabling it on a BBS.
It shares aliases and new qualifying scores with A-Net. Use an existing
A-Net registration for the same BBS. Existing course records stay local.
Press N in the clubhouse, then D for the daily hole. H shows the rules.
A saved daily round resumes until midnight UTC. Check T for standings.

SYNCHRONET
For a new door, extract the full ZIP to a dedicated directory such
as xtrn/bbsgolf32 under your Synchronet installation. Run the game
checks first. From Synchronet's exec directory run

   jsexec install-xtrn.js ../xtrn/bbsgolf32

On Unix use ./jsexec if the current directory is outside PATH.
Adjust the folder if needed. Select your games section and review
the entry before opening it to callers. The included install-xtrn.ini
sets up BBSGOLF as a native multiuser socket door in the node directory.
It uses doordrop.ini if XTRN_DOORDROP is available, otherwise door32.sys.
Keep the lowercase option and allow the door to inherit the socket.
Keep the existing entry when upgrading. The installer does not enable
A-Net or change Golf preferences. See NETWORK.txt for optional setup.

UPGRADE
Stop all Golf nodes and sync workers. Back up the whole game folder
and external data and backup paths. Extract the new ZIP separately.
From v3.1 RC10, replace only bbsgolf32 in the game folder.
From v3.0b or another older build, copy bbsgolf32 and the
complete audio folder. Back up any customized audio first.
Keep your bbsgolf32.ini, courses, saves and registration.
Refresh the text guides. Add [Network] once if desired as described
in NETWORK.txt. Use the same version on every node.
Run chmod 755 bbsgolf32 and check ldd ./bbsgolf32 for missing libraries.
Run --check before opening the door. To roll back, restore the full
backup.

Please report the OS, BBS, terminal, screen size, color mode and steps
to reproduce a problem. Keep secrets, drop files and player data private.
Share the original ZIP only. Never send an installed game folder.

PLAYER.txt covers controls. LICENSE.txt includes the credits. The
relink directory contains OpenDoors source and relinking material.
The game does not load these files during play.
