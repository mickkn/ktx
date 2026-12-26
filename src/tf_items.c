/**
 * @file tf_items.c
 * @brief Team Fortress: picking up ammo, armour and health, and packs that players drop.
 */

#include "g_local.h"

void SUB_regen(void);
float T_Heal(gedict_t *e, float healamount, float ignore);

#define CC_TF_MEDIKIT_PER_BOX	50
#define CC_TF_MAX_BOXES			20
#define CC_TF_PACK_LIFE			120
#define CC_TF_AMMO_RESPAWN		30
#define CC_TF_ARMOR_RESPAWN		20

/** How many cells an engineer needs to make one piece of ammo, by tf_ammo_t. */
static const int s_metal_cost[CC_TF_NUM_AMMO] = { 3, 2, 5, 1 };

/** How much ammo a player drops at a time, by tf_ammo_t. */
static const int s_drop_amount[CC_TF_NUM_AMMO] = { 20, 20, 10, 10 };

/**
 * @brief Whether a player can pick up the item "self" now.
 * @param player the player
 * @return whether the player can
 */
static qbool tf_may_pick_up(gedict_t *player)
{
	return tf_live() && (player->ct == ctPlayer) && !ISDEAD(player) && (player->tf.playerclass != tfcNone)
			&& !player->tf.aiming && !player->tf.feigning && (player->tf.busy != tfbDetpack)
			&& tf_can_use(self, player);
}

/**
 * @brief Take an item off the map until it comes back.
 * @param item the item
 * @param delay time until it does
 */
void tf_hide_item(gedict_t *item, float delay)
{
	item->model = "";
	item->s.v.solid = SOLID_NOT;
	item->think = (func_t) SUB_regen;
	item->s.v.nextthink = g_globalvars.time + delay;
}

/**
 * @brief A player has picked up the item "self".
 * @param player the player
 * @param noise the sound of it
 * @param delay time until the item comes back
 */
static void tf_picked_up(gedict_t *player, char *noise, float delay)
{
	gedict_t *item = self;

	sound(player, CHAN_ITEM, noise, 1, ATTN_NORM);
	stuffcmd(player, "bf\n");
	tf_hide_item(item, delay);

	self = player;
	tf_set_weapon();
	self = item;

	activator = player;
	SUB_UseTargets();
}

/**
 * @brief Give a player a grenade now and then, for a box of rockets.
 * @param player the player
 */
static void tf_find_grenade(gedict_t *player)
{
	int slot = i_rnd(0, CC_TF_NUM_GREN_SLOTS - 1);

	if ((g_random() < 0.5) && tf_give_grenades(player, slot, 1))
	{
		G_sprint(player, PRINT_LOW, "You found a %s\n", tf_grenade_name(player->tf.gren_type[slot]));
	}
}

/**
 * @brief The mode's touch function of ammo boxes.
 */
void tf_ammo_touch(void)
{
	int kind = self->s.v.weapon;
	float got;

	if (!tf_may_pick_up(other) || (kind < 1) || (kind > CC_TF_NUM_AMMO))
	{
		return;
	}

	got = tf_give_ammo(other, (tf_ammo_t)(kind - 1), self->aflag);

	if (got <= 0)
	{
		return;
	}

	if (kind - 1 == tfaRockets)
	{
		tf_find_grenade(other);
	}

	G_sprint(other, PRINT_LOW, "You got %d %s\n", (int)got, self->netname);
	tf_picked_up(other, "weapons/lock4.wav", CC_TF_AMMO_RESPAWN);
}

/**
 * @brief The mode's touch function of weapons, which are only good for their ammo.
 */
void tf_weapon_touch(void)
{
	tf_ammo_t ammo = tfaShells;
	int amount = 5;

	if (!tf_may_pick_up(other))
	{
		return;
	}

	if (streq(self->classname, "weapon_nailgun") || streq(self->classname, "weapon_supernailgun"))
	{
		ammo = tfaNails;
		amount = 30;
	}
	else if (streq(self->classname, "weapon_grenadelauncher") || streq(self->classname, "weapon_rocketlauncher"))
	{
		ammo = tfaRockets;
	}
	else if (streq(self->classname, "weapon_lightning"))
	{
		ammo = tfaCells;
		amount = 15;
	}

	if (tf_give_ammo(other, ammo, amount) <= 0)
	{
		return;
	}

	G_sprint(other, PRINT_LOW, "You got the %s\n", self->netname);
	tf_picked_up(other, "weapons/pkup.wav", CC_TF_AMMO_RESPAWN);
}

/**
 * @brief The mode's touch function of armour.
 */
void tf_armor_touch(void)
{
	float type = 0.3;
	float value = 100;
	qbool took;

	if (!tf_may_pick_up(other))
	{
		return;
	}

	if (streq(self->classname, "item_armor2"))
	{
		type = 0.6;
		value = 150;
	}
	else if (streq(self->classname, "item_armorInv"))
	{
		type = 0.8;
		value = 200;
	}

	took = tf_give_armor(other, type, value, self->tfm.armorclass);

	// an engineer melts down what is left of it
	if ((other->tf.playerclass == tfcEngineer) && (tf_give_ammo(other, tfaCells, value * type) > 0))
	{
		took = true;
	}

	if (!took)
	{
		return;
	}

	G_sprint(other, PRINT_LOW, "You got the %s\n", self->netname);
	tf_picked_up(other, "items/armor1.wav", CC_TF_ARMOR_RESPAWN);
}

/**
 * @brief The mode's touch function of health boxes.
 */
void tf_health_touch(void)
{
	qbool took;
	float before = other->s.v.health;

	if (!tf_may_pick_up(other))
	{
		return;
	}

	took = other->tf.leg_damage > 0;
	other->tf.leg_damage = 0;
	T_Heal(other, self->healamount, self->healtype == 2);
	took = took || (other->s.v.health > before);

	if (!took && (other->tf.playerclass == tfcMedic) && (other->tf.medikit < tf_class_info(tfcMedic)->medikit))
	{
		other->tf.medikit = min(tf_class_info(tfcMedic)->medikit, other->tf.medikit + CC_TF_MEDIKIT_PER_BOX);
		G_sprint(other, PRINT_LOW, "You gather %d medikit ammo\n", CC_TF_MEDIKIT_PER_BOX);
		took = true;
	}
	else if (took)
	{
		G_sprint(other, PRINT_LOW, "You receive %d health\n", (int)(other->s.v.health - before));
	}

	if (took)
	{
		tf_picked_up(other, self->noise, CC_TF_ARMOR_RESPAWN);
	}
}

/**
 * @brief Touch function of a pack that a player dropped.
 */
static void tf_pack_touch(void)
{
	gedict_t *pack = self;
	float got = 0;
	int i;

	if ((other->ct != ctPlayer) || ISDEAD(other) || (other->tf.playerclass == tfcNone) || other->tf.feigning
			|| ((PROG_TO_EDICT(self->s.v.owner) == other) && (g_globalvars.time < self->dmgtime)))
	{
		return;
	}

	for (i = 0; i < CC_TF_NUM_AMMO; i++)
	{
		got += tf_give_ammo(other, (tf_ammo_t)i, *tf_ammo(self, (tf_ammo_t)i));
	}

	if ((other->tf.playerclass == tfcEngineer) && (self->tf.armor > 0))
	{
		got += tf_give_ammo(other, tfaCells, self->tf.armor);
	}

	if (got <= 0)
	{
		return;
	}

	G_sprint(other, PRINT_LOW, "You picked up some ammo\n");
	sound(other, CHAN_ITEM, "weapons/lock4.wav", 1, ATTN_NORM);
	stuffcmd(other, "bf\n");

	self = other;
	tf_set_weapon();
	self = pack;
	ent_remove(self);
}

/**
 * @brief Create a pack at a player.
 * @param player the player
 * @param model what it looks like
 * @return the empty pack
 */
static gedict_t *tf_spawn_pack(gedict_t *player, char *model)
{
	gedict_t *pack = spawn();

	pack->classname = "tf_pack";
	pack->tf.kind = tfePack;
	pack->isMissile = true;
	pack->s.v.owner = EDICT_TO_PROG(player);
	pack->team_no = player->team_no;
	pack->s.v.movetype = MOVETYPE_TOSS;
	pack->s.v.solid = SOLID_TRIGGER;
	pack->s.v.flags = FL_ITEM;
	setmodel(pack, model);
	setsize(pack, -16, -16, 0, 16, 16, 56);
	setorigin(pack, player->s.v.origin[0], player->s.v.origin[1], player->s.v.origin[2] - 24);
	SetVector(pack->s.v.velocity, crandom() * 100, crandom() * 100, 300);
	pack->touch = (func_t) tf_pack_touch;
	pack->think = (func_t) SUB_Remove;
	pack->s.v.nextthink = g_globalvars.time + CC_TF_PACK_LIFE;

	return pack;
}

/**
 * @brief A dead player leaves a pack with all the ammo.
 * @param player the player
 */
void tf_drop_pack(gedict_t *player)
{
	gedict_t *pack;
	float total = player->s.v.armorvalue;
	int i;

	for (i = 0; i < CC_TF_NUM_AMMO; i++)
	{
		total += *tf_ammo(player, (tf_ammo_t)i);
	}

	if (!tf_live() || (player->tf.playerclass == tfcNone) || (total <= 0))
	{
		return;
	}

	pack = tf_spawn_pack(player, "progs/backpack.mdl");
	pack->tf.armor = player->s.v.armorvalue;

	for (i = 0; i < CC_TF_NUM_AMMO; i++)
	{
		*tf_ammo(pack, (tf_ammo_t)i) = *tf_ammo(player, (tf_ammo_t)i);
	}
}

/**
 * @brief A player throws a box of ammo to others. An engineer makes it from metal.
 * @param player the player, who must be "self"
 * @param ammo which ammo
 */
void tf_drop_ammo(gedict_t *player, tf_ammo_t ammo)
{
	int amount = s_drop_amount[ammo];
	tf_ammo_t from = ammo;
	int cost = amount;
	gedict_t *box;

	if (ISDEAD(player) || (player->tf.playerclass == tfcNone) || !tf_live())
	{
		return;
	}

	if ((player->tf.playerclass == tfcEngineer) && (*tf_ammo(player, ammo) < amount))
	{
		from = tfaCells;
		cost = amount * s_metal_cost[ammo];
	}

	if (*tf_ammo(player, from) < cost)
	{
		G_sprint(player, PRINT_HIGH, "You don't have enough ammo to drop\n");

		return;
	}

	*tf_ammo(player, from) -= cost;
	box = tf_spawn_pack(player, tf_asset(tfxAmmoBox));
	*tf_ammo(box, ammo) = amount;
	box->dmgtime = g_globalvars.time + 1;
	box->tf.level = 1;
	trap_makevectors(player->s.v.v_angle);
	VectorScale(g_globalvars.v_forward, 400, box->s.v.velocity);
	box->s.v.velocity[2] += 200;
	tf_limit_entities(tfePack, player->team_no, NULL, CC_TF_MAX_BOXES);
	tf_set_weapon();
}

/**
 * @brief A player throws away the ammo that no weapon of the class uses.
 * @param player the player, who must be "self"
 */
void tf_discard(gedict_t *player)
{
	qbool used[CC_TF_NUM_AMMO + 1] = { false, false, false, false, false };
	gedict_t *box = NULL;
	int i;

	if (ISDEAD(player) || (player->tf.playerclass == tfcNone) || !tf_live())
	{
		return;
	}

	for (i = tfwAxe; i < tfwMAX; i++)
	{
		if (tf_has_weapon(player, (tf_weapon_t)i))
		{
			used[tf_weapon_info((tf_weapon_t)i)->ammo] = true;
		}
	}

	used[tfaCells] = used[tfaCells] || (player->tf.playerclass == tfcEngineer)
			|| (player->tf.playerclass == tfcSpy) || (player->tf.playerclass == tfcScout);

	for (i = 0; i < CC_TF_NUM_AMMO; i++)
	{
		if (used[i] || (*tf_ammo(player, (tf_ammo_t)i) <= 0))
		{
			continue;
		}

		box = box ? box : tf_spawn_pack(player, tf_asset(tfxAmmoBox));
		*tf_ammo(box, (tf_ammo_t)i) = *tf_ammo(player, (tf_ammo_t)i);
		*tf_ammo(player, (tf_ammo_t)i) = 0;
		box->dmgtime = g_globalvars.time + 1;
	}

	if (!box)
	{
		return;
	}

	trap_makevectors(player->s.v.v_angle);
	VectorScale(g_globalvars.v_forward, 400, box->s.v.velocity);
	box->s.v.velocity[2] += 200;
	tf_set_weapon();
}
