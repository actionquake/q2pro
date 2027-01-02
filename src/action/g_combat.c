//-----------------------------------------------------------------------------
// g_combat.c
//
// $Id: g_combat.c,v 1.27 2002/09/04 11:23:09 ra Exp $
//
//-----------------------------------------------------------------------------
// $Log: g_combat.c,v $
// Revision 1.27  2002/09/04 11:23:09  ra
// Added zcam to TNG and bumped version to 3.0
//
// Revision 1.26  2002/04/01 15:47:51  freud
// Typo fixed for statistics
//
// Revision 1.25  2002/04/01 15:16:06  freud
// Stats code redone, tng_stats now much more smarter. Removed a few global
// variables regarding stats code and added kevlar hits to stats.
//
// Revision 1.24  2002/02/19 10:28:43  freud
// Added to %D hit in the kevlar vest and kevlar helmet, also body for handcannon
// and shotgun.
//
// Revision 1.23  2002/02/18 17:17:20  freud
// Fixed the CTF leaving team bug. Also made the shield more efficient,
// No falling damage.
//
// Revision 1.22  2002/02/18 13:55:35  freud
// Added last damaged players %P
//
// Revision 1.21  2002/02/01 17:49:56  freud
// Heavy changes in stats code. Removed lots of variables and replaced them
// with int arrays of MODs. This cleaned tng_stats.c up a whole lots and
// everything looks well, might need more testing.
//
// Revision 1.20  2002/01/24 02:24:56  deathwatch
// Major update to Stats code (thanks to Freud)
// new cvars:
// stats_afterround - will display the stats after a round ends or map ends
// stats_endmap - if on (1) will display the stats scoreboard when the map ends
//
// Revision 1.19  2002/01/23 14:51:35  ra
// Damn if statements from HELL (ff_afterrounds fix)
//
// Revision 1.18  2002/01/23 14:18:02  ra
// Fixed another ff_afterrounds bobo
//
// Revision 1.17  2001/12/23 21:19:41  deathwatch
// Updated stats with location and average
// cleaned it up a bit as well
//
// Revision 1.16  2001/12/23 16:30:50  ra
// 2.5 ready. New stats from Freud. HC and shotgun gibbing seperated.
//
// Revision 1.15  2001/09/28 13:48:34  ra
// I ran indent over the sources. All .c and .h files reindented.
//
// Revision 1.14  2001/08/18 01:28:06  deathwatch
// Fixed some stats stuff, added darkmatch + day_cycle, cleaned up several files, restructured ClientCommand
//
// Revision 1.13  2001/08/17 21:31:37  deathwatch
// Added support for stats
//
// Revision 1.12  2001/08/06 14:38:45  ra
// Adding UVtime for ctf
//
// Revision 1.11  2001/08/06 03:00:48  ra
// Added FF after rounds. Please someone look at the EVIL if statments for me :)
//
// Revision 1.10  2001/07/16 19:02:06  ra
// Fixed compilerwarnings (-g -Wall).  Only one remains.
//
// Revision 1.9  2001/06/22 18:54:38  igor_rock
// fixed the "accuracy" for killing teammates with headshots
//
// Revision 1.8  2001/06/20 07:21:21  igor_rock
// added use_warnings to enable/disable time/frags left msgs
// added use_rewards to enable/disable eimpressive, excellent and accuracy msgs
// change the configfile prefix for modes to "mode_" instead "../mode-" because
// they don't have to be in the q2 dir for doewnload protection (action dir is sufficient)
// and the "-" is bad in filenames because of linux command line parameters start with "-"
//
// Revision 1.7  2001/05/31 16:58:14  igor_rock
// conflicts resolved
//
// Revision 1.6.2.3  2001/05/25 18:59:52  igor_rock
// Added CTF Mode completly :)
// Support for .flg files is still missing, but with "real" CTF maps like
// tq2gtd1 the ctf works fine.
// (I hope that all other modes still work, just tested DM and teamplay)
//
// Revision 1.6.2.2  2001/05/20 18:54:19  igor_rock
// added original ctf code snippets from zoid. lib compilesand runs but
// doesn't function the right way.
// Jsut committing these to have a base to return to if something wents
// awfully wrong.
//
// Revision 1.6.2.1  2001/05/20 15:17:31  igor_rock
// removed the old ctf code completly
//
// Revision 1.6  2001/05/20 12:54:18  igor_rock
// Removed newlines from Centered Messages like "Impressive"
//
// Revision 1.5  2001/05/12 14:05:29  mort
// Hurting someone whilst they are "god" is fixed now
//
// Revision 1.4  2001/05/11 12:21:19  slicerdw
// Commented old Location support ( ADF ) With the ML/ETE Compatible one
//
// Revision 1.2  2001/05/07 20:06:45  igor_rock
// changed sound dir from sound/rock to sound/tng
//
// Revision 1.1.1.1  2001/05/06 17:30:50  igor_rock
// This is the PG Bund Edition V1.25 with all stuff laying around here...
//
//-----------------------------------------------------------------------------

#include "g_local.h"
#include "cgf_sfx_glass.h"

void Add_TeamWound (edict_t * attacker, edict_t * victim, int mod);

/*
  ============
  CanDamage
  
  Returns true if the inflictor can directly damage the target.  Used for
  explosions and melee attacks.
  ============
*/
qboolean CanDamage (edict_t * targ, edict_t * inflictor)
{
	vec3_t dest;
	trace_t trace;

	// bmodels need special checking because their origin is 0,0,0
	//GLASS FX
	if ((targ->movetype == MOVETYPE_PUSH) ||
	((targ->movetype == MOVETYPE_FLYMISSILE)
	&& (0 == Q_stricmp ("func_explosive", targ->classname))))
	//GLASS FX
	{
		VectorAdd (targ->absmin, targ->absmax, dest);
		VectorScale (dest, 0.5, dest);
		PRETRACE ();
		trace = gi.trace (inflictor->s.origin, vec3_origin, vec3_origin, dest,
			inflictor, MASK_SOLID);
		POSTTRACE ();
		if (trace.fraction == 1.0)
			return true;
		if (trace.ent == targ)
			return true;
		return false;
	}

	// Allows grenades to destroy func_buttons if they have health (city radio room for example)
	// in coop mode or training mode only (training maps for example)
	if (coop->value || training->value) {
		if ((0 == Q_stricmp("func_button", targ->classname)) && 0 == Q_stricmp("hgrenade", inflictor->classname)) {
			PRETRACE ();
			trace = gi.trace (inflictor->s.origin, vec3_origin, vec3_origin, targ->s.origin, inflictor, MASK_SOLID);
			POSTTRACE();
			return true;
		}
	}

	PRETRACE ();
	trace = gi.trace (inflictor->s.origin, vec3_origin, vec3_origin, targ->s.origin, inflictor, MASK_SOLID);
	if (trace.fraction == 1.0) {
		POSTTRACE();
		return true;
	}

	VectorCopy (targ->s.origin, dest);
	dest[0] += 15.0;
	dest[1] += 15.0;
	trace = gi.trace (inflictor->s.origin, vec3_origin, vec3_origin, dest, inflictor, MASK_SOLID);
	if (trace.fraction == 1.0) {
		POSTTRACE();
		return true;
	}

	VectorCopy (targ->s.origin, dest);
	dest[0] += 15.0;
	dest[1] -= 15.0;
	trace =	gi.trace (inflictor->s.origin, vec3_origin, vec3_origin, dest, inflictor, MASK_SOLID);
	if (trace.fraction == 1.0) {
		POSTTRACE();
		return true;
	}

	VectorCopy (targ->s.origin, dest);
	dest[0] -= 15.0;
	dest[1] += 15.0;
	trace = gi.trace (inflictor->s.origin, vec3_origin, vec3_origin, dest, inflictor, MASK_SOLID);
	if (trace.fraction == 1.0) {
		POSTTRACE();
		return true;
	}

	VectorCopy (targ->s.origin, dest);
	dest[0] -= 15.0;
	dest[1] -= 15.0;
	trace =	gi.trace (inflictor->s.origin, vec3_origin, vec3_origin, dest, inflictor, MASK_SOLID);
	POSTTRACE ();
	if (trace.fraction == 1.0)
		return true;

	//gi.dprintf("CanDamage: %s can't damage %s\n", inflictor->classname, targ->classname);
	return false;
}


/*
  ============
  Killed
  ============
*/
void Killed (edict_t * targ, edict_t * inflictor, edict_t * attacker, int damage, vec3_t point)
{
	if (targ->health < -999)
		targ->health = -999;

	if (targ->client)
	{
		targ->client->bleeding = 0;
		//targ->client->bleedcount = 0;
		targ->client->bleed_remain = 0;
	}

	targ->enemy = attacker;

	if (targ->movetype == MOVETYPE_PUSH || targ->movetype == MOVETYPE_STOP
	|| targ->movetype == MOVETYPE_NONE)
	{				// doors, triggers, etc
		targ->die (targ, inflictor, attacker, damage, point);
		return;
	}

	targ->die (targ, inflictor, attacker, damage, point);
}


/*
  ================
  SpawnDamage
  ================
*/
void SpawnDamage (int type, const vec3_t origin, const vec3_t normal, int damage)
{
	if (damage > 255)
		damage = 255;
	gi.WriteByte (svc_temp_entity);
	gi.WriteByte (type);
	//      gi.WriteByte (damage);
	gi.WritePosition (origin);
	gi.WriteDir (normal);
	gi.multicast (origin, MULTICAST_PVS);
}


/*
  ============
  T_Damage
  
  targ            entity that is being damaged
  inflictor       entity that is causing the damage
  attacker        entity that caused the inflictor to damage targ
  example: targ=monster, inflictor=rocket, attacker=player
  
  dir                     direction of the attack
  point           point at which the damage is being inflicted
  normal          normal vector from that point
  damage          amount of damage being inflicted
  knockback       force to be applied against targ as a result of the damage
  
  dflags          these flags are used to control how T_Damage works
  DAMAGE_RADIUS                   damage was indirect (from a nearby explosion)
  DAMAGE_NO_ARMOR                 armor does not protect from this damage
  DAMAGE_ENERGY                   damage is from an energy based weapon
  DAMAGE_NO_KNOCKBACK             do not affect velocity, just view angles
  DAMAGE_BULLET                   damage is from a bullet (used for ricochets)
  DAMAGE_NO_PROTECTION    kills godmode, armor, everything
  ============
*/

void BloodSprayThink(edict_t *self)
{
  G_FreeEdict (self);
}

void blood_spray_touch(edict_t *ent, edict_t *other, cplane_t *plane, csurface_t *surf)
{
	if( (other == ent->owner) || other->client )  // Don't stop on players.
		return;
	ent->think = G_FreeEdict;
	ent->nextthink = level.framenum + 1;
}

void spray_blood(edict_t *self, vec3_t start, const vec3_t dir, int damage, int mod)
{
	edict_t *blood;
	vec3_t	temp;
	int speed;

	switch (mod)
	{
	case MOD_MK23:
		speed = 1800;
		break;
	case MOD_MP5:
		speed = 1500;
		break;
	case MOD_M4:
		speed = 2400;
		break;
	case MOD_KNIFE:
		speed = 0;
		break;
	case MOD_KNIFE_THROWN:
		speed = 0;
		break;
	case MOD_DUAL:
		speed = 1800;
		break;
	case MOD_SNIPER:
		speed = 4000;
		break;
	default:
		speed = 1800;
		break;
	}

	blood = G_Spawn();
	VectorNormalize2(dir, temp);
	VectorCopy(start, blood->s.origin);
	VectorCopy(start, blood->old_origin);
	VectorCopy(temp, blood->movedir);
	vectoangles(temp, blood->s.angles);
	VectorScale(temp, speed, blood->velocity);
	blood->movetype = MOVETYPE_BLOOD;
	blood->clipmask = MASK_SHOT;
	blood->solid = SOLID_BBOX;
	blood->s.effects |= EF_GIB;
	VectorClear(blood->mins);
	VectorClear(blood->maxs);
	blood->s.modelindex = level.model_null;
	blood->owner = self;
	blood->nextthink = level.framenum + speed * HZ / 1000;  //3.2;
	blood->touch = blood_spray_touch;
	blood->think = BloodSprayThink;
	blood->dmg = damage;
	blood->classname = "blood_spray";

	gi.linkentity(blood);
}

// zucc based on some code in Action Quake
void spray_sniper_blood(edict_t *self, vec3_t start, const vec3_t dir)
{
	vec3_t forward;
	int mod = MOD_SNIPER;

	forward[0] = dir[0];
	forward[1] = dir[1];
	forward[2] = dir[2] + 0.03f;

	spray_blood( self, start, forward, 0, mod );

	forward[2] = dir[2] - 0.03f;
	spray_blood( self, start, forward, 0, mod );
	forward[2] = dir[2];

	if (dir[0] && dir[1]) {
		vec3_t diff = { 0.0f, 0.0f, 0.0f };
		if (dir[0] > 0.0f)
		{
			if (dir[1] > 0.0f) {
				diff[0] = -0.03f;
				diff[1] = 0.03f;
			}
			else {
				diff[0] = 0.03f;
				diff[1] = 0.03f;
			}
		}
		else
		{
			if (dir[1] > 0.0f) {
				diff[0] = -0.03f;
				diff[1] = -0.03f;
			}
			else {
				diff[0] = 0.03f;
				diff[1] = -0.03f;
			}
		}

		forward[0] = dir[0] + diff[0];
		forward[1] = dir[1] + diff[1];

		spray_blood( self, start, forward, 0, mod );

		forward[0] = dir[0] - diff[0];
		forward[1] = dir[1] - diff[1];

		spray_blood( self, start, forward, 0, mod );
	}

	spray_blood( self, start, dir, 0, mod );
}

void VerifyHeadShot(vec3_t point, vec3_t dir, float height, vec3_t newpoint)
{
	vec3_t normdir;

	VectorNormalize2(dir, normdir);
	VectorMA(point, height, normdir, newpoint);
}

// zucc adding location hit code
// location hit code based off ideas by pyromage and shockman
#define LEG_DAMAGE (height/2.2) - abs(targ->mins[2]) - 3
#define STOMACH_DAMAGE (height/1.8) - abs(targ->mins[2])
#define CHEST_DAMAGE (height/1.4) - abs(targ->mins[2])

#define HEAD_HEIGHT 12.0f

qboolean check_head_success(const vec3_t point, const vec3_t dir, vec3_t targ_origin, float targ_maxs2) {
    vec3_t new_point, deconst_point, deconst_dir;

    // De-constify the point and dir
    VectorCopy(point, deconst_point);
    VectorCopy(dir, deconst_dir);
    VerifyHeadShot(deconst_point, deconst_dir, HEAD_HEIGHT, new_point);
    VectorSubtract(new_point, targ_origin, new_point);

    if ((targ_maxs2 - new_point[2]) < HEAD_HEIGHT
        && (fabsf(new_point[1])) < HEAD_HEIGHT * .8
        && (fabsf(new_point[0])) < HEAD_HEIGHT * .8)
    {
        return true;
    }
    return false;
}

//=== Round damage summary: health actually removed, split by share of bleed pool ===
//
// Raw damage (resp.damage_dealt, gunstats[].damage) and true damage
// (resp.tdamage_dealt, gunstats[].tdamage: health actually removed, bleed split
// by share of the pool) are always both tracked. use_truedmg only selects which
// one the scoreboard, sorting and stats logs / API use (Stats_Damage,
// Stats_GunDamage); the stats command shows both. Hit markers stay raw.

static cvar_t *use_truedmg;

qboolean TrueDmg_On(void)
{
	if (!use_truedmg)
		use_truedmg = gi.cvar("use_truedmg", "0", 0);
	return use_truedmg->value != 0;
}

#define RD_POOL_MAX	16	// bleed pool entries per victim (entry 0 = untracked)
#define TD_MODS		MOD_TOTAL	// gunstats slot range for fractional per-weapon accumulators

typedef struct {
	short	att;	// attacker slot, -1 = untracked (world / friendly fire / self / warmup)
	short	mod;
	float	amt;
} rd_share_t;

static float round_dmg[MAX_CLIENTS][MAX_CLIENTS];		// [attacker][victim]
static float life_dmg[MAX_CLIENTS][MAX_CLIENTS];		// [attacker][victim] since the victim last spawned, for assists
static int first_hit[MAX_CLIENTS][MAX_CLIENTS];		// [attacker][victim] level.framenum + 1 of first hit, 0 = never
static rd_share_t bleed_pool[MAX_CLIENTS][RD_POOL_MAX];	// [victim][entry]
static int bleed_pool_n[MAX_CLIENTS];				// entries in use, 0 = not initialised
static qboolean leg_hit[MAX_CLIENTS][MAX_CLIENTS];	// [attacker][victim] leg hit still active (not bandaged), for assists

// Fractions of true damage not yet moved into the integer resp counters
static float td_acc_total[MAX_CLIENTS];
static float td_acc_gun[MAX_CLIENTS][TD_MODS];

void RoundDmg_Reset(void)
{
	memset(round_dmg, 0, sizeof(round_dmg));
	memset(first_hit, 0, sizeof(first_hit));
	memset(bleed_pool_n, 0, sizeof(bleed_pool_n));
	memset(leg_hit, 0, sizeof(leg_hit));
	memset(life_dmg, 0, sizeof(life_dmg));
}

void RoundDmg_ClearSlot(int idx)
{
	int i, j;
	if (idx < 0 || idx >= MAX_CLIENTS)
		return;
	for (j = 0; j < MAX_CLIENTS; j++) {
		round_dmg[idx][j] = round_dmg[j][idx] = 0;
		life_dmg[idx][j] = life_dmg[j][idx] = 0;
		first_hit[idx][j] = first_hit[j][idx] = 0;
		leg_hit[idx][j] = leg_hit[j][idx] = false;

		// idx's share of others' bleed pools becomes untracked
		for (i = 1; i < bleed_pool_n[j]; i++) {
			if (bleed_pool[j][i].att != idx)
				continue;
			bleed_pool[j][0].amt += bleed_pool[j][i].amt;
			bleed_pool[j][i] = bleed_pool[j][--bleed_pool_n[j]];
			i--;
		}
	}
	bleed_pool_n[idx] = 0;
	td_acc_total[idx] = 0;
	memset(td_acc_gun[idx], 0, sizeof(td_acc_gun[idx]));
}

// True damage att did to vic since vic last spawned. Same as RoundDmg_Get in
// teamplay, where a life is a round; in modes with respawns (TDM, CTF,
// Espionage) it starts over with each life, so assists only count damage
// to the life that was fragged.
int RoundDmg_LifeGet(int att, int vic)
{
	return (int)(life_dmg[att][vic] + 0.5f);
}

// vic (re)spawned: damage and leg hits on the previous life no longer count for assists
void RoundDmg_NewLife(int vic)
{
	int i;
	if (vic < 0 || vic >= MAX_CLIENTS)
		return;
	for (i = 0; i < MAX_CLIENTS; i++) {
		life_dmg[i][vic] = 0;
		leg_hit[i][vic] = false;
	}
}

int RoundDmg_Get(int att, int vic)
{
	return (int)(round_dmg[att][vic] + 0.5f);
}

// att's leg hit on vic this round is still active (vic has not bandaged since)
qboolean RoundDmg_LegHit(int att, int vic)
{
	if (att < 0 || att >= MAX_CLIENTS || vic < 0 || vic >= MAX_CLIENTS)
		return false;
	return leg_hit[att][vic];
}

// vic bandaged (ClientFixLegs): nobody's leg hit counts any more
void RoundDmg_ClearLegs(int vic)
{
	int i;
	if (vic < 0 || vic >= MAX_CLIENTS)
		return;
	for (i = 0; i < MAX_CLIENTS; i++)
		leg_hit[i][vic] = false;
}

// Frame (+1) when att first hit vic this round, 0 = never
int RoundDmg_FirstHit(int att, int vic)
{
	return first_hit[att][vic];
}

static void RoundDmg_MarkHit(int att, int vic)
{
	if (!first_hit[att][vic])
		first_hit[att][vic] = level.framenum + 1;
}

// Same gate as raw damage_dealt, minus self damage
static qboolean TrueDmg_Counts(edict_t *targ, edict_t *attacker, int mod)
{
	return targ->client && attacker && attacker->client && attacker != targ
		&& !OnSameTeam(targ, attacker) && !in_warmup
		&& mod != MOD_TELEFRAG;
}

// Credit health actually removed to the attacker's true damage totals
static void TrueDmg_Credit(int att, int mod, float amt)
{
	gclient_t *cl = game.clients + att;
	int whole, slot;

	if (amt <= 0)
		return;

	td_acc_total[att] += amt;
	whole = (int)td_acc_total[att];
	if (whole) {
		cl->resp.tdamage_dealt += whole;
		td_acc_total[att] -= whole;
	}

	slot = Stats_GunSlot(mod);
	if (slot) {
		td_acc_gun[att][slot] += amt;
		whole = (int)td_acc_gun[att][slot];
		if (whole) {
			cl->resp.gunstats[slot].tdamage += whole;
			td_acc_gun[att][slot] -= whole;
		}
	}
}

// Instant (non-bleed) damage: hp = health actually removed
static void TrueDmg_Instant(edict_t *targ, edict_t *attacker, int mod, int hp)
{
	int a, v;

	if (hp <= 0 || !TrueDmg_Counts(targ, attacker, mod))
		return;

	a = attacker->client - game.clients;
	v = targ->client - game.clients;
	if (team_round_going) {
		round_dmg[a][v] += hp;
		life_dmg[a][v] += hp;
		RoundDmg_MarkHit(a, v);
	}
	TrueDmg_Credit(a, mod, hp);
}

// Call BEFORE client->bleeding is increased
static void RoundDmg_AddPool(edict_t *targ, edict_t *attacker, int amount, int mod)
{
	gclient_t *cl = targ->client;
	int v = cl - game.clients;
	rd_share_t *p = bleed_pool[v];
	float pool = (float)(cl->bleeding + cl->bleed_remain);
	float sum = 0;
	int i, n;

	if (!bleed_pool_n[v]) {
		p[0].att = -1;
		p[0].mod = 0;
		p[0].amt = 0;
		bleed_pool_n[v] = 1;
	}
	n = bleed_pool_n[v];

	for (i = 0; i < n; i++)
		sum += p[i].amt;

	// Rescale existing shares to what's actually left in the pool
	// (pool == 0 after bandage/death/respawn drops stale shares)
	if (sum > 0) {
		if (pool > 0) {
			float k = pool / sum;
			for (i = 0; i < n; i++)
				p[i].amt *= k;
		} else {
			p[0].amt = 0;
			bleed_pool_n[v] = n = 1;
		}
	} else if (pool > 0) {
		p[0].amt = pool;
	}

	if (TrueDmg_Counts(targ, attacker, mod)) {
		int a = attacker->client - game.clients;

		for (i = 1; i < n; i++)
			if (p[i].att == a && p[i].mod == mod)
				break;
		if (i == n) {
			if (n < RD_POOL_MAX) {
				p[i].att = a;
				p[i].mod = mod;
				p[i].amt = 0;
				bleed_pool_n[v]++;
			} else {
				i = 0;	// pool full, treat as untracked
			}
		}
		p[i].amt += amount;
		if (amount > 0 && team_round_going)
			RoundDmg_MarkHit(a, v);
	}
	else
		p[0].amt += amount;
}

// Called from Do_Bleeding with the health actually removed this tick
void RoundDmg_Bleed(edict_t *ent, int hp)
{
	int v = ent->client - game.clients, i, n = bleed_pool_n[v];
	rd_share_t *p = bleed_pool[v];
	float sum = 0, share;

	if (hp <= 0 || in_warmup)
		return;

	for (i = 0; i < n; i++)
		sum += p[i].amt;
	if (sum <= 0)
		return;

	for (i = 1; i < n; i++) {
		if (p[i].amt <= 0 || p[i].att < 0)
			continue;
		share = hp * p[i].amt / sum;
		if (team_round_going) {
			round_dmg[p[i].att][v] += share;
			life_dmg[p[i].att][v] += share;
		}
		TrueDmg_Credit(p[i].att, p[i].mod, share);
	}
}
//=== end round damage summary ===

// ThrowGib spawns inside absmin/size, so shift that while the victim is rewound
static void ThrowGibLagged(edict_t *targ, const vec3_t lagdelta, int damage)
{
	vec3_t saved;

	VectorCopy(targ->absmin, saved);
	VectorAdd(targ->absmin, lagdelta, targ->absmin);
	ThrowGib(targ, "models/objects/gibs/sm_meat/tris.md2", damage, GIB_ORGANIC);
	VectorCopy(saved, targ->absmin);
}

void T_Damage (edict_t * targ, edict_t * inflictor, edict_t * attacker, const vec3_t dir,
	  const vec3_t point, const vec3_t normal, int damage, int knockback, int dflags,
	  int mod)
{
	gclient_t *client;
	//char buf[256]; // Unused
	int take, save;
	int asave, psave;
	int te_sparks, do_sparks = 0;
	int damage_type = 0;		// used for MOD later
	int bleeding = 0;		// damage causes bleeding
	int head_success = 0;
	int instant_dam = 1;
	float z_rel;
	int height, friendlyFire = 0, gotArmor = 0;
	float from_top;
	vec_t dist;
	float targ_maxs2;		//FB 6/1/99
	vec3_t lagdelta, fxpoint;	// antilag: hit point moved to where the victim really is, for effects

	if ((targ->flags & FL_GODMODE) || targ->solid == SOLID_NOT) return; //rekkie -- specators don't take damage

	// do this before teamplay check
	if (!targ->takedamage)
		return;

	client = targ->client;
	antilag_delta(targ, lagdelta);
	VectorAdd(point, lagdelta, fxpoint);
	if (targ != attacker && OnSameTeam( targ, attacker ))
		friendlyFire = 1;

	//FIREBLADE
	if (mod != MOD_TELEFRAG)
	{
		if (lights_camera_action) {
			return;
		}

		if (client)
		{
			if (client->uvTime > 0)
				return;
			if (attacker->client && attacker->client->uvTime > 0)
				return;
		}

		// AQ2:TNG - JBravo adding FF after rounds
		if (friendlyFire && DMFLAGS(DF_NO_FRIENDLY_FIRE)) {
			if (!teamplay->value || team_round_going || !ff_afterround->value)
				return;
		}
	}

	// damage reduction for shotgun
	// if far away, reduce it to original action levels
	if (mod == MOD_M3)
	{
		dist = Distance(targ->s.origin, inflictor->s.origin);
		if (dist > 450.0)
			damage = damage - 2;
	}

	targ_maxs2 = targ->maxs[2];
	if (targ_maxs2 == 4)
		targ_maxs2 = CROUCHING_MAXS2;	//FB 6/1/99

	height = abs (targ->mins[2]) + targ_maxs2;

	// locational damage code
	// base damage is head shot damage, so all the scaling is downwards
	if (client)
	{

		switch (mod) {
		case MOD_MK23:
		case MOD_DUAL:
			// damage reduction for longer range pistol shots
			dist = Distance( targ->s.origin, inflictor->s.origin );
			if (dist > 1400.0)
				damage = (int)(damage * 1 / 2);
			else if (dist > 600.0)
				damage = (int)(damage * 2 / 3);
			//Fallthrough
		case MOD_MP5:
		case MOD_M4:
		case MOD_SNIPER:
		case MOD_KNIFE:
		case MOD_KNIFE_THROWN:
		case MOD_GRENADE_IMPACT:

			z_rel = point[2] - targ->s.origin[2];
			from_top = targ_maxs2 - z_rel;
			if (from_top < 0.0)	//FB 6/1/99
				from_top = 0.0;	//Slightly negative values were being handled wrong
			bleeding = 1;
			instant_dam = 0;

			if (from_top < 2 * HEAD_HEIGHT) {
				head_success = check_head_success(point, dir, targ->s.origin, targ_maxs2);
			}

			if (head_success)
			{
				damage_type = LOC_HDAM;
				if (mod != MOD_KNIFE && mod != MOD_KNIFE_THROWN) //Knife doesnt care about helmet
					gotArmor = INV_AMMO( targ, HELM_NUM );

				if (attacker->client)
				{
					strcpy( attacker->client->last_damaged_players, client->pers.netname );
					Stats_AddHit( attacker, mod, (gotArmor) ? LOC_KVLR_HELMET : LOC_HDAM );

					//AQ2:TNG END
					if (!friendlyFire && !in_warmup)
					{
						attacker->client->resp.streakHS++;
						if (attacker->client->resp.streakHS > attacker->client->resp.streakHSHighest)
							attacker->client->resp.streakHSHighest = attacker->client->resp.streakHS;

						if(attacker->client->resp.streakHS % 3 == 0)
						{
							if (use_rewards->value) {
								Announce_Reward(attacker, ACCURACY);
							}
						}
					}
				}

				if (!gotArmor)
				{
					damage = damage * 1.8 + 1;
					gi.cprintf(targ, PRINT_HIGH, "Head damage\n");
					if (attacker->client)
						gi.cprintf(attacker, PRINT_HIGH, "You hit %s in the head\n", client->pers.netname);

					if (mod == MOD_GRENADE_IMPACT)
						gi.sound(targ, CHAN_VOICE, level.snd_grenhead, 1, ATTN_NORM, 0);
					else if (mod != MOD_KNIFE && mod != MOD_KNIFE_THROWN)
						gi.sound(targ, CHAN_VOICE, level.snd_headshot, 1, ATTN_NORM, 0);

				}
				else if (mod == MOD_SNIPER)
				{
					if (attacker->client)
					{
						gi.cprintf(attacker, PRINT_HIGH,
							"%s has a Kevlar Helmet, too bad you have AP rounds...\n",
							client->pers.netname);
						gi.cprintf(targ, PRINT_HIGH,
							"Kevlar Helmet absorbed some of %s's AP sniper round\n",
							attacker->client->pers.netname);
					}
					damage = (int) (damage * 0.325);
					gi.sound(targ, CHAN_VOICE, level.snd_headshot, 1, ATTN_NORM, 0);
				}
				else
				{
					if (attacker->client)
					{
						gi.cprintf( attacker, PRINT_HIGH, "%s has a Kevlar Helmet - AIM FOR THE BODY!\n",
							client->pers.netname );
						if (mod == MOD_GRENADE_IMPACT) {
							gi.cprintf( targ, PRINT_HIGH, "Kevlar Helmet absorbed a part of %s's grenade\n",
								attacker->client->pers.netname );
						} else {
							gi.cprintf( targ, PRINT_HIGH, "Kevlar Helmet absorbed a part of %s's shot\n",
								attacker->client->pers.netname );
						}
					}
					if (mod == MOD_GRENADE_IMPACT)
						gi.sound(targ, CHAN_ITEM, level.snd_grenhelm, 1, ATTN_NORM, 0);
					else
						gi.sound(targ, CHAN_ITEM, level.snd_vesthit, 1, ATTN_NORM, 0);
					damage = (int)(damage / 2);
					bleeding = 0;
					instant_dam = 1;
					stopAP = 1;
					do_sparks = 1;
				}
			}
			else if (z_rel < LEG_DAMAGE)
			{
				damage_type = LOC_LDAM;
				damage = damage * .25;
				if (attacker->client)
				{
					strcpy( attacker->client->last_damaged_players, client->pers.netname );
					Stats_AddHit( attacker, mod, LOC_LDAM );
					gi.cprintf(attacker, PRINT_HIGH, "You hit %s in the legs\n",
						client->pers.netname);
				}

				gi.cprintf(targ, PRINT_HIGH, "Leg damage\n");
				ClientLegDamage(targ);

				// Assists: an active leg hit counts whatever the damage. Not when
				// the hit did not cripple (enhanced slippers clear leg_damage)
				if (client->leg_damage && team_round_going && TrueDmg_Counts(targ, attacker, mod))
					leg_hit[attacker->client - game.clients][client - game.clients] = true;
			}
			else if (z_rel < STOMACH_DAMAGE)
			{
				damage_type = LOC_SDAM;
				damage = damage * .4;
				gi.cprintf(targ, PRINT_HIGH, "Stomach damage\n");
				if (attacker->client)
				{
					strcpy( attacker->client->last_damaged_players, client->pers.netname );
					Stats_AddHit(attacker, mod, LOC_SDAM);
					gi.cprintf(attacker, PRINT_HIGH, "You hit %s in the stomach\n",
						client->pers.netname);
				}
					
				//TempFile bloody gibbing
				if (mod == MOD_SNIPER && sv_gib->value)
					ThrowGibLagged(targ, lagdelta, damage);
			}
			else		//(z_rel < CHEST_DAMAGE)
			{
				damage_type = LOC_CDAM;
				if (mod != MOD_KNIFE && mod != MOD_KNIFE_THROWN) //Knife doesnt care about kevlar
					gotArmor = INV_AMMO( targ, KEV_NUM );

				if (attacker->client) {
					strcpy( attacker->client->last_damaged_players, client->pers.netname );
					Stats_AddHit(attacker, mod, (gotArmor) ? LOC_KVLR_VEST : LOC_CDAM);
				}

				if (!gotArmor)
				{
					damage = damage * .65;
					gi.cprintf(targ, PRINT_HIGH, "Chest damage\n");
					if (attacker->client)
						gi.cprintf(attacker, PRINT_HIGH, "You hit %s in the chest\n",
							client->pers.netname);

					//TempFile bloody gibbing
					if (mod == MOD_SNIPER && sv_gib->value)
						ThrowGibLagged(targ, lagdelta, damage);
				}
				else if (mod == MOD_SNIPER)
				{
					if (attacker->client)
					{
						gi.cprintf (attacker, PRINT_HIGH, "%s has a Kevlar Vest, too bad you have AP rounds...\n",
							client->pers.netname);
						gi.cprintf (targ, PRINT_HIGH, "Kevlar Vest absorbed some of %s's AP sniper round\n",
							attacker->client->pers.netname);
					}
					damage = damage * .325;
				}
				else
				{
					if (attacker->client)
					{
						gi.cprintf(attacker, PRINT_HIGH, "%s has a Kevlar Vest - AIM FOR THE HEAD!\n",
							client->pers.netname);
						gi.cprintf(targ, PRINT_HIGH, "Kevlar Vest absorbed most of %s's shot\n",
							attacker->client->pers.netname);
					}
					if (mod == MOD_GRENADE_IMPACT)
						gi.sound(targ, CHAN_ITEM, level.snd_grenbody, 1, ATTN_NORM, 0);
					else
						gi.sound(targ, CHAN_ITEM, level.snd_vesthit, 1, ATTN_NORM, 0);
					damage = (int)(damage / 10);
					bleeding = 0;
					instant_dam = 1;
					stopAP = 1;
					do_sparks = 1;
				}
			}
			break;
		case MOD_M3:
		case MOD_HC:
		case MOD_HELD_GRENADE:
		case MOD_HG_SPLASH:
		case MOD_G_SPLASH:
		case MOD_BREAKINGGLASS:
			//shotgun damage report stuff
			if (client)
				client->took_damage++;

			bleeding = 1;
			instant_dam = 0;
			break;
		default:
			break;
		}
		Aimlog_Hit(targ, attacker, mod, damage_type, gotArmor, friendlyFire, damage, point, dir, targ_maxs2);
		if(friendlyFire && team_round_going)
		{
			Add_TeamWound(attacker, targ, mod);
		}
    }


	if (damage_type && !instant_dam)	// bullets but not vest hits
	{
		vec3_t temporig;
		trace_t tr;

		// don't start the spray inside a wall behind the victim
		VectorMA(fxpoint, 20.0f, dir, temporig);
		PRETRACE();
		tr = gi.trace(fxpoint, NULL, NULL, temporig, targ, MASK_SOLID);
		POSTTRACE();
		VectorCopy(tr.endpos, temporig);
		if (mod != MOD_SNIPER)
			spray_blood(targ, temporig, dir, damage, mod);
		else
			spray_sniper_blood(targ, temporig, dir);
	}

	if (mod == MOD_FALLING && !(targ->flags & FL_GODMODE) )
	{
		if (client && targ->health > 0)
		{
			gi.cprintf(targ, PRINT_HIGH, "Leg damage\n");
			ClientLegDamage(targ);
			//bleeding = 1; for testing
		}
	}


	// friendly fire avoidance
	// if enabled you can't hurt teammates (but you can hurt yourself)
	// knockback still occurs
	if (friendlyFire)
	{
		if (DMFLAGS(DF_NO_FRIENDLY_FIRE) && (!teamplay->value || team_round_going || !ff_afterround->value))
			damage = 0;
		else
			mod |= MOD_FRIENDLY_FIRE;
	}

	meansOfDeath = mod;
	locOfDeath = damage_type;	// location

	if (dflags & DAMAGE_BULLET)
		te_sparks = TE_BULLET_SPARKS;
	else
		te_sparks = TE_SPARKS;

  // bonus damage for suprising a monster
  //      if (!(dflags & DAMAGE_RADIUS) && (targ->svflags & SVF_MONSTER) && (attacker->client) && (!targ->enemy) && (targ->health > 0))
  //              damage *= 2;

	if (targ->flags & FL_NO_KNOCKBACK)
		knockback = 0;

	// figure momentum add
	if (knockback && !(dflags & DAMAGE_NO_KNOCKBACK))
	{
		switch (targ->movetype) {
		case MOVETYPE_NONE:
		case MOVETYPE_BOUNCE:
		case MOVETYPE_PUSH:
		case MOVETYPE_STOP:
			break;
		default:
			if( mod != MOD_FALLING )
			{
				float mass = max( targ->mass, 50 );
				vec3_t flydir = {0.f,0.f,0.f}, kvel = {0.f,0.f,0.f};
				float accel_scale = (client && (attacker == targ)) ? 1600.f : 500.f; // the rocket jump hack...

				VectorNormalize2( dir, flydir );
				flydir[2] += 0.4f;

				VectorScale( flydir, accel_scale * (float) knockback / mass, kvel );

				VectorAdd( targ->velocity, kvel, targ->velocity );

				// Raptor007: Don't consider knockback part of falling damage (instant kick death).
				if( client )
					VectorAdd( client->oldvelocity, kvel, client->oldvelocity );
			}
			break;
		}
	}

	take = damage;
	save = 0;

	// zucc don't need this stuff, but to remove it need to change how damagefeedback works with colors
	if (!(dflags & DAMAGE_NO_PROTECTION))
	{
		// check for godmode
		if ((targ->flags & FL_GODMODE))
		{
			take = 0;
			save = damage;
			SpawnDamage(te_sparks, fxpoint, normal, save);
		}
		// check for invincibility
		else if (client && client->invincible_framenum > level.framenum)
		{
			if (targ->pain_debounce_framenum < level.framenum)
			{
				gi.sound(targ, CHAN_ITEM, gi.soundindex("items/protect4.wav"), 1,
					ATTN_NORM, 0);
				targ->pain_debounce_framenum = level.framenum + 2 * HZ;
			}
			take = 0;
			save = damage;
		}
	}

	psave = 0; // CheckPowerArmor( targ, point, normal, take, dflags );
	take -= psave;

	asave = 0; // CheckArmor( targ, point, normal, take, te_sparks, dflags );
	take -= asave;

	//treat cheat/powerup savings the same as armor
	asave += save;

	if (ctf->value)
		CTFCheckHurtCarrier (targ, attacker);

	// do the damage
	if (take)
	{
		// zucc added check for stopAP, if it hit a vest we want sparks
		if (((targ->svflags & SVF_MONSTER) || client) && !do_sparks)
			SpawnDamage(TE_BLOOD, fxpoint, normal, take);
		else
			SpawnDamage(te_sparks, fxpoint, normal, take);

		// all things that have at least some instantaneous damage, i.e. bruising/falling
		if (instant_dam)
		{
			if (targ->health > 0)
				TrueDmg_Instant(targ, attacker, mod, min(take, targ->health));
			targ->health = targ->health - take;
		}

		if (targ->health <= 0)
		{
			if (client && attacker->client)
			{
				if (!friendlyFire && !in_warmup) {
					qboolean raw = targ != attacker;	// self damage never counts as damage dealt (true damage: TrueDmg_Credit)
					if (mod != MOD_TELEFRAG) {
						if (raw)
							attacker->client->resp.damage_dealt += damage;
						// Hit markers
						attacker->client->damage_dealt += damage;
					}
					if (raw && Stats_GunSlot(mod)) {
						attacker->client->resp.gunstats[Stats_GunSlot(mod)].damage += damage;
					}
				}

				if (targ != attacker && attacker->client && targ->health > 0 &&
					!(targ->svflags % SVF_DEADMONSTER) && !(targ->flags & FL_NO_DAMAGE_EFFECTS) &&
					mod != MOD_TARGET_LASER) {
						attacker->client->damage_dealt += take + psave + asave;
					}
			
				client->attacker = attacker;
				client->attacker_mod = mod;
				client->attacker_loc = damage_type;
			}

			if ((targ->svflags & SVF_MONSTER) || client)
				targ->flags |= FL_NO_KNOCKBACK;
			vec3_t non_const_origin; // Convert to non-const
			VectorCopy(vec3_origin, non_const_origin);
			if (client)
				antilag_unmove(targ);	// die (and drop items) where they really are
			Killed(targ, inflictor, attacker, take, non_const_origin);
			return;
		}
	}

	if (client)
	{
		if (!(targ->flags & FL_GODMODE) && take)
			targ->pain(targ, attacker, knockback, take);
	}
	else if (take)
	{
		if (targ->pain)
			targ->pain(targ, attacker, knockback, take);
	}

	// add to the damage inflicted on a player this frame
	// the total will be turned into screen blends and view angle kicks
	// at the end of the frame
	if (client)
	{
		client->damage_parmor += psave;
		client->damage_armor += asave;
		client->damage_blood += take;
		client->damage_knockback += knockback;
		//zucc handle adding bleeding here
		if (bleeding)
		{
			vec3_t fwd, right, up, offset;

			RoundDmg_AddPool(targ, attacker, damage * BLEED_TIME, mod);
			client->bleeding += damage * BLEED_TIME;			
			AngleVectors( targ->s.angles, fwd, right, up );
			VectorSubtract( point, targ->s.origin, offset );
			targ->client->bleedloc_offset[0] = DotProduct( offset, fwd );
			targ->client->bleedloc_offset[1] = DotProduct( offset, right );
			targ->client->bleedloc_offset[2] = DotProduct( offset, up );
			
			client->bleeddelay = level.framenum + 2 * HZ;  // 2 seconds
		}
		if (attacker->client)
		{
			if (!friendlyFire && !in_warmup) {
				qboolean raw = targ != attacker;	// self damage never counts as damage dealt (true damage: TrueDmg_Credit)
				if (mod != MOD_TELEFRAG) {
					if (raw)
						attacker->client->resp.damage_dealt += damage;
					// Hit markers
					attacker->client->damage_dealt += damage;
				}
				// Weapon damage: guns, grenade (incl. held), punch, kick, grenade bonk
				if (raw && Stats_GunSlot(mod)) {
					attacker->client->resp.gunstats[Stats_GunSlot(mod)].damage += damage;
				}
			}

			client->attacker = attacker;
			client->attacker_mod = mod;
			client->attacker_loc = damage_type;
			client->push_timeout = 50;
		}
		VectorCopy(fxpoint, client->damage_from);
	}
}


/*
  ============
  T_RadiusDamage
  ============
*/
// Returns the number of other living players actually hurt (for grenade hit stats).
// Teammates only get hurt, and so only count, when friendly fire is on.
int T_RadiusDamage (edict_t * inflictor, edict_t * attacker, float damage,
		edict_t * ignore, float radius, int mod)
{
	float points;
	edict_t *ent = NULL;
	vec3_t v;
	vec3_t dir;
	int hurt = 0;

	while ((ent = findradius (ent, inflictor->s.origin, radius)) != NULL)
	{
		if (ent == ignore)
			continue;
		if (!ent->takedamage)
			continue;

		VectorAdd (ent->mins, ent->maxs, v);
		VectorMA (ent->s.origin, 0.5, v, v);
		VectorSubtract (inflictor->s.origin, v, v);
		points = damage - 0.5 * VectorLength (v);
		//zucc reduce damage for crouching, max is 32 when standing
		if (ent->maxs[2] < 20)
		{
			points = points * 0.5;	// hefty reduction in damage
		}
		//if (ent == attacker)
		//points = points * 0.5; 
		if (points > 0)
		{
#ifdef _DEBUG
			if (0 == Q_stricmp (ent->classname, "func_explosive"))
			{
				CGF_SFX_ShootBreakableGlass (ent, inflictor, 0, mod);
			}
			else
#endif
			if (CanDamage (ent, inflictor))
			{
				qboolean other = ent->client && attacker && attacker->client && ent != attacker
					&& IS_ALIVE(ent);
				int health = ent->health, bleeding = other ? ent->client->bleeding : 0;

				VectorSubtract (ent->s.origin, inflictor->s.origin, dir);
				// zucc scaled up knockback(kick) of grenades
				T_Damage (ent, inflictor, attacker, dir, ent->s.origin,
				vec3_origin, (int) (points * .75),
				(int) (points * .75), DAMAGE_RADIUS, mod);

				if (other && (ent->health != health || ent->client->bleeding != bleeding))
					hurt++;
			}
		}
	}
	return hurt;
}
