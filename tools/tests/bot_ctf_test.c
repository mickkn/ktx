#include "g_local.h"

#define CHECK(condition) do { if (!(condition)) { \
	fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #condition); return 1; \
} } while (0)

gedict_t g_edicts[8];
gedict_t *world = &g_edicts[0];
static char *bot_team = "red";
static qbool routing_available = true;
static vec3_t located_origin;

int streq(const char *a, const char *b)
{
	return !strcmp(a ? a : "", b ? b : "");
}

qbool isCTF(void)
{
	return true;
}

char* getteam(gedict_t *ent)
{
	return ent == &g_edicts[1] ? bot_team : ent == &g_edicts[4] ? "blue" : "red";
}

qbool SameTeam(gedict_t *a, gedict_t *b)
{
	return streq(getteam(a), getteam(b));
}

qbool ISLIVE(gedict_t *ent)
{
	return ent->s.v.health > 0;
}

gedict_t* ez_find(gedict_t *start, char *classname)
{
	int i;

	for (i = 2; i <= 3; ++i)
	{
		if (streq(classname, g_edicts[i].classname))
		{
			return &g_edicts[i];
		}
	}

	return NULL;
}

gedict_t* LocateMarker(vec3_t origin)
{
	VectorCopy(origin, located_origin);
	return routing_available ? &g_edicts[6] : NULL;
}

int main(void)
{
	gedict_t *bot = &g_edicts[1];
	gedict_t *red = &g_edicts[2];
	gedict_t *blue = &g_edicts[3];
	gedict_t *enemy = &g_edicts[4];
	gedict_t *ally = &g_edicts[5];

	red->classname = "item_flag_team1";
	blue->classname = "item_flag_team2";
	red->k_teamnumber = 1;
	blue->k_teamnumber = 2;
	enemy->ct = ally->ct = ctPlayer;
	enemy->s.v.health = ally->s.v.health = 100;

	CHECK(BotCTFGoal(bot) == blue);
	bot->fb.ctf_defender = true;
	CHECK(BotCTFGoal(bot) == red);

	red->cnt = FLAG_CARRIED;
	red->s.v.owner = EDICT_TO_PROG(enemy);
	CHECK(BotCTFGoal(bot) == enemy);
	CHECK(BotCTFCarrier(bot) == enemy);
	enemy->s.v.origin[0] = 300;
	CHECK(BotCTFGoal(bot) == enemy && located_origin[0] == 300);

	red->cnt = FLAG_DROPPED;
	red->s.v.origin[0] = 600;
	CHECK(BotCTFGoal(bot) == red && located_origin[0] == 600);
	CHECK(BotCTFCarrier(bot) == NULL);
	red->cnt = FLAG_AT_BASE;
	red->s.v.origin[0] = 0;
	CHECK(BotCTFGoal(bot) == red && located_origin[0] == 0);

	bot->fb.ctf_defender = false;
	blue->cnt = FLAG_DROPPED;
	CHECK(BotCTFGoal(bot) == blue);
	blue->cnt = FLAG_CARRIED;
	blue->s.v.owner = EDICT_TO_PROG(ally);
	CHECK(BotCTFGoal(bot) == ally);
	bot->ctf_flag = CTF_FLAG;
	CHECK(BotCTFGoal(bot) == red);
	red->cnt = FLAG_CARRIED;
	CHECK(BotCTFGoal(bot) == enemy);
	red->cnt = FLAG_DROPPED;
	CHECK(BotCTFGoal(bot) == red);

	bot_team = "blue";
	bot->ctf_flag = 0;
	bot->fb.ctf_defender = true;
	CHECK(BotCTFGoal(bot) == ally);
	blue->cnt = FLAG_AT_BASE;
	CHECK(BotCTFGoal(bot) == blue);
	bot->fb.ctf_defender = false;
	CHECK(BotCTFGoal(bot) == red);

	bot_team = "red";
	bot->fb.ctf_defender = true;
	red->cnt = FLAG_CARRIED;
	enemy->s.v.health = 0;
	CHECK(BotCTFCarrier(bot) == NULL);
	enemy->s.v.health = 100;
	red->s.v.owner = EDICT_TO_PROG(ally);
	CHECK(BotCTFCarrier(bot) == NULL);
	red->s.v.owner = EDICT_TO_PROG(world);
	CHECK(BotCTFCarrier(bot) == NULL);

	routing_available = false;
	CHECK(BotCTFGoal(bot) == NULL);
	routing_available = true;
	blue->classname = "";
	CHECK(BotCTFGoal(bot) == NULL);
	blue->classname = "item_flag_team2";
	bot_team = "";
	CHECK(BotCTFGoal(bot) == NULL);

	puts("CTF bot goal tests passed");
	return 0;
}
