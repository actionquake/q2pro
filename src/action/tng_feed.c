//-----------------------------------------------------------------------------
// tng_feed.c
//
// Stats feed: machine-readable match data sent as svc_userstatistic lines,
// so MVD2 demos carry it for demo parsers (see doc/stats-feed.md).
//
// Every record is one text line, "name key=value ...", carried in an
// svc_userstatistic message (string + long; the long is the format version).
// Keys follow the JSON stats log (tng_stats.c) and the SteamDB tables.
//
//   gamematch v= mid= m= gm= gmf= n1= n2= [n3=]
//                                     header: map start, demo start, round start,
//                                     team name change
//   pmap p= c= n= t=                  stats id <-> slot, name, team (c=-1: left)
//   rs r= gt=                         round start
//   re r= gt= wt= t1= t2= t3=         round end
//   frag v= k= vt= kt= w= l= i= ks= r= gt= ttk= as=
//                                     every death the game counts (Add_Death)
//   matchstats p= ...                 round end and match end: map totals so far,
//                                     every player
//   matchdelta p= ...                 live: keys changed since the last line
//
// Receivers: the MVD dummy (only its copy is recorded into demos, see
// filter_unicast_data in src/server/mvd.c), plus spectators (team 0) on
// protocol 38 who set userinfo cl_spectatorstats 1. Never players in teams.
//
// Teamplay only. stats_feed 0 turns it all off.
//-----------------------------------------------------------------------------

#include "g_local.h"

#define FEED_VERSION		1
#define FEED_LINE_MAX		900		// client reads at most 1024 per string
#define FEED_UNICAST_MAX	1800	// MVD records at most 2048 per unicast
#define FEED_BUF_SIZE		0x8000

static cvar_t *feed_cv;
static cvar_t *feed_live_cv;

// queued lines, '\0' separated, sent by Feed_Flush
static char feed_buf[FEED_BUF_SIZE];
static int feed_len;

//-----------------------------------------------------------------------------
// Counters: one fixed key table, so matchdelta can compare against what was
// last sent for every key
//-----------------------------------------------------------------------------

enum {
	K_T, K_SC, K_K, K_D, K_AS, K_SH, K_HT, K_DD, K_TDD, K_TK, K_HKS, K_HHS, K_PT,
	K_HLH, K_HLC, K_HLS, K_HLL, K_HLKH, K_HLKV, K_HLN,
	K_TOTALS
};

static const char *const total_keys[K_TOTALS] = {
	"t", "sc", "k", "d", "as", "sh", "ht", "dd", "tdd", "tk", "hks", "hhs", "pt",
	"hlh", "hlc", "hls", "hll", "hlkh", "hlkv", "hln"
};

// weapon slots, numbered like the MODs and the JSON log (gss1 .. gss35)
static const int feed_slots[] = {
	MOD_MK23, MOD_MP5, MOD_M4, MOD_M3, MOD_HC, MOD_SNIPER, MOD_DUAL,
	MOD_KNIFE, MOD_KNIFE_THROWN, MOD_HG_SPLASH, MOD_PUNCH, MOD_KICK,
	MOD_GRENADE_IMPACT
};
#define FEED_NUM_SLOTS	(int)(sizeof(feed_slots) / sizeof(feed_slots[0]))

enum {
	W_SS, W_SH, W_SHS, W_SK, W_SD, W_STD,
	W_HLH, W_HLC, W_HLS, W_HLL, W_HLKH, W_HLKV, W_HLN,
	W_KEYS
};

static const char *const gun_keys[W_KEYS] = {
	"gss", "gsh", "gshs", "gsk", "gsd", "gstd",
	"gshlh", "gshlc", "gshls", "gshll", "gshlkh", "gshlkv", "gshln"
};

#define FEED_KEYS	(K_TOTALS + FEED_NUM_SLOTS * W_KEYS)

// values last sent for each client slot (matchdelta sends what differs)
static int feed_sent[MAX_CLIENTS][FEED_KEYS];

// what pmap last said for each client slot (name/team changes)
typedef struct {
	int id;
	int team;
	char name[16];
} feed_pmap_t;
static feed_pmap_t feed_pmap[MAX_CLIENTS];

// frag being built while ClientObituary runs
static struct {
	edict_t *victim;
	edict_t *killer;
	int mod, loc;
	int assists[MAX_CLIENTS];
	int num_assists;
	int deaths;		// victim's resp.deaths before the game scored it
} feed_frag;

// team names as the last gamematch sent them
static char feed_teamname[TEAM_TOP][sizeof(teams[0].name)];

static int feed_last_live;		// level.framenum of the last matchdelta pass
static int feed_round_ended;	// level.matchTime of the last re, -1 = none yet
static int feed_snapshot_at;	// level.framenum to resend everything, 0 = none

//-----------------------------------------------------------------------------

static qboolean Feed_On(void)
{
	if (!feed_cv)
		feed_cv = gi.cvar("stats_feed", "1", 0);
	return feed_cv->value && teamplay->value;
}

static int Feed_LiveFrames(void)
{
	int ms;

	if (!feed_live_cv)
		feed_live_cv = gi.cvar("stats_live_ms", "1000", 0);
	ms = (int)feed_live_cv->value;
	if (ms <= 0)
		return 0;
	return max(1, ms * HZ / 1000);
}

static qboolean Feed_IsPlayer(const edict_t *ent)
{
	return ent->inuse && ent->client && ent->client->pers.connected && !ent->client->pers.mvdspec;
}

static int Feed_Slot(const edict_t *ent)
{
	return ent - g_edicts - 1;
}

// the stats id, given out on first use. It lives in pers, so a player keeps
// it across map changes while connected; ids are never reused while the
// server runs (game.feed_next_id only resets when the server restarts)
int Feed_Id(edict_t *ent)
{
	if (!ent || !ent->client || ent->client->pers.mvdspec)
		return 0;
	if (!ent->client->pers.feed_id)
		ent->client->pers.feed_id = ++game.feed_next_id;
	return ent->client->pers.feed_id;
}

static void Feed_Queue(const char *line)
{
	int len = strlen(line) + 1;

	if (feed_len + len > FEED_BUF_SIZE) {
		gi.dprintf("stats feed: buffer full, line dropped\n");
		return;
	}
	memcpy(feed_buf + feed_len, line, len);
	feed_len += len;
}

static qboolean Feed_Receives(edict_t *ent)
{
	if (!ent->inuse || !ent->client)
		return false;
	if (ent->client->pers.mvdspec)
		return true;
	if (!(ent->client->pers.spec_flags & SPECFL_STATS))
		return false;
	if (ent->client->resp.team != NOTEAM)
		return false;
	return Client_GetProtocol(ent) >= 38;	// older clients drop on svc_userstatistic
}

// send the queued lines, each receiver gets them packed into reliable
// unicasts of whole lines (filter_unicast_data looks at the first command)
static void Feed_Flush(void)
{
	int i, pos, start, size, len;
	edict_t *ent;

	if (!feed_len)
		return;

	for (i = 1; i <= game.maxclients; i++) {
		ent = g_edicts + i;
		if (!Feed_Receives(ent))
			continue;

		pos = 0;
		while (pos < feed_len) {
			start = pos;
			size = 0;
			while (pos < feed_len) {
				len = strlen(feed_buf + pos) + 1;
				if (size && size + len + 5 > FEED_UNICAST_MAX)
					break;
				size += len + 5;
				pos += len;
			}
			for (len = start; len < pos; len += strlen(feed_buf + len) + 1) {
				gi.WriteByte(svc_userstatistic);
				gi.WriteString(feed_buf + len);
				gi.WriteLong(FEED_VERSION);
			}
			gi.unicast(ent, true);
		}
	}
	feed_len = 0;
}

// appends " key=value" to a record, starting a new line of the same record
// (same prefix) when the line would get too long
static void Feed_Add(char *line, size_t size, const char *prefix, const char *key, int value)
{
	char kv[64];

	Q_snprintf(kv, sizeof(kv), " %s=%d", key, value);
	if (strlen(line) + strlen(kv) > FEED_LINE_MAX) {
		Feed_Queue(line);
		Q_strncpyz(line, prefix, size);
	}
	Q_strncatz(line, kv, size);
}

//-----------------------------------------------------------------------------
// Counters
//-----------------------------------------------------------------------------

static void Feed_Collect(edict_t *ent, int *v)
{
	gclient_t *cl = ent->client;
	const gunStats_t *g;
	int i, *w;

	v[K_T]    = cl->resp.team;
	v[K_SC]   = cl->resp.score;
	v[K_K]    = cl->resp.kills;
	v[K_D]    = cl->resp.deaths;
	v[K_AS]   = cl->resp.assists;
	v[K_SH]   = cl->resp.shotsTotal;
	v[K_HT]   = cl->resp.hitsTotal;
	v[K_DD]   = cl->resp.damage_dealt;		// always raw
	v[K_TDD]  = cl->resp.tdamage_dealt;		// always true damage
	v[K_TK]   = cl->resp.team_kills;
	v[K_HKS]  = cl->resp.streakKillsHighest;
	v[K_HHS]  = cl->resp.streakHSHighest;
	v[K_PT]   = Stats_PlayTime(cl);
	v[K_HLH]  = cl->resp.hitsLocations[LOC_HDAM];
	v[K_HLC]  = cl->resp.hitsLocations[LOC_CDAM];
	v[K_HLS]  = cl->resp.hitsLocations[LOC_SDAM];
	v[K_HLL]  = cl->resp.hitsLocations[LOC_LDAM];
	v[K_HLKH] = cl->resp.hitsLocations[LOC_KVLR_HELMET];
	v[K_HLKV] = cl->resp.hitsLocations[LOC_KVLR_VEST];
	v[K_HLN]  = cl->resp.hitsLocations[LOC_NO];

	for (i = 0; i < FEED_NUM_SLOTS; i++) {
		g = &cl->resp.gunstats[feed_slots[i]];
		w = v + K_TOTALS + i * W_KEYS;
		w[W_SS]   = g->shots;
		w[W_SH]   = g->hits;
		w[W_SHS]  = g->headshots;
		w[W_SK]   = g->kills;
		w[W_SD]   = g->damage;
		w[W_STD]  = g->tdamage;
		w[W_HLH]  = g->locations[LOC_HDAM];
		w[W_HLC]  = g->locations[LOC_CDAM];
		w[W_HLS]  = g->locations[LOC_SDAM];
		w[W_HLL]  = g->locations[LOC_LDAM];
		w[W_HLKH] = g->locations[LOC_KVLR_HELMET];
		w[W_HLKV] = g->locations[LOC_KVLR_VEST];
		w[W_HLN]  = g->locations[LOC_NO];
	}
}

static qboolean Feed_GunUsed(const int *w)
{
	int k;

	for (k = 0; k < W_KEYS; k++)
		if (w[k])
			return true;
	return false;
}

// full = matchstats (totals always, weapons that were used),
// else matchdelta (only keys that changed since the last line, never pt)
static void Feed_PlayerStats(edict_t *ent, qboolean full)
{
	int v[FEED_KEYS], *sent, i, k, idx;
	char prefix[32], line[1024], key[16];
	const int *w;

	Feed_Collect(ent, v);
	sent = feed_sent[Feed_Slot(ent)];

	Q_snprintf(prefix, sizeof(prefix), "%s p=%d", full ? "matchstats" : "matchdelta", Feed_Id(ent));
	Q_strncpyz(line, prefix, sizeof(line));

	for (k = 0; k < K_TOTALS; k++) {
		if (!full && (k == K_PT || v[k] == sent[k]))
			continue;
		Feed_Add(line, sizeof(line), prefix, total_keys[k], v[k]);
	}

	// weapons: only what was used, and in matchstats only non-zero values
	// (a reader takes a missing weapon key as 0)
	for (i = 0; i < FEED_NUM_SLOTS; i++) {
		w = v + K_TOTALS + i * W_KEYS;
		if (full && !Feed_GunUsed(w))
			continue;
		for (k = 0; k < W_KEYS; k++) {
			idx = K_TOTALS + i * W_KEYS + k;
			if (full ? !v[idx] : v[idx] == sent[idx])
				continue;
			Q_snprintf(key, sizeof(key), "%s%d", gun_keys[k], feed_slots[i]);
			Feed_Add(line, sizeof(line), prefix, key, v[idx]);
		}
	}

	memcpy(sent, v, sizeof(v));

	if (strcmp(line, prefix))
		Feed_Queue(line);
}

//-----------------------------------------------------------------------------
// Records
//-----------------------------------------------------------------------------

// names go in quotes, with \ and " escaped
static void Feed_Escape(const char *s, char *out, size_t size)
{
	char *o = out;

	for (; *s && o < out + size - 2; s++) {
		if (*s == '"' || *s == '\\')
			*o++ = '\\';
		*o++ = *s;
	}
	*o = 0;
}

static void Feed_GameMatch(void)
{
	char line[FEED_LINE_MAX], name[2 * sizeof(teams[0].name)];
	int i;

	Q_snprintf(line, sizeof(line), "gamematch v=%d mid=%s m=%s gm=%d gmf=%d",
		FEED_VERSION, game.matchid, level.mapname, Gamemode(), Gamemodeflag());
	for (i = TEAM1; i <= teamCount; i++) {
		Q_strncpyz(feed_teamname[i], teams[i].name, sizeof(feed_teamname[i]));
		Feed_Escape(teams[i].name, name, sizeof(name));
		Q_strncatz(line, va(" n%d=\"%s\"", i, name), sizeof(line));
	}
	Feed_Queue(line);
}

static void Feed_PmapLine(edict_t *ent, int id, int slot)
{
	char name[64];

	Feed_Escape(ent->client->pers.netname, name, sizeof(name));
	Feed_Queue(va("pmap p=%d c=%d n=\"%s\" t=%d", id, slot, name, ent->client->resp.team));
}

static void Feed_Pmap(edict_t *ent)
{
	feed_pmap_t *pm = &feed_pmap[Feed_Slot(ent)];

	pm->id = Feed_Id(ent);
	pm->team = ent->client->resp.team;
	Q_strncpyz(pm->name, ent->client->pers.netname, sizeof(pm->name));
	Feed_PmapLine(ent, pm->id, Feed_Slot(ent));
}

static void Feed_AllPmaps(void)
{
	int i;

	for (i = 1; i <= game.maxclients; i++)
		if (Feed_IsPlayer(g_edicts + i))
			Feed_Pmap(g_edicts + i);
}

// everything a demo needs to start: header, players, totals so far
static void Feed_Snapshot(void)
{
	int i;

	Feed_GameMatch();
	Feed_AllPmaps();
	for (i = 1; i <= game.maxclients; i++)
		if (Feed_IsPlayer(g_edicts + i) && g_edicts[i].client->resp.team != NOTEAM)
			Feed_PlayerStats(g_edicts + i, true);
}

//-----------------------------------------------------------------------------
// Hooks
//-----------------------------------------------------------------------------

// ClientBeginDeathmatch, after a ghost restore: new or returning player
void Feed_PlayerBegin(edict_t *ent)
{
	if (!Feed_On() || !Feed_IsPlayer(ent))
		return;

	memset(feed_sent[Feed_Slot(ent)], 0, sizeof(feed_sent[0]));
	Feed_Pmap(ent);
	Feed_Flush();
}

// ClientDisconnect
void Feed_PlayerLeft(edict_t *ent)
{
	feed_pmap_t *pm;

	if (!ent->client || ent->client->pers.mvdspec)
		return;
	pm = &feed_pmap[Feed_Slot(ent)];
	if (Feed_On() && ent->client->pers.feed_id) {
		// final numbers first, so a reader has them even without a round end
		if (ent->client->resp.team != NOTEAM)
			Feed_PlayerStats(ent, true);
		Feed_PmapLine(ent, ent->client->pers.feed_id, -1);
		Feed_Flush();
	}
	memset(pm, 0, sizeof(*pm));
}

// Cmd_Ghost_f: the returning player takes back the stats id they had
void Feed_Reclaim(edict_t *ent, int id)
{
	int old;

	if (!ent->client || !id)
		return;
	old = ent->client->pers.feed_id;
	ent->client->pers.feed_id = id;
	if (!Feed_On() || old == id)
		return;

	if (old)
		Feed_PmapLine(ent, old, -1);	// the id given at connect is gone
	memset(feed_sent[Feed_Slot(ent)], 0, sizeof(feed_sent[0]));
	Feed_Pmap(ent);
	Feed_Flush();
}

// ServerAutoRecordDemo: the recording starts when the command buffer runs,
// so the snapshot goes out a frame later
void Feed_DemoStarted(void)
{
	feed_snapshot_at = level.framenum + 1;
}

// ResetScores: a new match in the same demo, so send the header with the new
// match id, the players and their zeroed totals
void Feed_ScoresReset(void)
{
	feed_round_ended = -1;
	feed_snapshot_at = level.framenum + 1;
}

// StartRound
void Feed_RoundStart(void)
{
	if (!Feed_On())
		return;

	// header and players again: a demo or stream that started late is
	// complete from here on
	Feed_GameMatch();
	Feed_AllPmaps();
	Feed_Queue(va("rs r=%d gt=%d", game.roundNum + 1, (int)level.matchTime));
	Feed_Flush();
	feed_last_live = level.framenum;
}

// WonGame, after the scores are updated
void Feed_RoundEnd(int winner)
{
	int i;

	if (!Feed_On())
		return;

	Feed_Queue(va("re r=%d gt=%d wt=%d t1=%d t2=%d t3=%d", game.roundNum + 1, (int)level.matchTime,
		(winner == TEAM1 || winner == TEAM2 || winner == TEAM3) ? winner : 0,
		teams[TEAM1].score, teams[TEAM2].score, teams[TEAM3].score));
	feed_round_ended = (int)level.matchTime;

	for (i = 1; i <= game.maxclients; i++)
		if (Feed_IsPlayer(g_edicts + i) && g_edicts[i].client->resp.team != NOTEAM)
			Feed_PlayerStats(g_edicts + i, true);
	Feed_Flush();
}

// ClientObituary (and killPlayer for a punished suicide): a death starts
void Feed_FragBegin(edict_t *victim)
{
	if (feed_frag.victim == victim)
		return;		// killPlayer already started this one
	memset(&feed_frag, 0, sizeof(feed_frag));
	feed_frag.victim = victim;
	feed_frag.mod = meansOfDeath & ~MOD_FRIENDLY_FIRE;
	feed_frag.loc = locOfDeath;
	feed_frag.deaths = victim->client->resp.deaths;
}

// Add_Frag / Add_TeamKill: who gets the kill
void Feed_FragKiller(edict_t *killer, int mod)
{
	if (!feed_frag.victim || !killer || !killer->client)
		return;
	feed_frag.killer = killer;
	if (mod == MOD_SUICIDE) {	// punished suicide (killPlayer): credited with MOD_SUICIDE
		feed_frag.mod = mod;
		feed_frag.loc = 0;
	}
}

// Add_Assists
void Feed_FragAssist(edict_t *assister)
{
	if (!feed_frag.victim || feed_frag.num_assists >= MAX_CLIENTS)
		return;
	feed_frag.assists[feed_frag.num_assists++] = Feed_Id(assister);
}

// player_die, after ClientObituary
void Feed_FragEnd(void)
{
	edict_t *v = feed_frag.victim, *k = feed_frag.killer;
	int mod = feed_frag.mod, loc = feed_frag.loc;
	int assists[MAX_CLIENTS], num_assists = feed_frag.num_assists;
	int deaths = feed_frag.deaths;
	char line[1024];
	int i, round, ttk;

	memcpy(assists, feed_frag.assists, sizeof(assists));
	memset(&feed_frag, 0, sizeof(feed_frag));
	// only deaths the game scored (Add_Death): same rules as the stats, so
	// after a round a bleed-out or enemy kill is sent, while teamkills and
	// falls under ff_afterround are not.
	if (!v || !v->client || !Feed_On() || v->client->resp.deaths == deaths)
		return;

	if (k && k != v) {
		Q_snprintf(line, sizeof(line), "frag v=%d k=%d vt=%d kt=%d w=%d l=%d i=%d ks=%d",
			Feed_Id(v), Feed_Id(k), v->client->resp.team, k->client->resp.team, mod, loc,
			k->client->pers.chosenItem ? k->client->pers.chosenItem->typeNum : 0,
			k->client->resp.streakKills);
	} else {
		// world, falling, suicide
		Q_snprintf(line, sizeof(line), "frag v=%d k=0 vt=%d w=%d l=%d",
			Feed_Id(v), v->client->resp.team, mod, loc);
	}
	// r= is the round the frag belongs to. Between rounds that is the one
	// that just ended (WonGame has already counted game.roundNum up), and
	// ttk keeps running from its start: its length plus the time since re.
	if (team_round_going || feed_round_ended < 0)
		round = game.roundNum + 1, ttk = current_round_length / 10;
	else
		round = game.roundNum, ttk = current_round_length / 10 + (int)level.matchTime - feed_round_ended;
	Q_strncatz(line, va(" r=%d gt=%d ttk=%d", round, (int)level.matchTime, ttk), sizeof(line));

	for (i = 0; i < num_assists; i++)
		Q_strncatz(line, va("%s%d", i ? "," : " as=", assists[i]), sizeof(line));

	Feed_Queue(line);
	Feed_Flush();
}

// G_RunFrame
void Feed_Frame(void)
{
	int i, live;
	edict_t *ent;
	feed_pmap_t *pm;

	if (!Feed_On())
		return;

	if (feed_snapshot_at && level.framenum >= feed_snapshot_at) {
		feed_snapshot_at = 0;
		Feed_Snapshot();
	}

	// team names (teamname, captain changes): resend the header, once the
	// first one is out
	if (!feed_snapshot_at) {
		for (i = TEAM1; i <= teamCount; i++)
			if (strcmp(feed_teamname[i], teams[i].name))
				break;
		if (i <= teamCount)
			Feed_GameMatch();
	}

	// name and team changes
	for (i = 1; i <= game.maxclients; i++) {
		ent = g_edicts + i;
		if (!Feed_IsPlayer(ent) || !ent->client->pers.feed_id)
			continue;
		pm = &feed_pmap[i - 1];
		if (pm->id != ent->client->pers.feed_id || pm->team != ent->client->resp.team
			|| strcmp(pm->name, ent->client->pers.netname))
			Feed_Pmap(ent);
	}

	// live counters, also between rounds: a kill after re (bleed-out, round
	// time limit) still counts and shows up here
	live = Feed_LiveFrames();
	if (live && level.framenum - feed_last_live >= live) {
		feed_last_live = level.framenum;
		for (i = 1; i <= game.maxclients; i++) {
			ent = g_edicts + i;
			if (Feed_IsPlayer(ent) && ent->client->resp.team != NOTEAM)
				Feed_PlayerStats(ent, false);
		}
	}

	Feed_Flush();
}

// match end (BeginIntermission, matchmode EndMatch): final totals, which
// include anything scored after the last re
void Feed_MatchEnd(void)
{
	int i;

	if (!Feed_On())
		return;

	for (i = 1; i <= game.maxclients; i++)
		if (Feed_IsPlayer(g_edicts + i) && g_edicts[i].client->resp.team != NOTEAM)
			Feed_PlayerStats(g_edicts + i, true);
	Feed_Flush();
}

// map start (SpawnEntities): nothing carries over between maps
void Feed_InitLevel(void)
{
	memset(feed_sent, 0, sizeof(feed_sent));
	memset(feed_pmap, 0, sizeof(feed_pmap));
	memset(&feed_frag, 0, sizeof(feed_frag));
	memset(feed_teamname, 0, sizeof(feed_teamname));
	feed_len = 0;
	feed_last_live = 0;
	feed_round_ended = -1;
	feed_snapshot_at = 1;	// header + players once the map runs
}
