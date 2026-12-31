// tng_aimlog.c -- server-side input and shot logger
//
// sv_aimlog 1 writes one binary file per MVD, or per map without MVDs, to
// sv_aimlog_dir: every usercmd of every client, every bullet right after the
// antilag rewind, every locational hit, and each client's ping once a second.
// Records are fixed-size and little-endian; see doc/aimlog.md for the layout.
//
// Nothing here is sent to clients: no prints, configstrings or stuffcmds.
// Records are copied into a large memory buffer and written to disk every
// few seconds, at map change and at shutdown.

#include "g_local.h"
#include <time.h>
#include <errno.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define AL_MKDIR(p) _mkdir(p)
#else
#define AL_MKDIR(p) mkdir((p), 0755)
#endif

typedef unsigned char al_u8;
typedef signed char al_s8;
typedef unsigned short al_u16;
typedef short al_s16;
typedef unsigned int al_u32;
typedef long long al_s64;

#define AL_MAGIC		"AQ2AIMLG"
#define AL_VERSION		1
#define AL_HEADER_SIZE	256

enum {
	AL_REC_TIME = 1,
	AL_REC_CLIENT,
	AL_REC_CMD,
	AL_REC_DELTA,
	AL_REC_SHOT,
	AL_REC_HIT,
	AL_REC_PING,
	AL_REC_NAME,
	AL_REC_END,
	AL_REC_SETTINGS,
	AL_REC_COUNT
};

// per-client flags in CMD and PING records
#define AL_CF_BOT			0x01
#define AL_CF_OBSERVER		0x02	// not on a team / spectator
#define AL_CF_DEAD			0x04	// on a team but dead or not spawned
#define AL_CF_CHASE			0x08
#define AL_CF_INTERMISSION	0x10
#define AL_CF_PAUSED		0x20
#define AL_CF_MVDSPEC		0x40

// client events in CLIENT records
#define AL_CE_PRESENT		1	// already connected when the log was opened
#define AL_CE_NAME			2	// connect or name change
#define AL_CE_BEGIN			3	// entered the game
#define AL_CE_DISCONNECT	4

typedef struct {
	char	magic[8];
	al_u32	version;
	al_u32	header_size;
	al_u32	hz;
	al_u32	framediv;
	al_u32	maxclients;
	al_u32	flags;			// 1 sv_antilag, 2 sv_antilag_interp, 4 teamplay, 8 use_mvd2
	al_s64	unix_time;
	al_u32	realframe;
	al_u32	framenum;
	char	map[32];
	char	game_version[32];
	char	hostname[64];
	al_u8	rec_size[32];	// size of each record type, indexed by type
	char	matchid[40];	// game.matchid, one per map load; same as in the stats feed and stats log
	al_u8	reserved[8];
} al_header_t;

typedef struct {
	al_u8	type, flags, pad[2];	// flags: 1 round going, 2 lights/camera/action, 4 warmup,
	al_u32	frame;					// 8 paused, 16 intermission, 32 round countdown, 64 game going
	al_u32	framenum;
	al_u32	level_ms;
	al_s64	unix_time;
} al_time_t;

typedef struct {
	al_u8	type, client, event, flags;
	al_u32	frame;
	char	name[16];
} al_client_t;

typedef struct {
	al_u8	type, client, flags, msec;
	al_u32	frame;
	al_s16	angles[3];
	al_u8	buttons, weapon;
	al_s16	forwardmove, sidemove, upmove;
	al_s16	origin[3];		// pmove origin (1/8 units) at the start of this command
	al_u8	pm_flags;
	al_s8	viewheight;
	al_u8	fov;
	al_u8	health;
} al_cmd_t;

typedef struct {
	al_u8	type, client, pad[2];
	al_u32	frame;
	al_s16	delta_angles[3];
	al_s16	pad2;
} al_delta_t;

typedef struct {
	al_u8	type, shooter, mod, flags;	// flags: 1 antilag active, 2 antilag opt-out, 4 AP round, 8 start in water
	al_u32	frame;
	float	start[3];
	float	aimdir[3];
	float	dir[3];
	float	spread_r, spread_u;
	float	rewind;
	al_u16	ping;
	al_u16	hspread, vspread;
	al_u16	pellet;
} al_shot_t;

typedef struct {
	al_u8	type, attacker, target, mod;
	al_u32	frame;
	al_u8	loc, flags;		// flags: 1 friendly fire, 2 target rewound, 4 armor worn
	al_s16	damage;
	float	point[3];
	float	targ_origin[3];
	float	dir[3];
	float	att_origin[3];
	al_s16	targ_mins2, targ_maxs2;
} al_hit_t;

typedef struct {
	al_u8	type, client, team, flags;
	al_u32	frame;
	al_u16	ping;
	al_u16	cmds;		// usercmds since the previous PING record
	al_s16	health;
	al_u8	weapon;
	al_u8	loss;		// 255 = not available to the game
} al_ping_t;

typedef struct {
	al_u8	type, pad[3];
	al_u32	frame;
	char	name[128];
} al_name_t;

typedef struct {
	al_u8	type, pad[3];
	al_u32	frame;
} al_end_t;

// written at open and when a value changes
typedef struct {
	al_u8	type, client;
	al_u8	xerp;			// xerp in effect: 0 off, 1 full tick, 2 half tick
	al_u8	flags;			// 1 opted out of antilag
	al_u32	frame;
	al_u32	stats_id;		// p in the stats feed, 0 = none yet
} al_settings_t;

#define AL_ASSERT(name, cond) typedef char al_assert_##name[(cond) ? 1 : -1]
AL_ASSERT(header, sizeof(al_header_t) == AL_HEADER_SIZE);
AL_ASSERT(time, sizeof(al_time_t) == 24);
AL_ASSERT(client, sizeof(al_client_t) == 24);
AL_ASSERT(cmd, sizeof(al_cmd_t) == 32);
AL_ASSERT(delta, sizeof(al_delta_t) == 16);
AL_ASSERT(shot, sizeof(al_shot_t) == 64);
AL_ASSERT(hit, sizeof(al_hit_t) == 64);
AL_ASSERT(ping, sizeof(al_ping_t) == 16);
AL_ASSERT(name, sizeof(al_name_t) == 136);
AL_ASSERT(end, sizeof(al_end_t) == 8);
AL_ASSERT(settings, sizeof(al_settings_t) == 12);

// The log is written gzipped when the build has zlib.  Level 1 is about a third of
// the cpu time of the default level, for files about 12% bigger.
#if USE_ZLIB
#include <zlib.h>
typedef gzFile al_fp;
#define AL_EXT				".aimlog.gz"
#define AL_FOPEN(p)			gzopen( p, "wb1" )
#define AL_FWRITE(f, b, n)	(gzwrite( f, b, n ) == (n))
#define AL_FFLUSH(f)		gzflush( f, Z_SYNC_FLUSH )
#define AL_FCLOSE(f)		gzclose( f )
#else
typedef FILE *al_fp;
#define AL_EXT				".aimlog"
#define AL_FOPEN(p)			fopen( p, "wb" )
#define AL_FWRITE(f, b, n)	(fwrite( b, 1, n, f ) == (size_t)(n))
#define AL_FFLUSH(f)		fflush( f )
#define AL_FCLOSE(f)		fclose( f )
#endif

#define AL_BUFSIZE		(1024 * 1024)
#define AL_FLUSH_SECS	5

cvar_t *sv_aimlog;
cvar_t *sv_aimlog_dir;

static al_fp al_file;
static qboolean al_wait;		// no new log until the next map or MVD
static int al_shots;			// a log without shots is deleted
static char al_path[MAX_OSPATH];
static char al_demo[128];		// name of the MVD recorded on this map
static int al_demoframe;		// and the frame it started
static int al_open_realframe;
static int al_lastframe;
static int al_buflen;
static al_u8 *al_buf;

static char al_names[MAX_CLIENTS][16];
static short al_deltas[MAX_CLIENTS][3];
static qboolean al_delta_valid[MAX_CLIENTS];
static int al_cmdcount[MAX_CLIENTS];
static int al_settings[MAX_CLIENTS][2];	// last written, -1 = none

static al_shot_t al_lastshot;

static void AL_Flush( void )
{
	if (!al_file || !al_buflen)
		return;

	if (!AL_FWRITE( al_file, al_buf, al_buflen ) || AL_FFLUSH( al_file )) {
		gi.dprintf( "aimlog: write to %s failed, logging stopped for this map\n", al_path );
		AL_FCLOSE( al_file );
		al_file = NULL;
		al_wait = true;
	}
	al_buflen = 0;
}

static void *AL_Alloc( int size )
{
	void *p;

	if (al_buflen + size > AL_BUFSIZE)
		AL_Flush();
	if (!al_file)
		return NULL;

	p = al_buf + al_buflen;
	memset( p, 0, size );
	al_buflen += size;
	return p;
}

static int AL_ClientNum( edict_t *ent )
{
	return (int)(ent - g_edicts) - 1;
}

static int AL_ClientFlags( edict_t *ent )
{
	gclient_t *client = ent->client;
	int flags = 0;

#ifndef NO_BOTS
	if (ent->is_bot)
		flags |= AL_CF_BOT;
#endif
	if (client->pers.mvdspec)
		flags |= AL_CF_MVDSPEC;
	if (client->pers.spectator || (teamplay->value && client->resp.team == NOTEAM))
		flags |= AL_CF_OBSERVER;
	else if (!IS_ALIVE( ent ))
		flags |= AL_CF_DEAD;
	if (client->chase_mode)
		flags |= AL_CF_CHASE;
	if (level.intermission_framenum)
		flags |= AL_CF_INTERMISSION;
	if (level.pauseFrames > 0)
		flags |= AL_CF_PAUSED;
	return flags;
}

// Keep the file name to characters that are safe on every filesystem.
static void AL_CleanName( char *dst, const char *src, size_t size )
{
	size_t i;

	for (i = 0; i + 1 < size && src[i]; i++) {
		char c = src[i];
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.')
			dst[i] = c;
		else
			dst[i] = '_';
	}
	dst[i] = 0;
}

// Directory for the logs, by default aimlog/ next to the game directory, where
// clients can't download from.  Missing directories are created.
static void AL_Dir( char *dir, size_t size )
{
	char *p;

	Q_strncpyz( dir, *sv_aimlog_dir->string ? sv_aimlog_dir->string : "aimlog", size );

	for (p = dir + 1; *p; p++) {
		if (*p == '/' || *p == '\\') {
			char c = *p;
			*p = 0;
			AL_MKDIR( dir );
			*p = c;
		}
	}
	AL_MKDIR( dir );
}

static void AL_WriteClient( edict_t *ent, int event )
{
	int num = AL_ClientNum( ent );
	al_client_t *r = AL_Alloc( sizeof(*r) );

	if (!r)
		return;
	r->type = AL_REC_CLIENT;
	r->client = num;
	r->event = event;
	r->flags = ent->client ? AL_ClientFlags( ent ) : 0;
	r->frame = level.realFramenum;
	if (ent->client)
		memcpy( r->name, ent->client->pers.netname, sizeof(r->name) );
}

static void AL_WriteTime( void )
{
	al_time_t *r = AL_Alloc( sizeof(*r) );

	if (!r)
		return;
	r->type = AL_REC_TIME;
	r->flags = (team_round_going ? 1 : 0) | (lights_camera_action ? 2 : 0) | (in_warmup ? 4 : 0)
		| (level.pauseFrames > 0 ? 8 : 0) | (level.intermission_framenum ? 16 : 0)
		| (team_round_countdown ? 32 : 0) | (team_game_going ? 64 : 0);
	r->frame = level.realFramenum;
	r->framenum = level.framenum;
	r->level_ms = (al_u32)(level.time * 1000.0f + 0.5f);
	r->unix_time = (al_s64)time( NULL );
}

// xerp and antilag choices, for players whose settings changed
static void AL_WriteSettings( void )
{
	int i, xerp, flags;
	edict_t *ent;
	al_settings_t *r;

	for (i = 0; i < game.maxclients; i++) {
		ent = g_edicts + 1 + i;
		if (!ent->inuse || !ent->client || !ent->client->pers.connected) {
			al_settings[i][0] = -1;
			continue;
		}
		xerp = 0;
#ifdef AQTION_EXTENSION
		// same conditions as G_customizeentityforclient
		if (use_xerp->value && !sv_antilag_interp->value)
			xerp = ent->client->pers.cl_xerp;
#endif
		flags = ent->client->pers.antilag_optout ? 1 : 0;
		if (al_settings[i][0] == (xerp | (flags << 8)) && al_settings[i][1] == ent->client->pers.feed_id)
			continue;
		r = AL_Alloc( sizeof(*r) );
		if (!r)
			return;
		al_settings[i][0] = xerp | (flags << 8);
		al_settings[i][1] = ent->client->pers.feed_id;
		r->type = AL_REC_SETTINGS;
		r->client = i;
		r->xerp = xerp;
		r->flags = flags;
		r->frame = level.realFramenum;
		r->stats_id = ent->client->pers.feed_id;
	}
}

// Name the finished log after the MVD.  A log that still has its map name is
// either being written, from a crash, or was made without an MVD.
static void AL_Rename( void )
{
	char clean[128], newpath[MAX_OSPATH], *slash;
	struct stat st;

	Q_strncpyz( newpath, al_path, sizeof(newpath) );
	slash = strrchr( newpath, '/' );
	if (!slash)
		return;
	AL_CleanName( clean, al_demo, sizeof(clean) );
	Q_snprintf( slash + 1, sizeof(newpath) - (slash + 1 - newpath), "%s" AL_EXT, clean );
	if (stat( newpath, &st ) == 0)
		return;		// logging was turned off and on again during this MVD
	if (rename( al_path, newpath ))
		gi.dprintf( "aimlog: can't rename %s: %s\n", al_path, strerror( errno ) );
}

static void AL_Close( void )
{
	al_end_t *r;

	if (!al_file)
		return;

	r = AL_Alloc( sizeof(*r) );
	if (r) {
		r->type = AL_REC_END;
		r->frame = max( level.realFramenum, al_lastframe );	// level is cleared at a map change
	}
	AL_Flush();
	if (al_file)
		AL_FCLOSE( al_file );
	al_file = NULL;
	if (!al_shots)
		remove( al_path );	// nobody fired, nothing to look at
	else if (*al_demo)
		AL_Rename();
}

static void AL_WriteName( void )
{
	al_name_t *r = AL_Alloc( sizeof(*r) );

	if (!r)
		return;
	r->type = AL_REC_NAME;
	r->frame = al_demoframe;
	Q_strncpyz( r->name, al_demo, sizeof(r->name) );
}

static void AL_Open( void )
{
	char dir[MAX_OSPATH], map[64], stamp[32];
	al_header_t *h;
	time_t now;
	edict_t *ent;
	int i;
	union { int i; char c; } endian = { 1 };

	if (!endian.c)
		return;		// the format is little-endian only

	if (!al_buf) {
		al_buf = gi.TagMalloc( AL_BUFSIZE, TAG_GAME );
		if (!al_buf)
			return;
	}

	now = time( NULL );
	AL_Dir( dir, sizeof(dir) );
	strftime( stamp, sizeof(stamp), "%Y%m%d-%H%M%S", localtime( &now ) );
	AL_CleanName( map, level.mapname, sizeof(map) );
	Q_snprintf( al_path, sizeof(al_path), "%s/%s-%s" AL_EXT, dir, stamp, map );

	al_file = AL_FOPEN( al_path );
	if (!al_file) {
		gi.dprintf( "aimlog: can't open %s: %s\n", al_path, strerror( errno ) );
		al_wait = true;
		return;
	}

	al_buflen = 0;
	al_shots = 0;
	al_open_realframe = al_lastframe = level.realFramenum;
	memset( al_names, 0, sizeof(al_names) );
	memset( al_delta_valid, 0, sizeof(al_delta_valid) );
	memset( al_cmdcount, 0, sizeof(al_cmdcount) );
	memset( al_settings, -1, sizeof(al_settings) );
	memset( &al_lastshot, 0, sizeof(al_lastshot) );

	h = AL_Alloc( sizeof(*h) );
	memcpy( h->magic, AL_MAGIC, 8 );
	h->version = AL_VERSION;
	h->header_size = AL_HEADER_SIZE;
	h->hz = HZ;
	h->framediv = game.framediv;
	h->maxclients = game.maxclients;
	h->flags = (sv_antilag->value ? 1 : 0) | (sv_antilag_interp->value ? 2 : 0)
		| (teamplay->value ? 4 : 0) | (use_mvd2->value ? 8 : 0);
	h->unix_time = (al_s64)now;
	h->realframe = level.realFramenum;
	h->framenum = level.framenum;
	Q_strncpyz( h->map, level.mapname, sizeof(h->map) );
	Q_strncpyz( h->game_version, VERSION, sizeof(h->game_version) );
	Q_strncpyz( h->hostname, hostname->string, sizeof(h->hostname) );
	Q_strncpyz( h->matchid, game.matchid, sizeof(h->matchid) );
	h->rec_size[AL_REC_TIME] = sizeof(al_time_t);
	h->rec_size[AL_REC_CLIENT] = sizeof(al_client_t);
	h->rec_size[AL_REC_CMD] = sizeof(al_cmd_t);
	h->rec_size[AL_REC_DELTA] = sizeof(al_delta_t);
	h->rec_size[AL_REC_SHOT] = sizeof(al_shot_t);
	h->rec_size[AL_REC_HIT] = sizeof(al_hit_t);
	h->rec_size[AL_REC_PING] = sizeof(al_ping_t);
	h->rec_size[AL_REC_NAME] = sizeof(al_name_t);
	h->rec_size[AL_REC_END] = sizeof(al_end_t);
	h->rec_size[AL_REC_SETTINGS] = sizeof(al_settings_t);

	AL_WriteTime();
	for (i = 0; i < game.maxclients; i++) {
		ent = g_edicts + 1 + i;
		if (!ent->inuse || !ent->client || !ent->client->pers.connected)
			continue;
		memcpy( al_names[i], ent->client->pers.netname, sizeof(al_names[i]) );
		AL_WriteClient( ent, AL_CE_PRESENT );
	}
	if (*al_demo)
		AL_WriteName();		// recording started before this log
}

// Someone other than a bot or the MVD recorder is on the server
static qboolean AL_RealPlayer( void )
{
	int i;
	edict_t *ent;

	for (i = 0; i < game.maxclients; i++) {
		ent = g_edicts + 1 + i;
		if (!ent->inuse || !ent->client || !ent->client->pers.connected || ent->client->pers.mvdspec)
			continue;
#ifndef NO_BOTS
		if (ent->is_bot)
			continue;
#endif
		return true;
	}
	return false;
}

void Aimlog_Init( void )
{
	sv_aimlog = gi.cvar( "sv_aimlog", "0", 0 );
	sv_aimlog_dir = gi.cvar( "sv_aimlog_dir", "aimlog", 0 );
}

void Aimlog_MapStart( void )
{
	AL_Close();
	al_wait = false;
	al_demo[0] = 0;
	// Aimlog_Frame opens the log once a real player is there
}

void Aimlog_Shutdown( void )
{
	AL_Close();
	al_buf = NULL;	// freed with TAG_GAME
}

// Once per server frame: open/close when sv_aimlog changes, write time and
// pings once a second and flush every few seconds.
void Aimlog_Frame( void )
{
	int i, elapsed;
	edict_t *ent;
	al_ping_t *r;

	if (!sv_aimlog->value) {
		AL_Close();
		return;
	}
	if (sv_aimlog->modified) {
		sv_aimlog->modified = false;
		al_wait = false;
	}
	if (!al_file) {
		if (!al_wait && AL_RealPlayer())
			AL_Open();
		return;
	}

	al_lastframe = level.realFramenum;
	AL_WriteSettings();

	elapsed = level.realFramenum - al_open_realframe;
	if (elapsed <= 0 || elapsed % HZ)
		return;

	AL_WriteTime();
	for (i = 0; i < game.maxclients; i++) {
		ent = g_edicts + 1 + i;
		if (!ent->inuse || !ent->client)
			continue;
		r = AL_Alloc( sizeof(*r) );
		if (!r)
			return;
		r->type = AL_REC_PING;
		r->client = i;
		r->team = ent->client->resp.team;
		r->flags = AL_ClientFlags( ent );
		r->frame = level.realFramenum;
		r->ping = (al_u16)max( 0, min( ent->client->ping, 65535 ) );
		r->cmds = (al_u16)min( al_cmdcount[i], 65535 );
		r->health = (al_s16)max( -32768, min( ent->health, 32767 ) );
		r->weapon = ent->client->curr_weap;
		r->loss = 255;
		al_cmdcount[i] = 0;
	}

	if (elapsed % (AL_FLUSH_SECS * HZ) == 0)
		AL_Flush();
}

// An MVD starts: note its name and the frame, log frame = MVD frame + this one.
// The log gets the MVD's name when it closes.  Called by ServerAutoRecordDemo;
// other setups use "sv aimlog_name <name>".
void Aimlog_DemoStart( const char *name )
{
	if (!name || !*name)
		return;

	if (*al_demo)
		AL_Close();		// one log per MVD
	al_wait = false;
	Q_strncpyz( al_demo, name, sizeof(al_demo) );
	al_demoframe = level.realFramenum;
	if (al_file)
		AL_WriteName();		// otherwise AL_Open does it
}

// The MVD stops, and the log with it.
void Aimlog_DemoStop( void )
{
	AL_Close();
	al_demo[0] = 0;
	al_wait = true;
}

void SVCmd_Aimlog_f( void )
{
	if (gi.argc() >= 3) {
		Aimlog_DemoStart( gi.argv( 2 ) );
		return;
	}
	gi.cprintf( NULL, PRINT_HIGH, "aimlog: %s\n", al_file ? al_path : "not logging" );
}

void Aimlog_ClientInfo( edict_t *ent )
{
	int num = AL_ClientNum( ent );

	if (!al_file || num < 0 || num >= MAX_CLIENTS || !ent->client)
		return;
	if (!strncmp( al_names[num], ent->client->pers.netname, sizeof(al_names[num]) ))
		return;
	memcpy( al_names[num], ent->client->pers.netname, sizeof(al_names[num]) );
	AL_WriteClient( ent, AL_CE_NAME );
}

void Aimlog_ClientBegin( edict_t *ent )
{
	if (!al_file || !ent->client)
		return;
	Aimlog_ClientInfo( ent );
	AL_WriteClient( ent, AL_CE_BEGIN );
}

void Aimlog_ClientDisconnect( edict_t *ent )
{
	int num = AL_ClientNum( ent );

	if (!al_file || num < 0 || num >= MAX_CLIENTS)
		return;
	AL_WriteClient( ent, AL_CE_DISCONNECT );
	al_names[num][0] = 0;
	al_delta_valid[num] = false;
}

// Called at the top of ClientThink with the raw usercmd.
void Aimlog_Cmd( edict_t *ent, const usercmd_t *ucmd )
{
	gclient_t *client = ent->client;
	int num = AL_ClientNum( ent ), i, flags;
	al_cmd_t *r;

	if (!al_file || num < 0 || num >= MAX_CLIENTS)
		return;

	if (!al_delta_valid[num] || memcmp( al_deltas[num], client->ps.pmove.delta_angles, sizeof(al_deltas[num]) )) {
		al_delta_t *d = AL_Alloc( sizeof(*d) );
		if (!d)
			return;
		d->type = AL_REC_DELTA;
		d->client = num;
		d->frame = level.realFramenum;
		for (i = 0; i < 3; i++)
			d->delta_angles[i] = al_deltas[num][i] = client->ps.pmove.delta_angles[i];
		al_delta_valid[num] = true;
	}

	flags = AL_ClientFlags( ent );
	al_cmdcount[num]++;
	if (sv_aimlog->value >= 2 && (flags & (AL_CF_OBSERVER | AL_CF_MVDSPEC)))
		return;		// sv_aimlog 2: no commands from spectators

	r = AL_Alloc( sizeof(*r) );
	if (!r)
		return;
	r->type = AL_REC_CMD;
	r->client = num;
	r->flags = flags;
	r->msec = ucmd->msec;
	r->frame = level.realFramenum;
	for (i = 0; i < 3; i++) {
		r->angles[i] = ucmd->angles[i];
		r->origin[i] = client->ps.pmove.origin[i];
	}
	r->buttons = ucmd->buttons;
	r->weapon = client->curr_weap;
	r->forwardmove = ucmd->forwardmove;
	r->sidemove = ucmd->sidemove;
	r->upmove = ucmd->upmove;
	r->pm_flags = client->ps.pmove.pm_flags;
	r->viewheight = (al_s8)ent->viewheight;
	r->fov = (al_u8)max( 0, min( (int)client->ps.fov, 255 ) );
	r->health = (al_u8)max( 0, min( ent->health, 255 ) );
}

// Called from fire_lead / fire_lead_ap once the spread has been applied.
// The other players are rewound by antilag at this point.
void Aimlog_Shot( edict_t *self, const vec3_t start, const vec3_t aimdir, const vec3_t end,
	float r, float u, int hspread, int vspread, int mod, qboolean ap, qboolean water )
{
	int num = AL_ClientNum( self ), i;
	al_shot_t *s;
	vec3_t dir;

	if (!al_file || !self->client || num < 0 || num >= MAX_CLIENTS)
		return;
	s = AL_Alloc( sizeof(*s) );
	if (!s)
		return;

	al_shots++;
	s->type = AL_REC_SHOT;
	s->shooter = num;
	s->mod = mod;
	s->frame = level.realFramenum;
	if (sv_antilag->value && !self->client->pers.antilag_optout) {
		// same arithmetic as antilag_rewind_all
		float seek = self->client->antilag_state.curr_timestamp - ((float)self->client->ping) / 1000;

		s->rewind = level.time - max( seek, level.time - ANTILAG_REWINDCAP );
		s->flags |= 1;
	}
	if (self->client->pers.antilag_optout)
		s->flags |= 2;
	if (ap)
		s->flags |= 4;
	if (water)
		s->flags |= 8;

	VectorSubtract( end, start, dir );
	VectorNormalize( dir );
	for (i = 0; i < 3; i++) {
		s->start[i] = start[i];
		s->aimdir[i] = aimdir[i];
		s->dir[i] = dir[i];
	}
	s->spread_r = r;
	s->spread_u = u;
	s->ping = (al_u16)max( 0, min( self->client->ping, 65535 ) );
	s->hspread = (al_u16)max( 0, min( hspread, 65535 ) );
	s->vspread = (al_u16)max( 0, min( vspread, 65535 ) );

	// shotgun pellets: number them within one trigger pull
	if (al_lastshot.type && al_lastshot.shooter == s->shooter && al_lastshot.frame == s->frame
		&& al_lastshot.mod == s->mod && (mod == MOD_M3 || mod == MOD_HC))
		s->pellet = al_lastshot.pellet + 1;
	al_lastshot = *s;
}

// Called from T_Damage after the hit location has been worked out.
void Aimlog_Hit( edict_t *targ, edict_t *attacker, int mod, int damage_type, int gotArmor,
	int friendlyFire, int damage, const vec3_t point, const vec3_t dir, float targ_maxs2 )
{
	int num = AL_ClientNum( targ ), i;
	al_hit_t *h;

	if (!al_file || !targ->client || num < 0 || num >= MAX_CLIENTS)
		return;
	h = AL_Alloc( sizeof(*h) );
	if (!h)
		return;

	h->type = AL_REC_HIT;
	h->attacker = (attacker && attacker->client) ? AL_ClientNum( attacker ) : 255;
	h->target = num;
	h->mod = mod & 0xff;
	h->frame = level.realFramenum;
	h->loc = damage_type;
	if (gotArmor && damage_type == LOC_HDAM)
		h->loc = LOC_KVLR_HELMET;
	else if (gotArmor && damage_type == LOC_CDAM)
		h->loc = LOC_KVLR_VEST;
	h->flags = (friendlyFire ? 1 : 0) | (targ->client->antilag_state.rewound ? 2 : 0) | (gotArmor ? 4 : 0);
	h->damage = (al_s16)max( -32768, min( damage, 32767 ) );
	for (i = 0; i < 3; i++) {
		h->point[i] = point[i];
		h->targ_origin[i] = targ->s.origin[i];
		h->dir[i] = dir[i];
		h->att_origin[i] = attacker ? attacker->s.origin[i] : 0;
	}
	h->targ_mins2 = (al_s16)targ->mins[2];
	h->targ_maxs2 = (al_s16)targ_maxs2;
}
