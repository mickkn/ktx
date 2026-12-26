#ifdef BOT_SUPPORT

#include "g_local.h"

qbool BotCTFIsFlag(gedict_t *ent)
{
	return streq(ent->classname, "item_flag_team1")
			|| streq(ent->classname, "item_flag_team2");
}

static gedict_t* BotCTFOwnFlag(gedict_t *self)
{
	if (streq(getteam(self), "red"))
	{
		return ez_find(world, "item_flag_team1");
	}

	if (streq(getteam(self), "blue"))
	{
		return ez_find(world, "item_flag_team2");
	}

	return NULL;
}

gedict_t* BotCTFCarrier(gedict_t *self)
{
	gedict_t *flag;
	gedict_t *carrier;

	if (!isCTF())
	{
		return NULL;
	}

	flag = BotCTFOwnFlag(self);
	if (!flag || (flag->cnt != FLAG_CARRIED))
	{
		return NULL;
	}

	carrier = PROG_TO_EDICT(flag->s.v.owner);
	return carrier && (carrier->ct == ctPlayer) && ISLIVE(carrier)
			&& !SameTeam(self, carrier) ? carrier : NULL;
}

gedict_t* BotCTFGoal(gedict_t *self)
{
	gedict_t *own_flag = BotCTFOwnFlag(self);
	gedict_t *enemy_flag;
	gedict_t *goal;

	if (!own_flag)
	{
		return NULL;
	}

	enemy_flag = ez_find(world, own_flag->k_teamnumber == 1 ?
							"item_flag_team2" : "item_flag_team1");
	if (!enemy_flag)
	{
		return NULL;
	}

	// A carrier must recover its own flag before it can capture.
	if (self->fb.ctf_defender || (self->ctf_flag & CTF_FLAG))
	{
		goal = BotCTFCarrier(self);
		if (!goal)
		{
			goal = own_flag;
		}
	}
	else if (enemy_flag->cnt == FLAG_CARRIED)
	{
		goal = PROG_TO_EDICT(enemy_flag->s.v.owner);
		if (!goal || (goal->ct != ctPlayer) || !ISLIVE(goal) || !SameTeam(self, goal))
		{
			return NULL;
		}
	}
	else
	{
		goal = enemy_flag;
	}

	// Flags are not numbered markers: preserve the .bot file's entity ordering.
	goal->fb.touch_marker = LocateMarker(goal->s.v.origin);
	return goal->fb.touch_marker ? goal : NULL;
}

#endif
