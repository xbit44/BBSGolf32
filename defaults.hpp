#pragma once
// Same contents as package/BBSGOLF32.ini, also available after accidental removal.
inline constexpr char defaultsIni[]=R"ini(; BBS Golf v3.1  |  SQLite
; Values shown are the defaults. Save this file next to the program.
; Stop all golf sessions before changing storage or maintenance settings.
[Maintenance]
; Yes runs daily work on first available caller. No uses --maint only.
AutoMaint=Yes

[Backups]
; Yes takes a daily snapshot. No still keeps mandatory safety backups.
AutoBackup=Yes
; Successful daily snapshots to keep, 1 to 365. Manual copies never rotate.
BackupKeep=7
; Dedicated backup folder, absolute or relative to the program. Spaces allowed.
BackupPath=backups

[Database]
; SQLite is built in. For a shared game see SYSOP.txt before switching
; Engine to PostgreSQL. Uncomment both keys only in PostgreSQL mode.
; Service=bbsgolf
; BoardID=sfxhq
; Shared play always requires a stable ID. Set AllowNameFallback=No.
Engine=SQLite
; Board data on a local disk. Absolute or relative to the program. Spaces allowed.
DataPath=data

[Gameplay]
; 50 to 150 percent. Higher values move the swing meter faster.
SwingSpeed=100

[Display]
; Offer Unicode (2 or U) and detail (F) on UTF-8 calls only. Art starts off.
AllowUnicode=Yes

[Sound]
; Permission only. New players start with both off.
AllowMusic=Yes
AllowEffects=Yes

[Players]
; Yes offers a display name choice where available. No uses the handle for new players.
AllowNameChoice=Yes
; Yes accepts stable unique names without an ID. No requires a BBS ID.
AllowNameFallback=Yes

[Courses]
; Empty enables all. Comma-separated IDs to skip, e.g. OM,GR (GP,AC,GR,OM).
Disabled=

[Economy]
; Yes enables fictional dollars. No disables fees and prizes.
Enabled=Yes
; Amounts below use whole dollars, 0 to 1000000 except wagers.
; Initial funds for a new golfer.
StartingBalance=5000
; Entry charged at first stroke.
RoundFee=1000
; Additional fee for first start of the board day.
DailyFee=100
; Completion award.
Finish=2000
; Bonus for 1 to 3 over par.
OneToThreeOver=5000
; Bonus for par.
EvenPar=10000
; Bonus for better than par.
UnderPar=40000
; Extra per stroke below par.
PerStrokeUnder=10000
; Award for an ace.
HoleInOne=50000
; Three below par on one hole.
Albatross=5000
; Two below par.
Eagle=1000
; One below par.
Birdie=50
; Yes enables optional experimental wagers. No hides them.
Wagers=No
; Smallest wager, 1 to MaximumWager.
MinimumWager=100
; Largest wager, MinimumWager to 1000000.
MaximumWager=1000

[Rankings]
; Yes permits multiple scores per golfer. No keeps one personal best.
MultipleScores=No

[PlayLimits]
; Daily starts, 0 unlimited or 1 to 9999.
MaxRoundsPerDay=0
; Daily play minutes, 0 unlimited or 1 to 1440.
MaxMinutesPerDay=0
; Local uses the database server clock for PostgreSQL or this host for SQLite.
TimeZone=Local
; Board midnight. Only 00:00 is supported.
ResetTime=00:00
; Yes exempts --local from game limits. No applies them.
ExemptLocalPlayers=Yes

[Network]
; Optional A-Net scores. Set BBSName and enable only after reading NETWORK.txt.
; Leave BBSName blank to stay offline. Enabling networking shares new scores.
; Use 1 to 20 printable ASCII characters. Avoid # and semicolons.
Enabled=No
BBSName=
Hub=https://scores.a-net.online
SignatureHeader=X-A-Net-Signature
)ini";
