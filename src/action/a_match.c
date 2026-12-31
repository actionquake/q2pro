//-----------------------------------------------------------------------------
// Matchmode related code
//
// $Id: a_match.c,v 1.18 2004/04/08 23:19:51 slicerdw Exp $
//
//-----------------------------------------------------------------------------
// $Log: a_match.c,v $
// Revision 1.18  2004/04/08 23:19:51  slicerdw
// Optimized some code, added a couple of features and fixed minor bugs
//
// Revision 1.17  2003/06/15 21:43:53  igor
// added IRC client
//
// Revision 1.16  2003/02/10 02:12:25  ra
// Zcam fixes, kick crashbug in CTF fixed and some code cleanup.
//
// Revision 1.15  2002/03/28 12:10:11  freud
// Removed unused variables (compiler warnings).
// Added cvar mm_allowlock.
//
// Revision 1.14  2002/03/28 11:46:03  freud
// stat_mode 2 and timelimit 0 did not show stats at end of round.
// Added lock/unlock.
// A fix for use_oldspawns 1, crash bug.
//
// Revision 1.13  2002/03/25 23:34:06  slicerdw
// Small tweak on var handling ( prevent overflows )
//
// Revision 1.12  2001/12/05 15:27:35  igor_rock
// improved my english (actual -> current :)
//
// Revision 1.11  2001/12/02 16:15:32  igor_rock
// added console messages (for the IRC-Bot) to matchmode
//
// Revision 1.10  2001/11/25 19:09:25  slicerdw
// Fixed Matchtime
//
// Revision 1.9  2001/09/28 15:44:29  ra
// Removing Bill Gate's fingers from a_match.c
//
// Revision 1.8  2001/09/28 13:48:34  ra
// I ran indent over the sources. All .c and .h files reindented.
//
// Revision 1.7  2001/06/16 16:47:06  deathwatch
// Matchmode Fixed
//
// Revision 1.6  2001/06/13 15:36:31  deathwatch
// Small fix
//
// Revision 1.5  2001/06/13 07:55:17  igor_rock
// Re-Added a_match.h and a_match.c
// Added CTF Header for a_ctf.h and a_ctf.c
//
//-----------------------------------------------------------------------------

#include "g_local.h"
#include "a_match.h"

void SendScores(void)
{
	unsigned int mins, secs, gametime = level.matchTime;

	mins = gametime / 60;
	secs = gametime % 60;
	if(teamCount == 3) {
		gi.bprintf(PRINT_HIGH, "\x9D\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9F\n");
		gi.bprintf(PRINT_HIGH, " Team 1 Score - Team 2 Score - Team 3 Score\n");
		gi.bprintf(PRINT_HIGH, "    [%d]           [%d]           [%d]\n", teams[TEAM1].score, teams[TEAM2].score, teams[TEAM3].score);
		gi.bprintf(PRINT_HIGH, " Total Played Time: %d:%02d\n", mins, secs);
		gi.bprintf(PRINT_HIGH, "\x9D\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9F\n");
	} else {
		int team1score = 0, team2score = 0;

		if(ctf->value) {
			GetCTFScores(&team1score, &team2score);
		} else {
			team1score = teams[TEAM1].score;
			team2score = teams[TEAM2].score;
		}
		gi.bprintf(PRINT_HIGH, "\x9D\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9F\n");
		gi.bprintf(PRINT_HIGH, " Team 1 Score - Team 2 Score\n");
		gi.bprintf(PRINT_HIGH, "     [%d]           [%d]\n", team1score, team2score);
		gi.bprintf(PRINT_HIGH, " Total Played Time: %d:%02d\n", mins, secs);
		gi.bprintf(PRINT_HIGH, "\x9D\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9E\x9F\n");
	}
	gi.bprintf(PRINT_HIGH, "Match is over, waiting for next map, please vote a new one..\n");

	// Matchmode doesn't go through EndDMLevel, so stop the MVD here or it
	// keeps recording while idle players wait for a map vote.
	if (use_mvd2->value)
		StopAutoRecordDemo();

	// Needed to add this here because Matchmode does not call BeginIntermission, but other teamplay modes do call it
	LOG_MATCH(); // Generates end of game stats
	LOG_END_MATCH_STATS(); // Generates end of match stats
	Feed_MatchEnd();
	CALL_DISCORD_WEBHOOK(MM_MATCH_END_MSG, MATCH_END_MSG, AWARD_NONE);
	// Stats: Reset roundNum
	game.roundNum = 0;
	// Stats end

	// Clear carryover scores after map 2 is done.
	// Keep carryover_active=true so ExitLevel() won't re-save scores.
	// SpawnEntities() on map 3 will reset carryover_active when it finds no scores.
	if (game.carryover_active)
	{
		int i;
		for(i = TEAM1; i < TEAM_TOP; i++)
			game.carryover_scores[i] = 0;
		gi.dprintf("Matchmode carryover: cleared after map 2\n");
	}
}

void Cmd_Sub_f(edict_t * ent)
{
	if (!matchmode->value) {
		gi.cprintf(ent, PRINT_HIGH, "This command needs matchmode to be enabled\n");
		return;
	}

	if (ent->client->resp.team == NOTEAM) {
		gi.cprintf(ent, PRINT_HIGH, "You need to be on a team for that...\n");
		return;
	}
	if (!ent->client->resp.subteam) {
		killPlayer(ent, true); // lets kill em.
		gi.bprintf(PRINT_HIGH, "%s is now a substitute for %s\n", ent->client->pers.netname, teams[ent->client->resp.team].name);
		ent->client->resp.subteam = ent->client->resp.team;
		return;
	}

	gi.bprintf(PRINT_HIGH, "%s is no longer a substitute for %s\n", ent->client->pers.netname, teams[ent->client->resp.team].name);
	ent->client->resp.subteam = 0;
	if (team_round_going && !(gameSettings & GS_ROUNDBASED))
	{
		PutClientInServer (ent);
		AddToTransparentList (ent);
	}
}


/*
==============
MM_SetCaptain
==============
Set ent to be a captain of team, ent can be NULL to remove captain
*/
void MM_SetCaptain( int teamNum, edict_t *ent )
{
	int i;
	edict_t *oldCaptain = teams[teamNum].captain;

	if (teamNum == NOTEAM)
		ent = NULL;

	teams[teamNum].captain = ent;
	if (esp->value) {
		EspSetLeader(teamNum, ent);
	}
	if (!ent) {
		if (!team_round_going || (gameSettings & GS_ROUNDBASED)) {
			if (teams[teamNum].ready) {
				char temp[128];
				Q_snprintf( temp, sizeof( temp ), "%s is no longer ready to play!", teams[teamNum].name );
				CenterPrintAll( temp );
			}
			teams[teamNum].ready = 0;
		}
		if (oldCaptain) {
			gi.bprintf( PRINT_HIGH, "%s is no longer %s's captain\n", oldCaptain->client->pers.netname, teams[teamNum].name );
		}
		teams[teamNum].locked = 0;
		teams[teamNum].forfeit = 0;
		return;
	}

	if (ent != oldCaptain) {
		if (mm_captain_teamname->value)
			Cmd_Teamname_f(ent);
		gi.bprintf( PRINT_HIGH, "%s is now %s's captain\n", ent->client->pers.netname, teams[teamNum].name );
		gi.cprintf( ent, PRINT_CHAT, "You are the captain of '%s'\n", teams[teamNum].name );
		gi.sound( &g_edicts[0], CHAN_VOICE | CHAN_NO_PHS_ADD, gi.soundindex( "misc/comp_up.wav" ), 1.0, ATTN_NONE, 0.0 );

		for (i = TEAM1; i <= teamCount; i++) {
			if (i != teamNum && teams[i].wantReset)
				gi.cprintf( ent, PRINT_HIGH, "Team %i wants to reset scores, type 'resetscores' to accept\n", i );
		}
	}
	// Change the name of the team if enabled

}

void MM_LeftTeam( edict_t *ent )
{
	int teamNum = ent->client->resp.team;

	if (teams[teamNum].captain == ent) {
		MM_SetCaptain( teamNum, NULL );
	}
	ent->client->resp.subteam = 0;
}

qboolean TeamsReady( void )
{
	int i, ready = 0;

	for( i = TEAM1; i <= teamCount; i++ )
	{
		if( teams[i].ready )
			ready ++;
		else if( TeamHasPlayers(i) )
			return false;
	}
	return (ready >= 2);
}

void MM_CaptainLeader(edict_t * ent)
{
	int teamNum;
	edict_t *oldLeader;

	// Ignore if not Espionage mode
	if (!esp->value) {
		gi.cprintf(ent, PRINT_HIGH, "This command needs Espionage to be enabled\n");
		return;
	}

	// Ignore entity if not on a team
	teamNum = ent->client->resp.team;
	if (teamNum == NOTEAM) {
		gi.cprintf(ent, PRINT_HIGH, "You need to be on a team for that...\n");
		return;
	}

	// Ignore entity if they are a sub
	if (ent->client->resp.subteam == teamNum) {
		gi.cprintf(ent, PRINT_HIGH, "Subs cannot be leaders...\n");
		return;
	}

	// If the current leader is issuing this command again, remove them as leader
	oldLeader = teams[teamNum].leader;
	if (oldLeader == ent) {
		if (team_round_going || lights_camera_action > 0) {
			gi.cprintf(ent, PRINT_HIGH, "You cannot resign as leader while a round is in progress\n");
			return;
		}
		EspSetLeader( teamNum, NULL );
		// This is the last time we know this entity was the leader, so do some cleanup first
		oldLeader->client->resp.is_volunteer = false;
		oldLeader->client->resp.esp_leadertime = level.realFramenum;
		return;
	}

	// If the team already has a leader, send this message to the ent volunteering
	if (oldLeader) {
		gi.cprintf( ent, PRINT_HIGH, "Your team already has a leader (%s)\nYou are now volunteering for duty should he fall\n",
			teams[teamNum].leader->client->pers.netname );
		ent->client->resp.is_volunteer = true;
		return;
	}

	EspSetLeader( teamNum, ent );
}

void Cmd_Captain_f(edict_t * ent)
{
	int teamNum;
	edict_t *oldCaptain;

	// Aliases `captain` command to `volunteer` if Espionage is enabled
	if (esp->value && !matchmode->value) {
		MM_CaptainLeader(ent);
		return;
	}

	if (!matchmode->value) {
		gi.cprintf(ent, PRINT_HIGH, "This command needs matchmode to be enabled\n");
		return;
	}

	teamNum = ent->client->resp.team;
	if (teamNum == NOTEAM) {
		gi.cprintf(ent, PRINT_HIGH, "You need to be on a team for that...\n");
		return;
	}

	oldCaptain = teams[teamNum].captain;
	if (oldCaptain == ent) {
		MM_SetCaptain( teamNum, NULL );
		if (esp->value) {
			EspSetLeader(teamNum, NULL);
		}
		return;
	}

	if (oldCaptain) {
		gi.cprintf( ent, PRINT_HIGH, "Your team already has a captain\n" );
		return;
	}

	MM_SetCaptain( teamNum, ent );
	if (esp->value) {
		EspSetLeader( teamNum, ent );
	}
}

//extern int started; // AQ2:M - Matchmode - Used for ready command
void Cmd_Ready_f(edict_t * ent)
{
	char temp[128];
	int		teamNum;
	team_t	*team;

	if (!matchmode->value) {
		gi.cprintf(ent, PRINT_HIGH, "This command needs matchmode to be enabled\n");
		return;
	}

	teamNum = ent->client->resp.team;
	if (teamNum == NOTEAM) {
		gi.cprintf( ent, PRINT_HIGH, "You need to be on a team for that...\n" );
		return;
	}

	team = &teams[teamNum];
	if (team->captain != ent) {
		gi.cprintf( ent, PRINT_HIGH, "You need to be a captain for that\n" );
		return;
	}

	if (!(gameSettings & GS_ROUNDBASED) && team_round_going) {
		if(teamdm->value)
			gi.cprintf(ent, PRINT_HIGH, "You can't unready in teamdm, use 'pausegame' instead\n");
		else
			gi.cprintf(ent, PRINT_HIGH, "You can't unready in ctf, use 'pausegame' instead\n");
		return;
	}

	team->ready = !team->ready;
	Q_snprintf( temp, sizeof( temp ), "%s %s ready to play!", team->name, (team->ready) ? "is" : "is no longer" );
	CenterPrintAll( temp );
}

/*
==============
Cmd_Forfeit_f
==============
Captain issues forfeit. First use sets pending state, second use confirms.
Match ends when a captain confirms forfeit.
*/
void Cmd_Forfeit_f(edict_t * ent)
{
	char temp[128];
	int teamNum;
	team_t *team;

	if (!matchmode->value) {
		gi.cprintf(ent, PRINT_HIGH, "This command needs matchmode to be enabled\n");
		return;
	}

	if (!use_forfeit->value) {
		gi.cprintf(ent, PRINT_HIGH, "Forfeit is not enabled on this server\n");
		return;
	}

	teamNum = ent->client->resp.team;
	if (teamNum == NOTEAM) {
		gi.cprintf(ent, PRINT_HIGH, "You need to be on a team for that...\n");
		return;
	}

	team = &teams[teamNum];
	if (team->captain != ent) {
		gi.cprintf(ent, PRINT_HIGH, "You need to be a captain for that\n");
		return;
	}

	if (!team_game_going) {
		gi.cprintf(ent, PRINT_HIGH, "There is no match in progress\n");
		return;
	}

	if (team->forfeit == 0) {
		// First use: set pending
		team->forfeit = 1;
		Q_snprintf(temp, sizeof(temp), "%s captain wants to forfeit! Type forfeit again to confirm.", team->name);
		gi.bprintf(PRINT_HIGH, "%s\n", temp);
		CenterPrintAll(temp);
	} else if (team->forfeit == 1) {
		// Second use: confirm and end match
		int i;

		team->forfeit = 2;
		Q_snprintf(temp, sizeof(temp), "%s has forfeited. Match is over!", team->name);
		gi.bprintf(PRINT_HIGH, "%s\n", temp);
		CenterPrintAll(temp);
		IRC_printf(IRC_T_GAME, "%n has forfeited. Match is over!", team->name);

		SendScores();

		for (i = TEAM1; i < TEAM_TOP; i++) {
			teams[i].ready = 0;
			teams[i].forfeit = 0;
		}

		team_round_going = team_round_countdown = team_game_going = 0;
		MakeAllLivePlayersObservers();
	}
}

/*
==============
CheckAbandon
==============
Called every frame during matchmode. If all teams have zero players
and a match was in progress, count down the abandon timer.
Returns true if match was ended by abandonment.
*/
qboolean CheckAbandon(void)
{
	int i;
	qboolean match_in_progress;
	qboolean all_teams_empty;

	if (!matchmode->value || !use_forfeit->value)
		return false;

	/* Treat forfeit_abandon_time <= 0 as "abandonment detection disabled".
	 * Without this guard, abandonFrames becomes 0 in the registration path,
	 * the `!level.abandonFrames` branch fires every server tick, and the
	 * announcement spams the log forever. */
	if (forfeit_abandon_time->value <= 0)
		return false;

	if (!team_game_going)
		return false;

	// Check if a match is considered in progress
	match_in_progress = false;
	for (i = TEAM1; i <= teamCount; i++) {
		if (teams[i].score > 0) {
			match_in_progress = true;
			break;
		}
	}
	if (!match_in_progress && game.roundNum > 0)
		match_in_progress = true;

	if (!match_in_progress)
		return false;

	// Check if all teams are empty
	all_teams_empty = true;
	for (i = TEAM1; i <= teamCount; i++) {
		if (TeamHasPlayers(i)) {
			all_teams_empty = false;
			break;
		}
	}

	if (!all_teams_empty) {
		// Reset timer if someone is on a team
		if (level.abandonFrames)
			level.abandonFrames = 0;
		return false;
	}

	// All teams empty, start or continue countdown
	if (!level.abandonFrames) {
		level.abandonFrames = (int)(forfeit_abandon_time->value * HZ);
		gi.bprintf(PRINT_HIGH, "All teams abandoned! Match will end in %i seconds if no one rejoins.\n",
			(int)forfeit_abandon_time->value);
	}

	if (level.abandonFrames > 0) {
		// Print warnings at key intervals
		if (level.abandonFrames <= 5 * HZ) {
			if (level.abandonFrames % HZ == 0)
				gi.bprintf(PRINT_HIGH, "Abandon forfeit in %i seconds...\n", level.abandonFrames / HZ);
		} else if (level.abandonFrames == 10 * HZ) {
			gi.bprintf(PRINT_HIGH, "Abandon forfeit in 10 seconds!\n");
		} else if (level.abandonFrames == 30 * HZ) {
			gi.bprintf(PRINT_HIGH, "Abandon forfeit in 30 seconds...\n");
		}

		level.abandonFrames--;

		if (level.abandonFrames <= 0) {
			gi.bprintf(PRINT_HIGH, "Match forfeited due to abandonment!\n");
			IRC_printf(IRC_T_GAME, "Match forfeited due to abandonment!");

			SendScores();

			for (i = TEAM1; i < TEAM_TOP; i++) {
				teams[i].ready = 0;
				teams[i].forfeit = 0;
			}

			team_round_going = team_round_countdown = team_game_going = 0;
			MakeAllLivePlayersObservers();
			level.abandonFrames = 0;
			return true;
		}
	}

	return false;
}

/*
 * Replace shell/stuffcmd-dangerous characters with '_' in-place.
 * Why: team names are echoed into stuffcmd'd console commands (autorecord,
 * etc.). An unescaped '"', ';', '\n', or '$' lets a captain inject commands
 * into every other player's console.
 */
static void sanitize_command_arg(char *s)
{
	for (; *s; s++) {
		if (*s == '"' || *s == '\\' || *s == '\n' || *s == '\r' ||
		    *s == ';' || *s == '$' || (unsigned char)*s < 0x20) {
			*s = '_';
		}
	}
}

void Cmd_Teamname_f(edict_t * ent)
{
	int i, argc, teamNum;
	char temp[32];
	team_t *team;

	if (!matchmode->value) {
		gi.cprintf(ent, PRINT_HIGH, "This command needs matchmode to be enabled\n");
		return;
	}

	if(ctf->value) {
		gi.cprintf(ent, PRINT_HIGH, "You can't change teamnames in CTF mode\n");
		return;
	}

	if(esp->value) {
		gi.cprintf(ent, PRINT_HIGH, "You can't change teamnames in Espionage mode\n");
		return;
	}

	teamNum = ent->client->resp.team;
	if (teamNum == NOTEAM) {
		gi.cprintf( ent, PRINT_HIGH, "You need to be on a team for that...\n" );
		return;
	}

	team = &teams[teamNum];
	if (team->captain != ent) {
		gi.cprintf( ent, PRINT_HIGH, "You need to be a captain for that\n" );
		return;
	}

	if (team->ready) {
		gi.cprintf( ent, PRINT_HIGH, "You can't use this while 'ready'\n" );
		return;
	}

	if (team_round_going || team_game_going) {
		gi.cprintf(ent, PRINT_HIGH, "You can't use this while playing\n");
		return;
	}

	if (mm_captain_teamname->value){
		snprintf(temp, sizeof(temp), "Team %s", ent->client->pers.netname);
		temp[23] = '\0';  // Ensure that the team name is not too long
	} else {
		argc = gi.argc();
		if (argc < 2) {
			gi.cprintf( ent, PRINT_HIGH, "Your team name is %s\n", team->name );
			return;
		}
		Q_strncpyz(temp, gi.argv(1), sizeof(temp));
		for (i = 2; i < argc; i++) {
			Q_strncatz(temp, " ", sizeof(temp));
			Q_strncatz(temp, gi.argv(i), sizeof(temp));
		}
		temp[18] = 0;
	}

	if (!temp[0])
		strcpy( temp, "noname" );

	sanitize_command_arg(temp);

	if (!temp[0])
		strcpy( temp, "noname" );

	gi.dprintf("%s (team %i) is now known as %s\n", team->name, teamNum, temp);
	IRC_printf(IRC_T_GAME, "%n (team %k) is now known as %n", team->name, teamNum, temp);
	strcpy(team->name, temp);
	gi.cprintf(ent, PRINT_HIGH, "New team name: %s\n", team->name);

}

void Cmd_Teamskin_f(edict_t * ent)
{
	char *s, newskin[32];
	int i, teamNum;
	team_t *team;
	edict_t *e;

	if (esp->value) {
		gi.cprintf(ent, PRINT_HIGH, "Espionage skins are set in the .esp file\n");
		return;
	}

	if (!matchmode->value) {
		gi.cprintf(ent, PRINT_HIGH, "This command needs matchmode to be enabled\n");
		return;
	}

	teamNum = ent->client->resp.team;
	if (teamNum == NOTEAM) {
		gi.cprintf(ent, PRINT_HIGH, "You need to be on a team for that...\n");
		return;
	}

	team = &teams[teamNum];
	if (team->captain != ent) {
		gi.cprintf(ent, PRINT_HIGH, "You need to be a captain for that\n");
		return;
	}
	if (team->ready) {
		gi.cprintf(ent, PRINT_HIGH, "You can't use this while 'Ready'\n");
		return;
	}
	if (team_round_going || team_game_going) {
		gi.cprintf(ent, PRINT_HIGH, "You can't use this while playing\n");
		return;
	}
	if (gi.argc() < 2) {
		gi.cprintf(ent, PRINT_HIGH, "Your team skin is %s\n", team->skin);
		return;
	}

	s = gi.argv(1);
	Q_strncpyz(newskin, s, sizeof(newskin));
	if(ctf->value) {
		s = strchr(newskin, '/');
		if(s)
			s[1] = 0;
		else
			strcpy(newskin, "male/");
		Q_strncatz(newskin, teamNum == 1 ? CTF_TEAM1_SKIN : CTF_TEAM2_SKIN, sizeof(newskin));
	}

	if (!strcmp(newskin, team->skin)) {
		gi.cprintf(ent, PRINT_HIGH, "Your team skin is already %s\n", newskin);
		return;
	}

	Q_strncpyz(team->skin, newskin, sizeof(team->skin));

	Q_snprintf(team->skin_index, sizeof(team->skin_index), "../players/%s_i", team->skin );
	level.pic_teamskin[teamNum] = gi.imageindex(team->skin_index);
	for (i = 0, e = &g_edicts[1]; i < game.maxclients; i++, e++) { //lets update players skin
		if (!e->inuse || !e->client)
			continue;

		if (e->client->resp.team == teamNum)
			AssignSkin(e, team->skin, false);
	}
	gi.cprintf(ent, PRINT_HIGH, "New team skin: %s\n", team->skin);
}

void Cmd_Teamnone_f(edict_t *ent)
{
	int i;
	edict_t *other, *target;

	if (!matchmode->value) {
		gi.cprintf(ent, PRINT_HIGH, "This command needs matchmode to be enabled\n");
		return;
	}

	if (ent->client->resp.team == NOTEAM) {
		gi.cprintf(ent, PRINT_HIGH, "You need to be on a team for that...\n");
		return;
	}

	if (!IS_CAPTAIN(ent)) {
		gi.cprintf(ent, PRINT_HIGH, "You are not the captain of your team\n");
		return;
	}

	/* gi.argc() always returns at least 1 (the command name itself), so the
	 * previous `< 1` guard was dead code — missing-arg silently fell through
	 * with playernum=0 from atoi(""). */
	if (gi.argc() < 2) {
		gi.cprintf(ent, PRINT_HIGH, "You need to provide a playernum for this command\nUse 'playerlist' to get a list of playernums\n");
		return;
	}

	if (gi.argc() > 2) {
		gi.cprintf(ent, PRINT_HIGH, "You can only specify one playernum for this command\n");
		return;
	}

	int playernum = atoi(gi.argv(1));

	// Get entity of the playernum
	target = NULL;
	for (i = 0, other = &g_edicts[1]; i < game.maxclients; i++, other++) {
		if (!other->inuse || !other->client || other->is_bot) // Do not count bots
			continue;
		if (other->client->clientNum == playernum) {
			target = other;
			break;
		}
	}

	if (target != NULL) {
		if (target == ent || target->client->clientNum == ent->client->clientNum) {
			gi.cprintf(ent, PRINT_HIGH, "If you want to leave so badly, just do it the old fashioned way!\n");
			return;
		}

		if (target->client->resp.team == NOTEAM) {
			gi.cprintf(ent, PRINT_HIGH, "Player %i (%s) is not on a team\n", playernum, target->client->pers.netname);
			return;
		}

		if (target->client->resp.team != ent->client->resp.team) {
			gi.cprintf(ent, PRINT_HIGH, "You cannot remove a player from the other team\n");
			return;
		}
		
		if (target->is_bot) {
			gi.cprintf(ent, PRINT_HIGH, "You cannot remove bots in this way, use the sv bot commands\n");
			return;
		}
		// This should never happen but just in case...
		if (esp->value && IS_LEADER(target)){
			gi.cprintf(ent, PRINT_HIGH, "You cannot remove the leader of your team\n");
			return;
		}

		// Finally, after all the checks, remove the player from your team
		gi.bprintf(PRINT_HIGH, "%s removed %s (clientNum %i) from team %i\n", ent->client->pers.netname, target->client->pers.netname, playernum, target->client->resp.team);
		JoinTeam(target, NOTEAM, 1);
	} else {
		gi.cprintf(ent, PRINT_HIGH, "Player %i not found, check `playerlist`\n", playernum);
		return;
	}
}

void Cmd_TeamLock_f(edict_t *ent, int a_switch)
{
	char msg[128], *s;
	int teamNum, i;
	team_t *team;

	if (!matchmode->value) {
		gi.cprintf(ent, PRINT_HIGH, "This command needs matchmode to be enabled\n");
		return;
	}

	if (!mm_allowlock->value) {
		gi.cprintf(ent, PRINT_HIGH, "Team locking is disabled on this server\n");
		return;
	}

	//Admin can lock teams
	if (ent->client->pers.admin && gi.argc() > 1)
	{
		s = gi.argv(1);
		teamNum = TP_GetTeamFromArg(s);
		if (teamNum < 1) {
			gi.cprintf(ent, PRINT_HIGH, "Unknown team '%s'.\n", s);
			return;
		}
		team = &teams[teamNum];
		if (a_switch == team->locked) {
			gi.cprintf(ent, PRINT_HIGH, "Team %s locked\n", (a_switch) ? "is already" : "isn't");
			return;
		}
		if (a_switch) {
			gclient_t *client;

			for (i = 0, client = game.clients; i < game.maxclients; i++, client++) {
				if (client->pers.connected && client->resp.team == teamNum)
					break;
			}
			if (i == game.maxclients) {
				gi.cprintf(ent, PRINT_HIGH, "You can't lock teams without players\n");
				return;
			}
		}
	}
	else
	{
		teamNum = ent->client->resp.team;
		if (teamNum == NOTEAM) {
			gi.cprintf(ent, PRINT_HIGH, "You are not on a team\n");
			return;
		}

		team = &teams[teamNum];
		if (team->captain != ent) {
			gi.cprintf(ent, PRINT_HIGH, "You are not the captain of your team\n");
			return;
		}

		if (a_switch == team->locked) {
			gi.cprintf(ent, PRINT_HIGH, "Your team %s locked\n", (a_switch) ? "is already" : "isn't");
			return;
		}
	}

	team->locked = a_switch;
	Q_snprintf( msg, sizeof( msg ), "%s is now %s", team->name, (a_switch) ? "locked" : "unlocked" );
	CenterPrintAll(msg);
}

void Cmd_SetAdmin_f (edict_t * ent)
{
	if (ent->client->pers.admin) {
		gi.cprintf( ent, PRINT_HIGH, "You are no longer a match admin.\n" );
		gi.dprintf( "%s is no longer a match admin\n", ent->client->pers.netname );
		ent->client->pers.admin = 0;
	}

	if(!matchmode->value) {
		gi.cprintf(ent, PRINT_HIGH, "Matchmode is not enabled on this server.\n");
		return;
	}

	if (strcmp( mm_adminpwd->string, "0" ) == 0) {
		gi.cprintf( ent, PRINT_HIGH, "Match admin mode is not enabled on this server..\n" );
		return;
	}

	if (gi.argc() < 2) {
		gi.cprintf (ent, PRINT_HIGH, "Usage: matchadmin <password>\n");
		return;
	}

	if (strcmp( mm_adminpwd->string, gi.argv(1) )) {
		gi.cprintf( ent, PRINT_HIGH, "Wrong password\n" );
		return;
	}

	gi.cprintf (ent, PRINT_HIGH, "You are now a match admin.\n");
	gi.dprintf ("%s is now a match admin\n", ent->client->pers.netname);
	IRC_printf (IRC_T_GAME, "%n is now a match admin", ent->client->pers.netname);
	ent->client->pers.admin = 1;
}

void Cmd_ResetScores_f(edict_t * ent)
{
	int i, teamNum, otherCaptain = 0;

	if (!matchmode->value) {
		gi.cprintf(ent, PRINT_HIGH, "This command needs matchmode to be enabled\n");
		return;
	}

	if (ent->client->pers.admin) //Admins can resetscores
	{
		ResetScores(true);
		gi.bprintf(PRINT_HIGH, "Scores and time were reset by match admin %s\n", ent->client->pers.netname);
		return;
	}

	teamNum = ent->client->resp.team;
	if (teamNum == NOTEAM) {
		gi.cprintf(ent, PRINT_HIGH, "You need to be on a team for that...\n");
		return;
	}
	if (teams[teamNum].captain != ent) {
		gi.cprintf(ent, PRINT_HIGH, "You need to be a captain for that\n");
		return;
	}

	if (teams[teamNum].wantReset)
	{
		teams[teamNum].wantReset = 0;
		for (i = TEAM1; i<teamCount + 1; i++) {
			if (i != teamNum && teams[i].captain) {
				gi.cprintf(teams[i].captain, PRINT_HIGH, "Team %i doesn't want to reset afterall", teamNum);
			}
		}
		gi.cprintf(ent, PRINT_HIGH, "Your score reset request cancelled\n");
		return;
	}

	teams[teamNum].wantReset = 1;
	for(i = TEAM1; i<teamCount+1; i++) {
		if(!teams[i].wantReset)
			break;
	}
	if(i == teamCount+1)
	{
		ResetScores(true);
		gi.bprintf(PRINT_HIGH, "Scores and time were reset by request of captains\n");
		return;
	}

	for (; i<teamCount + 1; i++) {
		if (!teams[i].wantReset && teams[i].captain) {
			gi.cprintf(teams[i].captain, PRINT_HIGH, "Team %i wants to reset scores, type 'resetscores' to accept\n", teamNum);
			otherCaptain = 1;
		}
	}
	if(otherCaptain)
		gi.cprintf(ent, PRINT_HIGH, "Your score reset request was sent to the other team captain\n");
	else
		gi.cprintf(ent, PRINT_HIGH, "Other team needs a captain and his acceptance to reset the scores\n");

}

void Cmd_CallTimeout_f(edict_t * ent)
{
	int teamNum = ent->client->resp.team;

	if (!matchmode->value) {
		gi.cprintf(ent, PRINT_HIGH, "This command needs matchmode to be enabled\n");
		return;
	}

	if (mm_timeouttime->value < 1) {
		gi.cprintf(ent, PRINT_HIGH, "Timeouts are disabled on this server\n");
		return;
	}

	if (level.intermission_framenum) {
		gi.cprintf(ent, PRINT_HIGH, "You cannot call a timeout between maps\n" );
		return;
	}

	if (level.pauseFrames) {
		gi.cprintf(ent, PRINT_HIGH, "You cannot call a timeout while the game is paused\n" );
		return;
	}

	if (level.timeoutFrames) {
		gi.cprintf(ent, PRINT_HIGH, "You cannot call a timeout while currently in timeout\n" );
		return;
	}

	/* Skip the last-round guard when timelimit is unlimited (0). Otherwise
	 * `matchTime >= 0` is always true and timeouts are blocked permanently
	 * on unlimited-time servers. */
	if (timelimit->value > 0 && level.matchTime >= timelimit->value * 60) {
		gi.cprintf(ent, PRINT_HIGH, "You cannot call for a timeout on the last round of the match\n");
		return;
	}

	if (teamNum == NOTEAM) {
		gi.cprintf(ent, PRINT_HIGH, "You need to be on a team for that...\n");
		return;
	}

	if (!IS_CAPTAIN(ent)){
		gi.cprintf(ent, PRINT_HIGH, "You must be a Captain to call a timeout\n");
		return;
	}

	if (teams[teamNum].timeout_count < 1){
		gi.cprintf(ent, PRINT_HIGH, "Your team is out of timeouts!\n");
		return;
	}

	// If after all the checks pass, the timeout request is granted...
	teams[teamNum].timeout_count--;
	timeout_requested = true;
	gi.bprintf(PRINT_HIGH, "%s (%s) has called for a %i second timeout\nat the end of this round\n", 
		TeamName(teamNum),
		ent->client->pers.netname,
		(int)(mm_timeouttime->value));
}

void Cmd_TogglePause_f(edict_t * ent, qboolean pause)
{
	static int lastPaused = 0;
	int		teamNum;

	if (!matchmode->value) {
		gi.cprintf(ent, PRINT_HIGH, "This command needs matchmode to be enabled\n");
		return;
	}

	if ((int)mm_pausecount->value < 1) {
		gi.cprintf(ent, PRINT_HIGH, "Pause is disabled, mm_pausecount is 0\n");
		return;
	}

	if (mm_pausetime->value < FRAMETIME) {
		gi.cprintf( ent, PRINT_HIGH, "Pause is disabled, mm_pausetime is 0\n" );
		return;
	}

	teamNum = ent->client->resp.team;
	if (teamNum == NOTEAM) {
		gi.cprintf(ent, PRINT_HIGH, "You need to be on a team for that...\n");
		return;
	}

	if (!team_round_going) {
		gi.cprintf(ent, PRINT_HIGH, "No match running, so why pause?\n");
		//return;
	}

	if (ent->client->resp.subteam) {
		gi.cprintf(ent, PRINT_HIGH, "You can't pause when substitute\n");
		return;
	}

	if(pause)
	{
		if(level.pauseFrames > 0)
		{
			gi.cprintf(ent, PRINT_HIGH, "Game is already paused you silly\n");
			return;
		}
		if (level.intermission_framenum) {
			gi.cprintf(ent, PRINT_HIGH, "Can't pause in an intermission.\n");
			return;
		}
		if(teams[teamNum].pauses_used >= (int)mm_pausecount->value)
		{
			gi.cprintf(ent, PRINT_HIGH, "Your team doesn't have any pauses left.\n");
			return;
		}
		teams[teamNum].pauses_used++;

		CenterPrintAll (va("Game paused by %s\nTeam %i has %i pauses left", ent->client->pers.netname, ent->client->resp.team, (int)mm_pausecount->value - teams[ent->client->resp.team].pauses_used));
		level.pauseFrames = (int)(mm_pausetime->value * 60.0f * HZ);
		lastPaused = teamNum;
	}
	else
	{
		if (!level.pauseFrames)
		{
			gi.cprintf(ent, PRINT_HIGH, "Game is not paused\n");
			return;
		}
		if(!lastPaused)
		{
			gi.cprintf(ent, PRINT_HIGH, "Already unpausing\n");
			return;
		}
		if(lastPaused != teamNum)
		{
			gi.cprintf(ent, PRINT_HIGH, "You can't unpause when paused by the other team\n");
			return;
		}
		level.pauseFrames = 10 * HZ;
		lastPaused = 0;
	}
}

/*
Sets default values for Espionage Matchmode
*/
void MM_EspDefaultSettings(void)
{
	if (!matchmode->value || !esp->value)
		return;

	/*

	Enforced settings for official matches

	* Normal Slippers
	* No team punishment
	* Leader gets 1 weapon and all items
	* Leader is enhanced and receives a maximum of 1 healthkit

	*/

	gi.cvar_forceset("esp_enhancedslippers", "0");
	gi.cvar_forceset("esp_punish", "0");
	gi.cvar_forceset("esp_leaderequip", "1");
	gi.cvar_forceset("esp_leaderenhance", "1");
	gi.cvar_forceset("medkit_max", "1");
	gi.cvar_forceset("medkit_value", "25");
	gi.cvar_forceset("esp_respawn_uvtime", "10");
	gi.cvar_forceset("timelimit", "20");
	gi.dprintf("** Espionage default matchmode settings enforced **\n");
}