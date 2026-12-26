/**
 * @file tf_demoman.c
 * @brief Team Fortress: detpacks, detonating pipebombs, and disarming.
 */

#include "g_local.h"

#define CC_TF_DETPACK_SET_TIME		3
#define CC_TF_DETPACK_MIN_TIME		5
#define CC_TF_DETPACK_MAX_TIME		255
#define CC_TF_DETPACK_RANGE			700
#define CC_TF_DETPACK_GOAL_RANGE	1500
#define CC_TF_DETPACK_CLEARANCE		65
#define CC_TF_DISARM_TIME			3
#define CC_TF_DISARM_RANGE			64

/**
 * @brief Set off all the pipebombs of a player.
 * @param player the player
 */
void tf_detonate_pipebombs(gedict_t *player)
{
	gedict_t *e;

	if (player->tf.playerclass != tfcDemoman)
	{
		return;
	}

	for (e = world; (e = nextent(e));)
	{
		if ((e->tf.kind == tfePipebomb) && (PROG_TO_EDICT(e->s.v.owner) == player)
				&& (g_globalvars.time - e->spawn_time > 0.5))
		{
			e->s.v.nextthink = g_globalvars.time + 0.01;
		}
	}
}

/**
 * @brief Whether something keeps a detpack from being set where a player stands.
 * @param player the player
 * @return whether there is no room
 */
static qbool tf_detpack_blocked(gedict_t *player)
{
	gedict_t *e;

	for (e = world; (e = findradius_ignore_solid(e, player->s.v.origin, CC_TF_DETPACK_CLEARANCE));)
	{
		if ((e != player) && (((e->ct == ctPlayer) && !ISDEAD(e) && (e->tf.playerclass != tfcNone))
				|| (e->tf.kind == tfeDetpack) || (e->tf.kind == tfeDispenser) || (e->tf.kind == tfeSentry)))
		{
			return true;
		}
	}

	return false;
}

/**
 * @brief Find the detpack a player has set.
 * @param player the player
 * @return the detpack, or NULL
 */
static gedict_t *tf_find_detpack(gedict_t *player)
{
	gedict_t *e;

	for (e = world; (e = nextent(e));)
	{
		if ((e->tf.kind == tfeDetpack) && (PROG_TO_EDICT(e->s.v.owner) == player))
		{
			return e;
		}
	}

	return NULL;
}

/**
 * @brief A demoman starts to set a detpack.
 * @param player the player
 * @param seconds the timer
 */
void tf_detpack_start(gedict_t *player, int seconds)
{
	if ((player->tf.playerclass != tfcDemoman) || player->tf.busy || (match_in_progress == 1))
	{
		return;
	}

	if (player->tf.detpacks <= 0)
	{
		G_sprint(player, PRINT_HIGH, "You don't have a detpack\n");

		return;
	}

	if (tf_find_detpack(player))
	{
		G_sprint(player, PRINT_HIGH, "You can only have 1 detpack active at once\n");

		return;
	}

	if (!((int)player->s.v.flags & FL_ONGROUND))
	{
		G_sprint(player, PRINT_HIGH, "You can't set detpacks in the air\n");

		return;
	}

	if (tf_detpack_blocked(player))
	{
		G_sprint(player, PRINT_HIGH, "Not enough room to set a detpack\n");

		return;
	}

	seconds = bound(CC_TF_DETPACK_MIN_TIME, seconds, CC_TF_DETPACK_MAX_TIME);
	G_sprint(player, PRINT_HIGH, "Setting detpack for %d seconds...\n", seconds);
	player->tf.busy = tfbDetpack;
	player->tf.busy_until = g_globalvars.time + CC_TF_DETPACK_SET_TIME;
	player->tf.busy_arg = seconds;
	player->weaponmodel = "";
	tf_update_speed(player);
}

/**
 * @brief Hurt what is near a detpack that goes off, and activate goals.
 * @param owner whose detpack it is
 */
static void tf_detpack_blast(gedict_t *owner)
{
	gedict_t *head;
	vec3_t offset;
	float distance;

	for (head = world; (head = nextent(head));)
	{
		if ((head == self) || (!head->s.v.takedamage && !head->tfm.goal_activation))
		{
			continue;
		}

		tf_center(head, offset);
		VectorSubtract(offset, self->s.v.origin, offset);
		distance = vlen(offset);

		if ((distance <= CC_TF_DETPACK_GOAL_RANGE) && (head->tfm.goal_activation & CC_TF_ACTIVATE_DETPACK))
		{
			tf_detpack_hits_goal(self, head, owner);
		}

		if (head->s.v.takedamage && (distance <= CC_TF_DETPACK_RANGE) && CanDamage(head, self))
		{
			tf_hurt(head, self, owner, (CC_TF_DETPACK_RANGE - distance * 0.5) * 2, dtTF_DETPACK);
		}
	}
}

/**
 * @brief A detpack goes off.
 */
static void tf_detpack_explode(void)
{
	gedict_t *owner = PROG_TO_EDICT(self->s.v.owner);
	int contents = trap_pointcontents(PASSVEC3(self->s.v.origin));

	if ((contents == CONTENT_SOLID) || (contents == CONTENT_SKY) || !owner->team_no)
	{
		G_bprint(PRINT_MEDIUM, "A detpack fizzles out\n");
		ent_remove(self);

		return;
	}

	G_bprint(PRINT_MEDIUM, "FIRE IN THE HOLE!\n");
	sound(self, CHAN_VOICE, tf_asset(tfxSndDetpack), 1, ATTN_NONE);
	self->tf.kind = tfeNone;
	self->s.v.solid = SOLID_NOT;
	tf_detpack_blast(owner);
	tf_effect(TE_EXPLOSION, self->s.v.origin);
	ent_remove(self);
}

/**
 * @brief Count down the last seconds of a detpack.
 */
static void tf_detpack_think(void)
{
	gedict_t *owner = PROG_TO_EDICT(self->s.v.owner);
	int left = (int)(self->tf.expires - g_globalvars.time + 0.5);

	if (left <= 0)
	{
		tf_detpack_explode();

		return;
	}

	if (left < 10)
	{
		G_sprint(owner, PRINT_MEDIUM, "%d...\n", left);
		self->s.v.effects = EF_DIMLIGHT;
	}

	self->s.v.nextthink = min(self->tf.expires, g_globalvars.time + 1);
}

/**
 * @brief Make a detpack go off sooner.
 * @param detpack the detpack
 * @param seconds the time it has left at most
 */
void tf_detpack_shorten(gedict_t *detpack, float seconds)
{
	detpack->tf.expires = min(detpack->tf.expires, g_globalvars.time + seconds);
	detpack->s.v.nextthink = min(detpack->s.v.nextthink, detpack->tf.expires);
}

/**
 * @brief A demoman has finished setting a detpack.
 * @param player the player
 */
void tf_detpack_place(gedict_t *player)
{
	gedict_t *detpack = spawn();
	vec3_t dir;

	if (tf_live())
	{
		player->tf.detpacks--;
	}

	detpack->classname = "detpack";
	detpack->tf.kind = tfeDetpack;
	detpack->isMissile = true;
	detpack->s.v.owner = EDICT_TO_PROG(player);
	detpack->team_no = player->team_no;
	detpack->s.v.movetype = MOVETYPE_TOSS;
	detpack->s.v.solid = SOLID_BBOX;
	setmodel(detpack, tf_asset(tfxDetpack));
	setsize(detpack, -16, -16, 0, 16, 16, 8);
	SetVector(dir, 0, player->s.v.angles[1], 0);
	VectorCopy(dir, detpack->s.v.angles);
	setorigin(detpack, player->s.v.origin[0], player->s.v.origin[1], player->s.v.origin[2] - 23);
	detpack->tf.expires = g_globalvars.time + player->tf.busy_arg;
	detpack->think = (func_t) tf_detpack_think;
	detpack->s.v.nextthink = g_globalvars.time + 1;
	G_sprint(player, PRINT_HIGH, "Detpack set!\n");
	sound(player, CHAN_ITEM, "weapons/pkup.wav", 1, ATTN_NORM);
}

/**
 * @brief See whether a scout is looking at an enemy detpack, and start to disarm it.
 * @param player the player
 */
void tf_disarm_check(gedict_t *player)
{
	vec3_t dest;
	gedict_t *detpack;

	if ((player->tf.playerclass != tfcScout) || player->tf.busy || ISDEAD(player))
	{
		return;
	}

	trap_makevectors(player->s.v.v_angle);
	VectorMA(player->s.v.origin, CC_TF_DISARM_RANGE, g_globalvars.v_forward, dest);
	traceline(PASSVEC3(player->s.v.origin), PASSVEC3(dest), false, player);
	detpack = PROG_TO_EDICT(g_globalvars.trace_ent);

	if ((g_globalvars.trace_fraction == 1) || (detpack->tf.kind != tfeDetpack) || tf_same_team(player, detpack))
	{
		return;
	}

	G_sprint(player, PRINT_HIGH, "Disarming detpack...\n");
	player->tf.busy = tfbDisarm;
	player->tf.busy_until = g_globalvars.time + CC_TF_DISARM_TIME;
	player->tf.busy_ent = detpack;
}

/**
 * @brief A scout has finished disarming a detpack.
 * @param player the player
 */
void tf_disarm_done(gedict_t *player)
{
	gedict_t *detpack = player->tf.busy_ent;

	player->tf.busy_ent = NULL;

	if (!detpack || (detpack->tf.kind != tfeDetpack))
	{
		return;
	}

	G_bprint(PRINT_MEDIUM, "%s's detpack was defused by %s\n", PROG_TO_EDICT(detpack->s.v.owner)->netname,
				player->netname);
	ent_remove(detpack);

	if (tf_live())
	{
		player->s.v.frags += 1;
	}
}

/**
 * @brief Give up what a player is busy with.
 * @param player the player
 */
void tf_cancel_busy(gedict_t *player)
{
	player->tf.busy = tfbNothing;
	player->tf.busy_ent = NULL;
}

/**
 * @brief Finish what a player is busy with, once the time is up.
 * @param player the player
 */
void tf_busy_think(gedict_t *player)
{
	tf_busy_t busy = player->tf.busy;

	tf_disarm_check(player);

	if (!busy)
	{
		return;
	}

	if ((busy == tfbDisarm) && (!player->tf.busy_ent || (player->tf.busy_ent->tf.kind != tfeDetpack)))
	{
		tf_cancel_busy(player);

		return;
	}

	if (g_globalvars.time < player->tf.busy_until)
	{
		return;
	}

	player->tf.busy = tfbNothing;

	if (busy == tfbDetpack)
	{
		tf_detpack_place(player);
	}
	else if (busy == tfbDisarm)
	{
		tf_disarm_done(player);
	}
	else
	{
		tf_finish_building(player);
	}

	tf_update_speed(player);
	tf_set_weapon();
}
