/**
 * @file tf_class.c
 * @brief Team Fortress: the classes, what they carry, and changing class.
 */

#include "g_local.h"

#define CC_TF_W(weapon)			(1 << (weapon))

/** Classes, by tf_class_t. */
static const tf_class_info_t s_classes[tfcMAX] =
{
	{ "Observer", "", 100, 320, { 0, 0 }, { 0, 0 }, { 0, 0 }, 0, tfwNone, { 0, 0, 0, 0 }, { 0, 0, 0, 0 },
			{ tfgNone, tfgNone }, { 0, 0 }, { 0, 0 }, 0 },
	{ "Scout", "tf_scout", 75, 450, { 50, 25 }, { 0.3, 0.3 }, { 3, 0 },
			CC_TF_W(tfwAxe) | CC_TF_W(tfwShotgun) | CC_TF_W(tfwNailgun), tfwNailgun,
			{ 50, 200, 25, 100 }, { 25, 100, 0, 50 },
			{ tfgCaltrop, tfgConcussion }, { 2, 3 }, { 3, 3 }, 0 },
	{ "Sniper", "tf_snipe", 90, 300, { 50, 0 }, { 0.3, 0.3 }, { 3, 0 },
			CC_TF_W(tfwAxe) | CC_TF_W(tfwSniperRifle) | CC_TF_W(tfwAutoRifle) | CC_TF_W(tfwNailgun),
			tfwSniperRifle, { 75, 100, 25, 50 }, { 60, 50, 0, 0 },
			{ tfgHand, tfgFlare }, { 2, 3 }, { 4, 4 }, 0 },
	{ "Soldier", "tf_sold", 100, 240, { 200, 100 }, { 0.8, 0.8 }, { 31, 0 },
			CC_TF_W(tfwAxe) | CC_TF_W(tfwShotgun) | CC_TF_W(tfwSuperShotgun) | CC_TF_W(tfwRocketLauncher),
			tfwRocketLauncher, { 100, 100, 50, 50 }, { 50, 0, 10, 0 },
			{ tfgHand, tfgNail }, { 4, 1 }, { 4, 2 }, 0 },
	{ "Demolitions Man", "tf_demo", 90, 280, { 120, 50 }, { 0.6, 0.6 }, { 31, 4 },
			CC_TF_W(tfwAxe) | CC_TF_W(tfwShotgun) | CC_TF_W(tfwGrenadeLauncher) | CC_TF_W(tfwPipebombLauncher),
			tfwGrenadeLauncher, { 75, 50, 50, 50 }, { 30, 0, 20, 0 },
			{ tfgHand, tfgMirv }, { 4, 4 }, { 4, 4 }, 0 },
	{ "Combat Medic", "tf_medic", 90, 320, { 100, 50 }, { 0.6, 0.3 }, { 11, 0 },
			CC_TF_W(tfwMedikit) | CC_TF_W(tfwShotgun) | CC_TF_W(tfwSuperShotgun) | CC_TF_W(tfwSuperNailgun),
			tfwSuperNailgun, { 75, 150, 25, 50 }, { 50, 50, 0, 0 },
			{ tfgHand, tfgConcussion }, { 3, 2 }, { 4, 3 }, 100 },
	{ "Heavy Weapons Guy", "tf_hwguy", 100, 230, { 300, 150 }, { 0.8, 0.8 }, { 31, 0 },
			CC_TF_W(tfwAxe) | CC_TF_W(tfwShotgun) | CC_TF_W(tfwSuperShotgun) | CC_TF_W(tfwAssaultCannon),
			tfwAssaultCannon, { 200, 200, 25, 50 }, { 200, 0, 0, 30 },
			{ tfgHand, tfgMirv }, { 4, 1 }, { 4, 1 }, 0 },
	{ "Pyro", "tf_pyro", 100, 300, { 150, 50 }, { 0.6, 0.6 }, { 27, 16 },
			CC_TF_W(tfwAxe) | CC_TF_W(tfwShotgun) | CC_TF_W(tfwFlamethrower) | CC_TF_W(tfwIncendiary),
			tfwFlamethrower, { 40, 50, 60, 200 }, { 20, 0, 15, 120 },
			{ tfgHand, tfgNapalm }, { 1, 4 }, { 4, 4 }, 0 },
	{ "Spy", "tf_spy", 90, 300, { 100, 25 }, { 0.6, 0.6 }, { 27, 0 },
			CC_TF_W(tfwKnife) | CC_TF_W(tfwTranq) | CC_TF_W(tfwSuperShotgun) | CC_TF_W(tfwNailgun),
			tfwSuperShotgun, { 40, 100, 15, 30 }, { 40, 50, 0, 10 },
			{ tfgHand, tfgGas }, { 2, 2 }, { 4, 4 }, 0 },
	{ "Engineer", "tf_eng", 80, 300, { 50, 25 }, { 0.6, 0.3 }, { 31, 0 },
			CC_TF_W(tfwSpanner) | CC_TF_W(tfwRailgun) | CC_TF_W(tfwSuperShotgun), tfwRailgun,
			{ 50, 50, 30, 200 }, { 20, 25, 0, 100 },
			{ tfgHand, tfgEmp }, { 2, 2 }, { 4, 4 }, 0 },
	{ "Random", "", 100, 320, { 0, 0 }, { 0, 0 }, { 0, 0 }, 0, tfwNone, { 0, 0, 0, 0 }, { 0, 0, 0, 0 },
			{ tfgNone, tfgNone }, { 0, 0 }, { 0, 0 }, 0 },
	{ "Civilian", "base", 50, 240, { 0, 0 }, { 0, 0 }, { 0, 0 }, CC_TF_W(tfwAxe), tfwAxe, { 0, 0, 0, 0 },
			{ 0, 0, 0, 0 }, { tfgNone, tfgNone }, { 0, 0 }, { 0, 0 }, 0 },
};

/** Bit of each class in the class bans of info_tfdetect, by tf_class_t. */
static const int s_ban_bits[tfcMAX] = { 0, 1, 2, 4, 8, 16, 32, 64, 256, 512, 128, 0 };

/**
 * @brief The table entry of a class.
 * @param playerclass the class
 * @return its entry; that of the observer for a number out of range
 */
const tf_class_info_t *tf_class_info(int playerclass)
{
	if ((playerclass < 0) || (playerclass >= tfcMAX))
	{
		playerclass = tfcNone;
	}

	return &s_classes[playerclass];
}

/**
 * @brief The ammo a player has, as something that can be written to.
 * @param player the player, or a building or pack that holds ammo
 * @param ammo which ammo
 * @return the engine's field for it
 */
float *tf_ammo(gedict_t *player, tf_ammo_t ammo)
{
	switch (ammo)
	{
		case tfaShells:
			return &player->s.v.ammo_shells;

		case tfaNails:
			return &player->s.v.ammo_nails;

		case tfaRockets:
			return &player->s.v.ammo_rockets;

		default:
			return &player->s.v.ammo_cells;
	}
}

/**
 * @brief Give a player ammo, no more than the class can carry.
 * @param player the player
 * @param ammo which ammo
 * @param amount how much; negative to take it away
 * @return how much the player's ammo changed by
 */
float tf_give_ammo(gedict_t *player, tf_ammo_t ammo, float amount)
{
	const tf_class_info_t *info = tf_class_info(player->tf.playerclass);
	float *have = tf_ammo(player, ammo);
	float before = *have;

	*have = bound(0, before + amount, max(before, info->max_ammo[ammo]));

	return *have - before;
}

/**
 * @brief Give a player armour, no more and no better than the class can wear.
 * @param player the player
 * @param type share of the damage it takes
 * @param value how much
 * @param classes damage types it halves
 * @return whether the player took any of it
 */
qbool tf_give_armor(gedict_t *player, float type, float value, int classes)
{
	const tf_class_info_t *info = tf_class_info(player->tf.playerclass);

	type = min(type, info->armor_type[0]);
	value = min(value, info->armor[0]);

	if ((value <= 0) || ((player->s.v.armortype * player->s.v.armorvalue + 1.0e-6) >= (type * value)))
	{
		return false;
	}

	player->s.v.armortype = type;
	player->s.v.armorvalue = value;
	player->tf.armorclass = classes & info->armor_class[0];

	return true;
}

/**
 * @brief Give a player grenades, no more than the class can carry.
 * @param player the player
 * @param slot 0 or 1
 * @param count how many; negative to take them away
 * @return how many more the player has
 */
int tf_give_grenades(gedict_t *player, int slot, int count)
{
	const tf_class_info_t *info = tf_class_info(player->tf.playerclass);
	int before = player->tf.gren_count[slot];

	player->tf.gren_count[slot] = bound(0, before + count, max(before, info->gren_max[slot]));

	return player->tf.gren_count[slot] - before;
}

/**
 * @brief Whether the map and the server let a team play a class.
 * @param team the team, 1 to CC_TF_MAX_TEAMS
 * @param playerclass the class
 * @return whether it may be played
 */
qbool tf_class_legal(int team, int playerclass)
{
	const tf_level_t *level = tf_level();

	if ((team < 1) || (team > CC_TF_MAX_TEAMS) || (playerclass <= tfcNone) || (playerclass >= tfcMAX))
	{
		return false;
	}

	if (level->bans[team] == -1)
	{
		return playerclass == tfcCivilian;
	}

	if (playerclass == tfcCivilian)
	{
		return false;
	}

	return !((level->bans[0] | level->bans[team]) & s_ban_bits[playerclass]);
}

/**
 * @brief How many of a team play a class, for the class limits.
 * @param team the team
 * @param playerclass the class
 * @param ignore a player to leave out, or NULL
 * @return the number of players
 */
static int tf_class_count(int team, int playerclass, gedict_t *ignore)
{
	gedict_t *p;
	int count = 0;

	for (p = world; (p = find_plr(p));)
	{
		if ((p != ignore) && (p->team_no == team) && (p->tf.next_class == playerclass))
		{
			count++;
		}
	}

	return count;
}

/**
 * @brief Whether a team has as many of a class as the server allows.
 *
 * The limit is in the cvar "k_tf_limit_" and the first word of the class, for
 * instance k_tf_limit_sniper. 0 is no limit, and a negative number bans it.
 *
 * @param player the player who wants to play it
 * @param playerclass the class
 * @return whether there is no room for another
 */
qbool tf_class_full(gedict_t *player, int playerclass)
{
	static const char *s_limits[tfcMAX] =
	{ "", "scout", "sniper", "soldier", "demoman", "medic", "hwguy", "pyro", "spy", "engineer", "", "" };
	int limit;

	if (strnull(s_limits[playerclass]))
	{
		return false;
	}

	limit = cvar(va("k_tf_limit_%s", s_limits[playerclass]));

	return (limit < 0) || ((limit > 0) && (tf_class_count(player->team_no, playerclass, player) >= limit));
}

/**
 * @brief Pick a class at random from those the player may play.
 * @param player the player
 * @return the class; tfcSoldier if there is nothing to choose from
 */
static tf_class_t tf_random_class(gedict_t *player)
{
	int legal[tfcMAX];
	int count = 0;
	int i;

	for (i = tfcScout; i <= tfcEngineer; i++)
	{
		if (tf_class_legal(player->team_no, i) && !tf_class_full(player, i))
		{
			legal[count++] = i;
		}
	}

	return count ? (tf_class_t)legal[i_rnd(0, count - 1)] : tfcSoldier;
}

/**
 * @brief A player asks for a class.
 *
 * An observer starts playing at once. Anyone else changes with the next life.
 *
 * @param player the player
 * @param playerclass the class
 */
void tf_choose_class(gedict_t *player, int playerclass)
{
	if (!player->team_no)
	{
		tf_open_menu(player, tfmTeam);

		return;
	}

	if (!tf_class_legal(player->team_no, playerclass))
	{
		G_sprint(player, PRINT_HIGH, "Your team can't play that class on this map\n");

		return;
	}

	if (tf_class_full(player, playerclass))
	{
		G_sprint(player, PRINT_HIGH, "Your team has enough %ss\n", tf_class_info(playerclass)->name);

		return;
	}

	player->tf.next_class = (tf_class_t)playerclass;
	tf_close_menu(player);

	if (player->tf.playerclass == tfcNone)
	{
		if (player->tf.lives == 0)
		{
			G_sprint(player, PRINT_HIGH, "You have no lives left\n");

			return;
		}

		k_respawn(player, false);

		return;
	}

	G_sprint(player, PRINT_HIGH, "After dying you will return as %s\n", redtext((char *)tf_class_info(playerclass)->name));
}

/**
 * @brief Settle what a player who is about to spawn will play.
 * @param player the player
 */
void tf_take_next_class(gedict_t *player)
{
	tf_class_t next = player->tf.next_class;

	if (next == tfcRandom)
	{
		next = tf_random_class(player);
	}
	else if ((next != tfcNone) && !tf_class_legal(player->team_no, next))
	{
		next = player->tf.next_class = tfcNone;
	}

	if (player->tf.lives == 0)
	{
		next = tfcNone;
	}

	if ((next != player->tf.playerclass) && (player->tf.playerclass == tfcEngineer))
	{
		tf_remove_buildings(player);
	}

	player->tf.playerclass = next;
}

/**
 * @brief Hand a freshly spawned player the class's health, armour and weapons.
 * @param player the player
 */
void tf_equip(gedict_t *player)
{
	const tf_class_info_t *info = tf_class_info(player->tf.playerclass);
	int i;

	player->s.v.health = player->s.v.max_health = info->health;
	player->s.v.armorvalue = info->armor[1];
	player->s.v.armortype = info->armor[1] ? info->armor_type[1] : 0;
	player->tf.armorclass = info->armor[1] ? info->armor_class[1] : 0;

	for (i = 0; i < CC_TF_NUM_AMMO; i++)
	{
		*tf_ammo(player, (tf_ammo_t)i) = info->ammo[i];
	}

	for (i = 0; i < CC_TF_NUM_GREN_SLOTS; i++)
	{
		player->tf.gren_type[i] = info->gren_type[i];
		player->tf.gren_count[i] = info->gren_count[i];
	}

	for (i = 0; i < CC_TF_NUM_CLIPS; i++)
	{
		player->tf.clip_used[i] = 0;
	}

	player->tf.weapons = info->weapons;
	player->tf.weapon = player->tf.last_weapon = info->first_weapon;
	player->tf.medikit = info->medikit / 2;
	player->tf.detpacks = (player->tf.playerclass == tfcDemoman) ? 1 : 0;
}
