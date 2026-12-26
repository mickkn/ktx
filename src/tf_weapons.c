/**
 * @file tf_weapons.c
 * @brief Team Fortress: the weapons in the players' hands.
 */

#include "g_local.h"

void W_FireShotgun(void);
void W_FireSuperShotgun(void);
qbool can_prewar(qbool fire);

#define CC_TF_ROCKET_SPEED			900
#define CC_TF_NAIL_SPEED			1000
#define CC_TF_GRENADE_SPEED			600
#define CC_TF_GRENADE_LIFT			200
#define CC_TF_RIFLE_RANGE			8092
#define CC_TF_RIFLE_MIN_HEAT		50
#define CC_TF_RIFLE_MAX_HEAT		400
#define CC_TF_RIFLE_HEAT_STEP		3
#define CC_TF_RIFLE_STEADY_SPEED	50
#define CC_TF_CANNON_POWERUP_CELLS	7
#define CC_TF_MAX_PIPEBOMBS			15

/** Weapons, by tf_weapon_t. */
static const tf_weapon_info_t s_weapons[tfwMAX] =
{
	{ "nothing", 0, 0, tfaNone, 0, NULL, -1, 0, -1 },
	{ "Axe", 1, IT_AXE, tfaNone, 0, "progs/v_axe.mdl", -1, 0.5, -1 },
	{ "Knife", 1, IT_AXE, tfaNone, 0, NULL, tfxKnife, 0.5, -1 },
	{ "Spanner", 1, IT_AXE, tfaNone, 0, NULL, tfxSpanner, 0.5, -1 },
	{ "Medikit/Bioweapon", 1, IT_AXE, tfaNone, 0, NULL, tfxMedikit, 0.5, -1 },
	{ "Sniper Rifle", 2, IT_SHOTGUN, tfaShells, 1, NULL, tfxRifle, 1.5, -1 },
	{ "Rifle on Fully Auto", 3, IT_SUPER_SHOTGUN, tfaShells, 1, NULL, tfxRifle, 0.1, -1 },
	{ "Tranquiliser Gun", 2, IT_SHOTGUN, tfaShells, 1, "progs/v_shot.mdl", -1, 1.5, -1 },
	{ "Railgun", 2, IT_SHOTGUN, tfaNails, 1, NULL, tfxRailgun, 0.4, -1 },
	{ "Shotgun", 2, IT_SHOTGUN, tfaShells, 1, "progs/v_shot.mdl", -1, 0.5, 0 },
	{ "Super Shotgun", 3, IT_SUPER_SHOTGUN, tfaShells, 2, "progs/v_shot2.mdl", -1, 0.7, 1 },
	{ "Nailgun", 4, IT_NAILGUN, tfaNails, 1, "progs/v_nail.mdl", -1, 0.2, -1 },
	{ "Super Nailgun", 5, IT_SUPER_NAILGUN, tfaNails, 4, "progs/v_nail2.mdl", -1, 0.2, -1 },
	{ "Grenade Launcher", 6, IT_GRENADE_LAUNCHER, tfaRockets, 1, "progs/v_rock.mdl", -1, 0.6, 2 },
	{ "Pipebomb Launcher", 7, IT_ROCKET_LAUNCHER, tfaRockets, 1, "progs/v_rock.mdl", -1, 0.6, 2 },
	{ "Flamethrower", 6, IT_GRENADE_LAUNCHER, tfaCells, 1, "progs/v_rock.mdl", -1, 0.15, -1 },
	{ "Rocket Launcher", 7, IT_ROCKET_LAUNCHER, tfaRockets, 1, "progs/v_rock2.mdl", -1, 0.8, 3 },
	{ "Incendiary Cannon", 7, IT_ROCKET_LAUNCHER, tfaRockets, 3, "progs/v_rock2.mdl", -1, 1.2, -1 },
	{ "Assault Cannon", 7, IT_ROCKET_LAUNCHER, tfaShells, 1, NULL, tfxCannon, 0.1, -1 },
};

/** Rounds in each clip: shotgun, super shotgun, grenade and rocket launcher. */
static const int s_clip_size[CC_TF_NUM_CLIPS] = { 8, 16, 6, 4 };

/** Seconds to reload each clip. */
static const float s_reload_time[CC_TF_NUM_CLIPS] = { 2, 3, 4, 5 };

/**
 * @brief The table entry of a weapon.
 * @param weapon the weapon
 * @return its entry
 */
const tf_weapon_info_t *tf_weapon_info(tf_weapon_t weapon)
{
	return &s_weapons[weapon];
}

/**
 * @brief The clock that attack_finished of the player "self" runs on.
 * @return the time in seconds
 */
float tf_weapon_clock(void)
{
	return WeaponTime(self->client_time);
}

/**
 * @brief Hurt something, saying what with.
 * @param targ what is hit
 * @param inflictor the projectile, or the attacker
 * @param attacker who did it
 * @param damage how much
 * @param dtype what with
 */
void tf_hurt(gedict_t *targ, gedict_t *inflictor, gedict_t *attacker, float damage, deathType_t dtype)
{
	targ->deathtype = dtype;
	T_Damage(targ, inflictor, attacker, damage);
}

/**
 * @brief Send a temporary effect at a point to those who can see it.
 * @param type one of TE_*
 * @param org where
 */
void tf_effect(int type, vec3_t org)
{
	WriteByte(MSG_MULTICAST, SVC_TEMPENTITY);
	WriteByte(MSG_MULTICAST, type);

	if ((type == TE_GUNSHOT) || (type == TE_BLOOD))
	{
		WriteByte(MSG_MULTICAST, 3);
	}

	WriteCoord(MSG_MULTICAST, org[0]);
	WriteCoord(MSG_MULTICAST, org[1]);
	WriteCoord(MSG_MULTICAST, org[2]);
	trap_multicast(PASSVEC3(org), MULTICAST_PHS);
}

/**
 * @brief Nudge the view of the player "self", as firing does.
 * @param big whether it is a big nudge
 */
static void tf_kick(qbool big)
{
	g_globalvars.msg_entity = EDICT_TO_PROG(self);
	WriteByte(MSG_ONE, big ? SVC_BIGKICK : SVC_SMALLKICK);
}

/**
 * @brief Whether a player carries a weapon.
 * @param player the player
 * @param weapon the weapon
 * @return whether it is there
 */
qbool tf_has_weapon(gedict_t *player, tf_weapon_t weapon)
{
	return (weapon != tfwNone) && (player->tf.weapons & (1 << weapon));
}

/**
 * @brief Whether a player has the ammo to use a weapon.
 * @param player the player
 * @param weapon the weapon
 * @return whether there is enough for one shot
 */
static qbool tf_has_ammo_for(gedict_t *player, tf_weapon_t weapon)
{
	const tf_weapon_info_t *info = &s_weapons[weapon];

	if (info->ammo == tfaNone)
	{
		return true;
	}

	if ((weapon == tfwAssaultCannon) && (player->tf.spin == tfsStill)
			&& (player->s.v.ammo_cells < CC_TF_CANNON_POWERUP_CELLS))
	{
		return false;
	}

	// the double-barrelled guns can be let off with what is left
	return *tf_ammo(player, info->ammo) >= ((info->per_shot == 3) ? 3 : 1);
}

/**
 * @brief Work out the item bits that the status bar shows.
 * @param player the player
 */
void tf_update_items(gedict_t *player)
{
	static const int s_ammo_bits[CC_TF_NUM_AMMO + 1] = { IT_SHELLS, IT_NAILS, IT_ROCKETS, IT_CELLS, 0 };
	int items = (int)player->s.v.items & (IT_SUPERHEALTH | IT_INVISIBILITY | IT_INVULNERABILITY | IT_SUIT | IT_QUAD);
	int i;

	for (i = tfwAxe; i < tfwMAX; i++)
	{
		if (tf_has_weapon(player, (tf_weapon_t)i))
		{
			items |= s_weapons[i].item;
		}
	}

	items |= s_ammo_bits[s_weapons[player->tf.weapon].ammo] | player->tf.item_power;

	if (player->s.v.armorvalue > 0)
	{
		items |= (player->s.v.armortype > 0.61) ? IT_ARMOR3 : (player->s.v.armortype > 0.31) ? IT_ARMOR2 : IT_ARMOR1;
	}

	player->s.v.items = items;
}

/**
 * @brief Refresh what the client shows of the ammo of the weapon in hand.
 * @param player the player
 */
void tf_update_ammo(gedict_t *player)
{
	tf_ammo_t ammo = s_weapons[player->tf.weapon].ammo;

	if (player->tf.weapon == tfwMedikit)
	{
		player->s.v.currentammo = player->tf.medikit;
	}
	else if (player->tf.weapon == tfwSpanner)
	{
		player->s.v.currentammo = player->s.v.ammo_cells;
	}
	else
	{
		player->s.v.currentammo = (ammo == tfaNone) ? 0 : *tf_ammo(player, ammo);
	}
}

/**
 * @brief Take the weapon in tf.weapon into the hand of the player "self".
 */
void tf_set_weapon(void)
{
	const tf_weapon_info_t *info = &s_weapons[self->tf.weapon];

	if (ISDEAD(self) || (self->tf.playerclass == tfcNone) || self->tf.feigning)
	{
		return;
	}

	self->s.v.weapon = info->item;
	self->weaponmodel = info->model ? (char *)info->model : tf_asset((tf_asset_t)info->asset);
	self->weapon_index = info->slot;
	self->vw_index = vw_enabled ? info->slot : 0;
	self->walkframe = 0;
	player_run();
	tf_update_items(self);
	tf_update_ammo(self);
}

/**
 * @brief Whether the player "self" is held to the weapon in hand for now.
 * @return whether it can't be changed
 */
static qbool tf_weapon_locked(void)
{
	return self->tf.feigning || self->tf.busy || (self->tf.spin != tfsStill);
}

/**
 * @brief Put another weapon in the hand of the player "self".
 * @param weapon the weapon
 * @return whether it is in hand
 */
qbool tf_select_weapon(tf_weapon_t weapon)
{
	if (tf_weapon_locked() || !tf_has_weapon(self, weapon))
	{
		return false;
	}

	if (!tf_has_ammo_for(self, weapon))
	{
		G_sprint(self, PRINT_HIGH, "not enough ammo.\n");

		return false;
	}

	if (weapon == self->tf.weapon)
	{
		return true;
	}

	tf_stop_aiming(self);
	self->tf.last_weapon = self->tf.weapon;
	self->tf.weapon = weapon;
	self->tf.reload_done = 0;
	tf_set_weapon();

	return true;
}

/**
 * @brief Select the weapon of the player "self" that a number key stands for.
 * @param slot the number
 */
void tf_select_slot(int slot)
{
	int i;

	for (i = tfwAxe; i < tfwMAX; i++)
	{
		if ((s_weapons[i].slot == slot) && tf_has_weapon(self, (tf_weapon_t)i))
		{
			tf_select_weapon((tf_weapon_t)i);

			return;
		}
	}

	G_sprint(self, PRINT_HIGH, "no weapon.\n");
}

/**
 * @brief Select the next weapon of the player "self" that has ammo.
 * @param step 1 for the next, -1 for the one before
 */
void tf_cycle_weapon(int step)
{
	int weapon = self->tf.weapon;
	int i;

	for (i = 0; i < tfwMAX; i++)
	{
		weapon = (weapon + step + tfwMAX) % tfwMAX;

		if (tf_has_weapon(self, (tf_weapon_t)weapon) && tf_has_ammo_for(self, (tf_weapon_t)weapon))
		{
			tf_select_weapon((tf_weapon_t)weapon);

			return;
		}
	}
}

/**
 * @brief The player "self" is out of ammo: switch to the best weapon that has some.
 */
static void tf_out_of_ammo(void)
{
	int i;

	for (i = tfwMAX - 1; i >= tfwAxe; i--)
	{
		if ((i != tfwPipebombLauncher) && tf_has_weapon(self, (tf_weapon_t)i)
				&& tf_has_ammo_for(self, (tf_weapon_t)i))
		{
			tf_select_weapon((tf_weapon_t)i);

			return;
		}
	}
}

/**
 * @brief Take the ammo for a shot from the player "self". It is free before the match.
 * @param count how much
 */
static void tf_use_ammo(int count)
{
	float *ammo = tf_ammo(self, s_weapons[self->tf.weapon].ammo);

	if (tf_live())
	{
		*ammo = max(0, *ammo - count);
	}

	tf_update_ammo(self);
}

/**
 * @brief Say when the player "self" may attack again.
 * @param delay the weapon's own time, which a tranquiliser doubles
 */
void tf_attack_finished(float delay)
{
	if (self->tf.tranq_until > g_globalvars.time)
	{
		delay *= 2;
	}

	self->attack_finished = tf_weapon_clock() + delay;
}

/**
 * @brief Remove the oldest entities of a kind if a team has too many.
 * @param kind what to count
 * @param team the team, 0 for any
 * @param owner whose to count, or NULL for anyone's
 * @param limit how many may stay
 */
void tf_limit_entities(tf_entity_t kind, int team, gedict_t *owner, int limit)
{
	gedict_t *e;
	gedict_t *oldest;
	int count;

	do
	{
		count = 0;
		oldest = NULL;

		for (e = world; (e = nextent(e));)
		{
			if ((e->tf.kind != kind) || (team && (e->team_no != team)) || (e->ct == ctPlayer)
					|| (owner && (PROG_TO_EDICT(e->s.v.owner) != owner)))
			{
				continue;
			}

			count++;

			if (!oldest || (e->spawn_time < oldest->spawn_time))
			{
				oldest = e;
			}
		}

		if (count > limit)
		{
			ent_remove(oldest);
		}
	}
	while (count - 1 > limit);
}

/**
 * @brief Launch something.
 * @param owner whose it is
 * @param model its model
 * @param org where it starts
 * @param velocity how it moves
 * @param dtype what it does its damage as
 * @param touch what happens when it hits something
 * @return the new entity, which flies straight and goes after 6 seconds
 */
gedict_t *tf_launch(gedict_t *owner, char *model, vec3_t org, vec3_t velocity, deathType_t dtype, func_t touch)
{
	gedict_t *missile = spawn();

	missile->s.v.owner = EDICT_TO_PROG(owner);
	missile->team_no = owner->team_no;
	missile->isMissile = true;
	missile->s.v.movetype = MOVETYPE_FLYMISSILE;
	missile->s.v.solid = SOLID_BBOX;
	missile->deathtype = dtype;
	missile->touch = touch;
	missile->think = (func_t) SUB_Remove;
	missile->s.v.nextthink = g_globalvars.time + 6;
	VectorCopy(velocity, missile->s.v.velocity);
	vectoangles(velocity, missile->s.v.angles);
	setmodel(missile, model);
	setsize(missile, 0, 0, 0, 0, 0, 0);
	setorigin(missile, PASSVEC3(org));

	return missile;
}

/**
 * @brief Whether the projectile "self" is to do nothing about touching "other".
 *
 * It removes a projectile that has flown into the sky.
 *
 * @return whether the touch is over
 */
qbool tf_missile_ignores_touch(void)
{
	if (self->tf.hit_done || (EDICT_TO_PROG(other) == self->s.v.owner) || (other->s.v.solid == SOLID_TRIGGER))
	{
		return true;
	}

	self->tf.hit_done = true;

	if (trap_pointcontents(PASSVEC3(self->s.v.origin)) == CONTENT_SKY)
	{
		ent_remove(self);

		return true;
	}

	return false;
}

/**
 * @brief The player on whose account an entity does damage.
 * @param ent the entity
 * @return its owner, or the owner of that
 */
gedict_t *tf_responsible(gedict_t *ent)
{
	int i;

	for (i = 0; (i < 3) && (ent->ct != ctPlayer) && (ent->tf.builder || ent->s.v.owner); i++)
	{
		ent = ent->tf.builder ? ent->tf.builder : PROG_TO_EDICT(ent->s.v.owner);
	}

	return ent;
}

/**
 * @brief Touch function of nails and darts.
 */
void tf_nail_touch(void)
{
	if (tf_missile_ignores_touch())
	{
		return;
	}

	if (other->s.v.takedamage)
	{
		gedict_t *owner = tf_responsible(self);

		SpawnBlood(self->s.v.origin, self->dmg);
		tf_hurt(other, self, owner, self->dmg, (deathType_t)self->deathtype);

		if (self->deathtype == dtTF_TRANQ)
		{
			tf_tranquilise(other, owner);
		}
	}
	else
	{
		tf_effect((self->dmg > 18) ? TE_SUPERSPIKE : TE_SPIKE, self->s.v.origin);
	}

	ent_remove(self);
}

/**
 * @brief Touch function of the railgun's bolt, which passes through players.
 */
static void tf_rail_touch(void)
{
	vec3_t ahead;

	if (tf_missile_ignores_touch())
	{
		return;
	}

	if (!other->s.v.takedamage || (other->ct != ctPlayer))
	{
		if (other->s.v.takedamage)
		{
			tf_hurt(other, self, tf_responsible(self), self->dmg, (deathType_t)self->deathtype);
		}

		tf_effect(TE_LIGHTNINGBLOOD, self->s.v.origin);
		ent_remove(self);

		return;
	}

	SpawnBlood(self->s.v.origin, self->dmg);
	tf_hurt(other, self, tf_responsible(self), self->dmg, (deathType_t)self->deathtype);

	// go on behind the player
	normalize(self->s.v.velocity, ahead);
	VectorMA(self->s.v.origin, 64, ahead, ahead);

	if ((trap_pointcontents(PASSVEC3(ahead)) == CONTENT_SOLID) || (++self->tf.ticks > 4))
	{
		ent_remove(self);

		return;
	}

	VectorCopy(self->movement, self->s.v.velocity);
	setorigin(self, PASSVEC3(ahead));
	self->tf.hit_done = false;
}

/**
 * @brief Blow up a projectile and remove it.
 * @param damage damage at the centre
 * @param ignore someone the blast spares, or world
 */
void tf_explode(float damage, gedict_t *ignore)
{
	T_RadiusDamage(self, tf_responsible(self), damage, ignore, (deathType_t)self->deathtype);
	tf_effect(TE_EXPLOSION, self->s.v.origin);
	ent_remove(self);
}

/**
 * @brief Touch function of rockets, of players and of sentry guns.
 */
void tf_rocket_touch(void)
{
	vec3_t back;

	if (tf_missile_ignores_touch())
	{
		return;
	}

	if (other->s.v.takedamage)
	{
		tf_hurt(other, self, tf_responsible(self), 92 + g_random() * 20, (deathType_t)self->deathtype);
	}

	// out of the wall, so that the blast isn't stuck in it
	normalize(self->s.v.velocity, back);
	VectorMA(self->s.v.origin, -8, back, self->s.v.origin);
	tf_explode(self->dmg, other);
}

/**
 * @brief Touch function of the incendiary cannon's rockets.
 */
static void tf_incendiary_touch(void)
{
	gedict_t *owner = tf_responsible(self);
	gedict_t *head;
	vec3_t back;

	if (tf_missile_ignores_touch())
	{
		return;
	}

	normalize(self->s.v.velocity, back);
	VectorMA(self->s.v.origin, -8, back, self->s.v.origin);
	setorigin(self, PASSVEC3(self->s.v.origin));

	if (other->s.v.takedamage)
	{
		tf_hurt(other, self, owner, 30 + g_random() * 20, dtTF_INCENDIARY);
		tf_ignite(other, owner);
	}

	for (head = world; (head = findradius_ignore_solid(head, self->s.v.origin, 180));)
	{
		if (head->s.v.takedamage && (head != other) && CanDamage(head, self))
		{
			tf_hurt(head, self, owner, 10, dtTF_INCENDIARY);
			tf_ignite(head, owner);
		}
	}

	tf_spawn_flames(self->s.v.origin, owner, 3, 8);
	tf_effect(TE_EXPLOSION, self->s.v.origin);
	ent_remove(self);
}

/**
 * @brief Touch function of the flamethrower's flames.
 */
static void tf_flame_touch(void)
{
	gedict_t *owner = tf_responsible(self);

	if (tf_missile_ignores_touch())
	{
		return;
	}

	if (other->s.v.takedamage)
	{
		tf_hurt(other, self, owner, 10, dtTF_FLAME);
		tf_ignite(other, owner);
	}
	else if (g_random() < 0.3)
	{
		tf_spawn_flames(self->s.v.origin, owner, 1, 8);
	}

	ent_remove(self);
}

/**
 * @brief The hand weapon of the player "self" hits what is in front of it.
 *
 * The axe's animation calls it a moment after the attack.
 */
void tf_melee(void)
{
	vec3_t source;
	vec3_t dest;
	gedict_t *hit;

	antilag_lagmove_all_hitscan(self);
	trap_makevectors(self->s.v.v_angle);
	VectorCopy(self->s.v.origin, source);
	source[2] += 16;
	VectorMA(source, 64, g_globalvars.v_forward, dest);
	traceline(PASSVEC3(source), PASSVEC3(dest), false, self);
	antilag_unmove_all();

	if (g_globalvars.trace_fraction == 1.0)
	{
		return;
	}

	hit = PROG_TO_EDICT(g_globalvars.trace_ent);
	VectorMA(g_globalvars.trace_endpos, -4, g_globalvars.v_forward, dest);

	if ((self->tf.weapon == tfwSpanner) && tf_spanner_use(self, hit))
	{
		return;
	}

	if ((self->tf.weapon == tfwMedikit) && (hit->ct == ctPlayer))
	{
		tf_medikit_use(self, hit);

		return;
	}

	if (!hit->s.v.takedamage)
	{
		sound(self, CHAN_WEAPON, "player/axhit2.wav", 1, ATTN_NORM);
		tf_effect(TE_GUNSHOT, dest);

		return;
	}

	SpawnBlood(dest, 20);

	if (self->tf.weapon == tfwKnife)
	{
		qbool behind = tf_is_behind(self, hit);

		tf_hurt(hit, self, self, behind ? 120 : 40, behind ? dtTF_BACKSTAB : dtTF_KNIFE);

		return;
	}

	hit->axhitme = 1;
	tf_hurt(hit, self, self, 20, (self->tf.weapon == tfwSpanner) ? dtTF_SPANNER : dtAXE);
}

/**
 * @brief The player "self" shoots a rifle bullet, which hits at once.
 * @param damage what it does to the body
 * @param dtype what it does its damage as
 */
static void tf_fire_bullet(float damage, deathType_t dtype)
{
	vec3_t source;
	vec3_t dest;
	gedict_t *hit;
	float height;

	trap_makevectors(self->s.v.v_angle);
	VectorMA(self->s.v.origin, 10, g_globalvars.v_forward, source);
	source[2] = self->s.v.absmin[2] + self->s.v.size[2] * 0.7;
	VectorMA(source, CC_TF_RIFLE_RANGE, g_globalvars.v_forward, dest);

	antilag_lagmove_all_hitscan(self);
	traceline(PASSVEC3(source), PASSVEC3(dest), false, self);
	hit = PROG_TO_EDICT(g_globalvars.trace_ent);
	height = g_globalvars.trace_endpos[2] - hit->s.v.origin[2];
	antilag_unmove_all();

	if (g_globalvars.trace_fraction == 1.0)
	{
		return;
	}

	VectorMA(g_globalvars.trace_endpos, -4, g_globalvars.v_forward, dest);

	if (!hit->s.v.takedamage)
	{
		tf_effect(TE_GUNSHOT, dest);

		return;
	}

	SpawnBlood(dest, damage);

	if ((dtype == dtTF_SNIPER) && (hit->ct == ctPlayer))
	{
		if (height > 20)
		{
			damage *= 2;
			dtype = dtTF_SNIPER_HEAD;
		}
		else if (height < 0)
		{
			damage *= 0.5;
			dtype = dtTF_SNIPER_LEG;
			tf_hurt_legs(hit, self, 1);
		}
	}

	tf_hurt(hit, self, self, damage, dtype);
}

/**
 * @brief Stop charging a shot of the sniper rifle.
 * @param player the player
 */
void tf_stop_aiming(gedict_t *player)
{
	player->tf.aiming = false;
	player->tf.heat = 0;
	tf_set_fov(player, 0);
}

/**
 * @brief The player "self" pulls the trigger of the sniper rifle.
 */
static void tf_rifle_aim(void)
{
	if (!((int)self->s.v.flags & FL_ONGROUND))
	{
		return;
	}

	self->tf.aiming = true;
	self->tf.heat = CC_TF_RIFLE_MIN_HEAT;
	self->tf.heat_next = g_globalvars.time + 0.1;
}

/**
 * @brief While the player "self" holds the trigger of the sniper rifle, charge; then shoot.
 */
static void tf_rifle_think(void)
{
	float heat = self->tf.heat;
	qbool steady = vlen(self->s.v.velocity) <= CC_TF_RIFLE_STEADY_SPEED;

	if (!self->tf.aiming)
	{
		return;
	}

	if (!self->s.v.button0)
	{
		tf_stop_aiming(self);

		if (!((int)self->s.v.flags & FL_ONGROUND))
		{
			return;
		}

		tf_attack_finished(s_weapons[tfwSniperRifle].refire);
		sound(self, CHAN_WEAPON, tf_asset(tfxSndSniper), 1, ATTN_NORM);
		tf_kick(false);
		player_shot1();
		tf_use_ammo(1);
		tf_fire_bullet(heat, dtTF_SNIPER);

		return;
	}

	if (g_globalvars.time < self->tf.heat_next)
	{
		return;
	}

	self->tf.heat_next = g_globalvars.time + 0.1;

	if (steady)
	{
		self->tf.heat = min(heat + CC_TF_RIFLE_HEAT_STEP, CC_TF_RIFLE_MAX_HEAT);
	}

	if (self->tf.autozoom)
	{
		tf_set_fov(self, max(30, (self->tf.fov ? self->tf.fov : 90) - 5));
	}
}

/**
 * @brief Set the field of view of a player's client.
 * @param player the player
 * @param fov the angle, 0 to give the player's own back
 */
void tf_set_fov(gedict_t *player, int fov)
{
	if (fov == player->tf.fov)
	{
		return;
	}

	player->tf.fov = fov;

	if (!fov)
	{
		// the server can't read the client's fov, so players who want another say so
		fov = iKey(player, "tf_fov") ? bound(10, iKey(player, "tf_fov"), 170) : 90;
	}

	stuffcmd_flags(player, STUFFCMD_IGNOREINDEMO, "fov %d\n", fov);
}

/**
 * @brief Move the hands of the player "self" with a gun that fires on and on.
 * @param frame first of the two frames of the player's model
 * @param last last frame of the weapon's model
 */
static void tf_auto_animate(int frame, int last)
{
	int weaponframe = (int)self->s.v.weaponframe + 1;

	self->s.v.frame = (self->s.v.frame == frame) ? frame + 1 : frame;
	self->s.v.weaponframe = (weaponframe > last) ? 1 : weaponframe;
	self->client_nextthink = 0;
	self->think = (func_t) player_run;
	self->s.v.nextthink = g_globalvars.time + 0.25;
	muzzleflash();
}

/**
 * @brief The player "self" fires a nailgun.
 * @param super whether it is the super nailgun
 */
static void tf_fire_nails(qbool super)
{
	vec3_t org;
	vec3_t velocity;
	gedict_t *nail;

	// with too few nails for itself the super nailgun fires as the nailgun
	super = super && (self->s.v.ammo_nails >= 4);

	trap_makevectors(self->s.v.v_angle);
	VectorCopy(self->s.v.origin, org);
	org[2] += 16;

	if (!super)
	{
		self->tf.ticks = !self->tf.ticks;
		VectorMA(org, self->tf.ticks ? 4 : -4, g_globalvars.v_right, org);
	}

	VectorScale(g_globalvars.v_forward, CC_TF_NAIL_SPEED, velocity);
	sound(self, CHAN_WEAPON, super ? "weapons/spike2.wav" : "weapons/rocket1i.wav", 1, ATTN_NORM);
	nail = tf_launch(self, super ? "progs/s_spike.mdl" : "progs/spike.mdl", org, velocity, super ? dtSNG : dtNG,
						(func_t) tf_nail_touch);
	nail->dmg = super ? 26 : 18;
	nail->classname = "spike";
	tf_use_ammo(super ? 4 : 2);
	tf_auto_animate(103, 8);
	tf_kick(false);
}

/**
 * @brief The player "self" fires the tranquiliser gun or the railgun.
 * @param rail whether it is the railgun
 */
static void tf_fire_dart(qbool rail)
{
	vec3_t org;
	vec3_t velocity;
	gedict_t *dart;

	trap_makevectors(self->s.v.v_angle);
	VectorMA(self->s.v.origin, 8, g_globalvars.v_forward, org);
	org[2] += 16;
	VectorScale(g_globalvars.v_forward, 1500, velocity);
	sound(self, CHAN_WEAPON, tf_asset(rail ? tfxSndRailgun : tfxSndDart), 1, ATTN_NORM);
	dart = tf_launch(self, rail ? tf_asset(tfxRailBolt) : "progs/spike.mdl", org, velocity,
						rail ? dtTF_RAILGUN : dtTF_TRANQ, rail ? (func_t) tf_rail_touch : (func_t) tf_nail_touch);
	dart->dmg = rail ? 25 : 20;
	dart->classname = "spike";
	VectorCopy(velocity, dart->movement);
	tf_use_ammo(1);
	player_shot1();
	tf_kick(false);
}

/**
 * @brief The player "self" fires the rocket launcher or the incendiary cannon.
 * @param incendiary whether it is the incendiary cannon
 */
static void tf_fire_rocket(qbool incendiary)
{
	vec3_t org;
	vec3_t velocity;
	gedict_t *rocket;

	WS_Mark(self, wpRL);
	self->ps.wpn[wpRL].attacks++;
	trap_makevectors(self->s.v.v_angle);
	VectorMA(self->s.v.origin, 8, g_globalvars.v_forward, org);
	org[2] += 16;
	VectorScale(g_globalvars.v_forward, incendiary ? 600 : CC_TF_ROCKET_SPEED, velocity);
	sound(self, CHAN_WEAPON, "weapons/sgun1.wav", 1, ATTN_NORM);
	rocket = tf_launch(self, "progs/missile.mdl", org, velocity, incendiary ? dtTF_INCENDIARY : dtRL,
						incendiary ? (func_t) tf_incendiary_touch : (func_t) tf_rocket_touch);
	rocket->dmg = 92;
	rocket->classname = "rocket";
	tf_use_ammo(incendiary ? 3 : 1);
	player_rocket1();
	tf_kick(!incendiary);
}

/**
 * @brief A grenade from the launcher goes off.
 */
void tf_launched_explode(void)
{
	if (self->tf.kind == tfePipebomb)
	{
		self->tf.kind = tfeNone;
	}

	tf_explode(self->dmg, world);
}

/**
 * @brief Touch function of grenades and pipebombs from the launcher.
 */
static void tf_launched_touch(void)
{
	if (EDICT_TO_PROG(other) == self->s.v.owner)
	{
		return;
	}

	if ((self->tf.kind != tfePipebomb) && (other->s.v.takedamage == DAMAGE_AIM))
	{
		self->tf.hit_done = true;
		tf_launched_explode();

		return;
	}

	sound(self, CHAN_WEAPON, "weapons/bounce.wav", 1, ATTN_NORM);

	if (!self->s.v.velocity[0] && !self->s.v.velocity[1] && !self->s.v.velocity[2])
	{
		SetVector(self->s.v.avelocity, 0, 0, 0);
	}
}

/**
 * @brief The player "self" fires the grenade launcher.
 * @param pipebomb whether it is loaded with a pipebomb
 */
static void tf_fire_grenade(qbool pipebomb)
{
	vec3_t velocity;
	gedict_t *grenade;

	WS_Mark(self, wpGL);
	self->ps.wpn[wpGL].attacks++;
	trap_makevectors(self->s.v.v_angle);
	VectorScale(g_globalvars.v_forward, CC_TF_GRENADE_SPEED, velocity);
	VectorMA(velocity, CC_TF_GRENADE_LIFT + crandom() * 10, g_globalvars.v_up, velocity);
	VectorMA(velocity, crandom() * 10, g_globalvars.v_right, velocity);

	sound(self, CHAN_WEAPON, "weapons/grenade.wav", 1, ATTN_NORM);
	grenade = tf_launch(self, tf_asset(pipebomb ? tfxPipebomb : tfxHandGrenade), self->s.v.origin, velocity,
						pipebomb ? dtTF_PIPEBOMB : dtGL, (func_t) tf_launched_touch);
	grenade->s.v.movetype = MOVETYPE_BOUNCE;
	grenade->classname = "grenade";
	grenade->dmg = 120;
	SetVector(grenade->s.v.avelocity, 300, 300, 300);
	grenade->think = (func_t) tf_launched_explode;
	grenade->s.v.nextthink = g_globalvars.time + (pipebomb ? 120 : 2.5);

	if (pipebomb)
	{
		grenade->tf.kind = tfePipebomb;
		tf_limit_entities(tfePipebomb, self->team_no, NULL, CC_TF_MAX_PIPEBOMBS / max(1, tf_level()->teams));
	}

	tf_use_ammo(1);
	player_rocket1();
	tf_kick(false);
}

/**
 * @brief The player "self" fires the flamethrower.
 */
static void tf_fire_flame(void)
{
	vec3_t org;
	vec3_t velocity;
	gedict_t *flame;
	qbool drowned = self->s.v.waterlevel > 2;

	trap_makevectors(self->s.v.v_angle);
	VectorMA(self->s.v.origin, 16, g_globalvars.v_forward, org);
	org[2] += 16;
	VectorScale(g_globalvars.v_forward, drowned ? 50 : 600, velocity);
	tf_use_ammo(1);
	tf_auto_animate(107, 6);

	if (drowned)
	{
		sound(self, CHAN_WEAPON, tf_asset(tfxSndBubbles), 1, ATTN_NORM);
		flame = tf_launch(self, tf_asset(tfxBubble), org, velocity, dtTF_FLAME, (func_t) SUB_Remove);
		flame->s.v.velocity[2] = 80;
		flame->s.v.nextthink = g_globalvars.time + 1;
		tf_attack_finished(1);

		return;
	}

	sound(self, CHAN_AUTO, tf_asset(tfxSndFlame), 1, ATTN_NORM);
	flame = tf_launch(self, tf_asset(tfxFireSprite), org, velocity, dtTF_FLAME, (func_t) tf_flame_touch);
	flame->s.v.nextthink = g_globalvars.time + 0.6;
}

/**
 * @brief The player "self" fires a full automatic rifle.
 */
static void tf_fire_auto_rifle(void)
{
	sound(self, CHAN_WEAPON, tf_asset(tfxSndSniper), 1, ATTN_NORM);
	tf_use_ammo(1);
	tf_auto_animate(113, 6);
	tf_kick(false);
	tf_fire_bullet(8, dtTF_AUTORIFLE);
}

/**
 * @brief Set the phase of the barrels of the assault cannon of the player "self".
 * @param spin the phase
 */
static void tf_cannon_set(tf_spin_t spin)
{
	float now = tf_weapon_clock();

	self->tf.spin = spin;
	self->tf.heat_next = now;

	if (spin == tfsUp)
	{
		sound(self, CHAN_WEAPON, tf_asset(tfxSndCannonUp), 1, ATTN_NORM);
		self->tf.spin_until = now + 0.6;
	}
	else if (spin == tfsDown)
	{
		sound(self, CHAN_WEAPON, tf_asset(tfxSndCannonDown), 1, ATTN_NORM);
		self->tf.spin_until = now + 1.5;
	}

	tf_update_speed(self);
}

/**
 * @brief The player "self" pulls the trigger of the assault cannon.
 */
static void tf_cannon_start(void)
{
	if (!((int)self->s.v.flags & FL_ONGROUND))
	{
		return;
	}

	if (self->s.v.ammo_cells < CC_TF_CANNON_POWERUP_CELLS)
	{
		G_sprint(self, PRINT_MEDIUM, "Insufficient cells to power up the Assault Cannon\n");
		tf_attack_finished(0.5);

		return;
	}

	if (tf_live())
	{
		self->s.v.ammo_cells -= CC_TF_CANNON_POWERUP_CELLS;
	}

	tf_cannon_set(tfsUp);
}

/**
 * @brief Move the barrels of the assault cannon of the player "self", and fire it.
 */
static void tf_cannon_think(void)
{
	float now = tf_weapon_clock();
	qbool wants = self->s.v.button0 && (self->s.v.ammo_shells >= 1);
	vec3_t forward;

	if ((self->tf.spin == tfsStill) || (now < self->tf.heat_next))
	{
		return;
	}

	self->tf.heat_next = now + 0.1;
	self->s.v.weaponframe = ((int)self->s.v.weaponframe + 1) % 3;

	if ((self->tf.spin == tfsUp) && (now >= self->tf.spin_until))
	{
		tf_cannon_set(wants ? tfsFiring : tfsDown);
	}
	else if ((self->tf.spin == tfsDown) && (now >= self->tf.spin_until))
	{
		tf_cannon_set(tfsStill);
		tf_set_weapon();

		if (!tf_has_ammo_for(self, tfwAssaultCannon))
		{
			tf_out_of_ammo();
		}
	}
	else if ((self->tf.spin == tfsFiring) && !wants)
	{
		tf_cannon_set(tfsDown);
	}
	else if (self->tf.spin == tfsFiring)
	{
		SuperDamageSound();
		sound(self, CHAN_WEAPON, tf_asset(tfxSndCannonFire), 1, ATTN_NORM);
		tf_use_ammo(1);
		tf_auto_animate(103, 4);
		tf_kick(false);
		trap_makevectors(self->s.v.v_angle);
		aim(forward);
		FireBullets(5, forward, 0.04, 0.04, 0, dtTF_CANNON);
		self->s.v.currentammo = self->s.v.ammo_shells;
	}
}

/**
 * @brief Count the rounds of a shot of the player "self", and reload if the clip is empty.
 * @param rounds how many were fired
 */
static void tf_count_rounds(int rounds)
{
	int clip = s_weapons[self->tf.weapon].clip;

	if ((clip < 0) || !tf_live())
	{
		return;
	}

	self->tf.clip_used[clip] += rounds;

	if (self->tf.clip_used[clip] >= s_clip_size[clip])
	{
		tf_reload();
	}
}

/**
 * @brief The player "self" reloads the weapon in hand.
 */
void tf_reload(void)
{
	int clip = s_weapons[self->tf.weapon].clip;
	float left;

	if (self->tf.reload_done)
	{
		return;
	}

	if ((clip < 0) || (self->tf.clip_used[clip] <= 0))
	{
		if (clip >= 0)
		{
			G_sprint(self, PRINT_HIGH, "Your clip is full\n");
		}

		return;
	}

	left = *tf_ammo(self, s_weapons[self->tf.weapon].ammo);

	if (left <= s_clip_size[clip] - self->tf.clip_used[clip])
	{
		return; // everything there is, is in the clip
	}

	G_sprint(self, PRINT_HIGH, "reloading...\n");
	self->tf.reload_clip = clip;
	// a part of a clip takes a part of the time
	self->tf.reload_done = g_globalvars.time
			+ s_reload_time[clip] * min(1, (float)self->tf.clip_used[clip] / s_clip_size[clip]);
	self->weaponmodel = "";
}

/**
 * @brief See whether the player "self" has finished reloading.
 * @return whether the reload still goes on
 */
static qbool tf_reload_think(void)
{
	if (!self->tf.reload_done)
	{
		return false;
	}

	if (g_globalvars.time < self->tf.reload_done)
	{
		return true;
	}

	self->tf.reload_done = 0;
	self->tf.clip_used[self->tf.reload_clip] = 0;
	G_sprint(self, PRINT_HIGH, "finished reloading\n");
	tf_set_weapon();

	return false;
}

/**
 * @brief The player "self" swings the hand weapon.
 */
static void tf_swing(void)
{
	float r = g_random();

	sound(self, CHAN_WEAPON, "weapons/ax1.wav", 1, ATTN_NORM);

	if (r < 0.25)
	{
		player_axe1();
	}
	else if (r < 0.5)
	{
		player_axeb1();
	}
	else if (r < 0.75)
	{
		player_axec1();
	}
	else
	{
		player_axed1();
	}
}

/**
 * @brief Fire the shotgun or the super shotgun of the player "self".
 * @param super whether it is the super shotgun
 */
static void tf_fire_shotgun(qbool super)
{
	int rounds = (super && (self->s.v.ammo_shells >= 2)) ? 2 : 1;

	trap_makevectors(self->s.v.v_angle);
	player_shot1();
	self->s.v.currentammo = self->s.v.ammo_shells;

	if (super)
	{
		W_FireSuperShotgun();
	}
	else
	{
		W_FireShotgun();
	}

	tf_count_rounds(rounds);
}

/**
 * @brief The player "self" attacks with the weapon in hand.
 */
static void tf_attack(void)
{
	const tf_weapon_info_t *info = &s_weapons[self->tf.weapon];

	if (!tf_has_ammo_for(self, self->tf.weapon))
	{
		tf_out_of_ammo();
		tf_attack_finished(0.2);

		return;
	}

	tf_drop_disguise(self);

	if (self->tf.weapon == tfwSniperRifle)
	{
		tf_rifle_aim();

		return;
	}

	if (self->tf.weapon == tfwAssaultCannon)
	{
		tf_cannon_start();

		return;
	}

	self->show_hostile = g_globalvars.time + 1;
	SuperDamageSound();
	tf_attack_finished(info->refire);

	switch (self->tf.weapon)
	{
		case tfwAutoRifle:
			tf_fire_auto_rifle();
			break;

		case tfwTranq:
		case tfwRailgun:
			tf_fire_dart(self->tf.weapon == tfwRailgun);
			break;

		case tfwShotgun:
		case tfwSuperShotgun:
			tf_fire_shotgun(self->tf.weapon == tfwSuperShotgun);
			break;

		case tfwNailgun:
		case tfwSuperNailgun:
			tf_fire_nails(self->tf.weapon == tfwSuperNailgun);
			break;

		case tfwGrenadeLauncher:
		case tfwPipebombLauncher:
			tf_fire_grenade(self->tf.weapon == tfwPipebombLauncher);
			tf_count_rounds(1);
			break;

		case tfwFlamethrower:
			tf_fire_flame();
			break;

		case tfwRocketLauncher:
		case tfwIncendiary:
			tf_fire_rocket(self->tf.weapon == tfwIncendiary);
			tf_count_rounds(1);
			break;

		default:
			tf_swing();
			break;
	}
}

/**
 * @brief The mode's part of W_WeaponFrame(): commands and the weapon of the player "self".
 */
void tf_weapon_frame(void)
{
	tf_impulses();

	if ((self->tf.playerclass == tfcNone) || ISDEAD(self) || self->tf.feigning || intermission_running)
	{
		return;
	}

	if (self->tf.busy)
	{
		tf_stop_aiming(self);

		return;
	}

	tf_cannon_think();
	tf_rifle_think();

	if (tf_reload_think() || self->tf.aiming || (self->tf.spin != tfsStill))
	{
		return;
	}

	if (!self->s.v.button0 || (tf_weapon_clock() < self->attack_finished))
	{
		return;
	}

	if ((match_in_progress == 1) || !can_prewar(true))
	{
		return;
	}

	tf_attack();
}
