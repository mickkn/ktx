/**
 * @file tf_combat_test.c
 * @brief Tests of the damage rules in tf_combat.c.
 */

#include "g_local.h"

#define CHECK(condition) do { if (!(condition)) { \
	fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #condition); return 1; \
} } while (0)

gedict_t g_edicts[8];
gedict_t *world = &g_edicts[0];
gedict_t *self = &g_edicts[0];
globalvars_t g_globalvars;
gedict_t *damage_attacker, *damage_inflictor;

static int s_teamplay; /**< k_tf_teamplay */
static qbool s_live = true; /**< whether a match is on */
static int s_killed; /**< players killed */

/**
 * @brief Put a player back to full health.
 * @param armor points of armour, of a type that takes 0.75, which a float holds exactly
 * @param classes damage types the armour halves
 */
static void reset_target(float armor, int classes)
{
	gedict_t *targ = &g_edicts[1];

	targ->s.v.health = 100;
	targ->s.v.armorvalue = armor;
	targ->s.v.armortype = 0.75f;
	targ->tf.armorclass = classes;
	targ->s.v.deadflag = DEAD_NO;
}

/**
 * @brief Hit the first player.
 * @param attacker who does it
 * @param damage how much
 * @param dtype what with
 * @return health left
 */
static float hit(gedict_t *attacker, float damage, deathType_t dtype)
{
	g_edicts[1].deathtype = dtype;
	tf_damage(&g_edicts[1], attacker, attacker, damage);

	return g_edicts[1].s.v.health;
}

/** @brief Run the tests. @return 0 if all pass */
int main(void)
{
	gedict_t *targ = &g_edicts[1];
	gedict_t *enemy = &g_edicts[2];
	gedict_t *mate = &g_edicts[3];

	targ->ct = enemy->ct = mate->ct = ctPlayer;
	targ->team_no = mate->team_no = 1;
	enemy->team_no = 2;
	targ->tf.playerclass = enemy->tf.playerclass = mate->tf.playerclass = tfcSoldier;
	targ->s.v.takedamage = DAMAGE_AIM;
	g_globalvars.time = 10;

	CHECK(tf_same_team(targ, mate) && !tf_same_team(targ, enemy));

	// 50 * 0.9 = 45: armour takes 34 (33.75 rounded up), health the other 11
	reset_target(100, 0);
	CHECK(hit(enemy, 50, dtRL) == 89 && targ->s.v.armorvalue == 66);

	// armour of the right class halves it, of another it doesn't
	reset_target(100, CC_TF_DMG_EXPLOSION);
	CHECK(hit(enemy, 50, dtRL) == 94 && targ->s.v.armorvalue == 83);
	reset_target(100, CC_TF_DMG_FIRE);
	CHECK(hit(enemy, 50, dtRL) == 89);

	// used up armour loses its class, and a backstab ignores armour
	reset_target(10, CC_TF_DMG_FIRE);
	CHECK(hit(enemy, 50, dtRL) == 65 && targ->s.v.armorvalue == 0 && targ->tf.armorclass == 0);
	reset_target(100, 0);
	CHECK(hit(enemy, 50, dtTF_BACKSTAB) == 55 && targ->s.v.armorvalue == 100);

	// team-mates: 4 cancels bullets, 16 explosions, 2 and 8 halve them
	s_teamplay = 21;
	reset_target(0, 0);
	CHECK(hit(mate, 50, dtRL) == 100 && hit(mate, 50, dtSG) == 100 && hit(enemy, 50, dtSG) == 55);
	s_teamplay = 8 | 4;
	reset_target(0, 0);
	CHECK(hit(mate, 40, dtRL) == 82 && hit(mate, 40, dtSG) == 82);
	CHECK(tf_team_damage_scale(targ, targ, CC_TF_DMG_EXPLOSION) == 1);

	// nothing hurts before the match, and enough of it kills during it
	s_live = false;
	reset_target(0, 0);
	CHECK(hit(enemy, 200, dtRL) == 100 && s_killed == 0);
	s_live = true;
	hit(enemy, 200, dtRL);
	CHECK(s_killed == 1);

	printf("Team Fortress damage tests passed\n");

	return 0;
}

/* what tf_combat.c needs of the rest of the mod */

void Killed(gedict_t *targ, gedict_t *attacker, gedict_t *inflictor)
{
	s_killed++;
}

float cvar(const char *var)
{
	return s_teamplay;
}

qbool tf_live(void)
{
	return s_live;
}

qbool ISDEAD(gedict_t *e)
{
	return e->s.v.deadflag != DEAD_NO;
}

int strnull(const char *s1)
{
	return !s1 || !*s1;
}

float max(float a, float b)
{
	return (a > b) ? a : b;
}

void VectorMA(vec3_t veca, float scale, vec3_t vecb, vec3_t vecc)
{
}

void VectorScale(vec3_t in, vec_t scale, vec3_t out)
{
}

float VectorNormalize(vec3_t v)
{
	return 0;
}

qbool tf_rooted(gedict_t *player)
{
	return true;
}

void tf_update_items(gedict_t *player)
{
}

qbool tf_can_use(gedict_t *ent, gedict_t *player)
{
	return true;
}

void tf_damage_building(gedict_t *building, gedict_t *inflictor, gedict_t *attacker, float damage)
{
}

gedict_t *tf_responsible(gedict_t *ent)
{
	return ent;
}

void sound(gedict_t *ed, int channel, char *samp, float vol, float att)
{
}

void logfrag(gedict_t *killer, gedict_t *killee)
{
}

void G_bprint(int level, const char *fmt, ...)
{
}
