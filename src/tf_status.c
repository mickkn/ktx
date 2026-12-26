/**
 * @file tf_status.c
 * @brief Team Fortress: fire, infection, concussion, gas, tranquiliser, healing and speed.
 */

#include "g_local.h"

#define CC_TF_MAX_FLAMES			4
#define CC_TF_BURN_TIME				4.5
#define CC_TF_BURN_STEP				0.3
#define CC_TF_MAX_WORLD_FLAMES		20
#define CC_TF_CONC_MAX				800
#define CC_TF_CONC_STEP				0.25
#define CC_TF_GAS_STEP				0.3
#define CC_TF_INFECTION_STEP		3
#define CC_TF_INFECTION_RANGE		80
#define CC_TF_AIM_SPEED				80

/**
 * @brief Whether a player is held to the spot.
 * @param player the player
 * @return whether moving is refused
 */
qbool tf_rooted(gedict_t *player)
{
	return player->tf.busy || player->tf.feigning || (player->tf.spin != tfsStill);
}

/**
 * @brief Work out how fast a player can run.
 * @param player the player
 */
void tf_update_speed(gedict_t *player)
{
	float speed = tf_class_info(player->tf.playerclass)->speed;

	if (tf_rooted(player) && (player->tf.playerclass != tfcNone))
	{
		player->maxspeed = 0;

		return;
	}

	if (player->tf.item_effects & CC_TF_CARRY_SLOW)
	{
		speed *= 0.5;
	}

	if (player->tf.tranq_until > g_globalvars.time)
	{
		speed *= 0.5;
	}

	speed *= (10 - min(6, player->tf.leg_damage)) / 10;

	if (player->tf.aiming)
	{
		speed = min(speed, CC_TF_AIM_SPEED);
	}

	player->maxspeed = speed;
}

/**
 * @brief Whether an attack that does more than damage works on a player.
 * @param targ who is hit
 * @param attacker who did it
 * @param blast whether it counts as an explosion for the teamplay setting
 * @return whether it does
 */
qbool tf_can_afflict(gedict_t *targ, gedict_t *attacker, qbool blast)
{
	if ((targ->ct != ctPlayer) || ISDEAD(targ) || (targ->tf.playerclass == tfcNone) || !tf_live())
	{
		return false;
	}

	if (targ->invincible_finished > g_globalvars.time)
	{
		return false;
	}

	return tf_team_damage_scale(targ, attacker, blast ? CC_TF_DMG_EXPLOSION : CC_TF_DMG_BULLET) > 0;
}

/**
 * @brief Set a player on fire.
 * @param targ the player
 * @param attacker who did it
 */
void tf_ignite(gedict_t *targ, gedict_t *attacker)
{
	if (!tf_can_afflict(targ, attacker, true) || (targ->s.v.waterlevel > 1)
			|| (targ->radsuit_finished > g_globalvars.time))
	{
		return;
	}

	if ((targ->tf.armorclass & CC_TF_DMG_FIRE) && (targ->s.v.armorvalue > 0))
	{
		return;
	}

	if (!targ->tf.flames)
	{
		G_sprint(targ, PRINT_HIGH, "You are on fire!\n");
		stuffcmd_flags(targ, STUFFCMD_IGNOREINDEMO, "bf\n");
		targ->tf.burn_next = g_globalvars.time + CC_TF_BURN_STEP;
	}

	targ->tf.flames = min(CC_TF_MAX_FLAMES, targ->tf.flames + 1);
	targ->tf.burn_until = g_globalvars.time + CC_TF_BURN_TIME;
	targ->tf.igniter = attacker;
}

/**
 * @brief Burn a player who is on fire.
 * @param player the player
 */
static void tf_burn_think(gedict_t *player)
{
	if (!player->tf.flames || (g_globalvars.time < player->tf.burn_next))
	{
		return;
	}

	if ((g_globalvars.time >= player->tf.burn_until) || (player->s.v.waterlevel > 1))
	{
		if (player->s.v.waterlevel > 1)
		{
			sound(player, CHAN_AUTO, tf_asset(tfxSndBubbles), 1, ATTN_NORM);
		}

		player->tf.flames = 0;

		return;
	}

	player->tf.burn_next = g_globalvars.time + CC_TF_BURN_STEP;
	sound(player, CHAN_AUTO, tf_asset(tfxSndFire), 0.5, ATTN_NORM);
	tf_hurt(player, player->tf.igniter, player->tf.igniter, max(1, player->tf.flames * 0.9), dtTF_BURN);
}

/**
 * @brief Touch function of a flame on the floor.
 */
static void tf_world_flame_touch(void)
{
	gedict_t *owner = PROG_TO_EDICT(self->s.v.owner);

	if ((other->ct != ctPlayer) || (g_globalvars.time < other->tf.burn_next))
	{
		return;
	}

	tf_hurt(other, self, owner, 10, dtTF_BURN);
	tf_ignite(other, owner);
	other->tf.burn_next = g_globalvars.time + CC_TF_BURN_STEP;
}

/**
 * @brief Leave flames burning on the floor.
 * @param org where
 * @param owner whose doing it is
 * @param count how many
 * @param life for how many seconds
 */
void tf_spawn_flames(vec3_t org, gedict_t *owner, int count, float life)
{
	int i;

	if (trap_pointcontents(PASSVEC3(org)) != CONTENT_EMPTY)
	{
		return;
	}

	for (i = 0; i < count; i++)
	{
		gedict_t *flame = spawn();

		flame->tf.kind = tfeFlame;
		flame->classname = "flame";
		flame->isMissile = true;
		flame->s.v.owner = EDICT_TO_PROG(owner);
		flame->team_no = owner->team_no;
		flame->s.v.movetype = MOVETYPE_TOSS;
		flame->s.v.solid = SOLID_TRIGGER;
		SetVector(flame->s.v.velocity, crandom() * 100 * (count > 1), crandom() * 100 * (count > 1), 50);
		setmodel(flame, tf_asset(tfxFlame));
		setsize(flame, -8, -8, 0, 8, 8, 16);
		setorigin(flame, PASSVEC3(org));
		flame->touch = (func_t) tf_world_flame_touch;
		flame->think = (func_t) SUB_Remove;
		flame->s.v.nextthink = g_globalvars.time + life + g_random();
	}

	tf_limit_entities(tfeFlame, 0, NULL, CC_TF_MAX_WORLD_FLAMES);
}

/**
 * @brief Infect a player with the bioweapon.
 * @param targ the player
 * @param attacker who did it
 * @param team the team it was done for
 */
void tf_infect(gedict_t *targ, gedict_t *attacker, int team)
{
	if (targ->tf.infected || (targ->tf.playerclass == tfcMedic) || !tf_can_afflict(targ, attacker, false)
			|| (targ->team_no == team))
	{
		return;
	}

	G_sprint(targ, PRINT_HIGH, "You have been infected!\n");
	targ->tf.infected = true;
	targ->tf.infector = attacker;
	targ->tf.infector_team = team;
	targ->tf.infection_next = g_globalvars.time + 2;
}

/**
 * @brief Make a sick player sicker, and those around too.
 * @param player the player
 */
static void tf_infection_think(gedict_t *player)
{
	gedict_t *p;

	if (!player->tf.infected || (g_globalvars.time < player->tf.infection_next))
	{
		return;
	}

	player->tf.infection_next = g_globalvars.time + CC_TF_INFECTION_STEP;

	for (p = world; (p = findradius_ignore_solid(p, player->s.v.origin, CC_TF_INFECTION_RANGE));)
	{
		if ((p != player) && (p->ct == ctPlayer) && CanDamage(p, player))
		{
			tf_infect(p, player->tf.infector, player->tf.infector_team);
		}
	}

	SpawnBlood(player->s.v.origin, 8);
	tf_hurt(player, player->tf.infector, player->tf.infector, 8, dtTF_INFECTION);
}

/**
 * @brief Tranquilise a player.
 * @param targ the player
 * @param attacker who did it
 */
void tf_tranquilise(gedict_t *targ, gedict_t *attacker)
{
	if (!tf_can_afflict(targ, attacker, false))
	{
		return;
	}

	G_sprint(targ, PRINT_HIGH, "You feel tired...\n");
	targ->tf.tranq_until = g_globalvars.time + 15;
	tf_update_speed(targ);
}

/**
 * @brief Concuss a player. Another concussion adds to the first.
 * @param targ the player
 */
void tf_concuss(gedict_t *targ)
{
	if (!tf_live() || (targ->invincible_finished > g_globalvars.time)
			|| ((targ->tf.playerclass == tfcHwguy) && (targ->tf.spin == tfsFiring)))
	{
		return;
	}

	targ->tf.conc_level = min(CC_TF_CONC_MAX * 1.5, targ->tf.conc_level + CC_TF_CONC_MAX);
	targ->tf.conc_next = g_globalvars.time;
}

/**
 * @brief Make a concussed player stumble.
 *
 * It pushes the player about and leaves the view alone. In the air there is
 * half as much of it.
 *
 * @param player the player
 */
static void tf_conc_think(gedict_t *player)
{
	float angle = g_globalvars.time * 3 + NUM_FOR_EDICT(player);
	float push;

	if ((player->tf.conc_level <= 0) || (g_globalvars.time < player->tf.conc_next))
	{
		return;
	}

	player->tf.conc_next = g_globalvars.time + CC_TF_CONC_STEP;
	player->tf.conc_level -= (player->tf.playerclass == tfcMedic) ? 20 : 10;

	if (player->tf.conc_level <= 0)
	{
		player->tf.conc_level = 0;

		return;
	}

	if (tf_rooted(player))
	{
		return;
	}

	push = 160 * min(1, player->tf.conc_level / CC_TF_CONC_MAX);

	if (!((int)player->s.v.flags & FL_ONGROUND))
	{
		push *= 0.5;
	}

	player->s.v.velocity[0] += cos(angle) * push;
	player->s.v.velocity[1] += sin(angle * 0.7) * push;
}

/**
 * @brief Make a player hallucinate.
 * @param targ the player
 */
void tf_gas(gedict_t *targ)
{
	if (targ->tf.gas_level <= 0)
	{
		G_sprint(targ, PRINT_HIGH, "Run for your life! The bogeyman is after you!\n");
	}

	targ->tf.gas_level = (targ->tf.gas_level <= 0) ? 150 : targ->tf.gas_level + 25;
}

/**
 * @brief Show a player who breathed in gas something that isn't there.
 * @param player the player
 */
static void tf_gas_think(gedict_t *player)
{
	static const int s_visions[6] =
	{ TE_EXPLOSION, TE_SPIKE, TE_SUPERSPIKE, TE_TAREXPLOSION, TE_WIZSPIKE, TE_TELEPORT };

	if ((player->tf.gas_level <= 0) || (g_globalvars.time < player->tf.gas_next))
	{
		return;
	}

	player->tf.gas_next = g_globalvars.time + CC_TF_GAS_STEP;
	player->tf.gas_level -= (player->tf.playerclass == tfcMedic) ? 5 : 2.5;

	if (player->tf.gas_level <= 0)
	{
		G_sprint(player, PRINT_HIGH, "You feel a little better now\n");

		return;
	}

	g_globalvars.msg_entity = EDICT_TO_PROG(player);
	WriteByte(MSG_ONE, SVC_TEMPENTITY);
	WriteByte(MSG_ONE, s_visions[i_rnd(0, 5)]);
	WriteCoord(MSG_ONE, player->s.v.origin[0] + crandom() * 200);
	WriteCoord(MSG_ONE, player->s.v.origin[1] + crandom() * 200);
	WriteCoord(MSG_ONE, player->s.v.origin[2] + crandom() * 50);

	if (g_random() < 0.2)
	{
		stuffcmd_flags(player, STUFFCMD_IGNOREINDEMO, "bf\n");
	}
}

/**
 * @brief Hurt a player's legs.
 * @param targ the player
 * @param attacker who did it
 * @param amount how badly; each point costs a tenth of the speed
 */
void tf_hurt_legs(gedict_t *targ, gedict_t *attacker, float amount)
{
	if (!tf_can_afflict(targ, attacker, false))
	{
		return;
	}

	targ->tf.leg_damage = min(6, targ->tf.leg_damage + amount);
	tf_update_speed(targ);
}

/**
 * @brief Rid a player of everything but wounds.
 * @param player the player
 * @return whether there was anything to cure
 */
qbool tf_cure(gedict_t *player)
{
	qbool sick = player->tf.infected || player->tf.flames || (player->tf.conc_level > 0)
			|| (player->tf.gas_level > 0) || (player->tf.tranq_until > g_globalvars.time);

	player->tf.infected = false;
	player->tf.flames = 0;
	player->tf.conc_level = 0;
	player->tf.gas_level = 0;
	player->tf.tranq_until = 0;

	return sick;
}

/**
 * @brief A medic treats a team-mate with the medikit.
 * @param medic the medic
 * @param patient the team-mate
 */
static void tf_heal(gedict_t *medic, gedict_t *patient)
{
	float maximum = patient->s.v.max_health;
	qbool was_infected = patient->tf.infected;
	qbool by_enemy = was_infected && (patient->tf.infector_team != medic->team_no);

	if (tf_cure(patient))
	{
		G_sprint(patient, PRINT_HIGH, "You have been cured by %s!\n", medic->netname);
		G_sprint(medic, PRINT_HIGH, "You cured %s\n", patient->netname);

		if (by_enemy)
		{
			medic->s.v.frags += 1;
		}

		if (was_infected)
		{
			// the treatment is rough
			tf_hurt(patient, medic, medic, (int)(patient->s.v.health / 2), dtTF_INFECTION);

			return;
		}
	}

	patient->tf.leg_damage = 0;

	if (patient->s.v.health < maximum)
	{
		sound(patient, CHAN_ITEM, "items/r_item1.wav", 1, ATTN_NORM);
		patient->s.v.health = min(maximum, patient->s.v.health + 200);
		tf_effect(TE_LIGHTNINGBLOOD, patient->s.v.origin);
	}
	else if ((patient->s.v.health < maximum + 50) && (medic->tf.medikit > 0))
	{
		sound(patient, CHAN_ITEM, "items/r_item2.wav", 1, ATTN_NORM);
		patient->s.v.health = min(maximum + 50, patient->s.v.health + 5);
		medic->tf.medikit--;
		patient->tf.overheal_next = g_globalvars.time + 5;
		tf_update_ammo(medic);
	}
}

/**
 * @brief A medic hits a player with the medikit.
 * @param medic the medic
 * @param targ the player
 */
void tf_medikit_use(gedict_t *medic, gedict_t *targ)
{
	if (!tf_live())
	{
		return;
	}

	if (tf_same_team(medic, targ))
	{
		tf_heal(medic, targ);

		return;
	}

	SpawnBlood(targ->s.v.origin, 10);
	tf_hurt(targ, medic, medic, 10, dtTF_BIOWEAPON);
	tf_infect(targ, medic, medic->team_no);
}

/**
 * @brief Let a player's health go towards its normal level.
 * @param player the player
 */
static void tf_health_think(gedict_t *player)
{
	if ((player->tf.playerclass == tfcMedic) && tf_live() && (g_globalvars.time >= player->tf.regen_next))
	{
		player->tf.regen_next = g_globalvars.time + 3;

		if (player->s.v.health < player->s.v.max_health)
		{
			player->s.v.health = min(player->s.v.max_health, player->s.v.health + 2);
		}
	}

	if ((player->s.v.health > player->s.v.max_health) && player->tf.overheal_next
			&& (g_globalvars.time >= player->tf.overheal_next))
	{
		player->s.v.health -= 1;
		player->tf.overheal_next = g_globalvars.time + 1;
	}
}

/**
 * @brief Everything that others have done to a player and that takes time.
 * @param player the player
 */
void tf_status_think(gedict_t *player)
{
	tf_health_think(player);
	tf_conc_think(player);
	tf_gas_think(player);
	tf_burn_think(player);

	if (!ISDEAD(player))
	{
		tf_infection_think(player);
	}

	if (!ISDEAD(player))
	{
		tf_update_items(player);
		tf_update_ammo(player);
	}
}
