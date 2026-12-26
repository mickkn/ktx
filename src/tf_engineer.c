/**
 * @file tf_engineer.c
 * @brief Team Fortress: dispensers, sentry guns, and the spanner that keeps them up.
 */

#include "g_local.h"

#define CC_TF_DISPENSER_COST		100
#define CC_TF_SENTRY_COST			130
#define CC_TF_DISPENSER_TIME		2
#define CC_TF_SENTRY_TIME			5
#define CC_TF_BUILDING_HEALTH		150
#define CC_TF_DISPENSER_ARMOR		500
#define CC_TF_SENTRY_SHELLS			100
#define CC_TF_SENTRY_ROCKETS		20
#define CC_TF_SENTRY_RANGE			1000
#define CC_TF_SENTRY_SWEEP			50
#define CC_TF_SENTRY_TURN			10
#define CC_TF_SENTRY_BASE_HEIGHT	8
#define CC_TF_METAL_PER_REPAIR		5

/** What a dispenser can hold, by tf_ammo_t. */
static const int s_dispenser_max[CC_TF_NUM_AMMO] = { 400, 600, 300, 400 };

/** What a dispenser makes at a time, by tf_ammo_t. */
static const int s_dispenser_make[CC_TF_NUM_AMMO] = { 20, 30, 15, 20 };

/** What an engineer puts into a dispenser at a time, by tf_ammo_t. */
static const int s_dispenser_put[CC_TF_NUM_AMMO] = { 40, 40, 20, 20 };

/**
 * @brief The variable in which an engineer keeps a building.
 * @param player the engineer
 * @param kind dispenser or sentry gun
 * @return where the building is noted
 */
static gedict_t **tf_building_slot(gedict_t *player, tf_entity_t kind)
{
	return (kind == tfeSentry) ? &player->tf.sentry : &player->tf.dispenser;
}

/**
 * @brief Take a building away without a bang.
 * @param building the building
 */
static void tf_remove_building(gedict_t *building)
{
	gedict_t *owner = building->tf.builder;
	gedict_t **slot = tf_building_slot(owner, building->tf.kind);
	gedict_t *p;

	if (*slot == building)
	{
		*slot = NULL;
	}

	for (p = world; (p = find_plr(p));)
	{
		if (p->tf.menu_ent == building)
		{
			tf_close_menu(p);
		}
	}

	if (building->tf.base)
	{
		ent_remove(building->tf.base);
	}

	ent_remove(building);
}

/**
 * @brief Take a player's buildings away without a bang.
 * @param player the player
 */
void tf_remove_buildings(gedict_t *player)
{
	if (player->tf.dispenser)
	{
		tf_remove_building(player->tf.dispenser);
	}

	if (player->tf.sentry)
	{
		tf_remove_building(player->tf.sentry);
	}
}

/**
 * @brief Blow up a building and tell its owner.
 * @param building the building
 */
static void tf_building_explode(gedict_t *building)
{
	gedict_t *owner = building->tf.builder;
	qbool sentry = building->tf.kind == tfeSentry;
	float damage;

	if (sentry)
	{
		damage = 75 + 8 * building->s.v.ammo_rockets;
	}
	else
	{
		damage = min(250, 25 + 1.5 * building->s.v.ammo_rockets + building->s.v.ammo_cells);
	}

	G_sprint(owner, PRINT_HIGH, "Your %s was destroyed!\n", sentry ? "sentry gun" : "dispenser");
	building->s.v.takedamage = DAMAGE_NO;
	T_RadiusDamage(building, owner, damage, building, sentry ? dtTF_SENTRY_EXPLODE : dtTF_DISPENSER);
	tf_effect(TE_EXPLOSION, building->s.v.origin);
	sound(building, CHAN_VOICE, "weapons/r_exp3.wav", 1, ATTN_NORM);
	tf_remove_building(building);
}

/**
 * @brief Blow up the player's own building.
 * @param player the player
 * @param kind which one
 */
void tf_detonate_building(gedict_t *player, tf_entity_t kind)
{
	gedict_t *building = *tf_building_slot(player, kind);

	if (!building)
	{
		G_sprint(player, PRINT_HIGH, "You don't have one\n");

		return;
	}

	tf_building_explode(building);
}

/**
 * @brief Damage something that the TF code has put into the world.
 * @param building what is hit
 * @param inflictor what hit it
 * @param attacker who did it
 * @param damage how much
 */
void tf_damage_building(gedict_t *building, gedict_t *inflictor, gedict_t *attacker, float damage)
{
	gedict_t *owner = building->tf.builder;
	qbool blast = inflictor != attacker;

	if ((building->tf.kind != tfeDispenser) && (building->tf.kind != tfeSentry))
	{
		return;
	}

	if (attacker->ct == ctPlayer)
	{
		damage *= 0.9 * ((attacker->super_damage_finished > g_globalvars.time) ? 4 : 1);
	}

	if ((attacker != owner) || (inflictor->tf.kind == tfeNone))
	{
		int classes = blast ? CC_TF_DMG_EXPLOSION : CC_TF_DMG_BULLET;

		damage *= (attacker == owner) ? 1 : tf_team_damage_scale(building, attacker, classes);
	}

	if (!tf_live() || (damage <= 0))
	{
		return;
	}

	building->s.v.health -= damage;

	if (building->s.v.health > 0)
	{
		return;
	}

	if ((attacker->ct == ctPlayer) && !tf_same_team(attacker, building))
	{
		attacker->s.v.frags += 1;
		G_bprint(PRINT_MEDIUM, "%s destroys %s's %s\n", attacker->netname, owner->netname,
					(building->tf.kind == tfeSentry) ? "sentry gun" : "dispenser");
	}

	tf_building_explode(building);
}

/**
 * @brief Whether there is room for a building in front of a player.
 * @param player the player
 * @param org where it would stand, set by this function
 * @return whether it can stand there
 */
static qbool tf_find_building_spot(gedict_t *player, vec3_t org)
{
	static const int s_corners[4][2] = { { -16, -16 }, { -16, 16 }, { 16, -16 }, { 16, 16 } };
	vec3_t angles;
	gedict_t *e;
	int i;

	SetVector(angles, 0, player->s.v.v_angle[1], 0);
	trap_makevectors(angles);
	VectorMA(player->s.v.origin, 64, g_globalvars.v_forward, org);

	traceline(PASSVEC3(player->s.v.origin), PASSVEC3(org), true, player);
	if (g_globalvars.trace_fraction != 1)
	{
		return false;
	}

	for (i = 0; i < 4; i++)
	{
		int contents = trap_pointcontents(org[0] + s_corners[i][0], org[1] + s_corners[i][1], org[2]);

		if ((contents == CONTENT_SOLID) || (contents == CONTENT_SKY))
		{
			return false;
		}
	}

	for (e = world; (e = findradius_ignore_solid(e, org, 64));)
	{
		if ((e != player) && (e->s.v.solid != SOLID_NOT) && (e->s.v.solid != SOLID_TRIGGER)
				&& (e->s.v.solid != SOLID_BSP))
		{
			return false;
		}
	}

	traceline(PASSVEC3(org), org[0], org[1], org[2] - 64, true, player);
	if ((g_globalvars.trace_fraction == 1) || g_globalvars.trace_startsolid)
	{
		return false;
	}

	VectorCopy(g_globalvars.trace_endpos, org);
	org[2] += 1;

	return true;
}

/**
 * @brief An engineer starts to build.
 * @param player the player
 * @param kind what to build
 */
void tf_start_building(gedict_t *player, tf_entity_t kind)
{
	int cost = (kind == tfeSentry) ? CC_TF_SENTRY_COST : CC_TF_DISPENSER_COST;
	vec3_t org;

	if ((player->tf.playerclass != tfcEngineer) || player->tf.busy || ISDEAD(player) || (match_in_progress == 1))
	{
		return;
	}

	if (*tf_building_slot(player, kind))
	{
		G_sprint(player, PRINT_HIGH, "You can only have one %s\nTry dismantling your old one\n",
					(kind == tfeSentry) ? "sentry gun" : "dispenser");

		return;
	}

	if (tf_live() && (player->s.v.ammo_cells < cost))
	{
		G_sprint(player, PRINT_HIGH, "You don't have enough metal, you need %d\n", cost);

		return;
	}

	if (!((int)player->s.v.flags & FL_ONGROUND) || !tf_find_building_spot(player, org))
	{
		G_sprint(player, PRINT_HIGH, "Not enough room to build here\n");

		return;
	}

	G_sprint(player, PRINT_HIGH, "You start building...\n");
	player->tf.busy = tfbBuilding;
	player->tf.busy_arg = kind;
	player->tf.busy_until = g_globalvars.time
			+ ((kind == tfeSentry) ? CC_TF_SENTRY_TIME : CC_TF_DISPENSER_TIME);
	player->weaponmodel = "";
	tf_update_speed(player);
}

/**
 * @brief Touch function of a dispenser: ask the player what to take.
 */
static void tf_dispenser_touch(void)
{
	if ((other->ct != ctPlayer) || ISDEAD(other) || other->tf.feigning || other->tf.menu
			|| (g_globalvars.time < other->tf.dispense_next) || !tf_live())
	{
		return;
	}

	if (!tf_same_team(self, other))
	{
		G_centerprint(self->tf.builder, "Enemies are using your dispenser!\n");
	}

	other->tf.dispense_next = g_globalvars.time + 0.5;
	other->tf.menu_ent = self;
	tf_open_menu(other, tfmDispenserUse);
}

/**
 * @brief A dispenser makes ammo and armour.
 */
static void tf_dispenser_think(void)
{
	int i;

	self->s.v.nextthink = g_globalvars.time + 12;

	for (i = 0; i < CC_TF_NUM_AMMO; i++)
	{
		float *ammo = tf_ammo(self, (tf_ammo_t)i);

		*ammo = min(s_dispenser_max[i], *ammo + s_dispenser_make[i]);
	}

	self->tf.armor = min(CC_TF_DISPENSER_ARMOR, self->tf.armor + 25);
}

/**
 * @brief Create the part that dispensers and sentry guns have in common.
 * @param player the engineer
 * @param kind which building
 * @param org where it stands
 * @return the building
 */
static gedict_t *tf_spawn_building(gedict_t *player, tf_entity_t kind, vec3_t org)
{
	gedict_t *building = spawn();

	building->tf.kind = kind;
	building->classname = (kind == tfeSentry) ? "building_sentrygun" : "building_dispenser";
	building->tf.builder = player;
	building->team_no = player->team_no;
	building->s.v.colormap = 0;
	building->s.v.skin = (player->team_no == 1) ? 0 : 1;
	building->s.v.solid = SOLID_BBOX;
	building->s.v.takedamage = DAMAGE_AIM;
	building->s.v.health = building->s.v.max_health = CC_TF_BUILDING_HEALTH;
	building->netname = player->netname;
	SetVector(building->s.v.angles, 0, (int)(player->s.v.v_angle[1] + 360) % 360, 0);
	setorigin(building, PASSVEC3(org));

	return building;
}

/**
 * @brief Finish a dispenser. It starts with a part of what the engineer carries.
 * @param player the engineer
 * @param org where it stands
 */
static void tf_spawn_dispenser(gedict_t *player, vec3_t org)
{
	gedict_t *dispenser = tf_spawn_building(player, tfeDispenser, org);
	int i;

	setmodel(dispenser, tf_asset(tfxDispenser));
	setsize(dispenser, -16, -16, 0, 16, 16, 48);
	setorigin(dispenser, PASSVEC3(org));
	dispenser->s.v.movetype = MOVETYPE_TOSS;

	for (i = 0; i < CC_TF_NUM_AMMO; i++)
	{
		float share = floor(*tf_ammo(player, (tf_ammo_t)i) * 0.25);

		*tf_ammo(dispenser, (tf_ammo_t)i) = share;

		if (tf_live())
		{
			*tf_ammo(player, (tf_ammo_t)i) -= share;
		}
	}

	dispenser->tf.armor = floor(player->s.v.armorvalue * 0.25);

	if (tf_live())
	{
		player->s.v.armorvalue -= dispenser->tf.armor;
	}

	dispenser->touch = (func_t) tf_dispenser_touch;
	dispenser->think = (func_t) tf_dispenser_think;
	dispenser->s.v.nextthink = g_globalvars.time + 12;
	player->tf.dispenser = dispenser;
}

/**
 * @brief Whether a sentry gun would shoot at a player.
 * @param gun the sentry gun
 * @param targ the player
 * @return whether it is an enemy it can see
 */
static qbool tf_sentry_wants(gedict_t *gun, gedict_t *targ)
{
	vec3_t offset;

	if ((targ->ct != ctPlayer) || ISDEAD(targ) || (targ->tf.playerclass == tfcNone) || targ->tf.feigning
			|| tf_same_team(gun, targ) || (targ->tf.disguise_team == gun->team_no)
			|| ((int)targ->s.v.items & IT_INVISIBILITY) || ((int)targ->s.v.flags & FL_NOTARGET))
	{
		return false;
	}

	VectorSubtract(targ->s.v.origin, gun->s.v.origin, offset);

	if (vlen(offset) > CC_TF_SENTRY_RANGE)
	{
		return false;
	}

	traceline(gun->s.v.origin[0], gun->s.v.origin[1], gun->s.v.origin[2] + 32, PASSVEC3(targ->s.v.origin), true, gun);

	return (g_globalvars.trace_fraction == 1) && !(g_globalvars.trace_inopen && g_globalvars.trace_inwater);
}

/**
 * @brief Find the nearest player a sentry gun would shoot at.
 * @param gun the sentry gun
 * @return the player, or NULL
 */
static gedict_t *tf_sentry_find(gedict_t *gun)
{
	gedict_t *best = NULL;
	gedict_t *p;
	vec3_t offset;
	float nearest = CC_TF_SENTRY_RANGE + 1;

	for (p = world; (p = find_plr(p));)
	{
		VectorSubtract(p->s.v.origin, gun->s.v.origin, offset);

		if ((vlen(offset) < nearest) && tf_sentry_wants(gun, p))
		{
			nearest = vlen(offset);
			best = p;
		}
	}

	return best;
}

/**
 * @brief The angle from one yaw to another.
 * @param from the one
 * @param to the other
 * @return the difference, from -180 to 180
 */
static float tf_yaw_difference(float from, float to)
{
	float difference = to - from;

	while (difference > 180)
	{
		difference -= 360;
	}

	while (difference < -180)
	{
		difference += 360;
	}

	return difference;
}

/**
 * @brief Turn the sentry gun "self" towards a yaw.
 * @param yaw the yaw
 * @param speed how far it can turn now
 * @return how far it still has to go
 */
static float tf_sentry_turn(float yaw, float speed)
{
	float difference = tf_yaw_difference(self->s.v.angles[1], yaw);

	self->s.v.angles[1] += bound(-speed, difference, speed);

	return fabs(tf_yaw_difference(self->s.v.angles[1], yaw));
}

/**
 * @brief The sentry gun "self" fires a rocket.
 * @param targ at whom
 */
static void tf_sentry_rocket(gedict_t *targ)
{
	vec3_t org;
	vec3_t dir;
	gedict_t *rocket;

	VectorCopy(self->s.v.origin, org);
	org[2] += 32;
	VectorSubtract(targ->s.v.origin, org, dir);
	VectorNormalize(dir);
	VectorMA(org, 24, dir, org);
	VectorScale(dir, 800, dir);

	sound(self, CHAN_ITEM, "weapons/sgun1.wav", 1, ATTN_NORM);
	rocket = tf_launch(self, "progs/missile.mdl", org, dir, dtTF_SENTRY_ROCKET, (func_t) tf_rocket_touch);
	rocket->dmg = 150;
	rocket->classname = "rocket";
	self->s.v.ammo_rockets--;
	self->tf.next_rocket = g_globalvars.time + 3;

	if (self->s.v.ammo_rockets == 10)
	{
		G_sprint(self->tf.builder, PRINT_HIGH, "Sentry gun is low on rockets\n");
	}
}

/**
 * @brief The sentry gun "self" fires.
 * @param targ at whom
 */
static void tf_sentry_fire(gedict_t *targ)
{
	vec3_t dir;
	vec3_t angles;

	if ((self->tf.level == 3) && (self->s.v.ammo_rockets > 0) && (g_globalvars.time >= self->tf.next_rocket))
	{
		tf_sentry_rocket(targ);
	}

	if (self->s.v.ammo_shells <= 0)
	{
		return;
	}

	self->s.v.ammo_shells--;

	if (self->s.v.ammo_shells == 20)
	{
		G_sprint(self->tf.builder, PRINT_HIGH, "Sentry gun is low on shells\n");
	}

	VectorSubtract(targ->s.v.origin, self->s.v.origin, dir);
	dir[2] -= 32;
	VectorNormalize(dir);
	vectoangles(dir, angles);
	SetVector(self->s.v.v_angle, -angles[0], angles[1], 0);
	sound(self, CHAN_WEAPON, tf_asset(tfxSndSniper), 1, ATTN_NORM);
	self->s.v.frame = (self->tf.level - 1) * 3 + 1 + (((int)self->s.v.ammo_shells) & 1);
	muzzleflash();
	FireBullets(4, dir, 0.1, 0.1, 0, dtTF_SENTRY_GUN);
}

/**
 * @brief With nobody to shoot at, the sentry gun "self" looks from side to side.
 */
static void tf_sentry_sweep(void)
{
	self->s.v.frame = (self->tf.level - 1) * 3;
	self->s.v.nextthink = g_globalvars.time + 0.1;

	if (!tf_sentry_turn(self->tf.turn_mid + self->tf.turn_dir * CC_TF_SENTRY_SWEEP, 3))
	{
		self->tf.turn_dir = -self->tf.turn_dir;

		if (g_random() < 0.3)
		{
			sound(self, CHAN_ITEM, tf_asset(tfxSndSentryIdle), 1, ATTN_NORM);
		}
	}
}

/**
 * @brief What the sentry gun "self" does over and over.
 */
static void tf_sentry_think(void)
{
	gedict_t *base = self->tf.base;
	gedict_t *targ = PROG_TO_EDICT(self->s.v.enemy);
	vec3_t dir;

	if (fabs(base->s.v.origin[0] - self->s.v.origin[0]) + fabs(base->s.v.origin[1] - self->s.v.origin[1]) > 15)
	{
		G_sprint(self->tf.builder, PRINT_HIGH, "Your sentry gun malfunctions\n");
		tf_building_explode(self);

		return;
	}

	setorigin(self, self->s.v.origin[0], self->s.v.origin[1], base->s.v.origin[2] + CC_TF_SENTRY_BASE_HEIGHT);

	if (match_in_progress == 1)
	{
		self->s.v.nextthink = g_globalvars.time + 0.5;

		return;
	}

	if ((targ == world) || !tf_sentry_wants(self, targ))
	{
		targ = tf_sentry_find(self);
		self->s.v.enemy = EDICT_TO_PROG(targ ? targ : world);

		if (!targ)
		{
			tf_sentry_sweep();

			return;
		}

		sound(self, CHAN_ITEM, tf_asset(tfxSndSentrySpot), 1, ATTN_NORM);
	}

	self->s.v.nextthink = g_globalvars.time + ((self->tf.level == 1) ? 0.2 : 0.1);
	VectorSubtract(targ->s.v.origin, self->s.v.origin, dir);

	if (tf_sentry_turn(vectoyaw(dir), CC_TF_SENTRY_TURN * ((self->tf.level == 1) ? 4 : 2)) <= 10)
	{
		tf_sentry_fire(targ);
	}
}

/**
 * @brief Finish a sentry gun.
 * @param player the engineer
 * @param org where it stands
 */
static void tf_spawn_sentry(gedict_t *player, vec3_t org)
{
	gedict_t *gun = tf_spawn_building(player, tfeSentry, org);
	gedict_t *base = spawn();

	base->tf.kind = tfeSentryBase;
	base->classname = "building_sentrygun_base";
	base->s.v.owner = EDICT_TO_PROG(gun);
	base->team_no = player->team_no;
	base->s.v.movetype = MOVETYPE_TOSS;
	base->s.v.solid = SOLID_TRIGGER;
	setmodel(base, tf_asset(tfxSentryBase));
	setsize(base, -16, -16, 0, 16, 16, 4);
	setorigin(base, PASSVEC3(org));

	setmodel(gun, tf_asset(tfxSentryGun));
	setsize(gun, -16, -16, -CC_TF_SENTRY_BASE_HEIGHT, 16, 16, 48);
	setorigin(gun, org[0], org[1], org[2] + CC_TF_SENTRY_BASE_HEIGHT);
	gun->s.v.movetype = MOVETYPE_NONE;
	gun->tf.base = base;
	gun->tf.level = 1;
	gun->tf.turn_mid = gun->s.v.angles[1];
	gun->tf.turn_dir = 1;
	gun->s.v.ammo_shells = 25;
	gun->think = (func_t) tf_sentry_think;
	gun->s.v.nextthink = g_globalvars.time + 0.5;
	player->tf.sentry = gun;
	sound(gun, CHAN_ITEM, tf_asset(tfxSndSentrySet), 1, ATTN_NORM);
}

/**
 * @brief An engineer has finished building.
 * @param player the engineer
 */
void tf_finish_building(gedict_t *player)
{
	tf_entity_t kind = (tf_entity_t)player->tf.busy_arg;
	int cost = (kind == tfeSentry) ? CC_TF_SENTRY_COST : CC_TF_DISPENSER_COST;
	vec3_t org;

	if (!tf_find_building_spot(player, org))
	{
		G_sprint(player, PRINT_HIGH, "Something is in the way\n");

		return;
	}

	if (tf_live())
	{
		if (player->s.v.ammo_cells < cost)
		{
			return;
		}

		player->s.v.ammo_cells -= cost;
	}

	if (kind == tfeSentry)
	{
		tf_spawn_sentry(player, org);
	}
	else
	{
		tf_spawn_dispenser(player, org);
	}

	G_sprint(player, PRINT_HIGH, "You finish building the %s\n", (kind == tfeSentry) ? "sentry gun" : "dispenser");
}

/**
 * @brief Move ammo from a player into a building.
 * @param player the player
 * @param building the building
 * @param ammo which ammo
 * @param amount how much at most
 * @param limit how much the building can hold
 */
static void tf_put_ammo(gedict_t *player, gedict_t *building, tf_ammo_t ammo, float amount, float limit)
{
	float *from = tf_ammo(player, ammo);
	float *to = tf_ammo(building, ammo);

	amount = max(0, min(min(amount, *from), limit - *to));
	*from -= amount;
	*to += amount;
}

/**
 * @brief Repair a building with the player's metal.
 * @param player the player
 * @param building the building
 */
static void tf_repair(gedict_t *player, gedict_t *building)
{
	float metal = ceil((building->s.v.max_health - building->s.v.health) / CC_TF_METAL_PER_REPAIR);

	metal = min(metal, player->s.v.ammo_cells);
	player->s.v.ammo_cells -= metal;
	building->s.v.health = min(building->s.v.max_health, building->s.v.health + metal * CC_TF_METAL_PER_REPAIR);
}

/**
 * @brief Take a building apart for half of its metal.
 * @param player the player
 * @param building the building
 */
static void tf_dismantle(gedict_t *player, gedict_t *building)
{
	gedict_t *owner = building->tf.builder;
	qbool sentry = building->tf.kind == tfeSentry;

	tf_give_ammo(player, tfaCells, (sentry ? CC_TF_SENTRY_COST : CC_TF_DISPENSER_COST) / 2);

	if (player != owner)
	{
		tf_team_print(player->team_no, NULL, va("%s dismantles %s's %s\n", player->netname, owner->netname,
							sentry ? "sentry gun" : "dispenser"));
	}
	else
	{
		G_sprint(player, PRINT_HIGH, "You dismantle the %s\n", sentry ? "sentry gun" : "dispenser");
	}

	tf_remove_building(building);
}

/**
 * @brief Improve a sentry gun by a level.
 * @param player the engineer
 * @param gun the sentry gun
 */
static void tf_upgrade_sentry(gedict_t *player, gedict_t *gun)
{
	if (gun->tf.level >= 3)
	{
		G_sprint(player, PRINT_HIGH, "The sentry gun can't be upgraded any further\n");

		return;
	}

	if (player->s.v.ammo_cells < CC_TF_SENTRY_COST)
	{
		G_sprint(player, PRINT_HIGH, "You need %d metal to upgrade the sentry gun\n", CC_TF_SENTRY_COST);

		return;
	}

	player->s.v.ammo_cells -= CC_TF_SENTRY_COST;
	gun->tf.level++;
	gun->s.v.max_health = floor(gun->s.v.max_health * 1.2);
	gun->s.v.health = gun->s.v.max_health;
	gun->s.v.frame = (gun->tf.level - 1) * 3;

	if (gun->tf.level == 3)
	{
		gun->s.v.ammo_rockets = min(CC_TF_SENTRY_ROCKETS, gun->s.v.ammo_rockets);
	}

	sound(gun, CHAN_ITEM, tf_asset(tfxSndSentrySet), 1, ATTN_NORM);
	G_sprint(player, PRINT_HIGH, "You upgrade the sentry gun to level %d\n", gun->tf.level);
}

/**
 * @brief Anyone takes something out of a dispenser.
 * @param player the player
 * @param dispenser the dispenser
 * @param choice 1 for ammo, 2 for armour
 */
static void tf_dispenser_take(gedict_t *player, gedict_t *dispenser, int choice)
{
	const tf_class_info_t *info = tf_class_info(player->tf.playerclass);
	float amount;
	int i;

	if (choice == 1)
	{
		for (i = 0; i < CC_TF_NUM_AMMO; i++)
		{
			float *held = tf_ammo(dispenser, (tf_ammo_t)i);

			*held -= tf_give_ammo(player, (tf_ammo_t)i, *held);
		}
	}
	else if (choice == 2)
	{
		amount = max(0, min(dispenser->tf.armor, info->armor[0] - player->s.v.armorvalue));

		if ((amount > 0) && (player->s.v.armortype <= 0))
		{
			player->s.v.armortype = min(0.3, info->armor_type[0]);
		}

		player->s.v.armorvalue += amount;
		dispenser->tf.armor -= amount;
	}

	sound(player, CHAN_ITEM, "weapons/lock4.wav", 1, ATTN_NORM);
}

/**
 * @brief A player has chosen from the menu of a building.
 * @param player the player
 * @param building the building
 * @param choice the number chosen
 */
void tf_building_menu(gedict_t *player, gedict_t *building, int choice)
{
	qbool sentry = building->tf.kind == tfeSentry;
	int i;

	if (player->tf.menu == tfmDispenserUse)
	{
		tf_dispenser_take(player, building, choice);

		return;
	}

	if (choice == 1)
	{
		for (i = 0; (i < CC_TF_NUM_AMMO) && !sentry; i++)
		{
			tf_put_ammo(player, building, (tf_ammo_t)i, s_dispenser_put[i], s_dispenser_max[i]);
		}

		if (sentry)
		{
			float limit = CC_TF_SENTRY_SHELLS * building->s.v.max_health / CC_TF_BUILDING_HEALTH;

			tf_put_ammo(player, building, tfaShells, 40, floor(limit));
			tf_put_ammo(player, building, tfaRockets, (building->tf.level == 3) ? 20 : 0, CC_TF_SENTRY_ROCKETS);
		}
	}
	else if ((choice == 2) && sentry)
	{
		tf_upgrade_sentry(player, building);
	}
	else if (choice == 2)
	{
		int armor = min(min(80, player->s.v.armorvalue), CC_TF_DISPENSER_ARMOR - building->tf.armor);

		player->s.v.armorvalue -= armor;
		building->tf.armor += armor;
	}
	else if (choice == 3)
	{
		tf_repair(player, building);
	}
	else if (choice == 4)
	{
		tf_dismantle(player, building);
	}
	else if ((choice == 6) && sentry)
	{
		building->tf.turn_mid = (int)(building->tf.turn_mid + 45) % 360;
	}
}

/**
 * @brief An engineer repairs a team-mate's armour.
 * @param player the engineer
 * @param targ the team-mate
 */
static void tf_repair_armor(gedict_t *player, gedict_t *targ)
{
	const tf_class_info_t *info = tf_class_info(targ->tf.playerclass);
	int metal = ceil((info->armor[0] - targ->s.v.armorvalue) / 4);

	metal = min(metal, min(10, player->s.v.ammo_cells));

	if ((metal <= 0) || (targ->s.v.armortype <= 0))
	{
		return;
	}

	player->s.v.ammo_cells -= metal;
	targ->s.v.armorvalue = min(info->armor[0], targ->s.v.armorvalue + metal * 4);
	sound(targ, CHAN_ITEM, "items/armor1.wav", 1, ATTN_NORM);
}

/**
 * @brief An engineer uses the spanner on something.
 * @param player the engineer
 * @param targ what the spanner touches
 * @return false if it is something to hit, not to mend
 */
qbool tf_spanner_use(gedict_t *player, gedict_t *targ)
{
	if (((targ->tf.kind == tfeDispenser) || (targ->tf.kind == tfeSentry)) && tf_same_team(player, targ))
	{
		if (targ->tf.kind == tfeSentry)
		{
			G_sprint(player, PRINT_HIGH, "Level %d Sentry Gun has %d health, %d shells, %d rockets\n",
						targ->tf.level, (int)targ->s.v.health, (int)targ->s.v.ammo_shells,
						(int)targ->s.v.ammo_rockets);
		}
		else
		{
			G_sprint(player, PRINT_HIGH, "Dispenser has %d health\n%d shells, %d nails, %d rockets\n"
						"%d cells, and %d armor\n", (int)targ->s.v.health, (int)targ->s.v.ammo_shells,
						(int)targ->s.v.ammo_nails, (int)targ->s.v.ammo_rockets, (int)targ->s.v.ammo_cells,
						targ->tf.armor);
		}

		player->tf.menu_ent = targ;
		tf_open_menu(player, (targ->tf.kind == tfeSentry) ? tfmSentry : tfmDispenser);

		return true;
	}

	if ((targ->ct == ctPlayer) && tf_same_team(player, targ))
	{
		tf_repair_armor(player, targ);

		return true;
	}

	if (targ->tfm.goal_activation & CC_TF_ACTIVATE_SPANNER)
	{
		tf_spanner_hits_goal(player, targ);

		return true;
	}

	return false;
}
