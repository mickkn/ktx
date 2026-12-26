/**
 * @file tf_main.c
 * @brief Team Fortress: the mode itself, teams, spawning and what runs each frame.
 *
 * This is an independent implementation of the rules of Team Fortress 2.9 for
 * QuakeWorld. Models, sounds and skins of the original are not part of KTX. The
 * server uses them if it has them, and stock Quake ones if it has not.
 */

#include "g_local.h"

gedict_t *FindIntermission(void);

/** A file of the original game, and what to use where the server lacks it. */
typedef struct
{
	const char *file;			/**< the original */
	const char *fallback;		/**< a file every server has */
	qbool is_sound;				/**< a sound, not a model */
	qbool missing;				/**< the server lacks it */
} tf_asset_info_t;

/** Files, by tf_asset_t. */
static tf_asset_info_t s_assets[tfxMAX] =
{
	{ "progs/v_srifle.mdl", "progs/v_shot.mdl", false, false },
	{ "progs/v_rail.mdl", "progs/v_shot.mdl", false, false },
	{ "progs/v_knife.mdl", "progs/v_axe.mdl", false, false },
	{ "progs/v_span.mdl", "progs/v_axe.mdl", false, false },
	{ "progs/v_medi.mdl", "progs/v_axe.mdl", false, false },
	{ "progs/v_asscan.mdl", "progs/v_nail2.mdl", false, false },
	{ "progs/disp.mdl", "progs/backpack.mdl", false, false },
	{ "progs/turrbase.mdl", "progs/backpack.mdl", false, false },
	{ "progs/turrgun.mdl", "progs/g_rock2.mdl", false, false },
	{ "progs/detpack.mdl", "progs/backpack.mdl", false, false },
	{ "progs/hgren2.mdl", "progs/grenade.mdl", false, false },
	{ "progs/grenade2.mdl", "progs/grenade.mdl", false, false },
	{ "progs/grenade3.mdl", "progs/grenade.mdl", false, false },
	{ "progs/biggren.mdl", "progs/grenade.mdl", false, false },
	{ "progs/caltrop.mdl", "progs/spike.mdl", false, false },
	{ "progs/flare.mdl", "progs/laser.mdl", false, false },
	{ "progs/e_spike1.mdl", "progs/laser.mdl", false, false },
	{ "progs/ammobox.mdl", "progs/backpack.mdl", false, false },
	{ "progs/flame2.mdl", "progs/s_explod.spr", false, false },
	{ "progs/tf_flag.mdl", "progs/w_s_key.mdl", false, false },
	{ "progs/s_explod.spr", "progs/s_explod.spr", false, false },
	{ "progs/s_bubble.spr", "progs/s_bubble.spr", false, false },
	{ "progs/laser.mdl", "progs/laser.mdl", false, false },
	{ "weapons/sniper.wav", "weapons/guncock.wav", true, false },
	{ "weapons/railgun.wav", "weapons/spike2.wav", true, false },
	{ "weapons/dartgun.wav", "weapons/spike2.wav", true, false },
	{ "weapons/asscan1.wav", "weapons/lock4.wav", true, false },
	{ "weapons/asscan2.wav", "weapons/guncock.wav", true, false },
	{ "weapons/asscan3.wav", "weapons/lock4.wav", true, false },
	{ "weapons/asscan4.wav", "weapons/lock4.wav", true, false },
	{ "weapons/flmfire2.wav", "weapons/r_exp3.wav", true, false },
	{ "weapons/flmgrexp.wav", "weapons/r_exp3.wav", true, false },
	{ "weapons/detpack.wav", "weapons/r_exp3.wav", true, false },
	{ "weapons/turrset.wav", "weapons/lock4.wav", true, false },
	{ "weapons/turrspot.wav", "weapons/lock4.wav", true, false },
	{ "weapons/turridle.wav", "misc/talk.wav", true, false },
	{ "misc/vapeur2.wav", "misc/water1.wav", true, false },
	{ "speech/saveme1.wav", "player/pain5.wav", true, false },
	{ "speech/saveme2.wav", "player/pain6.wav", true, false },
	{ "ambience/fire1.wav", "weapons/lock4.wav", true, false },
	{ "doors/medtry.wav", "misc/talk.wav", true, false },
	{ "hknight/hit.wav", "player/axhit2.wav", true, false },
};

/** Names of the teams, by number. */
static const char *s_team_names[CC_TF_MAX_TEAMS + 1] = { "", "blue", "red", "yell", "gren" };

/** Shirt colours of the teams, by number. */
static const int s_team_colours[CC_TF_MAX_TEAMS + 1] = { 0, 13, 4, 12, 11 };

/** Set while the server itself changes a player's userinfo. */
static qbool s_own_userinfo = false;

/**
 * @brief Whether Team Fortress is being played.
 * @return whether it is; it can only change with the map
 */
qbool isTF(void)
{
	return k_tf;
}

/**
 * @brief Whether hits, items and goals count.
 * @return false in the warm-up and in the countdown
 */
qbool tf_live(void)
{
	return match_in_progress == 2;
}

/**
 * @brief The name of a model or sound the server has.
 * @param asset the model or sound
 * @return its path
 */
char *tf_asset(tf_asset_t asset)
{
	return (char *)(s_assets[asset].missing ? s_assets[asset].fallback : s_assets[asset].file);
}

/**
 * @brief Precache what the mode uses. Called while the world spawns.
 */
void tf_precache(void)
{
	int i;

	for (i = 0; i < tfxMAX; i++)
	{
		tf_asset_info_t *asset = &s_assets[i];

		asset->missing = strneq(asset->file, asset->fallback)
				&& !can_exec(va("%s%s", asset->is_sound ? "sound/" : "", asset->file));

		if (asset->is_sound)
		{
			trap_precache_sound(tf_asset((tf_asset_t)i));
		}
		else
		{
			trap_precache_model(tf_asset((tf_asset_t)i));
		}
	}

	trap_precache_model("progs/w_s_key.mdl");
	trap_precache_model("progs/backpack.mdl");
}

/**
 * @brief Say something to every player of a team.
 * @param team the team
 * @param ignore a player to leave out, or NULL
 * @param text what to say
 */
void tf_team_print(int team, gedict_t *ignore, const char *text)
{
	gedict_t *p;

	for (p = world; (p = find_plr(p));)
	{
		if ((p->team_no == team) && (p != ignore))
		{
			G_sprint(p, PRINT_HIGH, "%s", text);
		}
	}
}

/**
 * @brief The name of a team, as it is in the players' userinfo.
 * @param team the team
 * @return its name, "" for none
 */
char *tf_team_name(int team)
{
	return (char *)s_team_names[((team < 0) || (team > CC_TF_MAX_TEAMS)) ? 0 : team];
}

/**
 * @brief Set a key of a player's userinfo past the lock on the player's own changes.
 * @param player the player
 * @param key the key
 * @param value its value
 */
static void tf_set_info(gedict_t *player, const char *key, const char *value)
{
	if (streq(ezinfokey(player, (char *)key), value))
	{
		return;
	}

	s_own_userinfo = true;
	SetUserInfo(player, key, value, 0);
	s_own_userinfo = false;
}

/**
 * @brief Whether a change of a player's userinfo is to be refused.
 *
 * Skin and colours tell class and team, so the mode sets them.
 *
 * @param player the player
 * @param key the key
 * @param value its new value
 * @return whether to refuse it
 */
qbool tf_refuse_userinfo(gedict_t *player, const char *key, const char *value)
{
	if (s_own_userinfo || (player->ct != ctPlayer) || !player->team_no)
	{
		return false;
	}

	if (streq(key, "team"))
	{
		if (strneq(value, tf_team_name(player->team_no)))
		{
			G_sprint(player, PRINT_HIGH, "Use %s to change team\n", redtext("changeteam"));
			stuffcmd_flags(player, STUFFCMD_IGNOREINDEMO, "team \"%s\"\n", tf_team_name(player->team_no));
		}

		return true;
	}

	return streq(key, "skin") || streq(key, "topcolor") || streq(key, "bottomcolor");
}

/**
 * @brief Show a player in the skin and colour of class and team, or of the disguise.
 * @param player the player
 */
void tf_update_look(gedict_t *player)
{
	int team = player->tf.disguise_team ? player->tf.disguise_team : player->team_no;
	int playerclass = player->tf.disguise_class ? player->tf.disguise_class : player->tf.playerclass;
	char colour[8];

	if (!team)
	{
		return;
	}

	snprintf(colour, sizeof(colour), "%d", s_team_colours[team]);
	tf_set_info(player, "topcolor", colour);
	tf_set_info(player, "bottomcolor", colour);

	if ((playerclass != tfcNone) && !(tf_level()->toggles & CC_TF_TOGGLE_MULTISKIN))
	{
		tf_set_info(player, "skin", tf_class_info(playerclass)->skin);
	}
}

/**
 * @brief Count the players of a team.
 * @param team the team
 * @param ignore a player to leave out, or NULL
 * @return the number of players
 */
int tf_team_size(int team, gedict_t *ignore)
{
	gedict_t *p;
	int count = 0;

	for (p = world; (p = find_plr(p));)
	{
		if ((p->team_no == team) && (p != ignore))
		{
			count++;
		}
	}

	return count;
}

/**
 * @brief The team that most needs another player.
 * @param player the player who will join it
 * @return the team
 */
static int tf_smallest_team(gedict_t *player)
{
	int best = 1;
	int team;

	for (team = 2; team <= tf_level()->teams; team++)
	{
		if (tf_team_size(team, player) < tf_team_size(best, player))
		{
			best = team;
		}
	}

	return best;
}

/**
 * @brief Put a player into a team, and ask for a class.
 * @param player the player
 * @param team the team, 0 for the one that has the fewest players
 */
void tf_join_team(gedict_t *player, int team)
{
	int colour;

	if ((team < 0) || (team > tf_level()->teams))
	{
		G_sprint(player, PRINT_HIGH, "There is no such team on this map\n");

		return;
	}

	if (!team)
	{
		team = tf_smallest_team(player);
	}

	if (team != player->team_no)
	{
		if (player->tf.playerclass != tfcNone)
		{
			tf_leave_play(player);
		}

		player->team_no = team;
		player->tf.next_class = tfcNone;
		player->tf.lives = tf_level()->lives[team] ? tf_level()->lives[team] : -1;

		colour = s_team_colours[team];
		tf_set_info(player, "team", tf_team_name(team));
		tf_update_look(player);
		stuffcmd_flags(player, STUFFCMD_IGNOREINDEMO, "team \"%s\"\ncolor %d %d\n", tf_team_name(team), colour, colour);
		G_bprint(PRINT_HIGH, "%s joins team %s\n", player->netname, redtext(tf_team_name(team)));
		k_nochange = 0;
	}

	if (tf_level()->bans[team] == -1)
	{
		tf_choose_class(player, tfcCivilian);

		return;
	}

	tf_open_menu(player, tfmClass);
}

/**
 * @brief Take a player who is playing out of play, as an observer.
 *
 * It counts as a death if the match is on, or changing team would be a way out
 * of a lost fight.
 *
 * @param player the player
 */
void tf_leave_play(gedict_t *player)
{
	player->tf.next_class = tfcNone;

	if (!ISDEAD(player))
	{
		player->deathtype = dtSUICIDE;
		T_Damage(player, player, player, 999999);
	}

	tf_remove_buildings(player);
	player->tf.playerclass = tfcNone;

	if (ISDEAD(player))
	{
		k_respawn(player, false);
	}
}

/**
 * @brief A player has connected: start from nothing, and choose a team if there is no choice.
 * @param player the player
 */
void tf_client_connect(gedict_t *player)
{
	int team;

	memset(&player->tf, 0, sizeof(player->tf));
	player->team_no = 0;
	player->tf.lives = -1;
	player->tf.scan_enemies = true;

	if (player->isBot)
	{
		tf_join_team(player, 0);
		tf_close_menu(player);
		player->tf.next_class = tf_class_legal(player->team_no, tfcSoldier) ? tfcSoldier : tfcRandom;

		return;
	}

	if (tf_level()->toggles & CC_TF_TOGGLE_AUTOTEAM)
	{
		tf_join_team(player, 0);

		return;
	}

	for (team = 1; team <= tf_level()->teams; team++)
	{
		if ((k_captains == 2) && streq(getteam(player), tf_team_name(team)))
		{
			tf_join_team(player, team);

			return;
		}
	}

	// until then the player must not count for a team of another name
	tf_set_info(player, "team", "");
	tf_open_menu(player, tfmTeam);
}

/**
 * @brief A player is leaving: remove what the player has in the world.
 * @param player the player
 */
void tf_client_disconnect(gedict_t *player)
{
	tf_death(player);
	tf_remove_buildings(player);
	tf_forget_player(player);
	memset(&player->tf, 0, sizeof(player->tf));
	player->team_no = 0;
}

/**
 * @brief Drop every reference to a player that is about to go.
 * @param player the player
 */
void tf_forget_player(gedict_t *player)
{
	gedict_t *e;
	gedict_t *next;

	for (e = nextent(world); e; e = next)
	{
		next = nextent(e);

		if (e->tf.infector == player)
		{
			e->tf.infector = world;
		}

		if (e->tf.igniter == player)
		{
			e->tf.igniter = world;
		}

		if ((e->tf.kind != tfeNone) && (e != player) && (PROG_TO_EDICT(e->s.v.owner) == player))
		{
			ent_remove(e);
		}
	}
}

/**
 * @brief Turn a player who has no class into an observer.
 * @param player the player
 */
static void tf_observe(gedict_t *player)
{
	gedict_t *spot = FindIntermission();

	player->s.v.takedamage = DAMAGE_NO;
	player->s.v.solid = SOLID_NOT;
	player->s.v.movetype = MOVETYPE_NONE;
	player->s.v.modelindex = 0;
	player->model = "";
	player->weaponmodel = "";
	player->vw_index = 0;
	player->s.v.weapon = 0;
	player->s.v.items = 0;
	player->s.v.currentammo = 0;
	player->s.v.armorvalue = 0;

	if (spot)
	{
		VectorCopy(spot->s.v.origin, player->s.v.origin);
		VectorCopy(spot->mangle, player->s.v.angles);
		setorigin(player, PASSVEC3(player->s.v.origin));
	}

	if (!player->tf.menu && player->tf.lives)
	{
		tf_open_menu(player, player->team_no ? tfmClass : tfmTeam);
	}
}

/**
 * @brief Forget what the last life left behind.
 * @param player the player
 */
static void tf_clear_life(gedict_t *player)
{
	tf_cure(player);
	player->tf.leg_damage = 0;
	player->tf.reload_done = 0;
	player->tf.primed = tfgNone;
	player->tf.throw_queued = false;
	player->tf.busy = tfbNothing;
	player->tf.busy_ent = NULL;
	player->tf.heat = 0;
	player->tf.aiming = false;
	player->tf.spin = tfsStill;
	player->tf.feigning = false;
	player->tf.disguise_class = player->tf.disguise_team = 0;
	player->tf.want_class = player->tf.want_team = 0;
	player->tf.disguise_time = 0;
	player->tf.overheal_next = 0;
	player->tf.regen_next = 0;
	player->tf.respawn_time = 0;
	tf_set_fov(player, 0);
}

/**
 * @brief The mode's part of PutClientInServer().
 * @param spot where the player spawns, for its item and message
 */
void tf_put_client(gedict_t *spot)
{
	tf_clear_life(self);

	if (self->tf.playerclass == tfcNone)
	{
		tf_observe(self);

		return;
	}

	tf_equip(self);
	tf_refresh_items(self);
	tf_update_look(self);
	tf_set_weapon();
	tf_update_speed(self);
	tf_spawn_point_used(spot, self);
}

/**
 * @brief Clear the field for the start of a match.
 */
void tf_match_start(void)
{
	gedict_t *e;
	gedict_t *next;

	for (e = nextent(world); e; e = next)
	{
		next = nextent(e);

		if ((e->ct == ctPlayer) || (e->tf.kind == tfeNone))
		{
			continue;
		}

		ent_remove(e);
	}

	for (e = world; (e = find_plr(e));)
	{
		e->tf.dispenser = e->tf.sentry = NULL;
		e->tf.lives = tf_level()->lives[e->team_no] ? tf_level()->lives[e->team_no] : -1;
	}

	tf_map_reset();
}

/**
 * @brief Whether a dead player has to wait before the next life.
 * @param player the player
 * @return whether respawning is refused for now
 */
qbool tf_respawn_denied(gedict_t *player)
{
	return tf_live() && (g_globalvars.time < player->tf.respawn_time);
}

/**
 * @brief How long the dead wait, from the map's toggle flags or the server's setting.
 * @return the time in seconds
 */
static float tf_respawn_delay(void)
{
	static const float s_delays[4] = { 0, 5, 10, 20 };
	float forced = cvar("k_tf_respawn_delay");

	return (forced > 0) ? forced : s_delays[(tf_level()->toggles >> 4) & 3];
}

/**
 * @brief A player has died, or leaves: let go of everything held.
 * @param player the player
 */
void tf_death(gedict_t *player)
{
	if (player->tf.playerclass == tfcNone)
	{
		return;
	}

	tf_drop_primed(player);
	tf_items_on_death(player);
	tf_cancel_busy(player);
	tf_cure(player);
	tf_set_fov(player, 0);
	player->tf.spin = tfsStill;
	player->tf.aiming = false;
	player->tf.feigning = false;
	player->tf.respawn_time = g_globalvars.time + tf_respawn_delay();

	if (tf_live() && (player->tf.lives > 0))
	{
		player->tf.lives--;
	}
}

/**
 * @brief Before a player moves: hold still those who may not move.
 * @param player the player
 */
void tf_player_pre_think(gedict_t *player)
{
	tf_update_speed(player);

	if (!tf_rooted(player))
	{
		return;
	}

	player->s.v.velocity[0] = player->s.v.velocity[1] = 0;
	player->s.v.velocity[2] = min(player->s.v.velocity[2], 0);
	player->s.v.button2 = 0;
	player->s.v.flags = (int)player->s.v.flags & ~FL_JUMPRELEASED;
}

/**
 * @brief After a player has moved: everything of the mode that takes time.
 * @param player the player
 */
void tf_player_post_think(gedict_t *player)
{
	tf_send_aliases(player);
	tf_menu_think(player);

	if (player->tf.playerclass == tfcNone)
	{
		return;
	}

	tf_status_think(player);

	if (ISDEAD(player))
	{
		tf_impulses();

		return;
	}

	tf_primed_think(player);

	if (ISDEAD(player))
	{
		return;
	}

	tf_busy_think(player);
	tf_disguise_think(player);
	tf_scan_think(player);
}

/**
 * @brief The points of a team, for KTX's own score displays.
 * @param name the team's name
 * @return its points; 0 for a team that is not one of ours
 */
int tf_team_score(const char *name)
{
	int team;

	for (team = 1; team <= CC_TF_MAX_TEAMS; team++)
	{
		if (streq(name, s_team_names[team]))
		{
			return tf_level()->scores[team] + ((tf_level()->toggles & CC_TF_TOGGLE_TEAMFRAGS) ? tf_team_frags(team) : 0);
		}
	}

	return 0;
}

/**
 * @brief The frags of a team's players together.
 * @param team the team
 * @return the sum
 */
int tf_team_frags(int team)
{
	gedict_t *p;
	int from = 0;
	int frags = 0;

	for (p = world; (p = find_plrghst(p, &from));)
	{
		if (streq(getteam(p), tf_team_name(team)))
		{
			frags += p->s.v.frags;
		}
	}

	return frags;
}

/**
 * @brief Print the points of the teams.
 * @param to the player to tell, or NULL for everyone
 */
void tf_print_scores(gedict_t *to)
{
	int team;

	for (team = 1; team <= tf_level()->teams; team++)
	{
		char *line = va("%-5s %d\n", redtext(tf_team_name(team)), tf_team_score(tf_team_name(team)));

		if (to)
		{
			G_sprint(to, PRINT_HIGH, "%s", line);
		}
		else
		{
			G_bprint(PRINT_HIGH, "%s", line);
		}
	}
}

/**
 * @brief End the match because a goal says so.
 */
void tf_end_match(void)
{
	EndMatch(0);
}
