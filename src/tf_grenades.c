/**
 * @file tf_grenades.c
 * @brief Team Fortress: hand-thrown grenades.
 */

#include "g_local.h"

#define CC_TF_FUSE				3.0
#define CC_TF_CALTROP_FUSE		0.5
#define CC_TF_MIN_THROW			0.8
#define CC_TF_MAX_WORKING		2
#define CC_TF_MAX_FLARES		9
#define CC_TF_NAIL_TICKS		50
#define CC_TF_GAS_TICKS			20
#define CC_TF_NAPALM_TICKS		7
#define CC_TF_CALTROPS			6

/** Names of the grenades, by tf_grenade_t. */
static const char *s_names[tfgMAX] =
{ "", "Hand Grenade", "Concussion Grenade", "Nail Grenade", "Mirv Grenade", "Napalm Grenade", "Gas Grenade",
		"EMP Grenade", "Flare", "Caltrop Canister" };

/**
 * @brief The name of a grenade.
 * @param grenade the grenade
 * @return its name
 */
const char *tf_grenade_name(tf_grenade_t grenade)
{
	return s_names[grenade];
}

/**
 * @brief Start a grenade working where it lies, for those that go on for a while.
 * @param think what it does over and over
 * @param delay time before it starts
 */
static void tf_start_working(func_t think, float delay)
{
	self->tf.ticks = 0;
	self->think = think;
	self->s.v.nextthink = g_globalvars.time + delay;
	self->touch = (func_t) SUB_Null;
	self->s.v.solid = SOLID_NOT;
	SetVector(self->s.v.avelocity, 0, 0, 0);
}

/**
 * @brief One bomblet of a MIRV grenade goes off.
 */
static void tf_bomblet_explode(void)
{
	tf_explode(180, world);
}

/**
 * @brief A MIRV grenade goes off and scatters its bomblets.
 */
static void tf_mirv_explode(void)
{
	gedict_t *owner = PROG_TO_EDICT(self->s.v.owner);
	vec3_t velocity;
	int i;

	for (i = 0; i < 4; i++)
	{
		gedict_t *bomblet;

		SetVector(velocity, crandom() * 250, crandom() * 250, 300 + g_random() * 200);
		bomblet = tf_launch(owner, tf_asset(tfxBomblet), self->s.v.origin, velocity, dtTF_MIRV,
							(func_t) tf_grenade_bounce);
		bomblet->tf.kind = tfeGrenade;
		bomblet->tf.grenade = tfgMirv;
		bomblet->s.v.movetype = MOVETYPE_BOUNCE;
		SetVector(bomblet->s.v.avelocity, 250, 300, 400);
		bomblet->think = (func_t) tf_bomblet_explode;
		bomblet->s.v.nextthink = g_globalvars.time + 2 + g_random();
	}

	tf_explode(100, world);
}

/**
 * @brief A nail grenade fires its nails in all directions.
 */
static void tf_nail_grenade_think(void)
{
	gedict_t *owner = PROG_TO_EDICT(self->s.v.owner);
	vec3_t dir;
	vec3_t velocity;
	int i;

	SetVector(self->s.v.velocity, 0, 0, 0);

	if (++self->tf.ticks > CC_TF_NAIL_TICKS)
	{
		tf_explode(120, world);

		return;
	}

	self->s.v.angles[1] += 10 + g_random() * 20;
	self->s.v.nextthink = g_globalvars.time + 0.1;

	for (i = 0; i < 3; i++)
	{
		gedict_t *nail;

		SetVector(dir, 0, self->s.v.angles[1] + i * 120, 0);
		trap_makevectors(dir);
		VectorScale(g_globalvars.v_forward, 1000, velocity);
		nail = tf_launch(self, "progs/s_spike.mdl", self->s.v.origin, velocity, dtTF_NAILGREN,
							(func_t) tf_nail_touch);
		nail->s.v.owner = EDICT_TO_PROG(owner);
		nail->dmg = 40;
		// the owner isn't safe from it, but it mustn't hit the grenade
		nail->s.v.nextthink = g_globalvars.time + 2;
	}
}

/**
 * @brief A nail grenade has gone off: it rises and gets ready.
 */
static void tf_nail_grenade_start(void)
{
	tf_start_working((func_t) tf_nail_grenade_think, 0.7);
	self->tf.kind = tfeGrenadeCloud;
	self->s.v.movetype = MOVETYPE_FLY;
	setorigin(self, self->s.v.origin[0], self->s.v.origin[1], self->s.v.origin[2] + 8);
	SetVector(self->s.v.velocity, 0, 0, 40);
	tf_limit_entities(tfeGrenadeCloud, 0, PROG_TO_EDICT(self->s.v.owner), CC_TF_MAX_WORKING);
}

/**
 * @brief A concussion grenade goes off. It pushes everyone away and hurts no one.
 */
static void tf_concussion_explode(void)
{
	gedict_t *owner = PROG_TO_EDICT(self->s.v.owner);
	gedict_t *head;
	vec3_t offset;
	float points;

	for (head = world; (head = findradius_ignore_solid(head, self->s.v.origin, 240));)
	{
		if ((head->ct != ctPlayer) || ISDEAD(head) || (head->tf.playerclass == tfcNone) || head->tf.feigning)
		{
			continue;
		}

		VectorSubtract(head->s.v.origin, self->s.v.origin, offset);
		points = 240 - vlen(offset) * 0.5;

		if (!CanDamage(head, self) && (head != owner))
		{
			continue;
		}

		VectorScale(offset, points / 20, head->s.v.velocity);
		head->s.v.flags = (int)head->s.v.flags & ~FL_ONGROUND;

		if ((head == owner) || (tf_team_damage_scale(head, owner, CC_TF_DMG_EXPLOSION) > 0))
		{
			tf_concuss(head);
		}
	}

	tf_effect(TE_BLOOD, self->s.v.origin);
	tf_effect(TE_EXPLOSION, self->s.v.origin);
	ent_remove(self);
}

/**
 * @brief The fire of a napalm grenade flares up. It follows the grenade.
 */
static void tf_napalm_think(void)
{
	gedict_t *owner = PROG_TO_EDICT(self->s.v.owner);
	float damage = self->tf.ticks ? 20 : 40;
	gedict_t *head;

	if (trap_pointcontents(PASSVEC3(self->s.v.origin)) != CONTENT_EMPTY)
	{
		sound(self, CHAN_VOICE, tf_asset(tfxSndBubbles), 1, ATTN_NORM);
		ent_remove(self);

		return;
	}

	for (head = world; (head = findradius_ignore_solid(head, self->s.v.origin, 180));)
	{
		if (head->s.v.takedamage && CanDamage(head, self))
		{
			tf_hurt(head, self, owner, damage, dtTF_NAPALM);
			tf_ignite(head, owner);
		}
	}

	if (!self->tf.ticks)
	{
		tf_spawn_flames(self->s.v.origin, owner, 6, 20);
	}

	sound(self, CHAN_VOICE, tf_asset(tfxSndNapalm), 1, ATTN_NORM);
	tf_effect(TE_EXPLOSION, self->s.v.origin);
	self->s.v.nextthink = g_globalvars.time + 1;

	if (++self->tf.ticks > CC_TF_NAPALM_TICKS)
	{
		ent_remove(self);
	}
}

/**
 * @brief The gas of a gas grenade spreads.
 */
static void tf_gas_grenade_think(void)
{
	gedict_t *owner = PROG_TO_EDICT(self->s.v.owner);
	gedict_t *head;
	vec3_t org;

	if ((trap_pointcontents(PASSVEC3(self->s.v.origin)) != CONTENT_EMPTY) || (++self->tf.ticks > CC_TF_GAS_TICKS))
	{
		ent_remove(self);

		return;
	}

	for (head = world; (head = findradius_ignore_solid(head, self->s.v.origin, 200));)
	{
		if ((head->s.v.waterlevel < 3) && CanDamage(head, self) && tf_can_afflict(head, owner, true))
		{
			tf_gas(head);
			tf_hurt(head, self, owner, 10, dtTF_GAS);
		}
	}

	SetVector(org, self->s.v.origin[0] + crandom() * 80, self->s.v.origin[1] + crandom() * 80,
				self->s.v.origin[2] + g_random() * 50);
	tf_effect(TE_TAREXPLOSION, org);
	self->s.v.nextthink = g_globalvars.time + 0.75;
}

/**
 * @brief How hard an amount of ammo blows up in an EMP grenade's pulse.
 * @param ent the player, pack or building that holds the ammo
 * @param cells how much cells count for
 * @return the damage at the centre
 */
static float tf_ammo_blast(gedict_t *ent, float cells)
{
	return ent->s.v.ammo_shells * 0.75 + ent->s.v.ammo_rockets * 1.5 + ent->s.v.ammo_cells * cells;
}

/**
 * @brief The ammo that a player or a pack holds blows up.
 * @param ent the player or the pack
 * @param owner whose EMP grenade it was
 * @param damage how hard
 */
static void tf_blow_ammo(gedict_t *ent, gedict_t *owner, float damage)
{
	if (damage <= 0)
	{
		return;
	}

	T_RadiusDamage(ent, owner, damage, (ent->ct == ctPlayer) ? ent : world, dtTF_EMP_AMMO);
	tf_effect(TE_EXPLOSION, ent->s.v.origin);
}

/**
 * @brief A player is caught in the pulse of an EMP grenade.
 * @param targ the player
 * @param owner whose grenade it was
 */
static void tf_emp_player(gedict_t *targ, gedict_t *owner)
{
	float damage = tf_ammo_blast(targ, (targ->tf.playerclass == tfcEngineer) ? 0 : 0.75);

	if (!tf_can_afflict(targ, owner, true) || (damage <= 0))
	{
		return;
	}

	tf_blow_ammo(targ, owner, damage);
	targ->s.v.ammo_shells = (int)(targ->s.v.ammo_shells * 0.25);
	targ->s.v.ammo_rockets = (int)(targ->s.v.ammo_rockets * 0.25);

	if (targ->tf.playerclass != tfcEngineer)
	{
		targ->s.v.ammo_cells = (int)(targ->s.v.ammo_cells * 0.25);
	}

	tf_hurt(targ, self, owner, damage, dtTF_EMP_AMMO);
}

/**
 * @brief An ammo box or pack on the map is caught in the pulse of an EMP grenade.
 * @param item the box
 * @param owner whose grenade it was
 */
static void tf_emp_item(gedict_t *item, gedict_t *owner)
{
	float damage = 0;

	if (item->tf.kind == tfePack)
	{
		tf_blow_ammo(item, owner, min(250, tf_ammo_blast(item, 1.5)));
		ent_remove(item);

		return;
	}

	if ((item->s.v.solid != SOLID_TRIGGER) || !item->model || !tf_live())
	{
		return;
	}

	if (streq(item->classname, "item_shells"))
	{
		damage = 50 + item->aflag;
	}
	else if (streq(item->classname, "item_rockets"))
	{
		damage = 100 + 4 * item->aflag;
	}
	else if (streq(item->classname, "item_cells"))
	{
		damage = 100 + 3 * item->aflag;
	}
	else if (!strncmp(item->classname, "weapon_", 7))
	{
		damage = 60;
	}

	if (damage > 0)
	{
		tf_blow_ammo(item, owner, damage);
		tf_hide_item(item, 30);
	}
}

/**
 * @brief An EMP grenade goes off: whatever holds ammo or runs on power blows up.
 */
static void tf_emp_explode(void)
{
	gedict_t *owner = PROG_TO_EDICT(self->s.v.owner);
	gedict_t *caught[64];
	gedict_t *head;
	int count = 0;
	int i;

	// what blows up may remove others, so collect them first
	for (head = world; (count < 64) && (head = findradius_ignore_solid(head, self->s.v.origin, 240));)
	{
		if (head != self)
		{
			caught[count++] = head;
		}
	}

	for (i = 0; i < count; i++)
	{
		head = caught[i];

		if (strnull(head->classname) && (head->tf.kind == tfeNone))
		{
			continue;
		}

		if (head->ct == ctPlayer)
		{
			tf_emp_player(head, owner);
		}
		else if ((head->tf.kind == tfeDispenser) || (head->tf.kind == tfeSentry))
		{
			tf_hurt(head, self, owner, 200, dtTF_EMP);
		}
		else if (head->tf.kind == tfePipebomb)
		{
			head->s.v.nextthink = g_globalvars.time + 0.1;
		}
		else if (head->tf.kind == tfeDetpack)
		{
			tf_detpack_shorten(head, 1 + g_random() * 2);
		}
		else
		{
			tf_emp_item(head, owner);
		}
	}

	tf_effect(TE_TAREXPLOSION, self->s.v.origin);
	ent_remove(self);
}

/**
 * @brief Touch function of a caltrop on the floor.
 */
static void tf_caltrop_touch(void)
{
	gedict_t *owner = PROG_TO_EDICT(self->s.v.owner);

	if ((other->ct != ctPlayer) || ISDEAD(other) || !tf_can_afflict(other, owner, false))
	{
		return;
	}

	G_sprint(other, PRINT_HIGH, "Ouch! Caltrops!\n");
	tf_hurt_legs(other, owner, 2);
	tf_hurt(other, self, owner, 10, dtTF_CALTROP);
	ent_remove(self);
}

/**
 * @brief A caltrop canister opens and scatters its caltrops.
 */
static void tf_caltrop_explode(void)
{
	gedict_t *owner = PROG_TO_EDICT(self->s.v.owner);
	int i;

	for (i = 0; i < CC_TF_CALTROPS; i++)
	{
		gedict_t *caltrop = spawn();

		caltrop->classname = "caltrop";
		caltrop->tf.kind = tfeCaltrop;
		caltrop->isMissile = true;
		caltrop->s.v.owner = EDICT_TO_PROG(owner);
		caltrop->team_no = owner->team_no;
		caltrop->s.v.movetype = MOVETYPE_TOSS;
		caltrop->s.v.solid = SOLID_TRIGGER;
		setmodel(caltrop, tf_asset(tfxCaltrop));
		setsize(caltrop, -8, -8, 0, 8, 8, 8);
		setorigin(caltrop, PASSVEC3(self->s.v.origin));
		SetVector(caltrop->s.v.velocity, crandom() * 120, crandom() * 120, 150 + g_random() * 50);
		SetVector(caltrop->s.v.angles, 0, g_random() * 360, 0);
		caltrop->touch = (func_t) tf_caltrop_touch;
		caltrop->think = (func_t) SUB_Remove;
		caltrop->s.v.nextthink = g_globalvars.time + 10 + g_random() * 5;
	}

	ent_remove(self);
}

/**
 * @brief Touch function of a flare, which sticks to the world.
 */
static void tf_flare_touch(void)
{
	if ((EDICT_TO_PROG(other) == self->s.v.owner) || (other->s.v.solid != SOLID_BSP))
	{
		return;
	}

	SetVector(self->s.v.velocity, 0, 0, 0);
	SetVector(self->s.v.avelocity, 0, 0, 0);
	self->s.v.movetype = MOVETYPE_NONE;
	self->touch = (func_t) SUB_Null;
}

/**
 * @brief A player fires a flare, which needs no priming.
 * @param player the player
 */
static void tf_throw_flare(gedict_t *player)
{
	vec3_t velocity;
	gedict_t *flare;

	trap_makevectors(player->s.v.v_angle);
	VectorScale(g_globalvars.v_forward, 1200, velocity);
	flare = tf_launch(player, tf_asset(tfxFlare), player->s.v.origin, velocity, dtNONE, (func_t) tf_flare_touch);
	flare->tf.kind = tfeFlare;
	flare->s.v.effects = EF_BRIGHTLIGHT;
	flare->s.v.nextthink = g_globalvars.time + 40;
	sound(player, CHAN_WEAPON, "weapons/ax1.wav", 1, ATTN_NORM);
	tf_limit_entities(tfeFlare, player->team_no, NULL, CC_TF_MAX_FLARES / max(1, tf_level()->teams));
}

/**
 * @brief Touch function of a grenade that has not gone off.
 */
void tf_grenade_bounce(void)
{
	sound(self, CHAN_WEAPON, "weapons/bounce.wav", 1, ATTN_NORM);

	if (!self->s.v.velocity[0] && !self->s.v.velocity[1] && !self->s.v.velocity[2])
	{
		SetVector(self->s.v.avelocity, 0, 0, 0);
	}
}

/**
 * @brief A thrown grenade has reached the end of its fuse.
 */
static void tf_grenade_explode(void)
{
	self->tf.hit_done = true;

	switch (self->tf.grenade)
	{
		case tfgConcussion:
			tf_concussion_explode();
			break;

		case tfgNail:
			tf_nail_grenade_start();
			break;

		case tfgMirv:
			tf_mirv_explode();
			break;

		case tfgNapalm:
			tf_start_working((func_t) tf_napalm_think, 0);
			self->tf.kind = tfeGrenadeCloud;
			tf_limit_entities(tfeGrenadeCloud, 0, PROG_TO_EDICT(self->s.v.owner), CC_TF_MAX_WORKING);
			tf_napalm_think();
			break;

		case tfgGas:
			tf_start_working((func_t) tf_gas_grenade_think, 0.1);
			self->tf.kind = tfeGrenadeCloud;
			tf_limit_entities(tfeGrenadeCloud, 0, PROG_TO_EDICT(self->s.v.owner), CC_TF_MAX_WORKING);
			break;

		case tfgEmp:
			tf_emp_explode();
			break;

		case tfgCaltrop:
			tf_caltrop_explode();
			break;

		default:
			tf_explode(180, world);
			break;
	}
}

/**
 * @brief Let go of the primed grenade.
 * @param player the player
 * @param velocity how it flies
 * @param fuse time left before it goes off
 */
static void tf_release_grenade(gedict_t *player, vec3_t velocity, float fuse)
{
	static const deathType_t s_causes[tfgMAX] =
	{ dtNONE, dtTF_HANDGREN, dtNONE, dtTF_NAILGREN, dtTF_MIRV, dtTF_NAPALM, dtTF_GAS, dtTF_EMP, dtNONE, dtTF_CALTROP };
	static const tf_asset_t s_models[tfgMAX] =
	{ tfxHandGrenade, tfxHandGrenade, tfxHandGrenade, tfxBigGrenade, tfxBigGrenade, tfxBigGrenade, tfxPipebomb,
			tfxPipebomb, tfxFlare, tfxHandGrenade };
	tf_grenade_t type = player->tf.primed;
	gedict_t *grenade;

	player->tf.primed = tfgNone;
	player->tf.throw_queued = false;
	grenade = tf_launch(player, tf_asset(s_models[type]), player->s.v.origin, velocity, s_causes[type],
						(func_t) tf_grenade_bounce);
	grenade->classname = "grenade";
	grenade->tf.kind = tfeGrenade;
	grenade->tf.grenade = type;
	grenade->s.v.movetype = MOVETYPE_BOUNCE;
	grenade->s.v.skin = type;
	SetVector(grenade->s.v.avelocity, 300, 300, 300);
	grenade->think = (func_t) tf_grenade_explode;
	grenade->s.v.nextthink = g_globalvars.time + max(0.01, fuse);
}

/**
 * @brief The time between the pin coming out and the grenade going off.
 * @param grenade which grenade
 * @return the time in seconds
 */
static float tf_fuse(tf_grenade_t grenade)
{
	return CC_TF_MIN_THROW + ((grenade == tfgCaltrop) ? CC_TF_CALTROP_FUSE : CC_TF_FUSE);
}

/**
 * @brief A player pulls the pin of a grenade.
 * @param player the player
 * @param slot which grenade, 0 or 1
 */
void tf_prime(gedict_t *player, int slot)
{
	tf_grenade_t type = player->tf.gren_type[slot];

	if (player->tf.primed || player->tf.feigning || (player->tf.busy == tfbDetpack) || (match_in_progress == 1))
	{
		return;
	}

	if ((type == tfgNone) || (player->tf.gren_count[slot] <= 0))
	{
		G_sprint(player, PRINT_MEDIUM, "You have none of those\n");

		return;
	}

	if (tf_live())
	{
		player->tf.gren_count[slot]--;
	}

	if (type == tfgFlare)
	{
		G_sprint(player, PRINT_HIGH, "Flare lit\n");
		tf_throw_flare(player);

		return;
	}

	G_sprint(player, PRINT_HIGH, "%s primed, %s\n", s_names[type],
				(type == tfgCaltrop) ? "0.5 seconds..." : "3 seconds...");
	sound(player, CHAN_ITEM, "weapons/lock4.wav", 0.5, ATTN_IDLE);
	player->tf.primed = type;
	player->tf.primed_time = g_globalvars.time;
	player->tf.throw_queued = false;
}

/**
 * @brief A player throws the primed grenade, as soon as it can be thrown.
 * @param player the player
 */
void tf_throw(gedict_t *player)
{
	if (player->tf.primed)
	{
		player->tf.throw_queued = true;
	}
}

/**
 * @brief A dead player lets go of the primed grenade.
 * @param player the player
 */
void tf_drop_primed(gedict_t *player)
{
	vec3_t up;

	if (!player->tf.primed)
	{
		return;
	}

	SetVector(up, 0, 0, 200);
	tf_release_grenade(player, up, player->tf.primed_time + tf_fuse(player->tf.primed) - g_globalvars.time);
}

/**
 * @brief Watch the grenade in a player's hand: throw it, or let it go off.
 * @param player the player
 */
void tf_primed_think(gedict_t *player)
{
	float held = g_globalvars.time - player->tf.primed_time;
	float fuse;
	vec3_t velocity;

	if (!player->tf.primed)
	{
		return;
	}

	fuse = tf_fuse(player->tf.primed);

	if (held >= fuse)
	{
		G_sprint(player, PRINT_HIGH, "Next time throw the grenade and keep the pin!\n");
		SetVector(velocity, 0, 0, 1);
		tf_release_grenade(player, velocity, 0);

		return;
	}

	if (!player->tf.throw_queued || (held < ((player->tf.primed == tfgCaltrop) ? CC_TF_CALTROP_FUSE : CC_TF_MIN_THROW)))
	{
		return;
	}

	trap_makevectors(player->s.v.v_angle);
	VectorScale(g_globalvars.v_forward, 600, velocity);
	VectorMA(velocity, 200, g_globalvars.v_up, velocity);
	sound(player, CHAN_WEAPON, "weapons/ax1.wav", 1, ATTN_NORM);
	tf_drop_disguise(player);
	tf_release_grenade(player, velocity, fuse - held);
}
