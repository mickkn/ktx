/**
 * @file tf_spy.c
 * @brief Team Fortress: the spy's disguises and playing dead, and the scout's scanner.
 */

#include "g_local.h"

void DeathSound(void);

#define CC_TF_DISGUISE_TIME		4
#define CC_TF_FEIGN_CLEARANCE	64
#define CC_TF_SCAN_INTERVAL		2
#define CC_TF_SCAN_RANGE		1000
#define CC_TF_UNITS_PER_METRE	39.37

/**
 * @brief A spy starts to put on a disguise.
 * @param player the player
 * @param team team to show, 0 to leave that as it is
 * @param playerclass class to show, 0 to leave that as it is
 */
void tf_disguise(gedict_t *player, int team, int playerclass)
{
	if ((player->tf.playerclass != tfcSpy) || ISDEAD(player) || (team > tf_level()->teams))
	{
		return;
	}

	if (player->tf.item_effects & CC_TF_CARRY_NO_DISGUISE)
	{
		G_sprint(player, PRINT_HIGH, "You can't disguise yourself while carrying that\n");

		return;
	}

	if (!player->tf.disguise_time)
	{
		player->tf.want_team = player->tf.disguise_team;
		player->tf.want_class = player->tf.disguise_class;
	}

	if (team)
	{
		player->tf.want_team = (team == player->team_no) ? 0 : team;
	}

	if (playerclass)
	{
		player->tf.want_class = (playerclass == tfcSpy) ? 0 : playerclass;
	}

	player->tf.disguise_time = g_globalvars.time + CC_TF_DISGUISE_TIME;
	G_sprint(player, PRINT_HIGH, "Going undercover...\n");
}

/**
 * @brief Take a player's disguise off.
 * @param player the player
 */
void tf_drop_disguise(gedict_t *player)
{
	if (!player->tf.disguise_team && !player->tf.disguise_class && !player->tf.disguise_time)
	{
		return;
	}

	player->tf.disguise_team = player->tf.disguise_class = 0;
	player->tf.want_team = player->tf.want_class = 0;
	player->tf.disguise_time = 0;
	G_sprint(player, PRINT_HIGH, "Your disguise is gone\n");
	tf_update_look(player);
}

/**
 * @brief Finish a disguise once its time has come.
 * @param player the player
 */
void tf_disguise_think(gedict_t *player)
{
	if (!player->tf.disguise_time || (g_globalvars.time < player->tf.disguise_time))
	{
		return;
	}

	player->tf.disguise_time = 0;
	player->tf.disguise_team = player->tf.want_team;
	player->tf.disguise_class = player->tf.want_class;
	tf_update_look(player);
	G_sprint(player, PRINT_HIGH, "You now look like a %s of team %s\n",
				tf_class_info(player->tf.disguise_class ? player->tf.disguise_class : player->tf.playerclass)->name,
				tf_team_name(player->tf.disguise_team ? player->tf.disguise_team : player->team_no));
}

/**
 * @brief Whether an attacker stands behind a player, for the backstab.
 * @param attacker the attacker
 * @param targ the player
 * @return whether both look the same way
 */
qbool tf_is_behind(gedict_t *attacker, gedict_t *targ)
{
	vec3_t ahead;
	vec3_t yaw;

	if ((targ->ct != ctPlayer) || targ->tf.feigning)
	{
		return false;
	}

	SetVector(yaw, 0, targ->s.v.v_angle[1], 0);
	trap_makevectors(yaw);
	VectorCopy(g_globalvars.v_forward, ahead);
	SetVector(yaw, 0, attacker->s.v.v_angle[1], 0);
	trap_makevectors(yaw);

	return DotProduct(ahead, g_globalvars.v_forward) > 0.5;
}

/**
 * @brief Whether something keeps a spy who plays dead from getting up.
 * @param player the player
 * @return whether there is no room
 */
static qbool tf_feign_blocked(gedict_t *player)
{
	gedict_t *e;

	for (e = world; (e = findradius_ignore_solid(e, player->s.v.origin, CC_TF_FEIGN_CLEARANCE));)
	{
		if ((e == player) || (e->s.v.solid == SOLID_NOT) || (e->s.v.solid == SOLID_TRIGGER))
		{
			continue;
		}

		if ((e->ct == ctPlayer) || (e->tf.kind == tfeDetpack) || (e->tf.kind == tfeDispenser)
				|| (e->tf.kind == tfeSentry))
		{
			return true;
		}
	}

	return false;
}

/**
 * @brief Keep the pose of a player on the floor.
 */
static void tf_feign_hold(void)
{
	self->s.v.nextthink = g_globalvars.time + 0.1;

	if (self->tf.feigning && (self->s.v.frame < self->tf.ticks))
	{
		self->s.v.frame += 1;
	}
}

/**
 * @brief A spy gets up again.
 * @param player the player
 */
static void tf_unfeign(gedict_t *player)
{
	if (tf_feign_blocked(player))
	{
		G_sprint(player, PRINT_HIGH, "You can't get up, something is in the way\n");

		return;
	}

	player->tf.feigning = false;
	player->s.v.movetype = MOVETYPE_WALK;
	setsize(player, PASSVEC3(VEC_HULL_MIN), PASSVEC3(VEC_HULL_MAX));
	setorigin(player, PASSVEC3(player->s.v.origin));
	SetVector(player->s.v.view_ofs, 0, 0, 22);
	player->tf.weapon = (player->tf.weapon == tfwNone) ? tfwKnife : player->tf.weapon;
	tf_attack_finished(0.8);
	tf_set_weapon();
	tf_update_speed(player);
}

/**
 * @brief A spy plays dead, or gets up again.
 * @param player the player, who must be "self"
 * @param silent whether to fall without a sound
 */
void tf_feign(gedict_t *player, qbool silent)
{
	/** First and last frames of the ways to die. */
	static const int s_deaths[5][2] = { { 50, 60 }, { 61, 69 }, { 70, 84 }, { 85, 93 }, { 94, 102 } };
	int death = i_rnd(0, 4);

	if ((player->tf.playerclass != tfcSpy) || ISDEAD(player) || player->tf.busy)
	{
		return;
	}

	if (player->tf.feigning)
	{
		tf_unfeign(player);

		return;
	}

	if (!((int)player->s.v.flags & FL_ONGROUND) && (player->s.v.waterlevel < 2))
	{
		G_sprint(player, PRINT_HIGH, "You can't feign in the air\n");

		return;
	}

	if (tf_feign_blocked(player))
	{
		G_sprint(player, PRINT_HIGH, "Someone is too close for you to feign\n");

		return;
	}

	tf_items_on_feign(player);

	if (!silent)
	{
		DeathSound();
	}

	player->tf.feigning = true;
	player->s.v.movetype = MOVETYPE_TOSS;
	SetVector(player->s.v.view_ofs, 0, 0, 4);
	SetVector(player->s.v.velocity, 0, 0, 0);
	setsize(player, -16, -16, -24, 16, 16, -16);
	player->weaponmodel = "";
	player->vw_index = vw_enabled ? 9 : 0;
	player->s.v.frame = s_deaths[death][0];
	player->tf.ticks = s_deaths[death][1];
	player->client_nextthink = 0;
	player->think = (func_t) tf_feign_hold;
	player->s.v.nextthink = g_globalvars.time + 0.1;
	tf_update_speed(player);
}

/**
 * @brief Name what an entity is to a scanner.
 * @param player the scout
 * @param ent the entity
 * @param line where to write it
 * @param size size of that
 * @return whether the scanner shows it
 */
static qbool tf_scan_describe(gedict_t *player, gedict_t *ent, char *line, int size)
{
	int team = ent->team_no;
	int playerclass = ent->tf.playerclass;

	if (ent->ct == ctPlayer)
	{
		if (ISDEAD(ent) || ent->tf.feigning || (playerclass == tfcNone))
		{
			return false;
		}

		team = ent->tf.disguise_team ? ent->tf.disguise_team : team;
		playerclass = ent->tf.disguise_class ? ent->tf.disguise_class : playerclass;
		snprintf(line, size, "%s %s", tf_team_name(team), tf_class_info(playerclass)->name);
	}
	else if (ent->tf.kind == tfeSentry)
	{
		snprintf(line, size, "%s Sentry Gun", tf_team_name(team));
	}
	else if (streq(ent->classname, "item_tfgoal") && (ent->s.v.solid != SOLID_NOT))
	{
		snprintf(line, size, "%s", strnull(ent->netname) ? "Item" : ent->netname);

		return true;
	}
	else
	{
		return false;
	}

	return (team == player->team_no) ? player->tf.scan_friends : player->tf.scan_enemies;
}

/**
 * @brief A scout uses the scanner: report the nearest thing it finds.
 * @param player the player
 */
void tf_scan(gedict_t *player)
{
	char best[64];
	char line[64];
	gedict_t *found = NULL;
	gedict_t *e;
	vec3_t offset;
	float nearest = CC_TF_SCAN_RANGE;
	float distance;

	if ((player->tf.playerclass != tfcScout) || ISDEAD(player))
	{
		return;
	}

	best[0] = 0;

	for (e = world; (e = nextent(e));)
	{
		VectorSubtract(e->s.v.origin, player->s.v.origin, offset);
		distance = vlen(offset);

		if ((e != player) && (distance < nearest) && tf_scan_describe(player, e, line, sizeof(line)))
		{
			nearest = distance;
			found = e;
			strlcpy(best, line, sizeof(best));
		}
	}

	if (player->tf.scan_sound)
	{
		stuffcmd_flags(player, STUFFCMD_IGNOREINDEMO, "play misc/talk.wav\n");
	}

	if (!found)
	{
		if (!player->tf.scan_auto)
		{
			G_sprint(player, PRINT_HIGH, "Scanner: no blips\n");
		}

		return;
	}

	tf_point_out(player, found);
	G_sprint(player, PRINT_HIGH, "Scanner: %s, %d metres\n", best, (int)(nearest / CC_TF_UNITS_PER_METRE));
}

/**
 * @brief Scan again if the player's scanner is on automatic.
 * @param player the player
 */
void tf_scan_think(gedict_t *player)
{
	if (!player->tf.scan_auto || (player->tf.playerclass != tfcScout) || (g_globalvars.time < player->tf.scan_next))
	{
		return;
	}

	player->tf.scan_next = g_globalvars.time + CC_TF_SCAN_INTERVAL;
	tf_scan(player);
}

/**
 * @brief Draw a beam that only one player sees, from the player towards something.
 * @param player the player
 * @param targ what to point at
 */
void tf_point_out(gedict_t *player, gedict_t *targ)
{
	vec3_t dir;
	vec3_t end;

	VectorSubtract(targ->s.v.origin, player->s.v.origin, dir);
	VectorNormalize(dir);
	VectorMA(player->s.v.origin, 100, dir, end);

	g_globalvars.msg_entity = EDICT_TO_PROG(player);
	WriteByte(MSG_ONE, SVC_TEMPENTITY);
	WriteByte(MSG_ONE, TE_LIGHTNING1);
	WriteEntity(MSG_ONE, player);
	WriteCoord(MSG_ONE, player->s.v.origin[0]);
	WriteCoord(MSG_ONE, player->s.v.origin[1]);
	WriteCoord(MSG_ONE, player->s.v.origin[2]);
	WriteCoord(MSG_ONE, end[0]);
	WriteCoord(MSG_ONE, end[1]);
	WriteCoord(MSG_ONE, end[2]);
}
