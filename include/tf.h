/*
 *  Team Fortress mode for KTX.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 */

/**
 * @file tf.h
 * @brief Types and prototypes shared by the Team Fortress sources (tf_*.c).
 *
 * This header holds the data types and is pulled in by progs.h, because
 * gedict_t carries a tf_state_t and a tf_map_t. The prototypes are in
 * tf_local.h.
 */

#ifndef TF_H
#define TF_H

#define CC_TF_MAX_TEAMS			4
#define CC_TF_NUM_AMMO			4
#define CC_TF_NUM_GREN_SLOTS	2
#define CC_TF_NUM_CLIPS			4
#define CC_TF_NUM_STATUS		4

/** Player classes. The numbers are those that maps use in "playerclass". */
typedef enum
{
	tfcNone = 0,				/**< no class picked yet: an observer */
	tfcScout,					/**< Scout */
	tfcSniper,					/**< Sniper */
	tfcSoldier,					/**< Soldier */
	tfcDemoman,					/**< Demolitions Man */
	tfcMedic,					/**< Combat Medic */
	tfcHwguy,					/**< Heavy Weapons Guy */
	tfcPyro,					/**< Pyro */
	tfcSpy,						/**< Spy */
	tfcEngineer,				/**< Engineer */
	tfcRandom,					/**< a random class each life; never what is being played */
	tfcCivilian,				/**< Civilian, only where the map asks for it */
	tfcMAX						/**< number of entries */
} tf_class_t;

/** Weapons. A player's weapons are kept as a bit mask of (1 << weapon). */
typedef enum
{
	tfwNone = 0,				/**< nothing in hand */
	tfwAxe,						/**< axe */
	tfwKnife,					/**< spy's knife */
	tfwSpanner,					/**< engineer's spanner */
	tfwMedikit,					/**< medikit and bioweapon */
	tfwSniperRifle,				/**< sniper rifle */
	tfwAutoRifle,				/**< sniper rifle in automatic mode */
	tfwTranq,					/**< tranquiliser gun */
	tfwRailgun,					/**< engineer's railgun */
	tfwShotgun,					/**< shotgun */
	tfwSuperShotgun,			/**< super shotgun */
	tfwNailgun,					/**< nailgun */
	tfwSuperNailgun,			/**< super nailgun */
	tfwGrenadeLauncher,			/**< grenade launcher */
	tfwPipebombLauncher,		/**< grenade launcher in pipebomb mode */
	tfwFlamethrower,			/**< flamethrower */
	tfwRocketLauncher,			/**< rocket launcher */
	tfwIncendiary,				/**< incendiary cannon */
	tfwAssaultCannon,			/**< assault cannon */
	tfwMAX						/**< number of entries */
} tf_weapon_t;

/** Ammunition, in the order of the engine's ammo_* fields. */
typedef enum
{
	tfaShells = 0,				/**< shells */
	tfaNails,					/**< nails */
	tfaRockets,					/**< rockets */
	tfaCells,					/**< cells */
	tfaNone						/**< the weapon uses none */
} tf_ammo_t;

/** Grenades. */
typedef enum
{
	tfgNone = 0,				/**< the slot is empty */
	tfgHand,					/**< hand grenade */
	tfgConcussion,				/**< concussion grenade */
	tfgNail,					/**< nail grenade */
	tfgMirv,					/**< MIRV grenade */
	tfgNapalm,					/**< napalm grenade */
	tfgGas,						/**< hallucinogenic gas grenade */
	tfgEmp,						/**< EMP grenade */
	tfgFlare,					/**< flare */
	tfgCaltrop,					/**< caltrop canister */
	tfgMAX						/**< number of entries */
} tf_grenade_t;

/** What an entity spawned by the TF code is. */
typedef enum
{
	tfeNone = 0,				/**< not one of ours */
	tfeDispenser,				/**< dispenser */
	tfeSentry,					/**< sentry gun: the part that shoots and is hit */
	tfeSentryBase,				/**< the tripod below a sentry gun */
	tfeDetpack,					/**< set detpack */
	tfePipebomb,				/**< pipebomb */
	tfeGrenade,					/**< thrown grenade */
	tfeGrenadeCloud,			/**< working gas or napalm grenade */
	tfeFlare,					/**< burning flare */
	tfeCaltrop,					/**< a caltrop on the floor */
	tfeFlame,					/**< a flame on the floor */
	tfePack						/**< a dropped pack of ammo */
} tf_entity_t;

/** Menus drawn over the view; the number keys choose from them. */
typedef enum
{
	tfmNone = 0,				/**< no menu */
	tfmTeam,					/**< pick a team */
	tfmClass,					/**< pick a class */
	tfmBuild,					/**< engineer: what to build */
	tfmDispenser,				/**< engineer: use of a dispenser */
	tfmDispenserUse,			/**< anyone: take something out of a dispenser */
	tfmSentry,					/**< engineer: use of a sentry gun */
	tfmDisguise,				/**< spy: skin or colour */
	tfmDisguiseSkin,			/**< spy: which class */
	tfmDisguiseColour,			/**< spy: which team */
	tfmDetpack					/**< demoman: which timer */
} tf_menu_t;

/** Something that takes time and that roots the player to the spot. */
typedef enum
{
	tfbNothing = 0,				/**< free to move */
	tfbBuilding,				/**< an engineer building */
	tfbDetpack,					/**< a demoman setting a detpack */
	tfbDisarm					/**< a scout disarming a detpack */
} tf_busy_t;

/** Phases of the assault cannon's barrels. */
typedef enum
{
	tfsStill = 0,				/**< not turning */
	tfsUp,						/**< spinning up */
	tfsFiring,					/**< at full speed */
	tfsDown						/**< spinning down */
} tf_spin_t;

/** Team Fortress state of a player, or of an entity spawned by the TF code. */
typedef struct tf_state_s
{
	tf_entity_t kind;			/**< for entities: what this is */

	/* class and team */
	tf_class_t playerclass;		/**< class being played */
	tf_class_t next_class;		/**< class from the next life on */
	int lives;					/**< lives left, -1 for no limit */
	float respawn_time;			/**< no respawn before this time */
	int aliases_sent;			/**< how many aliases the client has been sent */
	tf_menu_t menu;				/**< menu on screen */
	float menu_time;			/**< when the menu is to be drawn again */
	struct gedict_s *menu_ent;	/**< building the menu is about */
	float dispense_next;		/**< no dispenser menu before this time */

	/* inventory */
	int weapons;				/**< bit mask of tf_weapon_t */
	tf_weapon_t weapon;			/**< weapon in hand */
	tf_weapon_t last_weapon;	/**< weapon before it */
	int armorclass;				/**< bit mask of damage types the armour halves */
	int medikit;				/**< medikit ammo */
	int detpacks;				/**< detpacks carried */
	int clip_used[CC_TF_NUM_CLIPS];	/**< rounds gone from the SG, SSG, GL and RL */
	float reload_done;			/**< when the reload under way ends, 0 for none */
	int reload_clip;			/**< clip being reloaded */

	/* grenades */
	tf_grenade_t gren_type[CC_TF_NUM_GREN_SLOTS];	/**< what each slot holds */
	int gren_count[CC_TF_NUM_GREN_SLOTS];	/**< how many each slot holds */
	tf_grenade_t primed;		/**< grenade in hand with its pin out */
	float primed_time;			/**< when the pin came out */
	qbool throw_queued;			/**< throw it as soon as it may be thrown */

	/* what others have done to the player */
	float leg_damage;			/**< slows the player until healed */
	float conc_level;			/**< concussion left */
	float conc_next;			/**< next concussion step */
	float gas_level;			/**< hallucination left */
	float gas_next;				/**< next hallucination step */
	float tranq_until;			/**< tranquilised until then */
	struct gedict_s *infector;	/**< who infected the player */
	int infector_team;			/**< and for which team */
	qbool infected;				/**< infected with the bioweapon */
	float infection_next;		/**< next damage from the infection */
	struct gedict_s *igniter;	/**< who set the player on fire */
	int flames;					/**< number of flames on the player, 0 for none */
	float burn_until;			/**< the flames go out then */
	float burn_next;			/**< next damage from them */
	float overheal_next;		/**< next point of health above the maximum to go */
	float regen_next;			/**< medic: next health regained */

	/* class abilities */
	tf_busy_t busy;				/**< what the player is busy with */
	float busy_until;			/**< when that is finished */
	int busy_arg;				/**< tf_entity_t to build, or detpack seconds */
	struct gedict_s *busy_ent;	/**< detpack being disarmed */
	float heat;					/**< sniper: charge of the shot */
	float heat_next;			/**< next step of the charge or of the barrels */
	qbool aiming;				/**< sniper: charging a shot */
	qbool autozoom;				/**< sniper: zoom in while aiming */
	int fov;					/**< field of view set by the zoom, 0 for the player's own */
	tf_spin_t spin;				/**< HWGuy: barrels of the assault cannon */
	float spin_until;			/**< when the barrels' phase ends */
	qbool feigning;				/**< spy: playing dead */
	int disguise_class;			/**< spy: class shown, 0 for the real one */
	int disguise_team;			/**< spy: team shown, 0 for the real one */
	int want_class;				/**< spy: class after the disguise is on */
	int want_team;				/**< spy: team after the disguise is on */
	float disguise_time;		/**< spy: when it will be, 0 if none is under way */
	qbool scan_auto;			/**< scout: scan every two seconds */
	qbool scan_friends;			/**< scout: scan finds the own team too */
	qbool scan_enemies;			/**< scout: scan finds the enemies */
	qbool scan_sound;			/**< scout: scan makes a sound */
	float scan_next;			/**< scout: next scan */
	struct gedict_s *dispenser;	/**< engineer: own dispenser */
	struct gedict_s *sentry;	/**< engineer: own sentry gun */

	/* goal items */
	int item_effects;			/**< bit mask of CC_TF_CARRY_* of the items carried */
	int item_power;				/**< IT_* powerups kept up by items carried */

	/* entities: buildings, grenades and the like */
	tf_grenade_t grenade;		/**< which grenade it is */
	struct gedict_s *builder;	/**< buildings: their engineer; the engine's owner can't touch them */
	int level;					/**< sentry gun level */
	int ticks;					/**< steps left, or steps done */
	float expires;				/**< the entity goes then */
	float next_action;			/**< next shot, countdown or message */
	float next_rocket;			/**< sentry gun: next rocket */
	int armor;					/**< dispenser: armour held */
	float turn_mid;				/**< sentry gun: yaw it sweeps about */
	int turn_dir;				/**< sentry gun: which way it is sweeping */
	struct gedict_s *base;		/**< sentry gun: its tripod, and the other way */
	struct gedict_s *stuck_to;	/**< the entity it is fastened to */
	qbool hit_done;				/**< the projectile has done its damage */
} tf_state_t;

/** What the map says about a goal, a goal item, a spawn point or a trigger. */
typedef struct tf_map_s
{
	int goal_no;				/**< number of this goal or item */
	int group_no;				/**< goal group it is in */
	int goal_group;				/**< item group it is in */
	int goal_state;				/**< one of CC_TF_GOAL_* */
	int start_state;			/**< state at the start of the match */
	int goal_activation;		/**< how it is activated */
	int goal_effects;			/**< whom it affects */
	int goal_result;			/**< what else it does */

	/* criteria */
	int playerclass;			/**< the player must be of this class */
	int items_allowed;			/**< the player must carry this item */
	int has_item_from_group;	/**< the player must carry an item of this group */
	int hasnt_item_from_group;	/**< the player must carry no item of this group */
	int if_goal_active;			/**< that goal must be active */
	int if_goal_inactive;		/**< that goal must be inactive */
	int if_goal_removed;		/**< that goal must be removed */
	int if_group_active;		/**< that whole group must be active */
	int if_group_inactive;		/**< that whole group must be inactive */
	int if_group_removed;		/**< that whole group must be removed */
	int if_item_moved;			/**< that item must be away from its base */
	int if_item_not_moved;		/**< that item must be at its base */
	int else_goal;				/**< goal to activate if the criteria fail */

	/* effects on other entities */
	int activate_goal_no;		/**< activate this goal */
	int inactivate_goal_no;		/**< inactivate this goal */
	int remove_goal_no;			/**< remove this goal */
	int restore_goal_no;		/**< restore this goal */
	int activate_group_no;		/**< activate this group */
	int inactivate_group_no;	/**< inactivate this group */
	int remove_group_no;		/**< remove this group */
	int restore_group_no;		/**< restore this group */
	int return_item_no;			/**< send this item back */
	int remove_item_group;		/**< take the items of this group from the players */
	int remove_spawnpoint;		/**< turn this spawn point off */
	int restore_spawnpoint;		/**< turn this spawn point on */
	int remove_spawngroup;		/**< turn this group of spawn points off */
	int restore_spawngroup;		/**< turn this group of spawn points on */
	int all_active;				/**< if this whole group is active ... */
	int last_impulse;			/**< ... activate this goal */
	int increase_team[CC_TF_MAX_TEAMS];	/**< points for each team */

	/* effects on players */
	int lives;					/**< lives given */
	int armorclass;				/**< armour class given */
	int ammo_medikit;			/**< medikit ammo given */
	int ammo_detpack;			/**< detpacks given */
	int no_grenades[CC_TF_NUM_GREN_SLOTS];	/**< grenades given */
	int maxammo[CC_TF_NUM_AMMO];	/**< team selectors, or limits of info_tfdetect */
	float health;				/**< health given; the engine's field is cleared */
	int impulse;				/**< goal activated on return, or toggle flags */
	int items;					/**< item given; on items, the keys shown on the status bar */

	/* times, positions and sizes */
	float delay_time;			/**< delay before the goal does its work */
	vec3_t goal_min;			/**< size of the entity */
	vec3_t goal_max;			/**< size of the entity */
	vec3_t home;				/**< where the item belongs */
	vec3_t home_angles;			/**< how the item stands there */
	int owned_by;				/**< team the entity belongs to */
	struct gedict_s *carrier;	/**< player who has the item */
	struct gedict_s *pending_ap;	/**< who activated the delayed goal */
	qbool pending_bonus;		/**< the delayed goal gives its bonuses */
	qbool used;					/**< the spawn point has given its item or message */

	/* messages */
	char *deathmsg;				/**< printed after the name of a player it kills */
	char *broadcast;			/**< to everyone */
	char *team_broadcast;		/**< to the player's team */
	char *non_team_broadcast;	/**< to the others */
	char *owners_team_broadcast;	/**< to the team that owns the entity */
	char *netname_broadcast;	/**< to everyone, after the player's name */
	char *netname_team_broadcast;	/**< to the team, after the player's name */
	char *netname_non_team_broadcast;	/**< to the others, after the player's name */
	char *netname_owners_broadcast;	/**< to the owners, after the player's name */
	char *team_drop;			/**< item dropped: to the owners */
	char *non_team_drop;		/**< item dropped: to the others */
	char *netname_team_drop;	/**< the same, after the player's name */
	char *netname_non_team_drop;	/**< the same, after the player's name */
	char *team_str_home;		/**< flag status: at home, for the owners */
	char *team_str_moved;		/**< flag status: lying about, for the owners */
	char *team_str_carried;		/**< flag status: carried, for the owners */
	char *non_team_str_home;	/**< flag status: at home, for the others */
	char *non_team_str_moved;	/**< flag status: lying about, for the others */
	char *non_team_str_carried;	/**< flag status: carried, for the others */
	int display_item[CC_TF_NUM_STATUS];	/**< items that "flaginfo" reports */
	int ex_skill_min;			/**< not in the map below this skill, -1 for 0 */
	int ex_skill_max;			/**< not in the map above this skill, -1 for 0 */
} tf_map_t;

#endif /* TF_H */
