//-----------------------------------------------------------------------------
//
//
// $Id: g_main.c,v 1.73 2004/04/08 23:19:51 slicerdw Exp $
//
//-----------------------------------------------------------------------------
// $Log: g_main.c,v $
// Revision 1.73  2004/04/08 23:19:51  slicerdw
// Optimized some code, added a couple of features and fixed minor bugs
//
// Revision 1.72  2004/01/18 11:25:31  igor_rock
// added flashgrenades
//
// Revision 1.71  2003/06/16 18:16:06  igor
// added IRC_poll to enable IRC mode (i had overseen it the first time)
//
// Revision 1.70  2003/06/15 21:43:53  igor
// added IRC client
//
// Revision 1.69  2003/06/15 15:34:32  igor
// - removed the zcam code from this branch (see other branch)
// - added fixes from 2.72 (source only) version
// - resetted version number to 2.72
// - This version should be exactly like the release 2.72 - just with a few
//   more fixes (which whoever did the source only variant didn't get because
//   he didn't use the CVS as he should. Shame on him.
//
// Revision 1.68  2002/09/04 11:23:10  ra
// Added zcam to TNG and bumped version to 3.0
//
// Revision 1.67  2002/08/12 09:36:34  freud
// Fixed the maxclients = 20 bug. G_RunEntity was not run if maxclients
// 20, very weird code.. :)
//
// Revision 1.66  2002/03/30 17:20:59  ra
// New cvar use_buggy_bandolier to control behavior of dropping bando and grenades
//
// Revision 1.65  2002/03/28 12:10:11  freud
// Removed unused variables (compiler warnings).
// Added cvar mm_allowlock.
//
// Revision 1.64  2002/03/28 11:46:03  freud
// stat_mode 2 and timelimit 0 did not show stats at end of round.
// Added lock/unlock.
// A fix for use_oldspawns 1, crash bug.
//
// Revision 1.63  2002/03/27 15:16:56  freud
// Original 1.52 spawn code implemented for use_newspawns 0.
// Teamplay, when dropping bandolier, your drop the grenades.
// Teamplay, cannot pick up grenades unless wearing bandolier.
//
// Revision 1.62  2002/03/25 23:35:19  freud
// Ghost code, use_ghosts and more stuff..
//
// Revision 1.61  2002/03/25 18:32:11  freud
// I'm being too productive.. New ghost command needs testing.
//
// Revision 1.60  2002/03/25 15:16:24  freud
// use_newspawns had a typo in g_main.c fixed.
//
// Revision 1.58  2002/02/19 09:32:47  freud
// Removed PING PONGs from CVS, not fit for release.
//
// Revision 1.57  2002/02/18 23:17:55  freud
// Polling tweaks for PINGs
//
// Revision 1.56  2002/02/18 20:33:48  freud
// PING PONG Change polling times
//
// Revision 1.55  2002/02/18 20:21:36  freud
// Added PING PONG mechanism for timely disconnection of clients. This is
// based on a similar scheme as the scheme used by IRC. The client has
// cvar ping_timeout seconds to reply or will be disconnected.
//
// Revision 1.54  2002/02/18 19:44:45  freud
// Fixed the teamskin/teamname bug after softmap/map_restart
//
// Revision 1.53  2002/02/17 20:10:09  freud
// Better naming of auto_items is auto_equip, requested by Deathwatch.
//
// Revision 1.52  2002/02/17 20:01:32  freud
// Fixed stat_mode overflows, finally.
// Added 2 new cvars:
// 	auto_join (0|1), enables auto joining teams from previous map.
// 	auto_items (0|1), enables weapon and items caching between maps.
//
// Revision 1.51  2002/02/17 19:04:14  freud
// Possible bugfix for overflowing clients with stat_mode set.
//
// Revision 1.50  2002/02/03 01:07:28  freud
// more fixes with stats
//
// Revision 1.49  2002/02/01 15:02:43  freud
// More stat_mode fixes, stat_mode 1 would overflow clients at EndDMLevel.
//
// Revision 1.48  2002/02/01 12:54:08  ra
// messin with stat_mode
//
// Revision 1.47  2002/01/24 11:29:34  ra
// Cleanup's in stats code
//
// Revision 1.46  2002/01/24 02:24:56  deathwatch
// Major update to Stats code (thanks to Freud)
// new cvars:
// stats_afterround - will display the stats after a round ends or map ends
// stats_endmap - if on (1) will display the stats scoreboard when the map ends
//
// Revision 1.45  2002/01/23 01:29:07  deathwatch
// rrot should be a lot more random now (hope it works under linux as well)
//
// Revision 1.44  2002/01/22 16:55:49  deathwatch
// fixed a bug with rrot which would make it override sv softmap (moved the dosoft check up in g_main.c
// fixed a bug with rrot which would let it go to the same map (added an if near the end of the rrot statement in the EndDMLevel function)
//
// Revision 1.43  2001/12/24 18:06:05  slicerdw
// changed dynamic check for darkmatch only
//
// Revision 1.41  2001/12/09 14:02:11  slicerdw
// Added gl_clear check -> video_check_glclear cvar
//
// Revision 1.40  2001/11/29 17:58:31  igor_rock
// TNG IRC Bot - First Version
//
// Revision 1.39  2001/11/25 19:09:25  slicerdw
// Fixed Matchtime
//
// Revision 1.38  2001/11/10 14:00:14  deathwatch
// Fixed resetting of teamXscores
//
// Revision 1.37  2001/11/09 23:58:12  deathwatch
// Fiixed the %me command to display '[DEAD]' properly
// Added the resetting of the teamXscore cvars at the exitlevel function where the team scores are reset as well. (not sure if that is correct)
//
// Revision 1.36  2001/11/08 10:05:09  igor_rock
// day/night changing smoothened
// changed default for day_cycle to 10 (because of more steps)
//
// Revision 1.35  2001/11/04 15:15:19  ra
// New server commands: "sv softmap" and "sv map_restart".  sv softmap
// takes one map as argument and starts is softly without restarting
// the server.   map_restart softly restarts the current map.
//
// Revision 1.34  2001/11/02 16:07:47  ra
// Changed teamplay spawn code so that teams dont spawn in the same place
// often in a row
//
// Revision 1.33  2001/09/30 03:09:34  ra
// Removed new stats at end of rounds and created a new command to
// do the same functionality.   Command is called "time"
//
// Revision 1.32  2001/09/29 19:54:04  ra
// Made a CVAR to turn off extratimingstats
//
// Revision 1.31  2001/09/28 13:48:34  ra
// I ran indent over the sources. All .c and .h files reindented.
//
// Revision 1.30  2001/09/28 13:44:23  slicerdw
// Several Changes / improvements
//
// Revision 1.29  2001/09/02 20:33:34  deathwatch
// Added use_classic and fixed an issue with ff_afterround, also updated version
// nr and cleaned up some commands.
//
// Updated the VC Project to output the release build correctly.
//
// Revision 1.28  2001/08/18 15:22:28  deathwatch
// fixed the if in CycleLights to prevent the lights from cycling in other modes
//
// Revision 1.27  2001/08/18 01:28:06  deathwatch
// Fixed some stats stuff, added darkmatch + day_cycle, cleaned up several files, restructured ClientCommand
//
// Revision 1.26  2001/08/15 14:50:48  slicerdw
// Added Flood protections to Radio & Voice, Fixed the sniper bug AGAIN
//
// Revision 1.25  2001/08/08 12:42:22  slicerdw
// Ctf Should finnaly be fixed now, lets hope so
//
// Revision 1.24  2001/08/06 14:38:45  ra
// Adding UVtime for ctf
//
// Revision 1.23  2001/08/06 03:00:49  ra
// Added FF after rounds. Please someone look at the EVIL if statments for me :)
//
// Revision 1.22  2001/07/25 23:02:02  slicerdw
// Fixed the source, added the weapons and items capping to choose command
//
// Revision 1.21  2001/07/20 11:56:04  slicerdw
// Added a check for the players spawning during countdown on ctf ( lets hope it works )
//
// Revision 1.19  2001/06/26 21:19:31  ra
// Adding timestamps to gameendings.
//
// Revision 1.18  2001/06/25 11:44:47  slicerdw
// New Video Check System - video_check and video_check_lockpvs no longer latched
//
// Revision 1.17  2001/06/23 14:09:17  slicerdw
// Small fix on the Time Reporting on matchmode
//
// Revision 1.16  2001/06/22 16:34:05  slicerdw
// Finished Matchmode Basics, now with admins, Say command tweaked...
//
// Revision 1.15  2001/06/21 00:05:30  slicerdw
// New Video Check System done -  might need some revision but works..
//
// Revision 1.12  2001/06/20 07:21:21  igor_rock
// added use_warnings to enable/disable time/frags left msgs
// added use_rewards to enable/disable eimpressive, excellent and accuracy msgs
// change the configfile prefix for modes to "mode_" instead "../mode-" because
// they don't have to be in the q2 dir for doewnload protection (action dir is sufficient)
// and the "-" is bad in filenames because of linux command line parameters start with "-"
//
// Revision 1.11  2001/06/18 12:36:40  igor_rock
// added new irvision mode (with reddish screen and alpha blend) and corresponding
// new cvar "new_irvision" to enable the new mode
//
// Revision 1.10  2001/06/13 08:39:13  igor_rock
// changed "cvote" to "use_cvote" (like the other votecvars)
//
// Revision 1.9  2001/06/01 19:18:42  slicerdw
// Added Matchmode Code
//
// Revision 1.8  2001/05/31 16:58:14  igor_rock
// conflicts resolved
//
// Revision 1.7.2.3  2001/05/25 18:59:52  igor_rock
// Added CTF Mode completly :)
// Support for .flg files is still missing, but with "real" CTF maps like
// tq2gtd1 the ctf works fine.
// (I hope that all other modes still work, just tested DM and teamplay)
//
// Revision 1.7.2.2  2001/05/20 18:54:19  igor_rock
// added original ctf code snippets from zoid. lib compilesand runs but
// doesn't function the right way.
// Jsut committing these to have a base to return to if something wents
// awfully wrong.
//
// Revision 1.7.2.1  2001/05/20 15:17:31  igor_rock
// removed the old ctf code completly
//
// Revision 1.7  2001/05/14 21:10:16  igor_rock
// added wp_flags support (and itm_flags skeleton - doesn't disturb in the moment)
//
// Revision 1.6  2001/05/13 01:23:01  deathwatch
// Added Single Barreled Handcannon mode, made the menus and scoreboards
// look nicer and made the voice command a bit less loud.
//
// Revision 1.5  2001/05/12 21:19:51  ra
//
//
// Added punishkills.
//
// Revision 1.4  2001/05/12 20:58:22  ra
//
//
// Adding public mapvoting and kickvoting. Its controlable via cvar's mv_public
// and vk_public (both default off)
//
// Revision 1.3  2001/05/07 21:18:35  slicerdw
// Added Video Checking System
//
// Revision 1.2  2001/05/07 08:32:17  mort
// Basic CTF code
// No spawns etc
// Just the cvars and flag entity
//
// Revision 1.1.1.1  2001/05/06 17:31:37  igor_rock
// This is the PG Bund Edition V1.25 with all stuff laying around here...
//
//-----------------------------------------------------------------------------

#include <time.h>
#include "g_local.h"
#include "a_game.h"

// Demo recording state
extern qboolean is_demo_recording;

game_locals_t game;
level_locals_t level;
game_import_t gi;
game_export_t globals;
const game_import_ex_t *gix;
spawn_temp_t st;

int sm_meat_index;
int meansOfDeath;
int locOfDeath;
int stopAP;

edict_t *g_edicts;

//FIREBLADE
/* LRCON cvars */
cvar_t *lrcon_config;
cvar_t *lrcon_claimer_name;
cvar_t *lrcon_claimer_ip;

cvar_t *hostname;
cvar_t *teamplay;
cvar_t *radiolog;
cvar_t *motd_time;
cvar_t *actionmaps;
cvar_t *roundtimelimit;
cvar_t *maxteamkills;
cvar_t *twbanrounds;
cvar_t *tkbanrounds;
cvar_t *limchasecam;
cvar_t *roundlimit;
cvar_t *skipmotd;
cvar_t *nohud;
cvar_t *hud_team_icon;
cvar_t *hud_items_cycle;
cvar_t *noscore;
cvar_t *hud_noscore;
cvar_t *use_newscore;
cvar_t *scoreboard;
cvar_t *actionversion;
cvar_t *net_port;
cvar_t *needpass;
cvar_t *use_voice;
cvar_t *ppl_idletime;
cvar_t *use_buggy_bandolier;
cvar_t *use_tourney;
cvar_t *use_3teams;
cvar_t *use_randoms; // Random weapons and items mode
cvar_t *use_kickvote;
cvar_t *mv_public;		// AQ:TNG - JBravo adding public voting
cvar_t *vk_public;		// AQ:TNG - JBravo adding public voting
cvar_t *punishkills;		// AQ:TNG - JBravo adding punishkills
cvar_t *mapvote_waittime;
cvar_t *ff_afterround;
cvar_t *uvtime;			// CTF Invunerability Time
cvar_t *sv_gib;
cvar_t *sv_crlf;		// Allow Control Char
cvar_t *vrot;			// Vote Rotation
cvar_t *rrot;			// Random Rotation
cvar_t *empty_rotate;   // Minutes of empty server to automatically rotate map.
cvar_t *empty_exec;     // Config to exec when empty rotation occurs.
cvar_t *strtwpn;		// Start DM Weapon
cvar_t *llsound;
cvar_t *loud_guns;
cvar_t *sync_guns;
cvar_t *silentwalk;
cvar_t *slopefix;
cvar_t *use_cvote;
cvar_t *new_irvision;
cvar_t *use_rewards;
cvar_t *use_warnings;
cvar_t *use_mapvote;
cvar_t *use_scramblevote;
cvar_t *deathmatch;
cvar_t *coop;
cvar_t *dmflags;
cvar_t *fraglimit;
cvar_t *timelimit;
cvar_t *maptime;
cvar_t *capturelimit;
cvar_t *password;
cvar_t *maxclients;
cvar_t *maxentities;
cvar_t *g_select_empty;
cvar_t *g_protocol_extensions;
cvar_t *dedicated;
cvar_t *steamid;
cvar_t *filterban;
cvar_t *silenceban; //rekkie -- silence ban
cvar_t *sv_maxvelocity;
cvar_t *sv_gravity;
cvar_t *sv_rollspeed;
cvar_t *sv_rollangle;
cvar_t *gun_x;
cvar_t *gun_y;
cvar_t *gun_z;
cvar_t *run_pitch;
cvar_t *run_roll;
cvar_t *bob_up;
cvar_t *bob_pitch;
cvar_t *bob_roll;
cvar_t *sv_cheats;
cvar_t *flood_threshold;
cvar_t *unique_weapons;
cvar_t *unique_items;
cvar_t *ir;
cvar_t *knifelimit;
cvar_t *tgren;
//SLIC2
/*cvar_t *flashgren;
cvar_t *flashradius;
cvar_t *flashtime;*/
//SLIC2
cvar_t *allweapon;
cvar_t *allitem;
cvar_t *allow_hoarding;
cvar_t *sv_shelloff;
cvar_t *shelllimit;
cvar_t *shelllife;
cvar_t *bholelimit;
cvar_t *splatlimit;
cvar_t *bholelife;
cvar_t *splatlife;
cvar_t *check_time;		// Time to wait before checks start ?
cvar_t *video_check;
cvar_t *video_checktime;
cvar_t *video_max_3dfx;
cvar_t *video_max_3dfxam;
cvar_t *video_max_opengl;
cvar_t *video_force_restart;
cvar_t *video_check_lockpvs;
cvar_t *video_check_glclear;
cvar_t *hc_single;
cvar_t *hc_boost; //rekkie -- allow HC to 'boost' the player
cvar_t *hc_boost_percent; //rekkie -- allow HC to 'boost' the player
cvar_t *hc_silencer;
cvar_t *wp_flags;		// Weapon Banning
cvar_t *itm_flags;		// Item Banning
cvar_t *matchmode;
cvar_t *darkmatch;		// Darkmatch
cvar_t *day_cycle;		// If darkmatch is on, this value is the nr of seconds between each interval (day, dusk, night, dawn)
cvar_t *use_flashlight;         // Allow flashlight when not darkmatch?
cvar_t *hearall;		// used for matchmode
cvar_t *deadtalk;
cvar_t *force_skin;

cvar_t *mm_forceteamtalk;
cvar_t *mm_adminpwd;
cvar_t *mm_allowlock;
cvar_t *mm_pausecount;
cvar_t *mm_pausetime;
cvar_t *mm_timeoutcount;
cvar_t *mm_timeouttime;
cvar_t *use_forfeit;
cvar_t *forfeit_abandon_time;

cvar_t *teamdm;
cvar_t *teamdm_respawn;
cvar_t *respawn_effect;

cvar_t *dm_shield;

cvar_t *tourney_lca;	// Enables lights camera action for tourney mode

cvar_t *item_respawnmode;

cvar_t *use_mvd2;	// JBravo: activate mvd2 recording on servers running q2pro

cvar_t *item_respawn;
cvar_t *weapon_respawn;
cvar_t *ammo_respawn;

cvar_t *wave_time;

/*cvar_t *team1score;
cvar_t *team2score;
cvar_t *team3score;*/
cvar_t *stats_endmap; // If on (1) show the fpm/etc stats when the map ends
cvar_t *stats_afterround;     // Collect TNG stats between rounds

cvar_t *auto_join;
cvar_t *auto_equip;
cvar_t *auto_menu;

cvar_t *dm_choose;

//TNG:Freud - new spawning system
cvar_t *use_oldspawns;
//TNG:Freud - ghosts
cvar_t *use_ghosts;

cvar_t *use_punch;

cvar_t *radio_max;		// max nr Radio and Voice requests
cvar_t *radio_time;		// max nr of time for the radio_max
cvar_t *radio_ban;		// silence for xx nr of secs
cvar_t *radio_repeat;		// same as radio_max, only for repeats
//SLIC2
cvar_t *radio_repeat_time;

cvar_t *use_classic;		// Used to reset spread/gren strength to 1.52
cvar_t *use_gren_bonk;

cvar_t *warmup;
cvar_t *warmup_bots;
cvar_t *round_begin;
cvar_t *spectator_hud;

cvar_t *medkit_drop;
cvar_t *medkit_time;
cvar_t *medkit_instant;
cvar_t *medkit_max;
cvar_t *medkit_value;

#ifndef NO_BOTS
cvar_t *ltk_jumpy;
cvar_t *ltk_skill;
cvar_t *ltk_showpath;
cvar_t *ltk_chat;
cvar_t *ltk_routing;
cvar_t *ltk_botfile;
cvar_t *ltk_loadbots;
//rekkie -- DEV_1 -- s
cvar_t* bot_enable;		// Enable/Disable bots
cvar_t* bot_showpath;
cvar_t* bot_skill;		// Skill setting for bots, range 0-10. 0 = easy, 10 = aimbot!
cvar_t* bot_skill_threshold; // Dynamic skill adjustment kicks in if a threshold has been hit
cvar_t* bot_remember;	// How long (in seconds) the bot remembers an enemy after visibility has been lost
cvar_t* bot_reaction;	// How long (in seconds) until the bot reacts to an enemy in sight
cvar_t* bot_maxteam;	// Max bots allowed in autoteam, default 10 (10 max bots per team)
cvar_t* bot_playercount;  // Preferred number of total clients (bots + humans) on the server
cvar_t* bot_rush;		// Bots rush players by going directly for them
cvar_t* bot_randvoice;	// Bots use random user voice wavs - percentage [min: 0 max: 100]
cvar_t* bot_randskill;	// When random bot join a game, they pick a random skill [min: 1, max: 10]. Using 0 will turn this off.
cvar_t* bot_randname;	// Allow bots to pick a random name
cvar_t* bot_chat; 		// Enable generic bot chat
cvar_t* bot_personality;   // Enable bot personality functionality [0 disable, 1 enable, 2 mixed with random bots]
cvar_t* bot_ragequit;	// Enable bot rage quitting (requires bot_personality to be enabled as well)
cvar_t* bot_countashuman;	// Allows bots to play teamplay games without humans (see a_vote.c _numclients() ) also enforces timelimit on DM games
cvar_t* bot_debug;		// Enable bot debug mode
cvar_t* bot_count_min;	// Minimum number of bots to keep on the server (will range between this and bot_count_max)
cvar_t* bot_count_max;	// Maximum number of bots to keep on the server (will range between this and bot_count_min)
cvar_t* bot_rotate;		// Disable/enable rotating bots on the server
cvar_t* bot_reportasclient; // Report bots as clients to the server browser
cvar_t* bot_reportpings; // Report bots simulated pings
cvar_t* bot_navautogen;	// Enable/Disable automatic generation of navigation files
//cvar_t* bot_randteamskin; // Bots can randomize team skins each map


cvar_t* gl_shaders;  // Temporarily adding gl_shaders so we can disable it for navmesh generation

//rekkie -- DEV_1 -- e
#endif

cvar_t *jump;			// jumping mod

// BEGIN AQ2 ETE
cvar_t *esp;
cvar_t *esp_atl;
cvar_t *esp_punish;
cvar_t *esp_etv_halftime;
cvar_t *esp_showleader;
cvar_t *esp_showtarget;
cvar_t *esp_leaderequip;
cvar_t *esp_leaderenhance;
cvar_t *esp_enhancedslippers;
cvar_t *esp_matchmode;
cvar_t *esp_respawn_uvtime;
cvar_t *esp_debug;
// END AQ2 ETE

// 2022

cvar_t *sv_limp_highping;
cvar_t *server_id;
cvar_t *stat_logs;
cvar_t *mapvote_next_limit;
cvar_t *stat_apikey;
cvar_t *stat_url;
cvar_t *gm;
cvar_t *gmf;
cvar_t *sv_idleremove;
cvar_t *g_spawn_items;

// 2023
cvar_t *use_killcounts;  // Display kill counts in console to clients on frag
cvar_t *zoom_comp; // Compensates zoom-in frames with ping (high ping = fewer frames)
cvar_t *item_kit_mode;  // Toggles item kit mode
cvar_t *gun_dualmk23_enhance; // Enables laser sight for dual mk23 pistols
cvar_t *printrules;  // Centerprint game rules when the countdown begins
cvar_t *timedmsgs; // Toggles timed messages
cvar_t *mm_captain_teamname; // Toggles if we want to use the captain's name for the team in matchmode
cvar_t *sv_killgib; // Gibs on 'kill' command

// 2024
cvar_t *warmup_unready; // Toggles warmup if captains unready
// cURL integration / tng_net.c
cvar_t *sv_curl_enable;					// Enable cURL integration
cvar_t *sv_discord_announce_enable;		// Enable Discord announcements
cvar_t *sv_curl_stat_enable;			// Enable cURL stat logging
cvar_t *sv_aws_access_key;				// AWS Access Key (stat logs)
cvar_t *sv_aws_secret_key;				// AWS Secret Key (stat logs)
cvar_t *sv_curl_discord_info_url;		// Discord webhook (#info-feed channel)
cvar_t *sv_curl_discord_pickup_url;		// Discord webhook (#pickup channel)
cvar_t *server_ip;						// Server IP
cvar_t *server_port;					// Server port
cvar_t *sv_last_announce_interval;		// Interval between announcements
cvar_t *sv_last_announce_time;			// Last announcement time
cvar_t *server_announce_url;			// Server announce URL
cvar_t *msgflags;						// Message flags (like dmflags) see Discord_Notifications enum for more info
cvar_t *use_pickup;						// Enable pickup notifications from the server
// end cURL integration cvars

cvar_t *training; // Sets training mode vars
cvar_t *g_highscores_dir; // Sets the highscores directory
cvar_t *g_highscores_countbots; // Toggles if we save highscores achieved by bots
cvar_t *lca_grenade; // Allows grenade pin pulling during LCA
cvar_t *breakableglass; // Moved from cgf_sfx_glass, enables breakable glass (0,1,2)
cvar_t *glassfragmentlimit; // Moved from cgf_sfx_glass, sets glass fragment limit
cvar_t *knife_catch; // Enables knife catching
cvar_t *grenade_drop; // Allows grenades to be dropped on death

// 2025
cvar_t *ctf_rewards; // Enables CTF awards
cvar_t *bots; 		// If bots are enabled and in the server

// 2026
cvar_t *use_buggy_ent_hitbox;  // Enables classic dead entity hitbox
cvar_t *mm_carryover; // Carry over team scores across maps in matchmode

#ifdef AQTION_EXTENSION
cvar_t *use_newirvision;
cvar_t *use_indicators;
cvar_t *use_xerp;
cvar_t *force_cl_xerp;
#endif

// Discord SDK integration with Q2Pro
cvar_t *cl_discord;
cvar_t *cl_discord_id;
cvar_t *cl_discord_discriminator;
cvar_t *cl_discord_username;
cvar_t *cl_discord_avatar;

void SpawnEntities (const char *mapname, const char *entities, const char *spawnpoint);
void ClientThink (edict_t * ent, usercmd_t * cmd);
qboolean ClientConnect (edict_t * ent, char *userinfo);
void ClientUserinfoChanged (edict_t * ent, char *userinfo);
void ClientDisconnect (edict_t * ent);
void ClientBegin (edict_t * ent);
void ClientCommand (edict_t * ent);
void CheckNeedPass (void);
void RunEntity (edict_t * ent);
void WriteGame (const char *filename, qboolean autosave);
void ReadGame (const char *filename);
void WriteLevel (const char *filename);
void ReadLevel (const char *filename);
void InitGame (void);
void G_RunFrame (void);

qboolean CheckTimelimit(void);
int dosoft;
int softquit = 0;


gghost_t ghost_players[MAX_GHOSTS];
int num_ghost_players;


//===================================================================


void ShutdownGame (void)
{
	gi.dprintf ("==== ShutdownGame ====\n");
	IRC_printf (IRC_T_SERVER, "==== ShutdownGame ====");
	IRC_exit ();
#ifndef NO_BOTS
	ACECM_Store();
	BOTLIB_FreeNodes(); //rekkie -- DEV_1 -- Hard map change. Free any existing node memory used
	BOTLIB_FreeAreaNodes(); //rekkie -- DEV_1 -- Soft map change. Free all area node memory used
	DC_Free_Spawnpoints();  //rekkie -- DEV_1 -- Hard map change. Free any existing spawnpoint memory used
	BOTLIB_SaveBotsFromPreviousMap(); //rekkie -- Hard map change.
#endif
	//PG BUND
	vExitGame ();
	gi.FreeTags (TAG_LEVEL);
	gi.FreeTags (TAG_GAME);

	gi.cvar_forceset("g_features", "0");
}


/*
  =================
  GetGameAPI
  
  Returns a pointer to the structure with all entry points
  and global variables
  =================
*/
q_exported game_export_t *GetGameAPI(game_import_t *import)
{
	gi = *import;
#ifndef NO_BOTS
	/* proxy ent printf calls trough the bot safe functions */
	real_cprintf = gi.cprintf;
	real_centerprintf = gi.centerprintf;
	gi.cprintf = safe_cprintf;
	gi.centerprintf = safe_centerprintf;
#endif
	globals.apiversion = GAME_API_VERSION;
	globals.Init = InitGame;
	globals.Shutdown = ShutdownGame;
	globals.SpawnEntities = SpawnEntities;

	globals.WriteGame = WriteGame;
	globals.ReadGame = ReadGame;
	globals.WriteLevel = WriteLevel;
	globals.ReadLevel = ReadLevel;

	globals.ClientThink = ClientThink;
	globals.ClientConnect = ClientConnect;
	globals.ClientUserinfoChanged = ClientUserinfoChanged;
	globals.ClientDisconnect = ClientDisconnect;
	globals.ClientBegin = ClientBegin;
	globals.ClientCommand = ClientCommand;

	globals.RunFrame = G_RunFrame;

	globals.ServerCommand = ServerCommand;

	globals.edict_size = sizeof (edict_t);

	return &globals;
}

const game_export_ex_t gex = {
    .apiversion = GAME_API_VERSION_EX,
    .structsize = sizeof(game_export_ex_t),

	// // Functionality examples?
	// // https://github.com/skullernet/q2pro/issues/294#issuecomment-1476818818
    .GetExtension = G_FetchGameExtension,

};

q_exported const game_export_ex_t *GetGameAPIEx(game_import_ex_t *importx)
{
    gix = importx;   // assign pointer, don't copy!
	
	//gex.GetExtension = G_FetchGameExtension;
	G_InitExtEntrypoints();
	engine_Client_GetProtocol = gix->GetExtension("Client_GetProtocol");
	engine_Client_GetVersion = gix->GetExtension("Client_GetVersion");

	engine_Ghud_ClearForClient = gix->GetExtension("Ghud_ClearForClient");
	engine_Ghud_NewElement = gix->GetExtension("Ghud_NewElement");
	engine_Ghud_RemoveElement = gix->GetExtension("Ghud_RemoveElement");
	engine_Ghud_SetFlags = gix->GetExtension("Ghud_SetFlags");
	engine_Ghud_SetInt = gix->GetExtension("Ghud_SetInt");
	engine_Ghud_SetText = gix->GetExtension("Ghud_SetText");
	engine_Ghud_SetPosition = gix->GetExtension("Ghud_SetPosition");
	engine_Ghud_SetAnchor = gix->GetExtension("Ghud_SetAnchor");
	engine_Ghud_SetColor = gix->GetExtension("Ghud_SetColor");
	engine_Ghud_SetSize = gix->GetExtension("Ghud_SetSize");

	engine_CvarSync_Set = gix->GetExtension("CvarSync_Set");

	SV_BSP = gix->GetExtension("Bsp");
	CS_NAV = gix->GetExtension("Nav");
	CS_DebugDraw = gix->GetExtension("DebugDraw");
	SV_BotConnect = gix->GetExtension("SV_BotConnect");
	SV_BotDisconnect = gix->GetExtension("SV_BotDisconnect");
	SV_BotUpdateInfo = gix->GetExtension("SV_BotUpdateInfo");
	SV_BotClearClients = gix->GetExtension("SV_BotClearClients");

    return &gex;
}

#ifndef GAME_HARD_LINKED
// this is only here so the functions in q_shared.c can link
void Com_LPrintf(print_type_t type, const char *fmt, ...)
{
    va_list     argptr;
    char        text[MAX_STRING_CHARS];

    if (type == PRINT_DEVELOPER) {
        return;
    }

    va_start(argptr, fmt);
    Q_vsnprintf(text, sizeof(text), fmt, argptr);
    va_end(argptr);

    gi.dprintf("%s", text);
}

void Com_Error(error_type_t type, const char *fmt, ...)
{
    va_list     argptr;
    char        text[MAX_STRING_CHARS];

    va_start(argptr, fmt);
    Q_vsnprintf(text, sizeof(text), fmt, argptr);
    va_end(argptr);

    gi.error("%s", text);
}

// // this is only here so the functions in q_shared.c and q_shwin.c can link
// void Sys_Error (const char *error, ...)
// {
//   va_list argptr;
//   char text[1024];

//   va_start (argptr, error);
//   vsnprintf (text, sizeof(text),error, argptr);
//   va_end (argptr);

//   gi.error("%s", text);
// }

// void Com_Printf (const char *msg, ...)
// {
//   va_list argptr;
//   char text[1024];

//   va_start (argptr, msg);
//   vsnprintf (text, sizeof(text), msg, argptr);
//   va_end (argptr);

//   gi.dprintf("%s", text);
// }

#endif


//======================================================================


/*
  =================
  ClientEndServerFrames
  =================
*/
void ClientEndServerFrames (void)
{
	int i, updateLayout = 0, spectators = 0;
	edict_t *ent;

	// Stagger intermission scoreboard sends across frames
	if (level.intermission_framenum) {
		for (i = 0, ent = g_edicts + 1; i < game.maxclients; i++, ent++) {
			if (!ent->inuse || !ent->client)
				continue;

			ClientEndServerFrame(ent);

			if (ent->client->needs_intermission_scoreboard) {
				int frames_since = level.realFramenum - level.intermission_framenum;
				int my_slot = i % 4;
				if (frames_since >= my_slot) {
					DeathmatchScoreboardMessage(ent, NULL);
#ifndef NO_BOTS
					if (!ent->is_bot)
#endif
					gi.unicast(ent, true);
					ent->client->needs_intermission_scoreboard = false;
				}
			}
		}
		return;
	}

	// teams_changed forces immediate update for all clients
	if( teams_changed && FRAMESYNC )
	{
		updateLayout = 1;
		teams_changed = false;
		UpdateJoinMenu();
	}

	// calc the player views now that all pushing
	// and damage has been added
	for (i = 0, ent = g_edicts + 1; i < game.maxclients; i++, ent++)
	{
		if (!ent->inuse || !ent->client)
			continue;

		ClientEndServerFrame(ent);

		// Stagger periodic layout updates: each client on a different frame
		// within the cycle, unless forced by teams_changed.
		// Cycle = max(3*HZ, maxclients) so every client gets a unique slot.
		// When maxclients <= 3*HZ (typical), cycle stays 3s and the refresh
		// rate is unchanged. When maxclients > 3*HZ (e.g., 64-player server
		// at HZ=10 gives 3*HZ=30), the cycle expands to maxclients frames
		// so refresh slows slightly but no two clients collide into the
		// same frame slot (which previously left some slots empty and
		// others double-loaded).
		int stagger_cycle = (game.maxclients > 3 * HZ) ? game.maxclients : 3 * HZ;
		int clientUpdate = updateLayout ||
			((level.realFramenum % stagger_cycle) == (i % stagger_cycle));

		if (clientUpdate && ent->client->layout) {
			if (ent->client->layout == LAYOUT_MENU)
				PMenu_Update(ent);
			else
				DeathmatchScoreboardMessage(ent, ent->enemy);

#ifndef NO_BOTS
			if( ! ent->is_bot )
#endif
			gi.unicast(ent, false);
		}
		if (teamplay->value && !ent->client->resp.team)
			spectators++;
	}

	int updateSpectators = updateLayout || !(level.realFramenum % (3 * HZ));
	if (updateSpectators && spectators && spectator_hud->value >= 0) {
		G_UpdateSpectatorStatusbar();
		if (level.spec_statusbar_lastupdate >= level.realFramenum - 3 * HZ)
		{
			for (i = 0, ent = g_edicts + 1; i < game.maxclients; i++, ent++)
			{
				if (!ent->inuse || !ent->client)
					continue;

				if (spectator_hud->value == 0 && !(ent->client->pers.spec_flags & SPECFL_SPECHUD))
					continue;

				if (!ent->client->resp.team)
					G_UpdatePlayerStatusbar(ent, 0);
			}
		}
	}

	for (i = 0, ent = g_edicts + 1; i < game.maxclients; i++, ent++)
	{
		if (!ent->inuse || !ent->client)
			continue;

		if (ent->client->chase_target)
			UpdateChaseCam(ent);
	}

	if (timedmsgs->value)
		FireTimedMessages();

	// Botlib chat
	UpdateBotChat();
}

/*
  =================
  EndDMLevel
  
  The timelimit or fraglimit has been exceeded
  -----------------
  =================
*/
void EndDMLevel (void)
{
	edict_t *ent = NULL; // TNG Stats was: edict_t *ent = NULL;
	qboolean byvote = false;
	//votelist_t *maptosort = NULL;
	votelist_t *tmp = NULL;
	//int newmappos; // TNG Stats, was: int newmappos;
	struct tm *now = NULL;
	time_t tnow = 0;
	char ltm[64] = "";
	char mvdstring[512] = "";

#ifndef NO_BOTS
	ACECM_Store();
#endif

	tnow = time ((time_t *) 0);
	now = localtime (&tnow);
	(void) strftime (ltm, 64, "%A %d %B %H:%M:%S", now);
	gi.bprintf (PRINT_HIGH, "Game ending at: %s\n", ltm);
	IRC_printf (IRC_T_GAME, "Game ending at: %s", ltm);

	// High scores from OpenFFA
	if (!matchmode->value) // Non-disruptive matchmode constraint
		G_RegisterScore();

	// JBravo: Stop q2pro MVD2 recording
	if (use_mvd2->value)
	{
		// If we were reecording a demo, stop it here
		StopAutoRecordDemo();
		// Q_snprintf( mvdstring, sizeof(mvdstring), "mvdstop\n" );
		// gi.AddCommandString( mvdstring );
		gi.bprintf( PRINT_HIGH, "Ending MVD recording.\n" );
	}
	// JBravo: End MVD2

	// stay on same level flag
	if (DMFLAGS(DF_SAME_LEVEL))
	{
		ent = G_Spawn ();
		ent->classname = "target_changelevel";
		ent->map = level.mapname;
	}
	//FIREBLADE
	//  else if (!actionmaps->value || num_maps < 1)
	//FIREBLADE
	//Igor[Rock] Begin
	else if (!actionmaps->value || (num_maps < 1 && (map_num_maps < 1 || !vrot->value || !rrot->value)))
	//Igor[Rock] End
	{
		if (level.nextmap[0])
		{			// go to a specific map
			ent = G_Spawn ();
			ent->classname = "target_changelevel";
			ent->map = level.nextmap;
		}
		else
		{			// search for a changelevel
			ent = G_Find (NULL, FOFS (classname), "target_changelevel");
			if (!ent)
			{			// the map designer didn't include a changelevel,
				// so create a fake ent that goes back to the same level
				ent = G_Spawn ();
				ent->classname = "target_changelevel";
				ent->map = level.mapname;
			}
		}
	}
	//FIREBLADE
	else
	{
		//Igor[Rock] BEGIN
		if (dosoft==1)
		{
			team_round_going = 0;
			team_game_going = 0;
			dosoft=0;
			ent = G_Spawn ();
			ent->map = level.nextmap;
		}
		else if( vrot->value && ((tmp = MapWithMostAllVotes())) )
		{
			int i;
			ent = G_Spawn();
			ent->classname = "target_changelevel";
			Q_strncpyz( level.nextmap, tmp->mapname, sizeof(level.nextmap) );
			ent->map = level.nextmap;
			for( i = 0; i < num_maps; i ++ )
			{
				if( Q_stricmp( map_rotation[i], tmp->mapname ) == 0 )
				{
					cur_map = i;
					break;
				}
			}
			/*
			Q_strncpyz(level.nextmap, map_votes->mapname, sizeof(level.nextmap));
			ent->map = level.nextmap;
			maptosort = map_votes;
			map_votes = maptosort->next;
			for (tmp = map_votes; tmp->next != NULL; tmp = tmp->next)
				;
			tmp->next = maptosort;
			maptosort->next = NULL;
			*/
		}
		else
		{
			ent = G_Spawn();
			ent->classname = "target_changelevel";
			if( num_maps > 1 )
			{
				cur_map += rrot->value ? rand_map : 1;
				cur_map %= num_maps;
				rand_map = rand() % (num_maps - 1) + 1;
			}
			else
			{
				cur_map = 0;
				rand_map = 1;
			}
			Q_strncpyz( level.nextmap, map_rotation[cur_map], sizeof(level.nextmap) );
			ent->map = level.nextmap;
		}
	//Igor[Rock] End
	}

	//PG BUND - BEGIN
	level.tempmap[0] = '\0';
	vExitLevel (level.tempmap);
	if (level.tempmap[0])
	{
		// change to new map...
		byvote = true;
		ent->map = level.tempmap;	// TempFile added ent->map to fit 1.52 EndDMLevel() conventions
		if (level.nextmap != NULL)
			level.nextmap[0] = '\0';
	}
	//PG BUND - END

	//Igor[Rock] Begin (we have to change the position in the maplist here, because now the votes are up-to-date
	// Raptor007: Keep votelist alphabetical and use MapWithMostAllVotes() for vrot instead.
	/*
	if ((maptosort != NULL) && (num_allvotes > map_num_maps))
	{				// I inserted the map_num_maps here to block an one user vote rotation...
		newmappos =	(int) (((100.0 - (((float) maptosort->num_allvotes * 100.0) / (float) num_allvotes)) * ((float) map_num_maps - 1.0)) / 100.0);
		if (!(newmappos == (map_num_maps - 1)))
		{
			// Delete the map from the end of the list
			for (tmp = map_votes; tmp->next != maptosort; tmp = tmp->next)
				;

			tmp->next = NULL;
			//insert it at the right position
			if (newmappos == 0)
			{
				maptosort->next = map_votes;
				map_votes = maptosort;
			}
			else
			{
				newmappos--;
				for (tmp = map_votes; newmappos > 0; tmp = tmp->next) {
					newmappos--;
				}
				maptosort->next = tmp->next;
				tmp->next = maptosort;
			}
		}
	}
	*/

	if (level.nextmap != NULL && !byvote) {
		gi.bprintf (PRINT_HIGH, "Next map in rotation is %s.\n", level.nextmap);
		IRC_printf (IRC_T_SERVER, "Next map in rotation is %s.", level.nextmap);
	}

	ReadMOTDFile();
	BeginIntermission(ent);
}


int _numclients( void );  // a_vote.c

/*
  =================
  CheckDMRules
  =================
*/
void CheckDMRules (void)
{
	int i;
	gclient_t *cl;

	if (level.intermission_framenum)
		return;

//rekkie -- DEV_1 -- s
#ifndef NO_BOTS
	if (FRAMESYNC)
	{
		BOTLIB_CheckBotRules();

		// Reduce noise timers
		for (int i = 0; i < MAX_CLIENTS; i++)
		{
			if (botlib_noises.self_time[i] > 0)
				botlib_noises.self_time[i]--;

			if (botlib_noises.weapon_time[i] > 0)
			{
				botlib_noises.weapon_time[i]--;
				//Com_Printf("%s %s counting PNOISE_WEAPON %d\n", __func__, botlib_noises.owner[i]->client->pers.netname, botlib_noises.weapon_time[i]);
			}

			if (botlib_noises.impact_time[i] > 0)
				botlib_noises.impact_time[i]--;
		}
	}
#endif
	//rekkie -- DEV_1 -- e

	//FIREBLADE
	if (teamplay->value)
	{
		if (matchmode->value && team_game_going)
			level.matchTime += FRAMETIME;

		if (!FRAMESYNC)
			return;

		if (CheckTeamRules())
			return;
	}
	else				/* not teamplay */
	{
		if (!FRAMESYNC)
			return;

		if (CheckTimelimit())
			return;

		if (vCheckVote()) {
			EndDMLevel();
			return;
		}
	}

	if (fraglimit->value > 0)
	{
		for (i = 0; i < game.maxclients; i++)
		{
			cl = game.clients + i;
			if (!g_edicts[i + 1].inuse)
				continue;
			if (cl->resp.score >= fraglimit->value)
			{
				gi.bprintf (PRINT_HIGH, "Fraglimit hit.\n");
				IRC_printf (IRC_T_GAME, "Fraglimit hit.");
				if (ctf->value || esp->value)
					ResetPlayers ();
				EndDMLevel ();
				return;
			}
		}
	}

	if( _numclients() )
		level.emptyTime = 0.f;
	else
	{
		level.emptyTime += FRAMETIME;

		// If the server is empty for empty_rotate minutes, rotate the map.
		if( empty_rotate->value && (level.emptyTime >= (empty_rotate->value * 60.f)) )
		{
			level.emptyTime = 0.f;

			// Optional empty_exec to revert to default settings, such as after configvote.
			// If you only want this to happen once, the file you exec should clear this cvar.
			if( empty_exec->string && empty_exec->string[0] )
			{
				char buf[ 1000 ] = "";
				Q_snprintf( buf, sizeof(buf), "exec \"%s\"\n", empty_exec->string );
				gi.AddCommandString( buf );
			}

			EndDMLevel();
			return;
		}
	}
}


/*
  =============
  ExitLevel
  =============
*/
void ExitLevel (void)
{
	int i;
	edict_t *ent;
	char command[256];

	BOTLIB_SaveBotsFromPreviousMap(); //rekkie -- Soft map change (timelimit, fraglimit)

	if(softquit) {
		gi.bprintf(PRINT_HIGH, "Soft quit was requested by admin. The server will now exit.\n");
		/* leave clients reconnecting just in case if the server will come back */
		for (i = 1; i <= game.maxclients; i++)
		{
			ent = getEnt (i);
			if(!ent->inuse)
				continue;

			stuffcmd (ent, "reconnect\n");
		}
		Q_snprintf (command, sizeof (command), "quit\n");
		gi.AddCommandString (command);
		level.changemap = NULL;
		level.intermission_exit = 0;
		level.intermission_framenum = 0;
		level.pauseFrames = 0;
		level.timeoutFrames = 0;
		ClientEndServerFrames ();
		return;
	}

	Q_snprintf (command, sizeof (command), "gamemap \"%s\"\n", level.changemap);
	gi.AddCommandString (command);
	level.changemap = NULL;
	level.intermission_exit = 0;
	level.intermission_framenum = 0;
	level.pauseFrames = 0;
	level.timeoutFrames = 0;
	ClientEndServerFrames ();

	// clear some things before going to next level
	if (teamplay->value)
	{
		// Save scores for carryover if enabled in matchmode
		if (mm_carryover->value && matchmode->value && !game.carryover_active)
		{
			for(i=TEAM1; i<TEAM_TOP; i++)
				game.carryover_scores[i] = teams[i].score;
			gi.dprintf("Matchmode carryover: saved scores t1=%d t2=%d t3=%d\n",
				game.carryover_scores[TEAM1],
				game.carryover_scores[TEAM2],
				game.carryover_scores[TEAM3]);
		}

		for(i=TEAM1; i<TEAM_TOP; i++)
		{
			teams[i].score = 0;
			// AQ2 TNG - Reset serverinfo score cvars too
			if (teams[i].teamscore)
				gi.cvar_forceset(teams[i].teamscore->name, "0");
		}
	}
}

// TNG Darkmatch
int day_cycle_at = 0;		// variable that keeps track where we are in the cycle (0 = normal, 1 = darker, 2 = dark, 3 = pitch black, 4 = dark, 5 = darker)
float day_next_cycle = 10.0;

void CycleLights (void)
{
	static const char brightness[] = "mmmlkjihgfedcbaaabcdefghijkl";
	char temp[2];

	if (darkmatch->value != 3 || !day_cycle->value)
		return;

	if (level.time == 10.0)
		day_next_cycle = level.time + day_cycle->value;

	if (day_next_cycle == level.time)
	{
		day_cycle_at++;
		if (day_cycle_at >= strlen(brightness))
		{
			day_cycle_at = 0;
		}
		temp[0] = brightness[day_cycle_at];
		temp[1] = 0;
		gi.configstring (game.csr.lights + 0, temp);
		day_next_cycle = level.time + day_cycle->value;
	}
}


/*
  ================
  G_RunFrame
  
  Advances the world by 0.1 seconds
  ================
*/
void G_RunFrame (void)
{
	int i;
	edict_t *ent;
	qboolean empty = false;

	// IRC poll
	IRC_poll ();

	// If the server is empty, don't wait at intermission.
	empty = ! _numclients();

	if( level.intermission_framenum && empty )
		level.intermission_exit = 1;

	// TODO #2: Stop demo if no active players (all spectators or empty server)
	if (use_mvd2->value && is_demo_recording) {
		int active_players = CountActivePlayers();
		if (active_players == 0) {
			gi.dprintf("No active players, stopping demo recording\n");
			StopAutoRecordDemo();
		}
	}

	// exit intermissions
	if (level.intermission_exit)
	{
		ExitLevel ();
		return;
	}

	// LRCON quit_on_empty logic.
	// Uses its own quit_empty_time field — sharing level.emptyTime with the
	// empty_rotate accumulator above caused the old comparison
	// `level.time - level.emptyTime > 5.0` to fire after one frame when a
	// player left a long-running server (level.time was already large but
	// emptyTime had just incremented from 0). Sentinel -1.0f means "not
	// currently empty" so we can distinguish from level.time == 0 at start.
	if (game.lrcon_config.quit_on_empty) {
		if (empty) {
			if (level.quit_empty_time < 0) {
				level.quit_empty_time = level.time;
				gi.dprintf("LRCON: Server empty, will quit in 5 seconds\n");
			} else if (level.time - level.quit_empty_time > 5.0f) {
				gi.dprintf("LRCON: Quitting server (empty for 5+ seconds)\n");
				gi.AddCommandString("quit\n");
			}
		} else {
			level.quit_empty_time = -1.0f;
		}
	}

	// TNG Darkmatch Cycle
	if(!level.pauseFrames)
	{
		int updateStatMode = (level.framenum % (80 * FRAMEDIV)) ? 0 : 1;

		CycleLights ();

		//Run pending curl requests
		#if USE_CURL
		#if AQTION_CURL
		if (sv_curl_enable->value)
			lc_once_per_gameframe();
		#endif
		#endif

		//
		// treat each object in turn
		// even the world gets a chance to think
		//
		ent = &g_edicts[0];
		for (i = 0; i < globals.num_edicts; i++, ent++)
		{
			if (!ent->inuse)
				continue;

			level.current_entity = ent;

			VectorCopy( ent->old_origin, ent->s.old_origin );

			// if the ground entity moved, make sure we are still on it
			if (ent->groundentity && ent->groundentity->linkcount != ent->groundentity_linkcount)
			{
				ent->groundentity = NULL;
			}

			if (i > 0 && i <= game.maxclients)
			{
				if (updateStatMode)
					stuffcmd(ent, "cmd_stat_mode $stat_mode\n");

				// TNG Stats End

				ClientBeginServerFrame (ent);

				// Matchmode only: other modes keep using connected time for FPM
				if (matchmode->value && team_game_going && ent->client->resp.team != NOTEAM && !ent->client->resp.subteam)
					ent->client->resp.active_frames++;

#ifndef NO_BOTS
				// allow bots to think
				if(!ent->is_bot)
#endif
				continue;
			}

			G_RunEntity (ent);
		}

		// see if it is time to end a deathmatch
		CheckDMRules ();
	}

	CheckNeedPass ();

	// build the playerstate_t structures for all players
	ClientEndServerFrames ();

	if (level.pauseFrames) {
		if (level.pauseFrames <= 5 * HZ) {
			if (level.pauseFrames % HZ == 0)
				CenterPrintAll( va( "Game will unpause in %i seconds!", level.pauseFrames / HZ ) );
		}
		else if (level.pauseFrames == 10 * HZ) {
			CenterPrintAll( "Game will unpause in 10 seconds!" );
		}
		else if ((level.pauseFrames % 10 * HZ) == 0) {
			gi.bprintf( PRINT_HIGH, "Game is paused for %i:%02i.\n", (level.pauseFrames / HZ) / 60, (level.pauseFrames / HZ) % 60 );
		}
		level.pauseFrames--;
	}

	if (level.timeoutFrames && !team_round_going) {
		if (level.timeoutFrames <= 5 * HZ) {
			if (level.timeoutFrames % HZ == 0)
				CenterPrintAll( va( "The match will continue in %i seconds!", level.timeoutFrames / HZ ) );
		}
		else if (level.timeoutFrames == 10 * HZ) {
			CenterPrintAll( "Prepare yourselves!\nThe match will continue in 10 seconds!" );
			timeout_requested = false;
		}
		else if ((level.timeoutFrames % (10 * HZ)) == 0) {
			gi.bprintf( PRINT_HIGH, "Match is in timeout for %i:%02i.\n", (level.timeoutFrames / HZ) / 60, (level.timeoutFrames / HZ) % 60 );
		}
		level.timeoutFrames--;
	}

	level.realFramenum++;
	if (!level.pauseFrames)
	{
		// save old_origins for next frame
		ent = &g_edicts[0];
		for(i = 0; i < globals.num_edicts; i++, ent++)
		{
			if (ent->inuse)
				VectorCopy( ent->s.origin, ent->old_origin );
		}
		level.framenum++;
		level.time = level.framenum * FRAMETIME;

		// Raptor007: So we can always use level.matchTime for timelimit / halftime.
		if( ! matchmode->value && ! empty )
			level.matchTime += FRAMETIME;

		if (level.framenum % (5 * HZ) == 0) {
			unsigned int gametime = level.matchTime;
			gi.cvar_forceset(maptime->name, va("%d:%02d", gametime / 60, gametime % 60));
		}
	}
}


//ADDED FROM 3.20 SOURCE -FB
//Commented out spectator_password stuff since we don't have that now.
/*
  =================
  CheckNeedPass
  =================
*/
void CheckNeedPass (void)
{
	int need;

	// if password or spectator_password has changed, update needpass
	// as needed
	if (password->modified /*|| spectator_password->modified */ )
	{
		password->modified = /*spectator_password->modified = */ false;

		need = 0;

		if (*password->string && Q_stricmp (password->string, "none"))
			need |= 1;
		/*
		if (*spectator_password->string && Q_stricmp(spectator_password->string, "none"))
		need |= 2;
		*/

		gi.cvar_set ("needpass", va ("%d", need));
	}
}

//FROM 3.20 END

// This doesn't work yet but I'll keep trying
edict_t *ChooseRandomPlayer(int teamNum, qboolean allowBot)
{
	int i, j;
	edict_t *ent;
	int pcount = 0;
	edict_t *plist[ MAX_CLIENTS ] = {NULL};

	// Supplied paramter must be a valid team number
	if (teamNum < TEAM1 && teamNum > TEAM3)
		return 0;
	if (teamCount == 2 && teamNum == 3) {
		// Somehow passing team 3 in a 2-team match?
		gi.dprintf("Warning: Unable to ChooseRandomPlayer for a team that doesn't exist\n");
		return 0;
	}

	for (i = 0, ent = &g_edicts[1]; i < game.maxclients; i++, ent++)
	{
		// Client must exist and be on a team, and not be a sub
		if (!ent->inuse || !ent->client || !ent->client->resp.team || ent->client->resp.subteam)
			continue;
		if (!allowBot)
			if (ent->is_bot)
				continue;
		pcount++;
		players[i] = ent;
		//gi.dprintf("%s\n", players[i]->client->pers.netname);
	}

	j = rand() % pcount;

	ent = plist[j];
	// Returns a random player
	return ent;
}
