# TNG stats feed

Machine-readable match data recorded into MVD2 demos, so demo parsers get
kills, assists and per-weapon stats without scraping console text.

The game module sends one text line per record in an `svc_userstatistic`
message (command 31: a string and a 32-bit long, the long being the format
version, currently `1`). Teamplay only.

## Who receives it

- **The MVD dummy**, always while `stats_feed 1`. The engine records only the
  dummy's copy into demos (`filter_unicast_data` in `src/server/mvd.c`), so
  every demo holds the feed exactly once, tagged with the dummy's client
  number.
- **Spectators who ask for it**: userinfo `cl_spectatorstats 1`, team 0 only,
  protocol 38 only (older clients drop on command 31). For bots and tools,
  e.g. `set cl_spectatorstats 1 u` in their config.
- **Never players in teams**, alive or dead.

On demo or GTV playback the engine forwards command 31 to every protocol 38
viewer and to no older viewer (`MVD_UnicastSend` in `src/server/mvd/parse.c`).
An AQtion client prints the lines with `cl_stats_echo 1`.

## Cvars

| Cvar | Default | Meaning |
|---|---|---|
| `stats_feed` | `1` | 0 turns the feed off |
| `stats_live_ms` | `1000` | `matchdelta` at most this often; 0 = only round-end `matchstats` and events |
| `cl_spectatorstats` (userinfo) | `0` | spectator receives the feed |
| `cl_stats_echo` (client) | `0` | print received feed lines as `[stat] ...` |

## Records

Every line is `name key=value ...`. Values are integers unless quoted; quoted
values escape `"` and `\` with a backslash. A reader should ignore unknown
records and keys. Keys follow the JSON stats log (`tng_stats.c`) and the
SteamDB tables. SteamIDs, Discord ids, IPs, server id and positions are never
sent.

| Record | When | Keys |
|---|---|---|
| `gamematch` | map start, right after the game starts an MVD recording, every round start, whenever a team name changes, and after `resetscores` | `v` format version, `mid` match id (UUID, new for every map load and every `resetscores`), `m` map, `gm` game mode, `gmf` game mode flags, `n1` `n2` (`n3` with 3 teams) team names, quoted like `pmap` names. Team names can change mid-map (`teamname`, captain changes, `sv t1name`); the latest `gamematch` is current |
| `pmap` | player enters, leaves, changes name or team; every round start | `p` stats id, `c` client slot (`-1` = left), `n` name, `t` team |
| `rs` | round start | `r` round, `gt` match time (s) |
| `re` | round end | `r`, `gt`, `wt` winning team (0 = tie), `t1` `t2` `t3` team scores. With `mm_carryover 1` the scores on the second map include the first map, unlike the `gamematch` row in the stats log |
| `frag` | instantly, for every death the game scores (the victim's `d` goes up). That includes kills after `re` when both teams still had players (round time limit), e.g. a bleed-out from a wound taken in the round; teamkills and falls after a round are not scored under `ff_afterround` and get no line. Such a frag belongs to the round that just ended: its `r`, and `ttk` keeps counting from that round's start | `v` victim id, `k` killer id (0 = world/suicide), `vt` `kt` teams, `w` MOD, `l` hit location, `i` killer's item, `ks` killer's streak, `r`, `gt`, `ttk` round time (s), `as` assister ids (comma separated) |
| `matchstats` | round end, match end, player leaving, demo start | full map totals so far for one player (see below) |
| `matchdelta` | during and between rounds, at most every `stats_live_ms` | only the `matchstats` keys that changed, with their current values (never `pt`) |

`matchstats`/`matchdelta` keys, always map totals (not per round):

- totals: `t` team, `sc` score, `k` kills, `d` deaths, `as` assists, `sh` shots,
  `ht` hits, `dd` raw damage, `tdd` true damage (both always sent, whatever
  `use_truedmg` is), `tk` team kills, `hks` highest kill streak, `hhs` highest
  headshot streak, `pt` time played (s), `hlh` `hlc` `hls` `hll` `hlkh` `hlkv`
  `hln` hits on head, chest, stomach, legs, kevlar helmet, kevlar vest, no
  location
- `pt` is the time the player has been playing, not how long they have been
  connected. FPM is `sc * 60 / pt` (0 if `pt` is 0), the same as `f` in the
  stats log and FPM on the scoreboard
- per weapon, number = MOD: `gss#` shots, `gsh#` hits, `gshs#` headshots,
  `gsk#` kills, `gsd#` raw damage, `gstd#` true damage, `gshlh#` `gshlc#`
  `gshls#` `gshll#` `gshlkh#` `gshlkv#` `gshln#` hit locations. Weapons:
  1 MK23, 2 MP5, 3 M4, 4 M3, 5 HC, 6 sniper, 7 dual, 8 knife, 9 thrown knife,
  13 grenade (splash, held, direct), 14 punch, 35 kick, 37 grenade impact.
  `matchstats` lists only weapons that were used and leaves out zero values;
  a missing key is 0.

A long `matchstats` line is split into several lines with the same `p`; merge
them. The last `matchstats` plus any later `matchdelta` for a player equals
their final numbers, the same as the `matchstats` row in the stats log.

`k` and `sc` follow TNG scoring, so they can go down: a fall, suicide or
teamkill takes one off. Counting `frag` lines therefore does not give `k`;
take totals from `matchstats`. Every scored death has exactly one `frag` line,
so `frag` lines per victim do add up to `d`.

## Score resets

`resetscores` (console, match admin or captains) starts a new match in the same
demo: a `gamematch` with a new `mid`, all `pmap` lines and `matchstats` with
zeroed totals. Rounds start at 1 again and `gt` at 0. Everything before it
belongs to the old `mid`, which never gets a `gamematch` row in the stats log.
When a demo has more than one `mid`, the last one is the match that counted.

## Stats ids

`p` is given out in order of first use and never reused while the server
runs; it starts at 1 again only when the server restarts, so compare `p`
values within one match, not across days. A player keeps their `p` across map
changes as long as they stay connected, so the demos of a two-map match share
ids. Every map's `pmap` lines list the ids in use; don't assume they start at
1 or have no gaps.

A player who leaves and comes back on the same map gets their old `p` back
when their ghost is restored (`use_ghosts 1` with the `ghost` command,
`use_ghosts 2` automatically). Ghosts are cleared on every map load, so
leaving between maps means a new `p`. A ghost matches on the address without
the port, then on the SteamID when both sides have one, otherwise on the name.

## Reading

A demo is `MVD2` followed by blocks, each a 16-bit little-endian length and
that many bytes; a zero length ends it. The feed is in the `mvd_unicast` and
`mvd_unicast_r` messages (`inc/common/protocol.h`). Their data is one or more
feed lines back to back: byte 31, the line as a zero-terminated string, and
the 32-bit format version. Demos are normally gzipped.

## Known limitation

In public teamplay with bots, a bot can take the MVD dummy's client slot at a
map change. That map's demo then has no feed. Matchmode is not affected, since
no bots are added there.
