/**
 * @file tf_map.c
 * @brief Team Fortress: goals, goal items, timers and spawn points of the maps.
 *
 * Written from the map makers' documentation of Team Fortress (tfortmap.txt).
 */

#include "g_local.h"

char *G_NewString(const char *string);

float T_Heal(gedict_t *e, float healamount, float ignore);

#define CC_TF_ITEM_LINGER		120
#define CC_TF_MAX_NESTING		16
#define CC_TF_MAX_SPOTS			128

/** What the map and the match say about the teams. */
static tf_level_t s_level;

/** How deep goals are activating one another, to stop maps that go in circles. */
static int s_nesting = 0;

static qbool tf_activate(gedict_t *goal, gedict_t *ap, qbool bonus);
static void tf_do_work(gedict_t *ent, gedict_t *ap);

/**
 * @brief What the map says about the teams, and their scores.
 * @return the only one there is
 */
tf_level_t *tf_level(void)
{
	return &s_level;
}

/**
 * @brief Forget the last map. Called before the entities of a map spawn.
 */
void tf_level_init(void)
{
	memset(&s_level, 0, sizeof(s_level));
	s_nesting = 0;
}

/**
 * @brief The middle of an entity, which for a brush is not its origin.
 * @param ent the entity
 * @param org set to its middle
 */
void tf_center(gedict_t *ent, vec3_t org)
{
	int i;

	for (i = 0; i < 3; i++)
	{
		org[i] = ent->s.v.origin[i] + (ent->s.v.mins[i] + ent->s.v.maxs[i]) * 0.5;
	}
}

/**
 * @brief Whether an entity is a goal or a timer.
 * @param ent the entity
 * @return whether it is
 */
static qbool tf_is_goal(gedict_t *ent)
{
	return streq(ent->classname, "info_tfgoal") || streq(ent->classname, "info_tfgoal_timer");
}

/**
 * @brief Whether an entity is a goal item.
 * @param ent the entity
 * @return whether it is
 */
static qbool tf_is_item(gedict_t *ent)
{
	return streq(ent->classname, "item_tfgoal");
}

/**
 * @brief Find a goal by its number.
 * @param number the number
 * @return the goal, or NULL
 */
static gedict_t *tf_find_goal(int number)
{
	gedict_t *e;

	for (e = world; number && (e = nextent(e));)
	{
		if ((e->tfm.goal_no == number) && tf_is_goal(e))
		{
			return e;
		}
	}

	return NULL;
}

/**
 * @brief Find a goal item by its number.
 * @param number the number
 * @return the item, or NULL
 */
static gedict_t *tf_find_item(int number)
{
	gedict_t *e;

	for (e = world; number && (e = nextent(e));)
	{
		if ((e->tfm.goal_no == number) && tf_is_item(e))
		{
			return e;
		}
	}

	return NULL;
}

/**
 * @brief Whether all goals of a group are in a state.
 * @param group the group
 * @param state the state
 * @return whether they are; false for a group that has no goals
 */
static qbool tf_group_is(int group, int state)
{
	gedict_t *e;
	qbool any = false;

	for (e = world; (e = nextent(e));)
	{
		if ((e->tfm.group_no != group) || !tf_is_goal(e))
		{
			continue;
		}

		if (e->tfm.goal_state != state)
		{
			return false;
		}

		any = true;
	}

	return any;
}

/**
 * @brief Whether a player carries an item of a group.
 * @param player the player
 * @param group the group
 * @return whether there is one
 */
static qbool tf_carries_from_group(gedict_t *player, int group)
{
	gedict_t *e;

	for (e = world; (e = nextent(e));)
	{
		if ((e->tfm.carrier == player) && (e->tfm.goal_group == group) && tf_is_item(e))
		{
			return true;
		}
	}

	return false;
}

/**
 * @brief Whether a goal is in a state.
 * @param number the goal's number
 * @param state the state
 * @return whether it is; true if there is no such goal to ask
 */
static qbool tf_goal_is(int number, int state)
{
	gedict_t *goal = tf_find_goal(number);

	return !goal || (goal->tfm.goal_state == state);
}

/**
 * @brief Whether the goals and items elsewhere are as an entity wants them.
 * @param map what the entity wants
 * @return whether they are
 */
static qbool tf_world_criteria(tf_map_t *map)
{
	gedict_t *item;

	if ((map->if_goal_active && !tf_goal_is(map->if_goal_active, CC_TF_GOAL_ACTIVE))
			|| (map->if_goal_inactive && !tf_goal_is(map->if_goal_inactive, CC_TF_GOAL_INACTIVE))
			|| (map->if_goal_removed && !tf_goal_is(map->if_goal_removed, CC_TF_GOAL_REMOVED))
			|| (map->if_group_active && !tf_group_is(map->if_group_active, CC_TF_GOAL_ACTIVE))
			|| (map->if_group_inactive && !tf_group_is(map->if_group_inactive, CC_TF_GOAL_INACTIVE))
			|| (map->if_group_removed && !tf_group_is(map->if_group_removed, CC_TF_GOAL_REMOVED)))
	{
		return false;
	}

	if (map->if_item_moved && (item = tf_find_item(map->if_item_moved))
			&& (item->tfm.goal_state == CC_TF_GOAL_INACTIVE))
	{
		return false;
	}

	return !(map->if_item_not_moved && (item = tf_find_item(map->if_item_not_moved))
			&& (item->tfm.goal_state != CC_TF_GOAL_INACTIVE));
}

/**
 * @brief Whether a player is whom an entity wants.
 * @param ent the entity
 * @param ap the player, or world if there is none
 * @return whether the criteria are met
 */
static qbool tf_meets_criteria(gedict_t *ent, gedict_t *ap)
{
	tf_map_t *map = &ent->tfm;
	gedict_t *item;

	if (ap->ct == ctPlayer)
	{
		if ((ent->team_no && (ent->team_no != ap->team_no))
				|| (map->playerclass && (map->playerclass != (int)ap->tf.playerclass)))
		{
			return false;
		}

		if (map->items_allowed && (!(item = tf_find_item(map->items_allowed)) || (item->tfm.carrier != ap)))
		{
			return false;
		}

		if ((map->has_item_from_group && !tf_carries_from_group(ap, map->has_item_from_group))
				|| (map->hasnt_item_from_group && tf_carries_from_group(ap, map->hasnt_item_from_group)))
		{
			return false;
		}
	}

	return tf_world_criteria(map);
}

/**
 * @brief Whether a player may use a door, a button, a trigger or something to pick up.
 * @param ent the entity
 * @param player the player
 * @return whether the map lets the player
 */
qbool tf_can_use(gedict_t *ent, gedict_t *player)
{
	gedict_t *other_goal;

	if (tf_meets_criteria(ent, player))
	{
		return true;
	}

	if ((other_goal = tf_find_goal(ent->tfm.else_goal)))
	{
		tf_activate(other_goal, player, (ent->tfm.goal_result & CC_TF_RESULT_BONUSES) != 0);
	}

	return false;
}

/**
 * @brief Set where an entity is seen and touched, or that it isn't.
 * @param ent the goal or item
 * @param there whether it is there
 */
static void tf_show(gedict_t *ent, qbool there)
{
	if (there)
	{
		ent->s.v.solid = (ent->tfm.goal_activation & CC_TF_ACTIVATE_SOLID) && tf_is_item(ent) ? SOLID_BBOX : SOLID_TRIGGER;

		if (!strnull(ent->mdl))
		{
			setmodel(ent, ent->mdl);
		}

		setsize(ent, PASSVEC3(ent->tfm.goal_min), PASSVEC3(ent->tfm.goal_max));
	}
	else
	{
		ent->s.v.solid = SOLID_NOT;
		ent->s.v.modelindex = 0;
		ent->model = "";
	}

	setorigin(ent, PASSVEC3(ent->s.v.origin));
}

/**
 * @brief Put a goal into the inactive state, where players can activate it.
 * @param goal the goal
 */
static void tf_set_inactive(gedict_t *goal)
{
	goal->tfm.goal_state = CC_TF_GOAL_INACTIVE;
	goal->tfm.pending_ap = NULL;
	tf_show(goal, true);

	if (streq(goal->classname, "info_tfgoal_timer"))
	{
		goal->think = (func_t) tf_timer_think;
		goal->s.v.nextthink = g_globalvars.time + max(0.1, goal->search_time);
		goal->s.v.solid = SOLID_NOT;
	}
}

/**
 * @brief Put a goal into the removed state.
 * @param goal the goal
 */
static void tf_set_removed(gedict_t *goal)
{
	goal->tfm.goal_state = CC_TF_GOAL_REMOVED;
	goal->tfm.pending_ap = NULL;
	goal->s.v.nextthink = 0;
	tf_show(goal, false);
}

/**
 * @brief Think function of a goal that was active for a time.
 */
static void tf_goal_ends(void)
{
	tf_set_inactive(self);
}

/**
 * @brief Send the text of an entity to a group of players.
 * @param text the text, may be NULL
 * @param team the team
 * @param same whether those in the team are meant, or those who are not
 * @param ap the player it is about, who is left out
 * @param name put this before it, or NULL
 */
static void tf_say_team(const char *text, int team, qbool same, gedict_t *ap, const char *name)
{
	gedict_t *p;

	if (strnull(text))
	{
		return;
	}

	for (p = world; (p = find_plr(p));)
	{
		if ((p == ap) || ((p->team_no == team) != same))
		{
			continue;
		}

		if (name)
		{
			G_sprint(p, PRINT_HIGH, "%s%s", name, text);
		}
		else
		{
			G_centerprint(p, "%s", text);
		}
	}
}

/**
 * @brief Send out the messages of a goal or an item, and play its sound.
 * @param ent the goal or item
 * @param ap the player it is about, or world
 */
static void tf_announce(gedict_t *ent, gedict_t *ap)
{
	tf_map_t *map = &ent->tfm;

	if (!strnull(ent->noise))
	{
		sound((ap->ct == ctPlayer) ? ap : ent, CHAN_ITEM, ent->noise, 1, ATTN_NORM);
	}

	if (!strnull(map->broadcast))
	{
		G_cp2all("%s", map->broadcast);
	}

	if (ap->ct != ctPlayer)
	{
		return;
	}

	if (!strnull(ent->message))
	{
		G_centerprint(ap, "%s", ent->message);
	}

	if (!strnull(map->netname_broadcast))
	{
		G_bprint(PRINT_HIGH, "%s%s", ap->netname, map->netname_broadcast);
	}

	tf_say_team(map->team_broadcast, ap->team_no, true, ap, NULL);
	tf_say_team(map->netname_team_broadcast, ap->team_no, true, ap, ap->netname);

	if (map->owned_by && (map->owned_by != ap->team_no) && !strnull(map->owners_team_broadcast))
	{
		tf_say_team(map->owners_team_broadcast, map->owned_by, true, ap, NULL);
	}
	else
	{
		tf_say_team(map->non_team_broadcast, ap->team_no, false, ap, NULL);
	}

	if (map->owned_by && (map->owned_by != ap->team_no) && !strnull(map->netname_owners_broadcast))
	{
		tf_say_team(map->netname_owners_broadcast, map->owned_by, true, ap, ap->netname);
	}
	else
	{
		tf_say_team(map->netname_non_team_broadcast, ap->team_no, false, ap, ap->netname);
	}
}

/**
 * @brief Whether a goal or item affects a player.
 * @param ent the goal or item
 * @param ap who activated it, or world
 * @param player the player in question
 * @return whether it does
 */
static qbool tf_affects(gedict_t *ent, gedict_t *ap, gedict_t *player)
{
	int effects = ent->tfm.goal_effects;
	int only = ent->tfm.maxammo[tfaShells];
	int except = ent->tfm.maxammo[tfaNails];
	qbool by_ap = (effects & 15) != 0;
	vec3_t org;
	vec3_t offset;

	if (ent->t_length)
	{
		tf_center(ent, org);
		VectorSubtract(player->s.v.origin, org, offset);

		if (vlen(offset) > ent->t_length)
		{
			return false;
		}

		if (effects & CC_TF_EFFECT_WALL)
		{
			traceline(PASSVEC3(org), PASSVEC3(player->s.v.origin), true, ent);

			if (g_globalvars.trace_fraction != 1)
			{
				return false;
			}
		}

		if (!by_ap && !only && !except)
		{
			return true;
		}
	}

	if (effects & CC_TF_EFFECT_SAME_ENVIRONMENT)
	{
		tf_center(ent, org);

		if (trap_pointcontents(PASSVEC3(org)) != trap_pointcontents(PASSVEC3(player->s.v.origin)))
		{
			return false;
		}
	}

	if ((only && (player->team_no == only)) || (except && (player->team_no != except)))
	{
		return true;
	}

	if (ap->ct != ctPlayer)
	{
		return false;
	}

	return ((effects & 1) && (player == ap)) || ((effects & 2) && (player->team_no == ap->team_no))
			|| ((effects & 4) && (player->team_no != ap->team_no)) || ((effects & 8) && (player != ap));
}

/**
 * @brief Change a player's health, by a goal or an item.
 * @param player the player
 * @param source the goal or item
 * @param amount health to give, or to take if it is negative
 */
static void tf_change_health(gedict_t *player, gedict_t *source, float amount)
{
	if (amount > 0)
	{
		player->tf.leg_damage = 0;
		T_Heal(player, amount, 0);
	}
	else if (amount < 0)
	{
		tf_hurt(player, source, source, -amount, dtTF_GOAL);
	}
}

/**
 * @brief Give a player the powerups of a goal.
 * @param player the player
 * @param goal the goal
 */
static void tf_give_powerups(gedict_t *player, gedict_t *goal)
{
	float now = g_globalvars.time;

	if (goal->invincible_finished > 0)
	{
		player->s.v.items = (int)player->s.v.items | IT_INVULNERABILITY;
		player->invincible_time = 1;
		player->invincible_finished = now + goal->invincible_finished;
	}

	if (goal->invisible_finished > 0)
	{
		player->s.v.items = (int)player->s.v.items | IT_INVISIBILITY;
		player->invisible_time = 1;
		player->invisible_finished = now + goal->invisible_finished;
	}

	if (goal->super_damage_finished > 0)
	{
		player->s.v.items = (int)player->s.v.items | IT_QUAD;
		player->super_time = 1;
		player->super_damage_finished = now + goal->super_damage_finished;
	}

	if (goal->radsuit_finished > 0)
	{
		player->s.v.items = (int)player->s.v.items | IT_SUIT;
		player->rad_time = 1;
		player->radsuit_finished = now + goal->radsuit_finished;
	}
}

/**
 * @brief Give a player the bonuses of a goal or an item.
 * @param player the player
 * @param source the goal or item
 * @param sign 1 to give them, -1 to take back those of an item
 */
static void tf_give_bonuses(gedict_t *player, gedict_t *source, int sign)
{
	tf_map_t *map = &source->tfm;
	int i;

	for (i = 0; i < CC_TF_NUM_AMMO; i++)
	{
		tf_give_ammo(player, (tf_ammo_t)i, sign * *tf_ammo(source, (tf_ammo_t)i));
	}

	for (i = 0; i < CC_TF_NUM_GREN_SLOTS; i++)
	{
		tf_give_grenades(player, i, sign * map->no_grenades[i]);
	}

	if (player->tf.playerclass == tfcMedic)
	{
		player->tf.medikit = bound(0, player->tf.medikit + sign * map->ammo_medikit, tf_class_info(tfcMedic)->medikit);
	}

	if (player->tf.playerclass == tfcDemoman)
	{
		player->tf.detpacks = bound(0, player->tf.detpacks + sign * map->ammo_detpack, 1);
	}

	if ((sign > 0) && ((source->s.v.armorvalue > 0) || (source->s.v.armortype > 0)))
	{
		const tf_class_info_t *info = tf_class_info(player->tf.playerclass);

		player->s.v.armorvalue = bound(0, player->s.v.armorvalue + source->s.v.armorvalue, info->armor[0]);

		if (source->s.v.armortype > 0)
		{
			player->s.v.armortype = min(source->s.v.armortype, info->armor_type[0]);
		}

		if (map->armorclass)
		{
			player->tf.armorclass = map->armorclass & info->armor_class[0];
		}
	}
	else if (source->s.v.armorvalue)
	{
		player->s.v.armorvalue = max(0, player->s.v.armorvalue + sign * source->s.v.armorvalue);
	}

	if (map->lives && (player->tf.lives >= 0))
	{
		player->tf.lives = max(0, player->tf.lives + sign * map->lives);
	}

	player->s.v.frags += (sign > 0) ? source->s.v.frags : 0;
	tf_change_health(player, source, sign * map->health);
}

/**
 * @brief Do to one player all that a goal does.
 * @param goal the goal
 * @param player the player
 * @param bonus whether the player gets its bonuses, or only its items
 */
static void tf_apply_to_player(gedict_t *goal, gedict_t *player, qbool bonus)
{
	gedict_t *item;

	if ((player->tf.playerclass == tfcNone) || ISDEAD(player))
	{
		return;
	}

	if ((item = tf_find_item(goal->tfm.items)))
	{
		tf_item_give(item, player, (goal->tfm.goal_result & CC_TF_RESULT_NO_ITEM_RESULTS) == 0);
	}

	if ((item = tf_find_item((int)goal->axhitme)) && (item->tfm.carrier == player))
	{
		tf_item_take(item);
	}

	if (goal->tfm.goal_result & CC_TF_RESULT_NO_DISGUISE)
	{
		tf_drop_disguise(player);
	}

	if (bonus)
	{
		tf_give_bonuses(player, goal, 1);
		tf_give_powerups(player, goal);
	}

	if ((goal->tfm.goal_result & CC_TF_RESULT_RESPAWN) && !ISDEAD(player))
	{
		tf_items_on_death(player);
		k_respawn(player, false);
	}
}

/**
 * @brief Take the items of a group from everyone.
 * @param group the group
 */
static void tf_take_item_group(int group)
{
	gedict_t *e;

	for (e = world; (e = nextent(e));)
	{
		if ((e->tfm.goal_group == group) && e->tfm.carrier && tf_is_item(e))
		{
			tf_item_take(e);
		}
	}
}

/**
 * @brief Switch spawn points on or off.
 * @param number a spawn point's number, or its group
 * @param group whether it is a group
 * @param on whether to switch them on
 */
static void tf_switch_spawns(int number, qbool group, qbool on)
{
	gedict_t *e;

	for (e = world; number && (e = find(e, FOFCLSN, "info_player_teamspawn"));)
	{
		if ((group ? e->tfm.group_no : e->tfm.goal_no) == number)
		{
			e->tfm.goal_state = on ? CC_TF_GOAL_INACTIVE : CC_TF_GOAL_REMOVED;
		}
	}
}

/**
 * @brief Do one thing to every goal of a group.
 * @param group the group, 0 for none
 * @param action one of CC_TF_DO_*
 * @param ap the player on whose account it happens, or world
 */
static void tf_act_on_group(int group, int action, gedict_t *ap)
{
	gedict_t *e;

	for (e = world; group && (e = nextent(e));)
	{
		if ((e->tfm.group_no == group) && tf_is_goal(e))
		{
			tf_act_on_goal(e, action, ap, false);
		}
	}
}

/**
 * @brief Do one thing to a goal.
 * @param goal the goal, or NULL
 * @param action one of CC_TF_DO_*
 * @param ap the player on whose account it happens, or world
 * @param bonus for activating: whether the goal gives its bonuses
 */
void tf_act_on_goal(gedict_t *goal, int action, gedict_t *ap, qbool bonus)
{
	if (!goal)
	{
		return;
	}

	if (action == CC_TF_DO_ACTIVATE)
	{
		tf_activate(goal, ap, bonus);
	}
	else if (action == CC_TF_DO_INACTIVATE)
	{
		if ((goal->tfm.goal_state == CC_TF_GOAL_ACTIVE) || (goal->tfm.goal_state == CC_TF_GOAL_DELAYED))
		{
			tf_set_inactive(goal);
		}
	}
	else if (action == CC_TF_DO_REMOVE)
	{
		tf_set_removed(goal);
	}
	else if (goal->tfm.goal_state == CC_TF_GOAL_REMOVED)
	{
		tf_set_inactive(goal);
	}
}

/**
 * @brief Do what a goal, an item or a trigger does to goals, items and spawn points.
 *
 * Groups come first, so that a map can switch a whole group off and then one of
 * it on again.
 *
 * @param ent the entity
 * @param ap the player on whose account it happens, or world
 */
static void tf_do_work(gedict_t *ent, gedict_t *ap)
{
	tf_map_t map = ent->tfm; // the work can end in the entity itself
	qbool bonus = (map.goal_result & CC_TF_RESULT_BONUSES) != 0;
	gedict_t *item;

	if (map.all_active && tf_group_is(map.all_active, CC_TF_GOAL_ACTIVE))
	{
		tf_act_on_goal(tf_find_goal(map.last_impulse), CC_TF_DO_ACTIVATE, ap, bonus);
	}

	tf_act_on_group(map.activate_group_no, CC_TF_DO_ACTIVATE, ap);
	tf_act_on_group(map.inactivate_group_no, CC_TF_DO_INACTIVATE, ap);
	tf_act_on_group(map.remove_group_no, CC_TF_DO_REMOVE, ap);
	tf_act_on_group(map.restore_group_no, CC_TF_DO_RESTORE, ap);

	tf_act_on_goal(tf_find_goal(map.activate_goal_no), CC_TF_DO_ACTIVATE, ap, bonus);
	tf_act_on_goal(tf_find_goal(map.inactivate_goal_no), CC_TF_DO_INACTIVATE, ap, false);
	tf_act_on_goal(tf_find_goal(map.remove_goal_no), CC_TF_DO_REMOVE, ap, false);
	tf_act_on_goal(tf_find_goal(map.restore_goal_no), CC_TF_DO_RESTORE, ap, false);

	if ((item = tf_find_item(map.return_item_no)))
	{
		tf_item_return(item);
	}

	if (map.remove_item_group)
	{
		tf_take_item_group(map.remove_item_group);
	}

	tf_switch_spawns(map.remove_spawngroup, true, false);
	tf_switch_spawns(map.restore_spawngroup, true, true);
	tf_switch_spawns(map.remove_spawnpoint, false, false);
	tf_switch_spawns(map.restore_spawnpoint, false, true);
}

/**
 * @brief Give the teams the points of a goal.
 * @param goal the goal
 * @param ap who activated it, or world
 */
static void tf_score(gedict_t *goal, gedict_t *ap)
{
	int i;

	if (goal->count && (ap->ct == ctPlayer) && ap->team_no)
	{
		s_level.scores[ap->team_no] += goal->count;
		ap->ps.caps += (goal->count > 0) ? 1 : 0;
	}

	for (i = 0; i < CC_TF_MAX_TEAMS; i++)
	{
		s_level.scores[i + 1] += goal->tfm.increase_team[i];
	}

	k_nochange = 0; // have KTX's scoreboards look again
}

/**
 * @brief Fire what a goal targets, the way Quake's triggers do.
 * @param goal the goal
 * @param ap who activated it, or world
 */
static void tf_fire_targets(gedict_t *goal, gedict_t *ap)
{
	gedict_t *oldself = self;
	gedict_t *oldactivator = activator;
	string_t message = goal->message;
	float delay = goal->delay;

	if (strnull(goal->target) && strnull(goal->killtarget))
	{
		return;
	}

	self = goal;
	activator = ap;
	goal->message = "";
	goal->delay = 0;
	SUB_UseTargets();
	goal->message = message;
	goal->delay = delay;
	activator = oldactivator;
	self = oldself;
}

/**
 * @brief Settle what becomes of a goal that has done everything.
 * @param goal the goal
 */
static void tf_after_results(gedict_t *goal)
{
	if (goal->tfm.goal_state != CC_TF_GOAL_ACTIVE)
	{
		return; // its own results have changed it
	}

	if (goal->tfm.goal_result & CC_TF_RESULT_SINGLE)
	{
		tf_set_removed(goal);
	}
	else if (goal->wait > 0)
	{
		tf_show(goal, false);
		goal->think = (func_t) tf_goal_ends;
		goal->s.v.nextthink = g_globalvars.time + goal->wait;
	}
	else if (goal->wait < 0)
	{
		tf_show(goal, false);
	}
	else
	{
		tf_set_inactive(goal);
	}
}

/**
 * @brief Do everything that an activated goal does.
 * @param goal the goal
 * @param ap who activated it, or world
 * @param bonus whether the players get its bonuses, or only its items
 */
static void tf_do_results(gedict_t *goal, gedict_t *ap, qbool bonus)
{
	gedict_t *p;

	goal->tfm.goal_state = CC_TF_GOAL_ACTIVE;
	goal->tfm.pending_ap = NULL;
	tf_announce(goal, ap);
	tf_score(goal, ap);

	for (p = world; (p = find_plr(p));)
	{
		if (tf_affects(goal, ap, p)
				&& (!(goal->tfm.goal_effects & CC_TF_EFFECT_CHECK_EACH) || tf_meets_criteria(goal, p)))
		{
			tf_apply_to_player(goal, p, bonus);
		}
	}

	tf_do_work(goal, ap);
	tf_fire_targets(goal, ap);
	tf_after_results(goal);

	if (goal->tfm.goal_result & CC_TF_RESULT_END_GAME)
	{
		tf_end_match();
	}
}

/**
 * @brief Think function of a goal that waits before it does its work.
 */
static void tf_delayed_results(void)
{
	gedict_t *ap = self->tfm.pending_ap;

	if (!ap || ((ap != world) && (ap->ct != ctPlayer)))
	{
		ap = world;
	}

	s_nesting = 0;
	tf_do_results(self, ap, self->tfm.pending_bonus);
}

/**
 * @brief Activate a goal, without asking whether it may be.
 * @param goal the goal
 * @param ap who does it, or world
 * @param bonus whether the players get its bonuses, or only its items
 * @return whether it was activated
 */
static qbool tf_activate(gedict_t *goal, gedict_t *ap, qbool bonus)
{
	if (!tf_live() || (goal->tfm.goal_state == CC_TF_GOAL_ACTIVE) || (goal->tfm.goal_state == CC_TF_GOAL_DELAYED))
	{
		return false;
	}

	if (s_nesting >= CC_TF_MAX_NESTING)
	{
		G_cprint("TF: goal %d is part of a circle of goals\n", goal->tfm.goal_no);

		return false;
	}

	if (goal->tfm.delay_time > 0)
	{
		goal->tfm.goal_state = CC_TF_GOAL_DELAYED;
		goal->tfm.pending_ap = ap;
		goal->tfm.pending_bonus = bonus;
		goal->think = (func_t) tf_delayed_results;
		goal->s.v.nextthink = g_globalvars.time + goal->tfm.delay_time;

		return true;
	}

	s_nesting++;
	tf_do_results(goal, ap, bonus);
	s_nesting--;

	return true;
}

/**
 * @brief A player or a detpack tries to activate a goal.
 * @param goal the goal
 * @param ap the player
 * @return whether it was activated
 */
static qbool tf_try_activate(gedict_t *goal, gedict_t *ap)
{
	qbool met = tf_meets_criteria(goal, ap);
	gedict_t *other_goal;

	if (goal->tfm.goal_activation & CC_TF_ACTIVATE_REVERSE)
	{
		met = !met;
	}

	if (met)
	{
		return tf_activate(goal, ap, true);
	}

	if ((other_goal = tf_find_goal(goal->tfm.else_goal)))
	{
		tf_activate(other_goal, ap, (goal->tfm.goal_result & CC_TF_RESULT_BONUSES) != 0);
	}

	return false;
}

/**
 * @brief Touch function of a goal.
 */
static void tf_goal_touch(void)
{
	if ((other->ct != ctPlayer) || ISDEAD(other) || (other->tf.playerclass == tfcNone) || other->tf.feigning
			|| (self->tfm.goal_state != CC_TF_GOAL_INACTIVE)
			|| !(self->tfm.goal_activation & CC_TF_ACTIVATE_TOUCH))
	{
		return;
	}

	tf_try_activate(self, other);
}

/**
 * @brief Use function of a goal: a trigger fires it.
 */
static void tf_goal_use(void)
{
	tf_activate(self, activator ? activator : world, true);
}

/**
 * @brief A detpack has gone off near an entity that answers to detpacks.
 * @param detpack the detpack
 * @param ent the entity
 * @param owner whose detpack it is
 */
void tf_detpack_hits_goal(gedict_t *detpack, gedict_t *ent, gedict_t *owner)
{
	vec3_t org;

	tf_center(ent, org);
	traceline(PASSVEC3(detpack->s.v.origin), PASSVEC3(org), true, detpack);

	if ((g_globalvars.trace_fraction != 1) && (PROG_TO_EDICT(g_globalvars.trace_ent) != ent))
	{
		return;
	}

	if (!tf_is_goal(ent))
	{
		tf_spanner_hits_goal(owner, ent);
	}
	else if (ent->tfm.goal_state == CC_TF_GOAL_INACTIVE)
	{
		tf_try_activate(ent, owner);
	}
}

/**
 * @brief An engineer's spanner touches an entity that answers to spanners.
 * @param player the engineer
 * @param ent the entity
 */
void tf_spanner_hits_goal(gedict_t *player, gedict_t *ent)
{
	gedict_t *oldself = self;

	if (!tf_live())
	{
		return;
	}

	if (tf_is_goal(ent))
	{
		if (ent->tfm.goal_state == CC_TF_GOAL_INACTIVE)
		{
			tf_try_activate(ent, player);
		}

		return;
	}

	if (!ent->use || !tf_can_use(ent, player))
	{
		return;
	}

	self = ent;
	activator = player;
	((void (*)(void))(self->use))();
	self = oldself;
}

/**
 * @brief Think function of a timer.
 */
void tf_timer_think(void)
{
	self->s.v.nextthink = g_globalvars.time + max(0.1, self->search_time);

	if (!tf_live() || (self->tfm.goal_state != CC_TF_GOAL_INACTIVE))
	{
		return;
	}

	if ((self->tfm.goal_effects & CC_TF_EFFECT_CHECK_EACH) || tf_meets_criteria(self, world))
	{
		tf_activate(self, world, true);
	}
}

/**
 * @brief Whether a trigger or button works before the match, so that players can leave their spawn.
 *
 * Only one that does nothing but open doors which close again does: the match
 * has to start with the map as it was.
 *
 * @param ent the trigger or button
 * @return whether it works
 */
qbool tf_opens_before_match(gedict_t *ent)
{
	gedict_t *door = world;
	qbool found = false;

	if (!isTF() || match_in_progress || cvar("k_freeze"))
	{
		return false;
	}

	if (strnull(ent->target) || !strnull(ent->killtarget) || (ent->wait < 0))
	{
		return false;
	}

	while ((door = find(door, FOFS(targetname), ent->target)))
	{
		if (strneq(door->classname, "door") || (door->wait < 0)
				|| ((int)door->s.v.spawnflags & CC_TF_DOOR_TOGGLE))
		{
			return false;
		}

		found = true;
	}

	return found;
}

/**
 * @brief Do what a door, a button or another trigger does to goals.
 * @param ent the trigger
 * @param ap who set it off
 */
void tf_trigger_fired(gedict_t *ent, gedict_t *ap)
{
	if (!tf_live() || tf_is_goal(ent) || tf_is_item(ent))
	{
		return;
	}

	tf_do_work(ent, ap ? ap : world);
}

/* items */

/**
 * @brief Work out how the items a player carries affect the player all the time.
 * @param player the player
 */
void tf_refresh_items(gedict_t *player)
{
	gedict_t *e;

	player->tf.item_effects = 0;
	player->tf.item_power = 0;

	for (e = world; (e = nextent(e));)
	{
		if ((e->tfm.carrier != player) || !tf_is_item(e))
		{
			continue;
		}

		player->tf.item_effects |= (e->tfm.goal_activation & CC_TF_ITEM_GLOW) ? CC_TF_CARRY_GLOW : 0;
		player->tf.item_effects |= (e->tfm.goal_activation & CC_TF_ITEM_SLOW) ? CC_TF_CARRY_SLOW : 0;
		player->tf.item_effects |= (e->tfm.goal_result & CC_TF_RESULT_NO_DISGUISE) ? CC_TF_CARRY_NO_DISGUISE : 0;
		player->tf.item_power |= e->tfm.items & (IT_KEY1 | IT_KEY2);
		tf_give_powerups_while_carried(player, e);
	}

	tf_update_speed(player);
}

/**
 * @brief Keep up the powerups of an item that a player carries.
 * @param player the player
 * @param item the item
 */
void tf_give_powerups_while_carried(gedict_t *player, gedict_t *item)
{
	float forever = 100000;
	float times[4];

	times[0] = item->invincible_finished;
	times[1] = item->invisible_finished;
	times[2] = item->super_damage_finished;
	times[3] = item->radsuit_finished;

	item->invincible_finished = times[0] ? forever : 0;
	item->invisible_finished = times[1] ? forever : 0;
	item->super_damage_finished = times[2] ? forever : 0;
	item->radsuit_finished = times[3] ? forever : 0;
	tf_give_powerups(player, item);

	item->invincible_finished = times[0];
	item->invisible_finished = times[1];
	item->super_damage_finished = times[2];
	item->radsuit_finished = times[3];
}

/**
 * @brief Take an item off its carrier, with what it gave.
 * @param item the item
 */
static void tf_item_detach(gedict_t *item)
{
	gedict_t *carrier = item->tfm.carrier;
	gedict_t *p;
	float now = g_globalvars.time;

	item->tfm.carrier = NULL;

	if (!carrier)
	{
		return;
	}

	for (p = world; (p = find_plr(p));)
	{
		if ((item->tfm.goal_activation & CC_TF_ITEM_KEEP_RESULTS) || ISDEAD(p) || !tf_affects(item, carrier, p))
		{
			continue;
		}

		tf_give_bonuses(p, item, -1);
	}

	carrier->invincible_finished = item->invincible_finished ? now : carrier->invincible_finished;
	carrier->invisible_finished = item->invisible_finished ? now : carrier->invisible_finished;
	carrier->super_damage_finished = item->super_damage_finished ? now : carrier->super_damage_finished;
	carrier->radsuit_finished = item->radsuit_finished ? now : carrier->radsuit_finished;
	tf_refresh_items(carrier);
}

/**
 * @brief Put an item at its place at the base.
 * @param item the item
 */
static void tf_item_go_home(gedict_t *item)
{
	item->tfm.goal_state = CC_TF_GOAL_INACTIVE;
	item->s.v.movetype = MOVETYPE_NONE;
	item->s.v.nextthink = 0;
	item->touch = (func_t) tf_item_touch;
	SetVector(item->s.v.velocity, 0, 0, 0);
	VectorCopy(item->tfm.home, item->s.v.origin);
	VectorCopy(item->tfm.home_angles, item->s.v.angles);
	item->s.v.effects = (item->tfm.goal_activation & CC_TF_ITEM_LIES_GLOWING) ? EF_DIMLIGHT : 0;
	tf_show(item, true);
}

/**
 * @brief Return an item to its base, and say so.
 * @param item the item
 */
void tf_item_return(gedict_t *item)
{
	gedict_t *restored = tf_find_goal(item->tfm.impulse);
	int owners = item->tfm.owned_by;

	if (item->tfm.goal_state == CC_TF_GOAL_INACTIVE)
	{
		return;
	}

	tf_item_detach(item);
	tf_item_go_home(item);
	sound(item, CHAN_ITEM, "items/itembk2.wav", 1, ATTN_NORM);
	tf_say_team(item->noise3, owners, true, NULL, "");
	tf_say_team(item->noise4, owners, false, NULL, "");

	if (restored)
	{
		tf_activate(restored, world, false);
	}
}

/**
 * @brief Take an item out of the game until a goal returns or gives it.
 * @param item the item
 */
static void tf_item_vanish(gedict_t *item)
{
	tf_item_detach(item);
	item->tfm.goal_state = CC_TF_GOAL_REMOVED;
	item->s.v.nextthink = 0;
	tf_show(item, false);
}

/**
 * @brief A goal takes an item from its carrier.
 * @param item the item
 */
void tf_item_take(gedict_t *item)
{
	if (item->tfm.goal_activation & CC_TF_ITEM_RETURN_ON_GOAL)
	{
		tf_item_return(item);
	}
	else
	{
		tf_item_vanish(item);
	}
}

/**
 * @brief Think function of an item that lies about: nobody has come for it.
 */
static void tf_item_expires(void)
{
	if (self->tfm.goal_activation & CC_TF_ITEM_RETURN_ON_REMOVE)
	{
		tf_item_return(self);
	}
	else
	{
		tf_item_vanish(self);
	}
}

/**
 * @brief Let an item fall where its carrier is.
 * @param item the item
 * @param tossed whether the carrier throws it, rather than dies
 */
static void tf_item_drop(gedict_t *item, qbool tossed)
{
	gedict_t *carrier = item->tfm.carrier;
	tf_map_t *map = &item->tfm;

	tf_item_detach(item);
	map->goal_state = CC_TF_GOAL_DELAYED;
	VectorCopy(carrier->s.v.origin, item->s.v.origin);
	item->s.v.origin[2] -= 8;
	item->s.v.movetype = MOVETYPE_TOSS;
	SetVector(item->s.v.velocity, 0, 0, 100);
	item->s.v.effects = (map->goal_activation & CC_TF_ITEM_LIES_GLOWING) ? EF_DIMLIGHT : 0;
	tf_show(item, true);

	if (tossed)
	{
		trap_makevectors(carrier->s.v.v_angle);
		VectorScale(g_globalvars.v_forward, 400, item->s.v.velocity);
		item->s.v.velocity[2] += 100;
	}

	// the one who let go of it is not to pick it up at once
	item->tfm.pending_ap = carrier;
	item->dmgtime = g_globalvars.time + (tossed ? 1.5 : 0.1);

	if (map->goal_activation & CC_TF_ITEM_EXPIRES)
	{
		item->think = (func_t) tf_item_expires;
		item->s.v.nextthink = g_globalvars.time + (item->pausetime ? item->pausetime : CC_TF_ITEM_LINGER);
	}

	tf_say_team(map->team_drop, map->owned_by, true, NULL, NULL);
	tf_say_team(map->non_team_drop, map->owned_by, false, NULL, NULL);
	tf_say_team(map->netname_team_drop, map->owned_by, true, NULL, carrier->netname);
	tf_say_team(map->netname_non_team_drop, map->owned_by, false, NULL, carrier->netname);
}

/**
 * @brief A player dies: settle what becomes of each item carried.
 * @param player the player
 */
void tf_items_on_death(gedict_t *player)
{
	gedict_t *e;

	for (e = world; (e = nextent(e));)
	{
		int flags = e->tfm.goal_activation;

		if ((e->tfm.carrier != player) || !tf_is_item(e))
		{
			continue;
		}

		if ((flags & CC_TF_ITEM_KEEP) && (player->ct == ctPlayer) && !intermission_running && player->k_accepted)
		{
			continue;
		}

		if (flags & CC_TF_ITEM_RETURN_ON_DROP)
		{
			tf_item_return(e);
		}
		else if (flags & CC_TF_ITEM_DROP)
		{
			tf_item_drop(e, false);
		}
		else
		{
			tf_item_take(e);
		}
	}
}

/**
 * @brief A spy plays dead, and lets go of what a dead player would drop.
 * @param player the player
 */
void tf_items_on_feign(gedict_t *player)
{
	tf_items_on_death(player);
}

/**
 * @brief A player throws away the items that the map lets players drop.
 * @param player the player
 */
void tf_drop_items(gedict_t *player)
{
	gedict_t *e;

	for (e = world; (e = nextent(e));)
	{
		if ((e->tfm.carrier == player) && tf_is_item(e) && (e->tfm.goal_activation & CC_TF_ITEM_CAN_DROP))
		{
			tf_item_drop(e, true);
		}
	}
}

/**
 * @brief Whether all items of a group are being carried.
 * @param group the group
 * @param player by this player, or NULL for anyone
 * @return whether they are
 */
static qbool tf_item_group_carried(int group, gedict_t *player)
{
	gedict_t *e;
	qbool any = false;

	for (e = world; (e = nextent(e));)
	{
		if ((e->tfm.goal_group != group) || !tf_is_item(e))
		{
			continue;
		}

		if (!e->tfm.carrier || (player && (e->tfm.carrier != player)))
		{
			return false;
		}

		any = true;
	}

	return any;
}

/**
 * @brief Give an item to a player.
 * @param item the item
 * @param player the player
 * @param results whether it has its effects on goals and players
 */
void tf_item_give(gedict_t *item, gedict_t *player, qbool results)
{
	gedict_t *p;

	if (item->tfm.carrier == player)
	{
		return;
	}

	tf_item_detach(item);
	item->tfm.carrier = player;
	item->tfm.goal_state = CC_TF_GOAL_ACTIVE;
	item->s.v.nextthink = 0;
	item->s.v.movetype = MOVETYPE_NONE;
	tf_show(item, false);
	tf_announce(item, player);
	player->ps.pickups++;

	for (p = world; results && (p = find_plr(p));)
	{
		if ((p->tf.playerclass != tfcNone) && !ISDEAD(p) && tf_affects(item, player, p))
		{
			tf_give_bonuses(p, item, 1);
		}
	}

	if (item->tfm.goal_result & CC_TF_RESULT_NO_DISGUISE)
	{
		tf_drop_disguise(player);
	}

	tf_refresh_items(player);

	if (results)
	{
		tf_do_work(item, player);
	}

	if ((int)item->distance && tf_item_group_carried((int)item->distance, NULL))
	{
		tf_act_on_goal(tf_find_goal((int)item->pain_finished), CC_TF_DO_ACTIVATE, player, true);
	}

	if ((int)item->speed && tf_item_group_carried((int)item->speed, player))
	{
		tf_act_on_goal(tf_find_goal((int)item->attack_finished), CC_TF_DO_ACTIVATE, player, true);
	}
}

/**
 * @brief Touch function of an item.
 */
void tf_item_touch(void)
{
	qbool met;
	gedict_t *other_goal;

	if (!tf_live() || (other->ct != ctPlayer) || ISDEAD(other) || (other->tf.playerclass == tfcNone)
			|| other->tf.feigning || self->tfm.carrier)
	{
		return;
	}

	if ((self->tfm.pending_ap == other) && (g_globalvars.time < self->dmgtime))
	{
		return;
	}

	met = tf_meets_criteria(self, other);

	if (self->tfm.goal_activation & CC_TF_ITEM_REVERSE)
	{
		met = !met;
	}

	if (met)
	{
		tf_item_give(self, other, true);
	}
	else if ((other_goal = tf_find_goal(self->tfm.else_goal)))
	{
		tf_activate(other_goal, other, (self->tfm.goal_result & CC_TF_RESULT_BONUSES) != 0);
	}
}

/**
 * @brief Tell a player where the items are that the map says to report.
 * @param player the player
 */
void tf_flag_info(gedict_t *player)
{
	gedict_t *detect = s_level.detect;
	int i;

	if (!detect)
	{
		return;
	}

	for (i = 0; i < CC_TF_NUM_STATUS; i++)
	{
		gedict_t *item = tf_find_item(detect->tfm.display_item[i]);
		tf_map_t *map;
		qbool own;
		const char *text;

		if (!item)
		{
			continue;
		}

		own = item->tfm.owned_by == player->team_no;
		map = (strnull(item->tfm.team_str_home) && strnull(item->tfm.non_team_str_home)) ? &detect->tfm : &item->tfm;

		if (item->tfm.carrier)
		{
			text = own ? map->team_str_carried : map->non_team_str_carried;
			G_sprint(player, PRINT_HIGH, "%s %s\n", strnull(text) ? item->netname : text, item->tfm.carrier->netname);
		}
		else if (item->tfm.goal_state == CC_TF_GOAL_INACTIVE)
		{
			text = own ? map->team_str_home : map->non_team_str_home;
			G_sprint(player, PRINT_HIGH, "%s\n", strnull(text) ? va("%s: at base", item->netname) : text);
		}
		else
		{
			text = own ? map->team_str_moved : map->non_team_str_moved;
			G_sprint(player, PRINT_HIGH, "%s\n", strnull(text) ? va("%s: not at base", item->netname) : text);
		}
	}
}

/* spawning */

/**
 * @brief Whether a spawn point can be used by a player.
 * @param spot the spawn point
 * @param player the player
 * @return whether the map says so
 */
static qbool tf_spot_usable(gedict_t *spot, gedict_t *player)
{
	return (spot->tfm.goal_state != CC_TF_GOAL_REMOVED) && tf_meets_criteria(spot, player);
}

/**
 * @brief Whether someone stands on a spawn point.
 * @param spot the spawn point
 * @param player the player who wants to spawn there
 * @return whether it is taken
 */
static qbool tf_spot_taken(gedict_t *spot, gedict_t *player)
{
	gedict_t *p;
	vec3_t offset;

	for (p = world; (p = find_plr(p));)
	{
		VectorSubtract(p->s.v.origin, spot->s.v.origin, offset);

		if ((p != player) && !ISDEAD(p) && (p->tf.playerclass != tfcNone) && (vlen(offset) < 64))
		{
			return true;
		}
	}

	return false;
}

/**
 * @brief Choose where a player spawns.
 * @param player the player
 * @return the spawn point, or NULL if the map has none for the player's team
 */
gedict_t *tf_select_spawn(gedict_t *player)
{
	gedict_t *spots[CC_TF_MAX_SPOTS];
	gedict_t *e;
	int count = 0;
	int first;
	int i;

	// the map may have spawn points for one class
	tf_take_next_class(player);

	if (player->tf.playerclass == tfcNone)
	{
		return NULL;
	}

	for (e = world; (count < CC_TF_MAX_SPOTS) && (e = find(e, FOFCLSN, "info_player_teamspawn"));)
	{
		if (tf_spot_usable(e, player))
		{
			spots[count++] = e;
		}
	}

	if (!count)
	{
		return NULL;
	}

	first = i_rnd(0, count - 1);

	for (i = 0; i < count; i++)
	{
		if (!tf_spot_taken(spots[(first + i) % count], player))
		{
			return spots[(first + i) % count];
		}
	}

	return spots[first];
}

/**
 * @brief A player has spawned: hand over what the spawn point has.
 * @param spot the spawn point
 * @param player the player
 */
void tf_spawn_point_used(gedict_t *spot, gedict_t *player)
{
	gedict_t *item;

	if (!spot || strneq(spot->classname, "info_player_teamspawn") || !tf_live())
	{
		return;
	}

	if (!strnull(spot->message) && (!spot->tfm.used || (spot->tfm.goal_activation & 2)))
	{
		G_centerprint(player, "%s", spot->message);
	}

	if ((item = tf_find_item(spot->tfm.items)) && (!spot->tfm.used || (spot->tfm.goal_activation & 1)))
	{
		tf_item_give(item, player, true);
	}

	spot->tfm.used = true;

	if (spot->tfm.goal_effects & 1)
	{
		spot->tfm.goal_state = CC_TF_GOAL_REMOVED;
	}
}

/**
 * @brief Put all goals, items and spawn points back to how the map starts.
 */
void tf_map_reset(void)
{
	gedict_t *e;

	memset(s_level.scores, 0, sizeof(s_level.scores));
	k_nochange = 0;

	for (e = world; (e = nextent(e));)
	{
		if (tf_is_item(e))
		{
			e->tfm.carrier = NULL;
			tf_item_go_home(e);

			if (e->tfm.start_state == CC_TF_GOAL_REMOVED)
			{
				tf_item_vanish(e);
			}
		}
		else if (tf_is_goal(e))
		{
			tf_set_inactive(e);

			if (e->tfm.start_state == CC_TF_GOAL_REMOVED)
			{
				tf_set_removed(e);
			}
			else if (e->tfm.start_state == CC_TF_GOAL_ACTIVE)
			{
				tf_show(e, false);
				e->tfm.goal_state = CC_TF_GOAL_ACTIVE;
			}
		}
		else if (streq(e->classname, "info_player_teamspawn"))
		{
			e->tfm.goal_state = e->tfm.start_state;
			e->tfm.used = false;
		}
	}

	for (e = world; (e = find_plr(e));)
	{
		tf_refresh_items(e);
	}
}

/**
 * @brief Leave an entity out if the map wants it for another skill.
 * @return whether the entity "self" has been removed
 */
static qbool tf_wrong_skill(void)
{
	int low = (self->tfm.ex_skill_min == -1) ? 0 : self->tfm.ex_skill_min;
	int high = (self->tfm.ex_skill_max == -1) ? 0 : self->tfm.ex_skill_max;

	if ((self->tfm.ex_skill_min && (skill < low)) || (self->tfm.ex_skill_max && (skill > high)))
	{
		ent_remove(self);

		return true;
	}

	return false;
}

/**
 * @brief Find the model a goal or item asks for, as maps get the path wrong in many ways.
 *
 * Some ask for "models/flag.mdl", "/progs/flag.mdl" or "progs\\Flag.MDL". What isn't
 * found as it is gets looked for in progs, in lower case. If it isn't there
 * either, items look like a flag and packs like a backpack, so that they can be seen.
 *
 * @param name the model the map asks for
 * @param is_item whether it is for an item
 * @return the model to use
 */
static char *tf_find_model(char *name, qbool is_item)
{
	char path[MAX_QPATH] = "progs/";
	int start = strlen(path);
	int len = start;
	char *from;

	// the server may find a file with a backslash, but the clients' downloads don't
	if ((name[0] == '*') || (!strchr(name, '\\') && can_exec(name)))
	{
		return name;
	}

	for (from = name; *from; from++)
	{
		if ((*from == '/') || (*from == '\\') || (*from == ' '))
		{
			len = start; // only what follows is the name of the file
		}
		else if (len < (int)sizeof(path) - 1)
		{
			path[len++] = ((*from >= 'A') && (*from <= 'Z')) ? (*from - 'A' + 'a') : *from;
		}
	}

	path[len] = 0;

	if (can_exec(path))
	{
		return G_NewString(path);
	}

	if (is_item)
	{
		return tf_asset(tfxFlag);
	}

	return strstr(path, "pack") ? "progs/backpack.mdl" : name;
}

/**
 * @brief Set up what goals and items have in common, for the entity "self".
 */
static void tf_setup_goal(void)
{
	tf_map_t *map = &self->tfm;

	// a goal must not look alive to the rest of the code
	map->health = self->s.v.health;
	self->s.v.health = 0;
	map->items = self->s.v.items;
	self->s.v.items = 0;
	map->impulse = self->s.v.impulse;
	self->s.v.impulse = 0;

	if (!strnull(self->noise))
	{
		trap_precache_sound(self->noise);
	}

	if (!strnull(self->mdl))
	{
		self->mdl = tf_find_model(self->mdl, tf_is_item(self));
		trap_precache_model(self->mdl);
	}

	if (!map->goal_min[0] && !map->goal_min[1] && !map->goal_min[2] && !map->goal_max[0] && !map->goal_max[1]
			&& !map->goal_max[2])
	{
		SetVector(map->goal_min, -16, -16, -24);
		SetVector(map->goal_max, 16, 16, 32);
	}

	map->start_state = map->goal_state ? map->goal_state : CC_TF_GOAL_INACTIVE;
	map->goal_state = map->start_state;
	VectorCopy(self->s.v.angles, map->home_angles);
	self->s.v.movetype = MOVETYPE_NONE;
	self->think = (func_t) tf_settle;
	self->s.v.nextthink = g_globalvars.time + 0.2;
}

/**
 * @brief Think function of a goal or item that has just spawned: let it find its place.
 */
void tf_settle(void)
{
	if (self->tfm.goal_activation & CC_TF_ACTIVATE_DROP)
	{
		setsize(self, PASSVEC3(self->tfm.goal_min), PASSVEC3(self->tfm.goal_max));
		self->s.v.movetype = MOVETYPE_TOSS;
		self->s.v.origin[2] += 6;

		if (!droptofloor(self))
		{
			G_cprint("TF: %s %d fell out of the map\n", self->classname, self->tfm.goal_no);
		}

		self->s.v.movetype = MOVETYPE_NONE;
	}

	VectorCopy(self->s.v.origin, self->tfm.home);
	self->s.v.nextthink = 0;

	if (tf_is_item(self))
	{
		tf_item_go_home(self);
	}
	else
	{
		tf_set_inactive(self);
	}

	if (self->tfm.start_state == CC_TF_GOAL_REMOVED)
	{
		self->tfm.goal_state = CC_TF_GOAL_REMOVED;
		self->s.v.nextthink = 0;
		tf_show(self, false);
	}
}

/**
 * @brief Spawn function of info_tfgoal.
 */
void SP_info_tfgoal(void)
{
	if (!isTF() || tf_wrong_skill())
	{
		if (!isTF())
		{
			ent_remove(self);
		}

		return;
	}

	self->classname = "info_tfgoal";
	tf_setup_goal();
	self->touch = (func_t) tf_goal_touch;
	self->use = (func_t) tf_goal_use;
}

/**
 * @brief Spawn function of info_tfgoal_timer.
 */
void SP_info_tfgoal_timer(void)
{
	if (!isTF() || tf_wrong_skill())
	{
		if (!isTF())
		{
			ent_remove(self);
		}

		return;
	}

	self->classname = "info_tfgoal_timer";
	tf_setup_goal();
	self->use = (func_t) tf_goal_use;
}

/**
 * @brief The mode's part of the spawn function of item_tfgoal.
 */
void tf_spawn_item(void)
{
	if (tf_wrong_skill())
	{
		return;
	}

	if (strnull(self->mdl))
	{
		self->mdl = "progs/w_s_key.mdl";
	}

	tf_setup_goal();
	self->touch = (func_t) tf_item_touch;
}

/**
 * @brief The mode's part of the spawn function of info_player_teamspawn.
 */
void tf_spawn_teamspawn(void)
{
	if (tf_wrong_skill())
	{
		return;
	}

	self->classname = "info_player_teamspawn";
	self->tfm.items = self->s.v.items;
	self->s.v.items = 0;
	self->tfm.start_state = self->tfm.goal_state ? self->tfm.goal_state : CC_TF_GOAL_INACTIVE;
	self->tfm.goal_state = self->tfm.start_state;

	if ((self->team_no >= 1) && (self->team_no <= CC_TF_MAX_TEAMS))
	{
		s_level.teams = max(s_level.teams, self->team_no);
	}
}

/**
 * @brief Spawn function of info_tfdetect, which says how a map is played.
 */
void SP_info_tfdetect(void)
{
	int i;

	if (!isTF())
	{
		ent_remove(self);

		return;
	}

	s_level.detect = self;
	s_level.toggles = self->s.v.impulse;
	s_level.bans[0] = self->tfm.playerclass;

	for (i = 0; i < CC_TF_MAX_TEAMS; i++)
	{
		s_level.bans[i + 1] = self->tfm.maxammo[i];
		s_level.lives[i + 1] = *tf_ammo(self, (tf_ammo_t)i);
	}

	if (!strnull(self->message))
	{
		tf_map_commands(self->message);
	}
}

/**
 * @brief Carry out what a map wants on the console. Only physics settings are let through.
 * @param text the commands, one to a line
 */
void tf_map_commands(const char *text)
{
	static const char *s_allowed[] =
	{ "sv_gravity", "sv_friction", "sv_maxspeed", "sv_accelerate", "sv_airaccelerate", "sv_waterfriction",
			"sv_wateraccelerate", "sv_stopspeed" };
	char line[128];
	char name[64];
	float value;
	int length;
	int i;

	while (*text)
	{
		for (length = 0; *text && (*text != '\n') && (*text != ';'); text++)
		{
			if (length < (int)sizeof(line) - 1)
			{
				line[length++] = *text;
			}
		}

		line[length] = 0;
		text += (*text != 0);

		for (i = 0; (i < length) && (line[i] == ' '); i++)
		{
			; // empty
		}

		if ((length - i >= (int)sizeof(name)) || (sscanf(line + i, "%s %f", name, &value) != 2))
		{
			continue;
		}

		for (i = 0; i < (int)(sizeof(s_allowed) / sizeof(s_allowed[0])); i++)
		{
			if (streq(name, s_allowed[i]))
			{
				trap_cvar_set_float(name, value);
			}
		}
	}
}

/**
 * @brief Settle the number of teams once all entities have spawned.
 */
void tf_level_spawned(void)
{
	if (!s_level.teams)
	{
		s_level.teams = 2;
	}
}
