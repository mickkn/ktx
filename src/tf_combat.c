/**
 * @file tf_combat.c
 * @brief Team Fortress: damage, armour, knockback and death messages.
 */

#include "g_local.h"

void Killed(gedict_t *targ, gedict_t *attacker, gedict_t *inflictor);

/** How a cause of death does its damage, and what is printed of it. */
typedef struct
{
	deathType_t dtype;			/**< the cause */
	int classes;				/**< damage types, for the armour classes */
	qbool no_armor;				/**< armour doesn't help */
	const char *kill;			/**< "victim <kill> attacker<after>" */
	const char *after;			/**< printed after the attacker */
	const char *self;			/**< "victim <self>", if it was the victim's own doing */
} tf_cause_t;

/** Causes of death. */
static const tf_cause_t s_causes[] =
{
	{ dtSG, CC_TF_DMG_BULLET, false, NULL, NULL, NULL },
	{ dtSSG, CC_TF_DMG_BULLET, false, NULL, NULL, NULL },
	{ dtNG, CC_TF_DMG_NAIL, false, NULL, NULL, NULL },
	{ dtSNG, CC_TF_DMG_NAIL, false, NULL, NULL, NULL },
	{ dtGL, CC_TF_DMG_EXPLOSION, false, NULL, NULL, NULL },
	{ dtRL, CC_TF_DMG_EXPLOSION, false, NULL, NULL, NULL },
	{ dtTF_KNIFE, 0, false, "was knifed by", "", NULL },
	{ dtTF_BACKSTAB, 0, true, "never saw the knife of", "", NULL },
	{ dtTF_SPANNER, 0, false, "was taken apart by", "'s spanner", NULL },
	{ dtTF_BIOWEAPON, 0, true, "got the wrong medicine from", "", NULL },
	{ dtTF_INFECTION, 0, true, "died of the disease spread by", "", "died of a disease" },
	{ dtTF_SNIPER, CC_TF_DMG_BULLET, false, "was picked off by", "", NULL },
	{ dtTF_SNIPER_LEG, CC_TF_DMG_BULLET, false, "was cut down at the knees by", "", NULL },
	{ dtTF_SNIPER_HEAD, CC_TF_DMG_BULLET, false, "took a bullet in the head from", "", NULL },
	{ dtTF_AUTORIFLE, CC_TF_DMG_BULLET, false, "was riddled by", "", NULL },
	{ dtTF_CANNON, CC_TF_DMG_BULLET, false, "was sawn in half by", "", NULL },
	{ dtTF_FLAME, CC_TF_DMG_FIRE, false, "was roasted by", "", "played with fire" },
	{ dtTF_BURN, CC_TF_DMG_FIRE, false, "was burnt to ashes by", "", "burnt to ashes" },
	{ dtTF_INCENDIARY, CC_TF_DMG_FIRE, false, "was grilled by", "'s rocket", "stood too close to the fire" },
	{ dtTF_TRANQ, CC_TF_DMG_NAIL, false, "was put to sleep for good by", "", NULL },
	{ dtTF_RAILGUN, CC_TF_DMG_ELECTRIC, false, "was run through by", "'s railgun", NULL },
	{ dtTF_PIPEBOMB, CC_TF_DMG_EXPLOSION, false, "walked into", "'s pipebombs", "forgot about those pipebombs" },
	{ dtTF_DETPACK, CC_TF_DMG_EXPLOSION, false, "didn't run far enough from", "'s detpack", "set the timer too short" },
	{ dtTF_HANDGREN, CC_TF_DMG_EXPLOSION, false, "caught", "'s grenade", "held on to the grenade" },
	{ dtTF_NAILGREN, CC_TF_DMG_NAIL, false, "was nailed by", "'s grenade", "was nailed by the wrong grenade" },
	{ dtTF_MIRV, CC_TF_DMG_EXPLOSION, false, "was scattered by", "'s Mirv grenade", "counted the bomblets wrong" },
	{ dtTF_CALTROP, 0, true, "stepped on", "'s caltrops", "stepped on the wrong caltrops" },
	{ dtTF_GAS, 0, true, "breathed in too much of", "'s gas", "forgot to hold the breath" },
	{ dtTF_NAPALM, CC_TF_DMG_FIRE, false, "was cremated by", "'s napalm", "was cremated by the wrong napalm" },
	{ dtTF_EMP, CC_TF_DMG_EXPLOSION, false, "was short-circuited by", "'s EMP grenade", "was short-circuited" },
	{ dtTF_EMP_AMMO, CC_TF_DMG_EXPLOSION, false, "carried too much ammo past", "'s EMP grenade", "blew up with the ammo" },
	{ dtTF_SENTRY_GUN, CC_TF_DMG_BULLET, false, "was mown down by", "'s sentry gun",
			"was shot by the wrong sentry gun" },
	{ dtTF_SENTRY_ROCKET, CC_TF_DMG_EXPLOSION, false, "met a rocket from", "'s sentry gun",
			"met a rocket from the wrong sentry gun" },
	{ dtTF_SENTRY_EXPLODE, CC_TF_DMG_EXPLOSION, false, "stood too close to", "'s broken sentry gun",
			"went up with the sentry gun" },
	{ dtTF_DISPENSER, CC_TF_DMG_EXPLOSION, false, "was dispensed with by", "", "went up with the dispenser" },
	{ dtTF_GOAL, 0, true, NULL, NULL, NULL },
};

/**
 * @brief Find what is known of a cause of death.
 * @param dtype the cause
 * @return its entry, or NULL if there is none
 */
static const tf_cause_t *tf_cause(int dtype)
{
	int i;

	for (i = 0; i < (int)(sizeof(s_causes) / sizeof(s_causes[0])); i++)
	{
		if ((int)s_causes[i].dtype == dtype)
		{
			return &s_causes[i];
		}
	}

	return NULL;
}

/**
 * @brief Whether two players are in the same team.
 * @param a a player
 * @param b another
 * @return whether they are
 */
qbool tf_same_team(gedict_t *a, gedict_t *b)
{
	return a->team_no && (a->team_no == b->team_no);
}

/**
 * @brief What the teamplay setting leaves of the damage done to one's own team.
 *
 * k_tf_teamplay takes the bits that "teamplay" has in Team Fortress: 2 and 4
 * halve or cancel bullets and the like, 8 and 16 the same for explosions.
 *
 * @param targ who is hit
 * @param attacker who did it
 * @param classes damage types
 * @return the part of the damage that is done
 */
float tf_team_damage_scale(gedict_t *targ, gedict_t *attacker, int classes)
{
	int teamplay_bits = cvar("k_tf_teamplay");
	qbool blast = (classes & (CC_TF_DMG_EXPLOSION | CC_TF_DMG_FIRE)) != 0;

	if ((targ == attacker) || (attacker->ct != ctPlayer) || !tf_same_team(targ, attacker))
	{
		return 1;
	}

	if (teamplay_bits & (blast ? 16 : 4))
	{
		return 0;
	}

	return (teamplay_bits & (blast ? 8 : 2)) ? 0.5 : 1;
}

/**
 * @brief Push a player who is hit.
 * @param targ the player
 * @param inflictor what hit
 * @param attacker who did it
 * @param damage how hard
 */
static void tf_knockback(gedict_t *targ, gedict_t *inflictor, gedict_t *attacker, float damage)
{
	vec3_t middle;
	vec3_t dir;
	float scale;

	if ((inflictor == world) || (targ->s.v.movetype != MOVETYPE_WALK) || tf_rooted(targ)
			|| (targ->deathtype == dtTF_NAILGREN))
	{
		return;
	}

	if (targ->tf.playerclass == tfcHwguy)
	{
		if (damage <= 50)
		{
			return;
		}

		damage /= 3;
	}

	scale = ((damage < 60) && (attacker->ct == ctPlayer) && (targ != attacker)) ? 11 : 8;

	VectorAdd(inflictor->s.v.absmin, inflictor->s.v.absmax, middle);
	VectorScale(middle, 0.5, middle);
	VectorSubtract(targ->s.v.origin, middle, dir);
	VectorNormalize(dir);
	VectorMA(targ->s.v.velocity, damage * scale, dir, targ->s.v.velocity);
}

/**
 * @brief What is left of the damage once armour has taken its share.
 * @param targ the player who is hit
 * @param damage the damage
 * @param cause what did it, or NULL
 * @return the damage to the player's health
 */
static float tf_armor_take(gedict_t *targ, float damage, const tf_cause_t *cause)
{
	float save;

	if ((cause && cause->no_armor) || (damage >= 1000) || (targ->deathtype == dtWATER_DMG))
	{
		return ceil(damage);
	}

	save = ceil(targ->s.v.armortype * damage);

	if (save >= targ->s.v.armorvalue)
	{
		save = targ->s.v.armorvalue;
		targ->s.v.armortype = 0;
		targ->tf.armorclass = 0;
	}

	targ->s.v.armorvalue -= save;
	targ->s.v.dmg_save += save;
	tf_update_items(targ);

	return max(1, ceil(damage - save));
}

/**
 * @brief Note the damage in the players' statistics.
 * @param targ who was hit
 * @param attacker who did it
 * @param damage how much
 */
static void tf_count_damage(gedict_t *targ, gedict_t *attacker, float damage)
{
	if ((targ->ct != ctPlayer) || (damage >= 1000))
	{
		return;
	}

	targ->ps.dmg_t += damage;

	if (attacker == targ)
	{
		targ->ps.dmg_self += damage;
	}
	else if (attacker->ct == ctPlayer)
	{
		if (tf_same_team(targ, attacker))
		{
			attacker->ps.dmg_team += damage;
		}
		else
		{
			attacker->ps.dmg_g += damage;
		}
	}
}

/**
 * @brief Work out what a hit comes to before armour takes its share.
 * @param targ who is hit
 * @param attacker who did it
 * @param damage the damage of the weapon
 * @param classes damage types
 * @return the damage
 */
static float tf_scale_damage(gedict_t *targ, gedict_t *attacker, float damage, int classes)
{
	int shared = classes & targ->tf.armorclass;

	if (damage >= 1000)
	{
		return damage; // a telefrag, a suicide or the like
	}

	if (attacker->ct == ctPlayer)
	{
		damage *= 0.9;

		if (attacker->super_damage_finished > g_globalvars.time)
		{
			damage *= 4;
		}
	}

	while (shared)
	{
		damage *= (shared & 1) ? 0.5 : 1;
		shared >>= 1;
	}

	return damage;
}

/**
 * @brief Damage a player.
 * @param targ the player
 * @param inflictor what hit
 * @param attacker who did it
 * @param damage how much
 */
static void tf_damage_player(gedict_t *targ, gedict_t *inflictor, gedict_t *attacker, float damage)
{
	const tf_cause_t *cause = tf_cause(targ->deathtype);
	int classes = cause ? cause->classes : 0;

	damage = tf_scale_damage(targ, attacker, damage, classes);
	tf_knockback(targ, inflictor, attacker, damage);

	if ((targ->invincible_finished >= g_globalvars.time) && (damage < 1000))
	{
		if (targ->invincible_sound < g_globalvars.time)
		{
			sound(targ, CHAN_AUTO, "items/protect3.wav", 1, ATTN_NORM);
			targ->invincible_sound = g_globalvars.time + 2;
		}

		return;
	}

	if (damage < 1000)
	{
		damage *= tf_team_damage_scale(targ, attacker, classes);
	}

	// before the match only a suicide, a telefrag or the like does anything
	if ((damage <= 0) || (!tf_live() && (damage < 1000)))
	{
		return;
	}

	damage = tf_armor_take(targ, damage, cause);
	targ->s.v.dmg_take += damage;
	targ->s.v.dmg_inflictor = EDICT_TO_PROG(inflictor);
	tf_count_damage(targ, attacker, damage);
	targ->s.v.health -= damage;

	if (targ->s.v.health > 0 && targ->s.v.health < 1)
	{
		targ->s.v.health = 1;
	}
}

/**
 * @brief The mode's T_Damage(). What the damage is done with is in targ->deathtype.
 * @param targ who is hit
 * @param inflictor what hit
 * @param attacker who did it
 * @param damage how much
 */
void tf_damage(gedict_t *targ, gedict_t *inflictor, gedict_t *attacker, float damage)
{
	gedict_t *oldself = self;

	damage_inflictor = inflictor;
	damage_attacker = attacker = (attacker->tf.kind != tfeNone) ? tf_responsible(attacker) : attacker;

	if (!targ->s.v.takedamage || ISDEAD(targ))
	{
		return;
	}

	if (targ->tf.kind != tfeNone)
	{
		tf_damage_building(targ, inflictor, attacker, damage);

		return;
	}

	if (targ->ct == ctPlayer)
	{
		if (targ->tf.playerclass == tfcNone)
		{
			return;
		}

		tf_damage_player(targ, inflictor, attacker, damage);
	}
	else
	{
		if (!tf_live() || ((attacker->ct == ctPlayer) && !tf_can_use(targ, attacker)))
		{
			return;
		}

		targ->s.v.health -= damage;
	}

	if (ISDEAD(targ) || (targ->s.v.health <= 0))
	{
		Killed(targ, attacker, inflictor);

		return;
	}

	self = targ;

	if (self->th_pain && !self->tf.feigning)
	{
		self->th_pain(attacker, damage);
	}

	self = oldself;
}

/**
 * @brief Print who died and of what, and count it, for the mode's own causes.
 * @param targ who died
 * @param attacker who did it
 * @return whether it has been dealt with; if not, it is one of Quake's own causes
 */
qbool tf_obituary(gedict_t *targ, gedict_t *attacker)
{
	const tf_cause_t *cause = tf_cause(targ->deathtype);

	if (targ->deathtype == dtTF_GOAL)
	{
		const char *message = damage_inflictor->tfm.deathmsg;

		G_bprint(PRINT_MEDIUM, "%s%s", targ->netname, strnull(message) ? " died\n" : message);
		targ->s.v.frags -= 1;
		logfrag(targ, targ);

		return true;
	}

	if (!cause || !cause->kill)
	{
		return false;
	}

	if ((targ == attacker) || (attacker->ct != ctPlayer))
	{
		G_bprint(PRINT_MEDIUM, "%s %s\n", targ->netname, cause->self ? cause->self : "died");
		targ->s.v.frags -= 1;
		logfrag(targ, targ);

		return true;
	}

	G_bprint(PRINT_MEDIUM, "%s %s %s%s\n", targ->netname, cause->kill, attacker->netname, cause->after);

	if (tf_same_team(targ, attacker))
	{
		attacker->s.v.frags -= 1;
		logfrag(attacker, attacker);
	}
	else
	{
		attacker->s.v.frags += 1;
		logfrag(attacker, targ);
	}

	return true;
}
