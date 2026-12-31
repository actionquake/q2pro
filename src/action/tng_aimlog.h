// tng_aimlog.h -- server-side input and shot logger (off by default, sv_aimlog)
//
// Writes every usercmd, bullet, hit and once-a-second ping of every client to
// a binary file per MVD.  Nothing is sent to clients.  See doc/aimlog.md.

#ifndef TNG_AIMLOG_H
#define TNG_AIMLOG_H

extern cvar_t *sv_aimlog;

void Aimlog_Init( void );
void Aimlog_MapStart( void );
void Aimlog_Shutdown( void );
void Aimlog_Frame( void );
void Aimlog_DemoStart( const char *name );
void Aimlog_DemoStop( void );
void Aimlog_ClientInfo( edict_t *ent );
void Aimlog_ClientBegin( edict_t *ent );
void Aimlog_ClientDisconnect( edict_t *ent );
void Aimlog_Cmd( edict_t *ent, const usercmd_t *ucmd );
void Aimlog_Shot( edict_t *self, const vec3_t start, const vec3_t aimdir, const vec3_t end,
	float r, float u, int hspread, int vspread, int mod, qboolean ap, qboolean water );
void Aimlog_Hit( edict_t *targ, edict_t *attacker, int mod, int damage_type, int gotArmor,
	int friendlyFire, int damage, const vec3_t point, const vec3_t dir, float targ_maxs2 );
void SVCmd_Aimlog_f( void );

#endif
