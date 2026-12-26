/**
 * @file tf_local.h
 * @brief Constants, tables and prototypes of the Team Fortress sources (tf_*.c).
 */

#ifndef TF_LOCAL_H
#define TF_LOCAL_H

/* damage types, which armour classes halve */
#define CC_TF_DMG_BULLET				1
#define CC_TF_DMG_NAIL					2
#define CC_TF_DMG_EXPLOSION				4
#define CC_TF_DMG_ELECTRIC				8
#define CC_TF_DMG_FIRE					16

/* toggle flags of info_tfdetect */
#define CC_TF_TOGGLE_MULTISKIN			1
#define CC_TF_TOGGLE_AUTOTEAM			64
#define CC_TF_TOGGLE_TEAMFRAGS			128

/* what the items a player carries do all the time */
#define CC_TF_CARRY_GLOW				1
#define CC_TF_CARRY_SLOW				2
#define CC_TF_CARRY_NO_DISGUISE			4

/* states of goals and items; for items: carried, at base, gone, lying about */
#define CC_TF_GOAL_ACTIVE				1
#define CC_TF_GOAL_INACTIVE				2
#define CC_TF_GOAL_REMOVED				3
#define CC_TF_GOAL_DELAYED				4

/* goal_activation of goals */
#define CC_TF_ACTIVATE_TOUCH			1
#define CC_TF_ACTIVATE_DETPACK			2
#define CC_TF_ACTIVATE_REVERSE			4
#define CC_TF_ACTIVATE_SPANNER			8
#define CC_TF_ACTIVATE_DROP				2048
#define CC_TF_ACTIVATE_SOLID			8192

/* spawnflag of a door that stays as it is until it is used again */
#define CC_TF_DOOR_TOGGLE				32

/* goal_activation of items */
#define CC_TF_ITEM_GLOW					1
#define CC_TF_ITEM_SLOW					2
#define CC_TF_ITEM_DROP					4
#define CC_TF_ITEM_RETURN_ON_DROP		8
#define CC_TF_ITEM_RETURN_ON_GOAL		16
#define CC_TF_ITEM_RETURN_ON_REMOVE		32
#define CC_TF_ITEM_REVERSE				64
#define CC_TF_ITEM_EXPIRES				128
#define CC_TF_ITEM_KEEP					256
#define CC_TF_ITEM_LIES_GLOWING			512
#define CC_TF_ITEM_KEEP_RESULTS			1024
#define CC_TF_ITEM_CAN_DROP				4096

/* goal_effects; the lowest four bits choose players by their relation to the activator */
#define CC_TF_EFFECT_WALL				16
#define CC_TF_EFFECT_SAME_ENVIRONMENT	32
#define CC_TF_EFFECT_CHECK_EACH			64

/* goal_result */
#define CC_TF_RESULT_SINGLE				1
#define CC_TF_RESULT_BONUSES			2
#define CC_TF_RESULT_END_GAME			4
#define CC_TF_RESULT_NO_ITEM_RESULTS	8
#define CC_TF_RESULT_NO_DISGUISE		16
#define CC_TF_RESULT_RESPAWN			32

/* what one goal can do to another */
#define CC_TF_DO_ACTIVATE				1
#define CC_TF_DO_INACTIVATE				2
#define CC_TF_DO_REMOVE					3
#define CC_TF_DO_RESTORE				4

/** What a class is and carries. */
typedef struct
{
	const char *name;						/**< name of the class */
	const char *skin;						/**< skin that shows it */
	int health;								/**< health at spawn, and the most it can heal to */
	float speed;							/**< running speed */
	int armor[2];							/**< most armour, and armour at spawn */
	float armor_type[2];					/**< share of the damage it takes: best, and at spawn */
	int armor_class[2];						/**< damage it halves: possible, and at spawn */
	int weapons;							/**< bit mask of (1 << tf_weapon_t) */
	tf_weapon_t first_weapon;				/**< weapon in hand at spawn */
	int max_ammo[CC_TF_NUM_AMMO];			/**< most ammo */
	int ammo[CC_TF_NUM_AMMO];				/**< ammo at spawn */
	tf_grenade_t gren_type[CC_TF_NUM_GREN_SLOTS];	/**< grenades */
	int gren_count[CC_TF_NUM_GREN_SLOTS];	/**< grenades at spawn */
	int gren_max[CC_TF_NUM_GREN_SLOTS];		/**< most grenades */
	int medikit;							/**< most medikit ammo */
} tf_class_info_t;

/** What a weapon is. */
typedef struct
{
	const char *name;			/**< name of the weapon */
	int slot;					/**< number key that selects it */
	int item;					/**< IT_* bit that shows it on the status bar */
	tf_ammo_t ammo;				/**< what it fires */
	int per_shot;				/**< ammo for each shot */
	const char *model;			/**< stock view model, if it has no model of its own */
	int asset;					/**< tf_asset_t of its view model, -1 for none */
	float refire;				/**< time between shots */
	int clip;					/**< shots before it has to be reloaded, 0 for no limit */
} tf_weapon_info_t;

/** What the map and the match say about the teams. Index 0 stands for all teams. */
typedef struct
{
	int teams;							/**< number of teams */
	int bans[CC_TF_MAX_TEAMS + 1];		/**< classes each may not play, -1 for civilians only */
	int lives[CC_TF_MAX_TEAMS + 1];		/**< lives of each player, 0 for no limit */
	int toggles;						/**< CC_TF_TOGGLE_* */
	int scores[CC_TF_MAX_TEAMS + 1];	/**< points */
	gedict_t *detect;					/**< the map's info_tfdetect, or NULL */
} tf_level_t;

/** Models and sounds of the original game, in the order of the table in tf_main.c. */
typedef enum
{
	tfxRifle = 0,				/**< sniper rifle in hand */
	tfxRailgun,					/**< railgun in hand */
	tfxKnife,					/**< knife in hand */
	tfxSpanner,					/**< spanner in hand */
	tfxMedikit,					/**< medikit in hand */
	tfxCannon,					/**< assault cannon in hand */
	tfxDispenser,				/**< dispenser */
	tfxSentryBase,				/**< tripod of a sentry gun */
	tfxSentryGun,				/**< sentry gun */
	tfxDetpack,					/**< detpack */
	tfxHandGrenade,				/**< hand grenade */
	tfxPipebomb,				/**< pipebomb */
	tfxBomblet,					/**< bomblet of a MIRV grenade */
	tfxBigGrenade,				/**< MIRV, nail or napalm grenade */
	tfxCaltrop,					/**< caltrop */
	tfxFlare,					/**< flare */
	tfxRailBolt,				/**< bolt of the railgun */
	tfxAmmoBox,					/**< dropped box of ammo */
	tfxFlame,					/**< flame on the floor */
	tfxFlag,					/**< flag */
	tfxFireSprite,				/**< burst of the flamethrower */
	tfxBubble,					/**< bubble */
	tfxLaser,					/**< laser bolt */
	tfxSndSniper,				/**< sniper rifle and sentry gun */
	tfxSndRailgun,				/**< railgun */
	tfxSndDart,					/**< tranquiliser gun */
	tfxSndCannonUp,				/**< assault cannon spins up */
	tfxSndCannonFire,			/**< assault cannon fires */
	tfxSndCannonDown,			/**< assault cannon spins down */
	tfxSndCannonIdle,			/**< assault cannon turns */
	tfxSndFlame,				/**< flamethrower */
	tfxSndNapalm,				/**< napalm grenade */
	tfxSndDetpack,				/**< detpack */
	tfxSndSentrySet,			/**< sentry gun is set up */
	tfxSndSentrySpot,			/**< sentry gun finds a target */
	tfxSndSentryIdle,			/**< sentry gun looks around */
	tfxSndBubbles,				/**< fire goes out in water */
	tfxSndSaveMe1,				/**< call for a medic */
	tfxSndSaveMe2,				/**< another call for a medic */
	tfxSndFire,					/**< a player burns */
	tfxSndNoUse,				/**< something can't be used */
	tfxSndHit,					/**< a blade hits */
	tfxMAX						/**< number of entries */
} tf_asset_t;

/* tf_class.c */
const tf_class_info_t *tf_class_info(int playerclass);
float *tf_ammo(gedict_t *player, tf_ammo_t ammo);
float tf_give_ammo(gedict_t *player, tf_ammo_t ammo, float amount);
qbool tf_give_armor(gedict_t *player, float type, float value, int classes);
int tf_give_grenades(gedict_t *player, int slot, int count);
qbool tf_class_legal(int team, int playerclass);
qbool tf_class_full(gedict_t *player, int playerclass);
void tf_choose_class(gedict_t *player, int playerclass);
void tf_take_next_class(gedict_t *player);
void tf_equip(gedict_t *player);

/* tf_main.c */
qbool isTF(void);
qbool tf_live(void);
char *tf_asset(tf_asset_t asset);
void tf_precache(void);
void tf_team_print(int team, gedict_t *ignore, const char *text);
char *tf_team_name(int team);
qbool tf_refuse_userinfo(gedict_t *player, const char *key, const char *value);
void tf_update_look(gedict_t *player);
int tf_team_size(int team, gedict_t *ignore);
void tf_join_team(gedict_t *player, int team);
void tf_leave_play(gedict_t *player);
void tf_client_connect(gedict_t *player);
void tf_client_disconnect(gedict_t *player);
void tf_forget_player(gedict_t *player);
void tf_put_client(gedict_t *spot);
void tf_match_start(void);
qbool tf_respawn_denied(gedict_t *player);
void tf_death(gedict_t *player);
void tf_player_pre_think(gedict_t *player);
void tf_player_post_think(gedict_t *player);
int tf_team_score(const char *name);
int tf_team_frags(int team);
void tf_print_scores(gedict_t *to);
void tf_end_match(void);

/* tf_weapons.c */
const tf_weapon_info_t *tf_weapon_info(tf_weapon_t weapon);
float tf_weapon_clock(void);
void tf_hurt(gedict_t *targ, gedict_t *inflictor, gedict_t *attacker, float damage, deathType_t dtype);
void tf_effect(int type, vec3_t org);
qbool tf_has_weapon(gedict_t *player, tf_weapon_t weapon);
void tf_update_items(gedict_t *player);
void tf_update_ammo(gedict_t *player);
void tf_set_weapon(void);
qbool tf_select_weapon(tf_weapon_t weapon);
void tf_select_slot(int slot);
void tf_cycle_weapon(int step);
void tf_attack_finished(float delay);
void tf_limit_entities(tf_entity_t kind, int team, gedict_t *owner, int limit);
gedict_t *tf_launch(gedict_t *owner, char *model, vec3_t org, vec3_t velocity, deathType_t dtype, func_t touch);
qbool tf_missile_ignores_touch(void);
gedict_t *tf_responsible(gedict_t *ent);
void tf_nail_touch(void);
void tf_explode(float damage, gedict_t *ignore);
void tf_rocket_touch(void);
void tf_melee(void);
void tf_stop_aiming(gedict_t *player);
void tf_set_fov(gedict_t *player, int fov);
void tf_launched_explode(void);
void tf_reload(void);
void tf_weapon_frame(void);

/* tf_combat.c */
qbool tf_same_team(gedict_t *a, gedict_t *b);
float tf_team_damage_scale(gedict_t *targ, gedict_t *attacker, int classes);
void tf_damage(gedict_t *targ, gedict_t *inflictor, gedict_t *attacker, float damage);
qbool tf_obituary(gedict_t *targ, gedict_t *attacker);

/* tf_status.c */
qbool tf_rooted(gedict_t *player);
void tf_update_speed(gedict_t *player);
qbool tf_can_afflict(gedict_t *targ, gedict_t *attacker, qbool blast);
void tf_ignite(gedict_t *targ, gedict_t *attacker);
void tf_spawn_flames(vec3_t org, gedict_t *owner, int count, float life);
void tf_infect(gedict_t *targ, gedict_t *attacker, int team);
void tf_tranquilise(gedict_t *targ, gedict_t *attacker);
void tf_concuss(gedict_t *targ);
void tf_gas(gedict_t *targ);
void tf_hurt_legs(gedict_t *targ, gedict_t *attacker, float amount);
qbool tf_cure(gedict_t *player);
void tf_medikit_use(gedict_t *medic, gedict_t *targ);
void tf_status_think(gedict_t *player);

/* tf_grenades.c */
const char *tf_grenade_name(tf_grenade_t grenade);
void tf_grenade_bounce(void);
void tf_prime(gedict_t *player, int slot);
void tf_throw(gedict_t *player);
void tf_drop_primed(gedict_t *player);
void tf_primed_think(gedict_t *player);

/* tf_demoman.c */
void tf_detonate_pipebombs(gedict_t *player);
void tf_detpack_start(gedict_t *player, int seconds);
void tf_detpack_shorten(gedict_t *detpack, float seconds);
void tf_detpack_place(gedict_t *player);
void tf_disarm_check(gedict_t *player);
void tf_disarm_done(gedict_t *player);
void tf_cancel_busy(gedict_t *player);
void tf_busy_think(gedict_t *player);

/* tf_engineer.c */
void tf_remove_buildings(gedict_t *player);
void tf_detonate_building(gedict_t *player, tf_entity_t kind);
void tf_damage_building(gedict_t *building, gedict_t *inflictor, gedict_t *attacker, float damage);
void tf_start_building(gedict_t *player, tf_entity_t kind);
void tf_finish_building(gedict_t *player);
void tf_building_menu(gedict_t *player, gedict_t *building, int choice);
qbool tf_spanner_use(gedict_t *player, gedict_t *targ);

/* tf_spy.c */
void tf_disguise(gedict_t *player, int team, int playerclass);
void tf_drop_disguise(gedict_t *player);
void tf_disguise_think(gedict_t *player);
qbool tf_is_behind(gedict_t *attacker, gedict_t *targ);
void tf_feign(gedict_t *player, qbool silent);
void tf_scan(gedict_t *player);
void tf_scan_think(gedict_t *player);
void tf_point_out(gedict_t *player, gedict_t *targ);

/* tf_map.c */
tf_level_t *tf_level(void);
void tf_level_init(void);
void tf_center(gedict_t *ent, vec3_t org);
qbool tf_can_use(gedict_t *ent, gedict_t *player);
void tf_act_on_goal(gedict_t *goal, int action, gedict_t *ap, qbool bonus);
void tf_detpack_hits_goal(gedict_t *detpack, gedict_t *ent, gedict_t *owner);
void tf_spanner_hits_goal(gedict_t *player, gedict_t *ent);
void tf_timer_think(void);
qbool tf_opens_before_match(gedict_t *ent);
void tf_trigger_fired(gedict_t *ent, gedict_t *ap);
void tf_refresh_items(gedict_t *player);
void tf_give_powerups_while_carried(gedict_t *player, gedict_t *item);
void tf_item_return(gedict_t *item);
void tf_item_take(gedict_t *item);
void tf_items_on_death(gedict_t *player);
void tf_items_on_feign(gedict_t *player);
void tf_drop_items(gedict_t *player);
void tf_item_give(gedict_t *item, gedict_t *player, qbool results);
void tf_item_touch(void);
void tf_flag_info(gedict_t *player);
gedict_t *tf_select_spawn(gedict_t *player);
void tf_spawn_point_used(gedict_t *spot, gedict_t *player);
void tf_map_reset(void);
void tf_settle(void);
void SP_info_tfgoal(void);
void SP_info_tfgoal_timer(void);
void tf_spawn_item(void);
void tf_spawn_teamspawn(void);
void SP_info_tfdetect(void);
void tf_map_commands(const char *text);
void tf_level_spawned(void);

/* tf_items.c */
void tf_hide_item(gedict_t *item, float delay);
void tf_ammo_touch(void);
void tf_weapon_touch(void);
void tf_armor_touch(void);
void tf_health_touch(void);
void tf_drop_pack(gedict_t *player);
void tf_drop_ammo(gedict_t *player, tf_ammo_t ammo);
void tf_discard(gedict_t *player);

/* tf_commands.c */
void tf_send_aliases(gedict_t *player);
void tf_open_menu(gedict_t *player, tf_menu_t menu);
void tf_close_menu(gedict_t *player);
void tf_menu_think(gedict_t *player);
void tf_identify(gedict_t *player);
void tf_impulses(void);

#endif /* TF_LOCAL_H */
