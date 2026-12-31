# Aimlog: server-side input and shot logger

With `sv_aimlog 1` the game writes a binary log of what every player does, for
looking into suspected cheating and for measuring antilag:

- every usercmd: view angles, buttons and movement, with the player's position,
  weapon, zoom and health
- every bullet, right after the antilag rewind: start, aim direction, final
  direction with spread, rewind time and ping
- every hit on a player: location, hit point and the target's (rewound) position
- once a second: each player's ping and team, the round state and the time
- connects, name changes, and each player's xerp and antilag settings

It is off by default. It changes nothing in the game and sends nothing to
clients.

## Privacy

A log holds every player's name and raw input. It has no IP addresses or
SteamIDs, but the match id links it to the stats log, which does. If you turn it
on:

- **Tell your players**, for example in the MOTD. The game doesn't do it for you.
- Keep the logs private, and delete them when you no longer need them.
- Keep them out of directories that are uploaded or that clients can download
  from.

## Settings

- `sv_aimlog [0/1/2]` (default: "0") - 1 logs everything, 2 leaves out the
  commands of spectators. Can be changed at any time.
- `sv_aimlog_dir` (default: "aimlog") - where the logs go: an absolute path, or
  relative to the directory the server runs in. The default is `aimlog/` next to
  `action/`. It is created if it doesn't exist.

Example: `set sv_aimlog 2`

`sv aimlog_name` prints the current log's path.

## Files

- Logs are gzipped (`.aimlog.gz`). A build without zlib writes plain `.aimlog`.
- A log opens when the first real player is on the server, as
  `<date>-<time>-<map>.aimlog.gz`.
- When the MVD that the game records (`use_mvd2`) stops, the log closes and gets
  the MVD's name. So a log with an MVD's name is finished. The next MVD on the
  same map gets its own log.
- Without an MVD the log closes at the map change and keeps its first name.
- If something else records the MVDs, run `sv aimlog_name <name>` right after its
  `mvdrecord`. That log closes at the map change, or at the next `aimlog_name`.
- A log in which nobody fired is deleted.
- Data is written every 5 seconds. After a crash the log is readable up to there,
  but unzip tools warn about an unexpected end.

A 20-minute 4v4 match is about 8 MB, or 27 MB unpacked. Nothing deletes old logs.

## Format (version 1)

Little-endian. A 256-byte header, then fixed-size records whose first byte is the
type. The header lists the size of every type, so a reader can skip types it
doesn't know.

`frame` in every record is `level.realFramenum`, which counts every server frame,
also while paused.

### Header (256 bytes)

| Offset | Type | Field |
|---|---|---|
| 0 | char[8] | magic `AQ2AIMLG` |
| 8 | u32 | format version (1) |
| 12 | u32 | header size (256) |
| 16 | u32 | hz: server frames per second |
| 20 | u32 | framediv (hz / 10) |
| 24 | u32 | maxclients |
| 28 | u32 | flags: 1 sv_antilag, 2 sv_antilag_interp, 4 teamplay, 8 use_mvd2 |
| 32 | i64 | unix time when the log was opened |
| 40 | u32 | realFramenum at open |
| 44 | u32 | framenum at open |
| 48 | char[32] | map |
| 80 | char[32] | game version |
| 112 | char[64] | hostname |
| 176 | u8[32] | size of each record type, indexed by type |
| 208 | char[40] | match id, `mid` in the stats feed and the stats log |
| 248 | u8[8] | reserved (0) |

### Records

`client` is the client slot, 0 to maxclients - 1, the same number as the player
number in the MVD and `c` in the stats feed.

Client flags (CMD, PING, CLIENT): 1 bot, 2 observer (not on a team / spectator),
4 dead or not spawned, 8 chasecam, 16 intermission, 32 paused, 64 MVD spectator.

**1 TIME** (24), once a second and at open

| 0 u8 type | 1 u8 flags: 1 round going, 2 lights-camera-action, 4 warmup, 8 paused, 16 intermission, 32 round countdown, 64 game going | 2 pad[2] | 4 u32 frame | 8 u32 framenum | 12 u32 level time ms | 16 i64 unix time |

**2 CLIENT** (24): connect/name change, begin, disconnect

| 0 type | 1 u8 client (slot 0..maxclients-1) | 2 u8 event: 1 present at open, 2 connect or name change, 3 entered game, 4 disconnect | 3 u8 flags | 4 u32 frame | 8 char[16] name |

**3 CMD** (32): one per usercmd, written before the command is executed

| Offset | Type | Field |
|---|---|---|
| 0 | u8 | type |
| 1 | u8 | client |
| 2 | u8 | flags |
| 3 | u8 | msec |
| 4 | u32 | frame |
| 8 | i16[3] | angles (raw usercmd shorts; view = angles + delta_angles) |
| 14 | u8 | buttons (1 attack, 2 use, 128 any) |
| 15 | u8 | weapon (`curr_weap`, NAME_NUM value) |
| 16 | i16[3] | forwardmove, sidemove, upmove |
| 22 | i16[3] | origin in 1/8 units (pmove), position *before* this command |
| 28 | u8 | pm_flags (1 ducked, 4 on ground, ...) |
| 29 | i8 | viewheight |
| 30 | u8 | fov (90 = unzoomed) |
| 31 | u8 | health (clamped 0..255) |

**4 DELTA** (16): the client's `pmove.delta_angles`, written before the first
CMD and whenever it changes (spawn, teleport)

| 0 type | 1 u8 client | 2 pad[2] | 4 u32 frame | 8 i16[3] delta_angles | 14 pad |

**5 SHOT** (64): one per bullet/pellet, after antilag rewind and spread

| Offset | Type | Field |
|---|---|---|
| 0 | u8 | type |
| 1 | u8 | shooter |
| 2 | u8 | mod (1 MK23, 2 MP5, 3 M4, 4 M3, 5 HC, 6 SNIPER, 7 DUAL) |
| 3 | u8 | flags: 1 antilag applied, 2 client opted out of antilag, 4 AP round (`fire_lead_ap`), 8 start in water |
| 4 | u32 | frame |
| 8 | f32[3] | start (muzzle) |
| 20 | f32[3] | aim direction before spread (view + kick) |
| 32 | f32[3] | final direction including spread (unit vector) |
| 44 | f32 | spread offset right (units at 8192) |
| 48 | f32 | spread offset up |
| 52 | f32 | antilag rewind, seconds (same formula as `antilag_rewind_all`) |
| 56 | u16 | shooter ping, ms |
| 58 | u16 | hspread |
| 60 | u16 | vspread |
| 62 | u16 | pellet index within one trigger pull (shotgun/HC), else 0 |

Shots blocked inside a wall (muzzle trace fails in `fire_lead`) are not
logged; knife throws, kicks and grenades are not shots (their hits are).

**6 HIT** (64): every damage event on a player from `T_Damage`

| Offset | Type | Field |
|---|---|---|
| 0 | u8 | type |
| 1 | u8 | attacker (255 = not a client) |
| 2 | u8 | target |
| 3 | u8 | mod |
| 4 | u32 | frame |
| 8 | u8 | location: 0 none, 1 head, 2 chest, 3 stomach, 4 legs, 5 kevlar helmet, 6 kevlar vest |
| 9 | u8 | flags: 1 friendly fire, 2 target was antilag-rewound, 4 armor worn |
| 10 | i16 | damage after location scaling |
| 12 | f32[3] | hit point |
| 24 | f32[3] | target origin (rewound when flag 2) |
| 36 | f32[3] | damage direction |
| 48 | f32[3] | attacker origin |
| 60 | i16 | target mins[2] |
| 62 | i16 | target maxs[2] as used for the location (crouch-adjusted) |

**7 PING** (16), each client once a second

| 0 type | 1 u8 client | 2 u8 team | 3 u8 flags | 4 u32 frame | 8 u16 ping ms | 10 u16 usercmds since previous PING | 12 i16 health | 14 u8 weapon | 15 u8 packet loss (255 = not available to the game) |

**8 NAME** (136): the MVD that is being recorded. `frame` is the log frame
where it starts: log frame = MVD frame + this frame.

| 0 type | 1 pad[3] | 4 u32 frame | 8 char[128] name |

**9 END** (8): clean close

| 0 type | 1 pad[3] | 4 u32 frame |

**10 SETTINGS** (12): when the log opens and when a value changes

| 0 type | 1 u8 client | 2 u8 xerp in effect: 0 off, 1 full tick, 2 half tick | 3 u8 flags: 1 opted out of antilag | 4 u32 frame | 8 u32 stats feed id (`p` in `doc/stats-feed.md`, 0 = none) |
