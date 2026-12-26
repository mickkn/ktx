/**
 * @file tf_commands.c
 * @brief Team Fortress: menus, impulses, and the aliases that players bind keys to.
 */

#include "g_local.h"

#define CC_TF_MENU_REFRESH		1.5
#define CC_TF_ALIASES_AT_ONCE	8
#define CC_TF_BUILDING_REACH	100
#define CC_TF_ID_RANGE			2048

/** A command of Team Fortress and the impulse behind it. */
typedef struct
{
	const char *name;			/**< what the player types or binds */
	const char *command;		/**< what it does */
} tf_alias_t;

/** The aliases every client gets. */
static const tf_alias_t s_aliases[] =
{
	{ "inv", "impulse 135" },
	{ "showtf", "impulse 145" },
	{ "showscores_tf", "impulse 145" },
	{ "showclasses", "impulse 144" },
	{ "changeteam", "impulse 98" },
	{ "changeclass", "impulse 99" },
	{ "scout", "impulse 101" },
	{ "sniper", "impulse 102" },
	{ "soldier", "impulse 103" },
	{ "demoman", "impulse 104" },
	{ "medic", "impulse 105" },
	{ "hwguy", "impulse 106" },
	{ "pyro", "impulse 107" },
	{ "spy", "impulse 108" },
	{ "engineer", "impulse 109" },
	{ "randompc", "impulse 110" },
	{ "primeone", "impulse 150" },
	{ "primetwo", "impulse 151" },
	{ "throwgren", "impulse 152" },
	{ "+gren1", "impulse 150" },
	{ "-gren1", "impulse 152" },
	{ "+gren2", "impulse 151" },
	{ "-gren2", "impulse 152" },
	{ "autoscan", "impulse 159" },
	{ "scan", "impulse 160" },
	{ "scansound", "impulse 162" },
	{ "scanf", "impulse 163" },
	{ "scane", "impulse 164" },
	{ "det5", "impulse 165" },
	{ "det20", "impulse 166" },
	{ "det50", "impulse 167" },
	{ "detpipe", "impulse 170" },
	{ "special", "impulse 171" },
	{ "dropammo", "impulse 172" },
	{ "reload", "impulse 173" },
	{ "autozoom", "impulse 174" },
	{ "zoomtoggle", "impulse 113" },
	{ "medikit", "impulse 176" },
	{ "disguise", "impulse 177" },
	{ "feign", "impulse 178" },
	{ "sfeign", "impulse 199" },
	{ "build", "impulse 179" },
	{ "detdispenser", "impulse 187" },
	{ "detsentry", "impulse 188" },
	{ "saveme", "impulse 181" },
	{ "discard", "impulse 184" },
	{ "id", "impulse 185" },
	{ "dropitems", "impulse 194" },
	{ "flaginfo", "impulse 23" },
	{ "lastweapon", "impulse 69" },
};

/**
 * @brief Send a client some of the aliases, a few each time so as not to overflow it.
 * @param player the player
 */
void tf_send_aliases(gedict_t *player)
{
	int count = sizeof(s_aliases) / sizeof(s_aliases[0]);
	int i;

	if (player->isBot)
	{
		return;
	}

	for (i = 0; (i < CC_TF_ALIASES_AT_ONCE) && (player->tf.aliases_sent < count); i++)
	{
		const tf_alias_t *alias = &s_aliases[player->tf.aliases_sent++];

		stuffcmd_flags(player, STUFFCMD_IGNOREINDEMO, "alias %s \"%s\"\n", alias->name, alias->command);
	}
}

/**
 * @brief Write the menu of the teams.
 * @param text where to write
 * @param size size of that
 */
static void tf_team_menu(char *text, int size)
{
	int team;

	strlcpy(text, "Choose a team\n\n", size);

	for (team = 1; team <= tf_level()->teams; team++)
	{
		strlcat(text, va("%d. %-6s %2d players\n", team, tf_team_name(team), tf_team_size(team, NULL)), size);
	}

	strlcat(text, "5. automatic        \n", size);
}

/**
 * @brief Write the menu of the classes that a player can choose.
 * @param player the player
 * @param text where to write
 * @param size size of that
 */
static void tf_class_menu(gedict_t *player, char *text, int size)
{
	int i;

	strlcpy(text, "Choose a class\n\n", size);

	for (i = tfcScout; i <= tfcRandom; i++)
	{
		if (tf_class_legal(player->team_no, i))
		{
			strlcat(text, va("%d. %-18s%s\n", i % 10, tf_class_info(i)->name,
							tf_class_full(player, i) ? "-" : " "), size);
		}
	}
}

/**
 * @brief Write the menu that is on a player's screen.
 * @param player the player
 * @param text where to write
 * @param size size of that
 */
static void tf_menu_text(gedict_t *player, char *text, int size)
{
	int i;

	text[0] = 0;

	switch (player->tf.menu)
	{
		case tfmTeam:
			tf_team_menu(text, size);
			break;

		case tfmClass:
			tf_class_menu(player, text, size);
			break;

		case tfmBuild:
			strlcpy(text, "Build\n\n1. dispenser   (100)\n2. sentry gun  (130)\n3. nothing          \n", size);
			break;

		case tfmDispenser:
			strlcpy(text, "Dispenser\n\n1. put in ammo  \n2. put in armour\n3. repair       \n"
					"4. dismantle    \n5. nothing      \n", size);
			break;

		case tfmDispenserUse:
			strlcpy(text, "Use dispenser\n\n1. take ammo  \n2. take armour\n3. nothing    \n", size);
			break;

		case tfmSentry:
			strlcpy(text, "Sentry gun\n\n1. put in ammo\n2. upgrade    \n3. repair     \n4. dismantle  \n"
					"5. nothing    \n6. turn       \n", size);
			break;

		case tfmDisguise:
			strlcpy(text, "Disguise\n\n1. change skin  \n2. change colour\n3. take it off  \n4. nothing      \n", size);
			break;

		case tfmDisguiseSkin:
			strlcpy(text, "Look like a\n\n", size);

			for (i = tfcScout; i <= tfcEngineer; i++)
			{
				strlcat(text, va("%d. %-18s\n", i, tf_class_info(i)->name), size);
			}
			break;

		case tfmDisguiseColour:
			strlcpy(text, "Look like team\n\n", size);

			for (i = 1; i <= tf_level()->teams; i++)
			{
				strlcat(text, va("%d. %-6s\n", i, tf_team_name(i)), size);
			}
			break;

		case tfmDetpack:
			strlcpy(text, "Detpack timer\n\n1. 5 seconds \n2. 20 seconds\n3. 50 seconds\n4. nothing   \n", size);
			break;

		default:
			break;
	}
}

/**
 * @brief Show a player a menu.
 * @param player the player
 * @param menu which one
 */
void tf_open_menu(gedict_t *player, tf_menu_t menu)
{
	if (player->isBot)
	{
		return;
	}

	player->tf.menu = menu;
	player->tf.menu_time = 0;
}

/**
 * @brief Take a player's menu off the screen.
 * @param player the player
 */
void tf_close_menu(gedict_t *player)
{
	if (player->tf.menu)
	{
		G_centerprint(player, "\n");
	}

	player->tf.menu = tfmNone;
	player->tf.menu_ent = NULL;
}

/**
 * @brief Keep a player's menu on screen, for as long as it makes sense.
 * @param player the player
 */
void tf_menu_think(gedict_t *player)
{
	char text[512];
	gedict_t *building = player->tf.menu_ent;
	vec3_t offset;

	if (!player->tf.menu)
	{
		return;
	}

	if (building)
	{
		VectorSubtract(building->s.v.origin, player->s.v.origin, offset);

		if (ISDEAD(player) || (vlen(offset) > CC_TF_BUILDING_REACH))
		{
			tf_close_menu(player);

			return;
		}
	}

	if (g_globalvars.time < player->tf.menu_time)
	{
		return;
	}

	player->tf.menu_time = g_globalvars.time + CC_TF_MENU_REFRESH;
	tf_menu_text(player, text, sizeof(text));
	G_centerprint(player, "%s", text);
}

/**
 * @brief A player chooses from the disguise menus.
 * @param player the player
 * @param menu which of them
 * @param choice the number
 */
static void tf_disguise_menu(gedict_t *player, tf_menu_t menu, int choice)
{
	if (menu == tfmDisguiseSkin)
	{
		tf_disguise(player, 0, (choice <= tfcEngineer) ? choice : 0);
	}
	else if (menu == tfmDisguiseColour)
	{
		tf_disguise(player, choice, 0);
	}
	else if (choice == 1)
	{
		tf_open_menu(player, tfmDisguiseSkin);
	}
	else if (choice == 2)
	{
		tf_open_menu(player, tfmDisguiseColour);
	}
	else if (choice == 3)
	{
		tf_drop_disguise(player);
	}
}

/**
 * @brief A player presses a number while a menu is up.
 * @param player the player
 * @param choice the number, 10 for 0
 */
static void tf_menu_choice(gedict_t *player, int choice)
{
	static const int s_timers[4] = { 0, 5, 20, 50 };
	tf_menu_t menu = player->tf.menu;
	gedict_t *building = player->tf.menu_ent;

	if (menu == tfmTeam)
	{
		if ((choice <= tf_level()->teams) || (choice == 5))
		{
			tf_close_menu(player);
			tf_join_team(player, (choice == 5) ? 0 : choice);
		}

		return;
	}

	if (menu == tfmClass)
	{
		tf_choose_class(player, choice);

		return;
	}

	if (building)
	{
		tf_building_menu(player, building, choice);
	}

	tf_close_menu(player);

	if (menu == tfmDetpack)
	{
		if (choice < 4)
		{
			tf_detpack_start(player, s_timers[choice]);
		}
	}
	else if (menu == tfmBuild)
	{
		if (choice < 3)
		{
			tf_start_building(player, (choice == 1) ? tfeDispenser : tfeSentry);
		}
	}
	else if (!building)
	{
		tf_disguise_menu(player, menu, choice);
	}

	tf_set_weapon();
}

/**
 * @brief Tell a player what the player carries.
 * @param player the player
 */
static void tf_inventory(gedict_t *player)
{
	const tf_class_info_t *info = tf_class_info(player->tf.playerclass);
	int i;

	G_sprint(player, PRINT_HIGH, "%s, team %s\n", info->name, tf_team_name(player->team_no));

	for (i = 0; i < CC_TF_NUM_GREN_SLOTS; i++)
	{
		if (player->tf.gren_type[i])
		{
			G_sprint(player, PRINT_HIGH, "%d x %s\n", player->tf.gren_count[i],
						tf_grenade_name(player->tf.gren_type[i]));
		}
	}

	if (player->tf.playerclass == tfcMedic)
	{
		G_sprint(player, PRINT_HIGH, "%d medikit ammo\n", player->tf.medikit);
	}

	if (player->tf.playerclass == tfcDemoman)
	{
		G_sprint(player, PRINT_HIGH, "%d detpack\n", player->tf.detpacks);
	}

	if (player->tf.lives >= 0)
	{
		G_sprint(player, PRINT_HIGH, "%d lives left\n", player->tf.lives);
	}
}

/**
 * @brief Tell a player which classes the team is playing.
 * @param player the player
 */
static void tf_show_classes(gedict_t *player)
{
	gedict_t *p;

	for (p = world; (p = find_plr(p));)
	{
		if ((p->team_no == player->team_no) && (p->tf.playerclass != tfcNone))
		{
			G_sprint(player, PRINT_HIGH, "%-20s %s\n", tf_class_info(p->tf.playerclass)->name, p->netname);
		}
	}
}

/**
 * @brief Tell a player who it is that the player looks at.
 * @param player the player, or a spectator
 */
void tf_identify(gedict_t *player)
{
	gedict_t *targ;
	vec3_t end;
	int team;
	int playerclass;
	qbool friendly;

	trap_makevectors(player->s.v.v_angle);
	VectorMA(player->s.v.origin, CC_TF_ID_RANGE, g_globalvars.v_forward, end);
	traceline(player->s.v.origin[0], player->s.v.origin[1], player->s.v.origin[2] + 16, PASSVEC3(end), false, player);
	targ = PROG_TO_EDICT(g_globalvars.trace_ent);

	if ((g_globalvars.trace_fraction == 1) || (targ->ct != ctPlayer))
	{
		if ((targ->tf.kind == tfeDispenser) || (targ->tf.kind == tfeSentry))
		{
			G_centerprint(player, "%s\nbuilt by %s\n", (targ->tf.kind == tfeSentry) ? "Sentry Gun" : "Dispenser",
							targ->tf.builder->netname);
		}

		return;
	}

	friendly = (player->ct == ctSpec) || tf_same_team(player, targ);

	if (targ->tf.feigning && !friendly)
	{
		return;
	}

	team = (!friendly && targ->tf.disguise_team) ? targ->tf.disguise_team : targ->team_no;
	playerclass = (!friendly && targ->tf.disguise_class) ? targ->tf.disguise_class : targ->tf.playerclass;

	if (friendly)
	{
		G_centerprint(player, "%s\n%s\n%d health, %d armour\n", targ->netname, tf_class_info(playerclass)->name,
						(int)targ->s.v.health, (int)targ->s.v.armorvalue);
	}
	else
	{
		G_centerprint(player, "%s\n%s %s\n", targ->netname, tf_team_name(team), tf_class_info(playerclass)->name);
	}
}

/**
 * @brief A player calls for a medic.
 * @param player the player
 */
static void tf_save_me(gedict_t *player)
{
	gedict_t *p;

	if (g_globalvars.time < player->pain_finished)
	{
		return;
	}

	player->pain_finished = g_globalvars.time + 2;
	sound(player, CHAN_VOICE, tf_asset((g_random() < 0.5) ? tfxSndSaveMe1 : tfxSndSaveMe2), 1, ATTN_NORM);

	for (p = world; (p = find_plr(p));)
	{
		if ((p != player) && tf_same_team(p, player)
				&& ((p->tf.playerclass == tfcMedic) || (p->tf.playerclass == tfcEngineer)))
		{
			G_sprint(p, PRINT_HIGH, "%s needs help!\n", player->netname);
			tf_point_out(p, player);
		}
	}
}

/**
 * @brief The key that does what the class is good at.
 * @param player the player
 */
static void tf_special(gedict_t *player)
{
	switch (player->tf.playerclass)
	{
		case tfcScout:
			player->tf.scan_auto = !player->tf.scan_auto;
			G_sprint(player, PRINT_HIGH, "Scanner %s\n", OnOff(player->tf.scan_auto));
			break;

		case tfcSniper:
			player->tf.autozoom = !player->tf.autozoom;
			G_sprint(player, PRINT_HIGH, "Autozoom %s\n", OnOff(player->tf.autozoom));
			break;

		case tfcSoldier:
			tf_reload();
			break;

		case tfcDemoman:
			tf_detonate_pipebombs(player);
			break;

		case tfcMedic:
			tf_select_weapon((player->tf.weapon == tfwMedikit) ? tfwSuperNailgun : tfwMedikit);
			break;

		case tfcHwguy:
			tf_select_weapon((player->tf.weapon == tfwAssaultCannon) ? tfwSuperShotgun : tfwAssaultCannon);
			break;

		case tfcPyro:
			tf_select_weapon((player->tf.weapon == tfwFlamethrower) ? tfwIncendiary : tfwFlamethrower);
			break;

		case tfcSpy:
			tf_open_menu(player, tfmDisguise);
			break;

		case tfcEngineer:
			tf_open_menu(player, tfmBuild);
			break;

		default:
			break;
	}
}

/**
 * @brief The impulses about teams, classes and scores, which the dead can use too.
 * @param player the player
 * @param number the impulse
 * @return whether it was one of them
 */
static qbool tf_team_impulse(gedict_t *player, int number)
{
	if ((number >= 101) && (number <= 110))
	{
		tf_choose_class(player, number - 100);
	}
	else if ((number >= 140) && (number <= 143))
	{
		tf_join_team(player, number - 139);
	}
	else if (number == 98)
	{
		tf_open_menu(player, tfmTeam);
	}
	else if (number == 99)
	{
		tf_open_menu(player, player->team_no ? tfmClass : tfmTeam);
	}
	else if (number == 135)
	{
		tf_inventory(player);
	}
	else if (number == 144)
	{
		tf_show_classes(player);
	}
	else if (number == 145)
	{
		tf_print_scores(player);
	}
	else if (number == 23)
	{
		tf_flag_info(player);
	}
	else if (number == 185)
	{
		tf_identify(player);
	}
	else
	{
		return false;
	}

	return true;
}

/**
 * @brief The impulses of the scout's scanner.
 * @param player the player
 * @param number the impulse
 */
static void tf_scan_impulse(gedict_t *player, int number)
{
	if (number == 159)
	{
		player->tf.scan_auto = !player->tf.scan_auto;
		G_sprint(player, PRINT_HIGH, "Scanner %s\n", OnOff(player->tf.scan_auto));
	}
	else if (number == 162)
	{
		player->tf.scan_sound = !player->tf.scan_sound;
		G_sprint(player, PRINT_HIGH, "Scanner sound %s\n", OnOff(player->tf.scan_sound));
	}
	else if (number == 163)
	{
		player->tf.scan_friends = !player->tf.scan_friends;
		G_sprint(player, PRINT_HIGH, "Scanning for friends %s\n", OnOff(player->tf.scan_friends));
	}
	else if (number == 164)
	{
		player->tf.scan_enemies = !player->tf.scan_enemies;
		G_sprint(player, PRINT_HIGH, "Scanning for enemies %s\n", OnOff(player->tf.scan_enemies));
	}
	else
	{
		tf_scan(player);
	}
}

/**
 * @brief The impulses of the demoman, the spy and the engineer.
 * @param player the player
 * @param number the impulse
 * @return whether it was one of them
 */
static qbool tf_class_impulse(gedict_t *player, int number)
{
	switch (number)
	{
		case 165:
			tf_detpack_start(player, 5);
			break;

		case 166:
			tf_detpack_start(player, 20);
			break;

		case 167:
			tf_detpack_start(player, 50);
			break;

		case 168:
			tf_open_menu(player, (player->tf.playerclass == tfcDemoman) ? tfmDetpack : player->tf.menu);
			break;

		case 169:
			if (player->tf.busy == tfbDetpack)
			{
				tf_cancel_busy(player);
			}
			break;

		case 170:
			tf_detonate_pipebombs(player);
			break;

		case 177:
			tf_open_menu(player, (player->tf.playerclass == tfcSpy) ? tfmDisguise : player->tf.menu);
			break;

		case 178:
		case 199:
			tf_feign(player, number == 199);
			break;

		case 179:
			tf_open_menu(player, (player->tf.playerclass == tfcEngineer) ? tfmBuild : player->tf.menu);
			break;

		case 187:
			tf_detonate_building(player, tfeDispenser);
			break;

		case 188:
			tf_detonate_building(player, tfeSentry);
			break;

		default:
			return false;
	}

	return true;
}

/**
 * @brief The other impulses of a living player.
 * @param player the player
 * @param number the impulse
 */
static void tf_action_impulse(gedict_t *player, int number)
{
	switch (number)
	{
		case 113:
			tf_set_fov(player, player->tf.fov ? 0 : ((player->tf.playerclass == tfcSniper) ? 30 : 0));
			break;

		case 150:
		case 151:
			tf_prime(player, number - 150);
			break;

		case 152:
			tf_throw(player);
			break;

		case 171:
			tf_special(player);
			break;

		case 172:
			tf_drop_ammo(player, (tf_ammo_t)bound(tfaShells, tf_weapon_info(player->tf.weapon)->ammo, tfaCells));
			break;

		case 173:
			tf_reload();
			break;

		case 174:
			player->tf.autozoom = !player->tf.autozoom;
			G_sprint(player, PRINT_HIGH, "Autozoom %s\n", OnOff(player->tf.autozoom));
			break;

		case 176:
			tf_select_weapon(tfwMedikit);
			break;

		case 181:
			tf_save_me(player);
			break;

		case 184:
			tf_discard(player);
			break;

		case 194:
		case 175:
			tf_drop_items(player);
			break;

		default:
			break;
	}
}

/**
 * @brief Carry out the impulse of "self".
 */
void tf_impulses(void)
{
	int number = self->s.v.impulse;

	if (!number)
	{
		return;
	}

	self->s.v.impulse = 0;

	if (self->tf.menu && (number >= 1) && (number <= 10))
	{
		tf_menu_choice(self, number);

		return;
	}

	if (tf_team_impulse(self, number) || ISDEAD(self) || (self->tf.playerclass == tfcNone))
	{
		return;
	}

	// throwing must work whatever else the player is doing
	if (self->tf.feigning && (number != 178) && (number != 199))
	{
		return;
	}

	if ((number >= 1) && (number <= 8))
	{
		tf_select_slot(number);
	}
	else if ((number == 10) || (number == 12))
	{
		tf_cycle_weapon((number == 10) ? 1 : -1);
	}
	else if (number == 69)
	{
		tf_select_weapon(self->tf.last_weapon);
	}
	else if ((number >= 159) && (number <= 164))
	{
		tf_scan_impulse(self, number);
	}
	else if (!tf_class_impulse(self, number))
	{
		tf_action_impulse(self, number);
	}
}
