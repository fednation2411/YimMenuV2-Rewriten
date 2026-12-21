// I cracked YimMenuV2.dll then rewrote it's 73K+ slop of slop code into something a little simpler.
// the hashes r for the build i was on, if a toggle does nth its prob a hash or a `pat` | I AM NOT, fixing it.
// I left a few comments, it SHOULD help anybody with more than 2 brain cells :)

#define _CRT_SECURE_NO_WARNINGS 1
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define LOGFILE "YimMenuV2.log"
#define INIFILE "YimMenuV2.ini"
#define CNT(x) (sizeof(x) / sizeof((x)[0]))

// logger, writes to the log file and the debugger output
static FILE *gLog;

static void lg(const char *f, ...)
{
	char b[1024];
	va_list a;
	va_start(a, f);
	vsnprintf(b, sizeof(b), f, a);
	va_end(a);
	OutputDebugStringA(b);
	OutputDebugStringA("\n");
	if (gLog)
	{
		fprintf(gLog, "%s\n", b);
		fflush(gLog);
	}
}

// cfg, ini saves n loads this struct, table down there does the boring shitty part
typedef struct
{
	// self mods
	bool god;
	bool godVeh;
	bool noRagdoll;
	float speed;
	// gun mods
	bool infAmmo;
	bool explAmmo;
	// cars
	int veh;
	// world mods
	bool lockWeather;
	int weather;
	bool lockTime;
	int hour;
	bool noWanted;
	// esp config
	bool esp;
	bool espBox;
	bool espName;
	bool espDist;
	bool espLine;
	// menu state (open/closed)
	bool menuOpen;
	// random mods idek tbh
	bool tpWay;
	bool wantVeh;
	bool wantGuns;
	bool heal;
} Cfg;

static Cfg cfg;

static void cfgDef(void)
{
	memset(&cfg, 0, sizeof(cfg));
	cfg.speed = 1.0f;
	cfg.hour = 12;
	cfg.espBox = true;
	cfg.espName = true;
	cfg.espDist = true;
}

// lazy key table so i dont write 20 ifs for save and another 20 for load lol
// t: 0 bool, 1 int, 2 float
typedef struct { const char *k; int t; void *p; } CK;

static const CK gCK[] = {
	{ "god", 0, &cfg.god },
	{ "godveh", 0, &cfg.godVeh },
	{ "noragdoll", 0, &cfg.noRagdoll },
	{ "speed", 2, &cfg.speed },
	{ "infammo", 0, &cfg.infAmmo },
	{ "explammo", 0, &cfg.explAmmo },
	{ "veh", 1, &cfg.veh },
	{ "lockweather", 0, &cfg.lockWeather },
	{ "weather", 1, &cfg.weather },
	{ "locktime", 0, &cfg.lockTime },
	{ "hour", 1, &cfg.hour },
	{ "nowanted", 0, &cfg.noWanted },
	{ "esp", 0, &cfg.esp },
	{ "espbox", 0, &cfg.espBox },
	{ "espname", 0, &cfg.espName },
	{ "espdist", 0, &cfg.espDist },
	{ "espline", 0, &cfg.espLine },
};

static void cfgSave(void)
{
	FILE *f = fopen(INIFILE, "w");
	if (!f)
	{
		lg("couldnt open %s for writing", INIFILE);
		return;
	}
	fprintf(f, "; yim smol cfg, it writes itself dont edit while game is on\n");
	for (int i = 0; i < (int)CNT(gCK); i++)
	{
		const CK *c = &gCK[i];
		if (c->t == 0) fprintf(f, "%s=%d\n", c->k, *(bool *)c->p ? 1 : 0);
		else if (c->t == 1) fprintf(f, "%s=%d\n", c->k, *(int *)c->p);
		else fprintf(f, "%s=%.2f\n", c->k, *(float *)c->p);
	}
	fclose(f);
	lg("cfg saved");
}

static void cfgLoad(void)
{
	FILE *f = fopen(INIFILE, "r");
	if (!f)
	{
		lg("no cfg yet, making a fresh one");
		cfgSave();
		return;
	}
	char ln[256];
	while (fgets(ln, sizeof(ln), f))
	{
		if (ln[0] == ';' || ln[0] == '#' || ln[0] == '\n' || ln[0] == '\r')
			continue;
		char *eq = strchr(ln, '=');
		if (!eq)
			continue;
		*eq = 0;
		char *key = ln;
		char *val = eq + 1;
		char *nl = strpbrk(val, "\r\n");
		if (nl)
			*nl = 0;
		for (int i = 0; i < (int)CNT(gCK); i++)
		{
			if (strcmp(key, gCK[i].k))
				continue;
			if (gCK[i].t == 0) *(bool *)gCK[i].p = atoi(val) != 0;
			else if (gCK[i].t == 1) *(int *)gCK[i].p = atoi(val);
			else *(float *)gCK[i].p = (float)atof(val);
			break;
		}
	}
	fclose(f);
	lg("cfg loaded");
}

// memory bullshit and garbage, module size n pattern scan
static uint8_t *gBase;
static size_t gSz;

static void *vprot(void *p, size_t n, DWORD prot)
{
	DWORD o;
	VirtualProtect(p, n, prot, &o);
	return p;
}

static void modInfo(void)
{
	uint8_t *b = (uint8_t *)GetModuleHandleA(0);
	uint32_t nt = *(uint32_t *)(b + 0x3C);
	gBase = b;
	// SizeOfImage sits at the same spot in the optional header for 32 and 64 bit, handy ik
	gSz = *(uint32_t *)(b + nt + 0x50);
	lg("base %p size 0x%llx", (void *)b, (unsigned long long)gSz);
}

static uint8_t pB[256];
static uint8_t pM[256];
static int pN;

static void patMake(const char *s)
{
	pN = 0;
	while (*s && pN < 256)
	{
		if (*s == ' ')
		{
			s++;
			continue;
		}
		if (*s == '?')
		{
			pB[pN] = 0;
			pM[pN] = 0;
			pN++;
			s++;
			if (*s == '?')
				s++;
			continue;
		}
		unsigned v = 0;
		sscanf(s, "%2x", &v);
		pB[pN] = (uint8_t)v;
		pM[pN] = 1;
		pN++;
		s += 2;
	}
}

static void *patScan(const char *sig, void *from, size_t len)
{
	uint8_t *b = (uint8_t *)from;
	patMake(sig);
	for (size_t i = 0; i + (size_t)pN <= len; i++)
	{
		int ok = 1;
		for (int j = 0; j < pN; j++)
		{
			if (pM[j] && b[i + j] != pB[j])
			{
				ok = 0;
				break;
			}
		}
		if (ok)
			return b + i;
	}
	return 0;
}

// hooking, lil x64 detour with a trampoline (took a lot of praying)

// rough instruction lenght guesser, i only need it so i dont cut an instruction in half
// it handles the common ones, the rest gets a modrm guess. worked for everything i hooked so far
static int insLen(const uint8_t *p)
{
	const uint8_t *s = p;
	int rex = 0;
	while (*p == 0x66 || *p == 0x67 || *p == 0xF0 || *p == 0xF2 || *p == 0xF3 || (*p >= 0x40 && *p <= 0x4F))
	{
		if (*p >= 0x40 && *p <= 0x4F)
			rex = 1;
		p++;
	}
	uint8_t op = *p++;
	if (op == 0xC3 || op == 0xCC || op == 0x90 || (op >= 0x50 && op <= 0x5F) || op == 0x98 || op == 0x99 || op == 0xC9)
		return (int)(p - s);
	if (op == 0xE8 || op == 0xE9)
		return (int)(p - s) + 4;
	if (op == 0xEB || (op >= 0x70 && op <= 0x7F))
		return (int)(p - s) + 1;
	if (op == 0x68)
		return (int)(p - s) + 4;
	if (op == 0x6A)
		return (int)(p - s) + 1;
	if (op >= 0xB8 && op <= 0xBF)
		return (int)(p - s) + 4 + (rex ? 4 : 0);
	if (op >= 0xB0 && op <= 0xB7)
		return (int)(p - s) + 1;
	// most other stuff got a modrm byte so heres the lazy way of getting the size
	uint8_t m = *p++;
	int len = (int)(p - s);
	int mod = m >> 6, rm = m & 7;
	if (mod != 3)
	{
		if (rm == 4)
		{
			uint8_t sib = *p++;
			if (mod == 0 && (sib & 7) == 5)
				len += 4;
		}
		if (mod == 0 && rm == 5)
			len += 4;
		else if (mod == 1)
			len += 1;
		else if (mod == 2)
			len += 4;
	}
	if (op == 0x81 || op == 0xC7 || op == 0xF7)
		len += 4;
	else if (op == 0x83 || op == 0xC6 || op == 0xF6)
		len += 1;
	return len;
}

// puts a jmp to "to" at "where", stolen bytes go to a tramp and then jump back
// returns the tramp so i can call the original
static void *hookAt(void *where, void *to)
{
	uint8_t *t = (uint8_t *)where;
	uint8_t *tr = (uint8_t *)VirtualAlloc(0, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
	if (!tr)
	{
		lg("hook alloc failed");
		return 0;
	}
	int n = 0;
	while (n < 14)
		n += insLen(t + n);
	memcpy(tr, t, n);
	// jmp [rip+0] back to after the stolen part
	tr[n] = 0xFF;
	tr[n + 1] = 0x25;
	*(uint32_t *)(tr + n + 2) = 0;
	*(uint64_t *)(tr + n + 6) = (uint64_t)(t + n);
	// same method but into my function
	uint8_t j[14] = { 0xFF, 0x25, 0, 0, 0, 0 };
	*(uint64_t *)(j + 6) = (uint64_t)to;
	vprot(t, n, PAGE_EXECUTE_READWRITE);
	memcpy(t, j, 14);
	return tr;
}

// native invoker, Inv() for normal calls, InvV() when the native gives a vec3
typedef uint64_t (*InvFn)(uint64_t hash, uint64_t *args, int cnt, uint64_t *ret);
static InvFn gInv;

// floats in the arg list are just their 4 bytes stuffed into the 8 byte slot
static uint64_t FF(float f)
{
	uint32_t u;
	memcpy(&u, &f, 4);
	return (uint64_t)u;
}

static float asF(uint64_t v)
{
	uint32_t u = (uint32_t)v;
	float f;
	memcpy(&f, &u, 4);
	return f;
}

static uint64_t Inv(uint64_t h, int n, ...)
{
	uint64_t a[32];
	va_list v;
	va_start(v, n);
	for (int i = 0; i < n && i < 32; i++)
		a[i] = va_arg(v, uint64_t);
	va_end(v);
	uint64_t r[4] = { 0, 0, 0, 0 };
	if (gInv)
		gInv(h, a, n, r);
	return r[0];
}

static void InvV(uint64_t h, float *out, int n, ...)
{
	uint64_t a[32];
	va_list v;
	va_start(v, n);
	for (int i = 0; i < n && i < 32; i++)
		a[i] = va_arg(v, uint64_t);
	va_end(v);
	uint64_t r[4] = { 0, 0, 0, 0 };
	if (gInv)
		gInv(h, a, n, r);
	// vec3 comes back as 3 floats packed in the return buffer, dont ask me why
	out[0] = asF(r[0]);
	out[1] = asF(r[1]);
	out[2] = asF(r[2]);
}

// hashes, the names r from the dump / the natives list. if one does nothing its outdated
#define H_PLAYER_ID                     0x4F8644BC0DD28F24ULL
#define H_PLAYER_PED_ID                 0xD80958FC74E988A6ULL
#define H_GET_PLAYER_PED                0x43A66C31C68491C0ULL
#define H_PLAYER_NAME                   0x6D0DE6A7B5DA71F8ULL
#define H_SET_ENTITY_INVINCIBLE         0x3882114BDE571AD4ULL
#define H_SET_PLAYER_INVINCIBLE         0xB721981B2B939E07ULL
#define H_SET_ENTITY_HEALTH             0x6B76DC1F3AE6E6A3ULL
#define H_SET_PED_ARMOUR                0x2E3C2508EDC7A4D6ULL
#define H_SET_ENTITY_COORDS             0x06843DA7060A026BULL
#define H_GET_ENTITY_COORDS             0x3FEF039A9C4BDA95ULL
#define H_GET_ENTITY_HEADING            0xE83D4F9BA2A38914ULL
#define H_SET_PED_CAN_RAGDOLL           0xB128377056A54E2AULL
#define H_SET_PED_MOVE_RATE_OVERRIDE    0x085BF80FA50A39D1ULL
#define H_GET_VEHICLE_PED_IS_IN         0x9A9112A0FE9A4713ULL
#define H_SET_PED_INTO_VEHICLE          0xF75B0D629E1C063DULL
#define H_CREATE_VEHICLE                0xAF35D0D2583051B0ULL
#define H_REQUEST_MODEL                 0x963D27A58DF860ACULL
#define H_HAS_MODEL_LOADED              0x98A4EB5D89A0C952ULL
#define H_SET_MODEL_AS_NO_LONGER_NEEDED 0xE532F5D78798DAABULL
#define H_GET_HASH_KEY                  0xD24D37CC275948CCULL
#define H_GIVE_WEAPON_TO_PED            0xBF0FD6E56C964FCBULL
#define H_SET_PED_INFINITE_AMMO_CLIP    0x183DADC6AA953186ULL
#define H_SET_EXPLOSIVE_AMMO_THIS_FRAME 0xA66C71C98D5F2CFBULL
#define H_SET_PLAYER_WANTED_LEVEL       0x39FF761A931FF30FULL
#define H_SET_WEATHER_TYPE_NOW_PERSIST  0xED712CA327900C8AULL
#define H_SET_CLOCK_TIME                0x6D38F1F04CBB37EAULL
#define H_PAUSE_CLOCK                   0x4055E40BD2DBEC1DULL
#define H_GET_FIRST_BLIP_INFO_ID        0x1BEDE233E6CD2A1FULL
#define H_GET_WAYPOINT_BLIP_ENUM_ID     0x186E5D252FA50E7DULL
#define H_GET_BLIP_INFO_ID_COORD        0xFA7C7F0AADF25D09ULL
#define H_DOES_BLIP_EXIST               0xA6DB27D19ECBB7DAULL
#define H_IS_PED_DEAD_OR_DYING          0x3317DEDB88C95038ULL

static uint64_t me(void)
{
	return Inv(H_PLAYER_PED_ID, 0);
}

static void getPos(uint64_t ent, float *p)
{
	InvV(H_GET_ENTITY_COORDS, p, 2, ent, 1ULL);
}

static void tpMe(float x, float y, float z)
{
	uint64_t ped = me();
	uint64_t v = Inv(H_GET_VEHICLE_PED_IS_IN, 2, ped, 0ULL);
	uint64_t t = v ? v : ped;
	if (!t)
		return;
	Inv(H_SET_ENTITY_COORDS, 8, t, FF(x), FF(y), FF(z), 0ULL, 0ULL, 0ULL, 1ULL);
}

// features, all called from mainScript every tick
static const char *gWeather[] = {
	"CLEAR", "EXTRASUNNY", "CLOUDS", "OVERCAST", "RAIN", "CLEARING", "THUNDER",
	"SMOG", "FOGGY", "XMAS", "SNOW", "SNOWLIGHT", "BLIZZARD", "HALLOWEEN"
};

static const char *gVehs[] = {
	"adder", "zentorno", "t20", "banshee", "sultan", "kuruma", "insurgent",
	"deluxo", "oppressor2", "buzzard", "lazer", "rhino"
};

static const uint64_t gWeaps[] = {
	0x1B06D571ULL, // pistol
	0xBFEFFF6DULL, // assault rifle
	0x1D073A89ULL, // pump shotgun
	0x2BE6766BULL, // smg
	0xB1CA77B1ULL, // rpg
	0x958A4A8FULL, // bat
	0x99B507EAULL, // knife
};

static void doGod(void)
{
	uint64_t ped = me();
	if (!ped)
		return;
	uint64_t pl = Inv(H_PLAYER_ID, 0);
	Inv(H_SET_ENTITY_INVINCIBLE, 2, ped, cfg.god ? 1ULL : 0ULL);
	Inv(H_SET_PLAYER_INVINCIBLE, 2, pl, cfg.god ? 1ULL : 0ULL);
	if (cfg.god || cfg.heal)
	{
		Inv(H_SET_ENTITY_HEALTH, 2, ped, 200ULL);
		Inv(H_SET_PED_ARMOUR, 2, ped, 100ULL);
	}
	cfg.heal = false;
	if (cfg.noRagdoll)
		Inv(H_SET_PED_CAN_RAGDOLL, 2, ped, 0ULL);
	if (cfg.speed != 1.0f)
		Inv(H_SET_PED_MOVE_RATE_OVERRIDE, 2, ped, FF(cfg.speed));
	uint64_t v = Inv(H_GET_VEHICLE_PED_IS_IN, 2, ped, 0ULL);
	if (v)
		Inv(H_SET_ENTITY_INVINCIBLE, 2, v, cfg.godVeh ? 1ULL : 0ULL);
}

static void giveGuns(void)
{
	uint64_t ped = me();
	if (!ped)
		return;
	for (int i = 0; i < (int)CNT(gWeaps); i++)
		Inv(H_GIVE_WEAPON_TO_PED, 5, ped, gWeaps[i], 9999ULL, 0ULL, 1ULL);
	lg("gave all the guns");
}

static void doWeapons(void)
{
	uint64_t ped = me();
	if (!ped)
		return;
	if (cfg.infAmmo)
		Inv(H_SET_PED_INFINITE_AMMO_CLIP, 2, ped, 1ULL);
	if (cfg.explAmmo)
		Inv(H_SET_EXPLOSIVE_AMMO_THIS_FRAME, 1, Inv(H_PLAYER_ID, 0));
	if (cfg.wantGuns)
	{
		cfg.wantGuns = false;
		giveGuns();
	}
}

static void doWorld(void)
{
	if (cfg.lockWeather)
	{
		int w = cfg.weather;
		if (w < 0 || w >= (int)CNT(gWeather))
			w = 0;
		Inv(H_SET_WEATHER_TYPE_NOW_PERSIST, 1, (uint64_t)gWeather[w]);
	}
	if (cfg.lockTime)
	{
		Inv(H_SET_CLOCK_TIME, 3, (uint64_t)(cfg.hour % 24), 0ULL, 0ULL);
		Inv(H_PAUSE_CLOCK, 1, 1ULL);
	}
	if (cfg.noWanted)
		Inv(H_SET_PLAYER_WANTED_LEVEL, 3, Inv(H_PLAYER_ID, 0), 0ULL, 0ULL);
}

static void doTp(void)
{
	if (!cfg.tpWay)
		return;
	cfg.tpWay = false;
	uint64_t b = Inv(H_GET_FIRST_BLIP_INFO_ID, 1, Inv(H_GET_WAYPOINT_BLIP_ENUM_ID, 0));
	if (!b || !Inv(H_DOES_BLIP_EXIST, 1, b))
	{
		lg("no waypoint on the map");
		return;
	}
	float w[3];
	InvV(H_GET_BLIP_INFO_ID_COORD, w, 1, b);
	tpMe(w[0], w[1], w[2] + 1.0f);
	lg("tp to waypoint done");
}

static void spawnVeh(const char *nm)
{
	uint64_t h = Inv(H_GET_HASH_KEY, 1, (uint64_t)nm);
	if (!h)
	{
		lg("bad veh name: %s", nm);
		return;
	}
	Inv(H_REQUEST_MODEL, 1, h);
	for (int i = 0; i < 200 && !Inv(H_HAS_MODEL_LOADED, 1, h); i++)
		Sleep(10);
	if (!Inv(H_HAS_MODEL_LOADED, 1, h))
	{
		lg("model wont load: %s", nm);
		return;
	}
	uint64_t ped = me();
	float p[3];
	getPos(ped, p);
	float hd = asF(Inv(H_GET_ENTITY_HEADING, 1, ped));
	float rad = hd * 0.0174533f;
	float sx = p[0] - sinf(rad) * 3.0f;
	float sy = p[1] + cosf(rad) * 3.0f;
	uint64_t v = Inv(H_CREATE_VEHICLE, 7, h, FF(sx), FF(sy), FF(p[2]), FF(hd), 1ULL, 1ULL);
	if (v)
	{
		Inv(H_SET_PED_INTO_VEHICLE, 3, ped, v, (uint64_t)-1);
		lg("spawned %s", nm);
	}
	Inv(H_SET_MODEL_AS_NO_LONGER_NEEDED, 1, h);
}

static void doVeh(void)
{
	if (!cfg.wantVeh)
		return;
	cfg.wantVeh = false;
	int vi = cfg.veh;
	if (vi < 0 || vi >= (int)CNT(gVehs))
		vi = 0;
	spawnVeh(gVehs[vi]);
}

// fibers, short version of the script manager from the dump
// every script is a fiber that sleeps until its wake time, the game thread
// keeps switching into them from the RunScriptThreads hook
#define MAXSCR 8

typedef struct
{
	void *fib;
	uint32_t wake;
	bool dead;
	void (*fn)(void);
} Scr;

static Scr gScr[MAXSCR];
static int gScrCnt;
static void *gMainFib;
static int gCur = -1;
static uint32_t gNow;

// call this in a script to give the game back its thread, wake up after ms
static void scrWait(uint32_t ms)
{
	gScr[gCur].wake = gNow + ms;
	SwitchToFiber(gMainFib);
}

static void WINAPI scrTramp(void *arg)
{
	(void)arg;
	for (;;)
	{
		gScr[gCur].fn();
		// if the fn ever comes back just wait a bit and run it again
		scrWait(500);
	}
}

static void scrAdd(void (*fn)(void), uint32_t wait)
{
	if (gScrCnt >= MAXSCR)
		return;
	int i = gScrCnt++;
	gScr[i].fn = fn;
	gScr[i].wake = GetTickCount() + wait;
	gScr[i].dead = false;
	gScr[i].fib = CreateFiber(0, scrTramp, 0);
	lg("script %d added", i);
}

static void scrTick(void)
{
	if (!gMainFib)
		return;
	gNow = GetTickCount();
	for (int i = 0; i < gScrCnt; i++)
	{
		Scr *s = &gScr[i];
		if (!s->fib || s->dead)
			continue;
		if ((int32_t)(gNow - s->wake) < 0)
			continue;
		gCur = i;
		SwitchToFiber(s->fib);
	}
	gCur = -1;
}

static void mainScript(void)
{
	// this is the loop that runs every tick, 0 = as fast as the game ticks us
	for (;;)
	{
		doGod();
		doWeapons();
		doWorld();
		doTp();
		doVeh();
		scrWait(0);
	}
}

// overlay window + gdi drawing, no imgui in here i did it with raw gdi lol
// bg is pure black and its the colorkey so the black parts go see thrue
static HWND gWnd;
static HDC gDC;
static HBITMAP gBmp;
static uint32_t *gPix;
static int gW, gH;
static HFONT gFnt;
static bool gShown;
static int gMx, gMy;
static bool gClk, gMDown;

#define CL(r, g, b) ((uint32_t)(((r) << 16) | ((g) << 8) | (b)))
#define COL_BG  CL(12, 14, 20)
#define COL_PAN CL(26, 30, 40)
#define COL_TX  CL(238, 238, 242)
#define COL_DIM CL(130, 135, 150)
#define COL_ACC CL(64, 165, 255)
#define COL_ON  CL(70, 200, 110)
#define COL_YEL CL(255, 190, 70)
#define COL_RED CL(240, 80, 80)

static void px(int x, int y, uint32_t c)
{
	if (x < 0 || y < 0 || x >= gW || y >= gH)
		return;
	gPix[y * gW + x] = c;
}

static void dRect(int x, int y, int w, int h, uint32_t c)
{
	for (int j = 0; j < h; j++)
		for (int i = 0; i < w; i++)
			px(x + i, y + j, c);
}

static void dBox(int x, int y, int w, int h, uint32_t c)
{
	dRect(x, y, w, 1, c);
	dRect(x, y + h - 1, w, 1, c);
	dRect(x, y, 1, h, c);
	dRect(x + w - 1, y, 1, h, c);
}

static void dLine(int x0, int y0, int x1, int y1, uint32_t c)
{
	int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
	int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
	int e = dx + dy;
	for (;;)
	{
		px(x0, y0, c);
		if (x0 == x1 && y0 == y1)
			break;
		int e2 = e * 2;
		if (e2 >= dy)
		{
			e += dy;
			x0 += sx;
		}
		if (e2 <= dx)
		{
			e += dx;
			y0 += sy;
		}
	}
}

static void tx(int x, int y, uint32_t c, const char *s)
{
	SetTextColor(gDC, RGB((c >> 16) & 255, (c >> 8) & 255, c & 255));
	TextOutA(gDC, x, y, s, (int)strlen(s));
}

static bool hot(int x, int y, int w, int h)
{
	return gMx >= x && gMy >= y && gMx < x + w && gMy < y + h;
}

// menu widgets, every one draws the row and gives back true when u changed it
#define MW 330
#define MH 470
#define MX 90
#define MY 90

static int gTab;
static const char *gTabs[] = { "self", "veh", "gun", "world", "esp", "cfg" };

static bool mChk(int x, int *y, const char *nm, bool *v)
{
	int w = MW - 20;
	bool h = hot(x, *y, w, 22);
	if (h)
		dRect(x, *y, w, 22, COL_PAN);
	tx(x + 8, *y + 3, h ? COL_ACC : COL_TX, nm);
	int bx = x + w - 34;
	dRect(bx, *y + 4, 26, 14, *v ? COL_ON : COL_DIM);
	dRect(*v ? bx + 13 : bx + 1, *y + 6, 11, 10, COL_TX);
	*y += 24;
	if (h && gClk)
	{
		*v = !*v;
		return true;
	}
	return false;
}

static bool mSld(int x, int *y, const char *nm, float *v, float mn, float mx, float st)
{
	int w = MW - 20;
	tx(x + 8, *y, COL_TX, nm);
	char b[24];
	snprintf(b, sizeof(b), "%.2f", *v);
	tx(x + w - 44, *y, COL_YEL, b);
	bool ch = false;
	if (hot(x, *y + 18, w, 14) && gClk)
	{
		float t = (float)(gMx - x) / (float)w;
		if (t < 0)
			t = 0;
		if (t > 1)
			t = 1;
		float nv = mn + (mx - mn) * t;
		nv = mn + floorf((nv - mn) / st + 0.5f) * st;
		if (nv > mx)
			nv = mx;
		*v = nv;
		ch = true;
	}
	dRect(x + 2, *y + 22, w - 4, 6, COL_PAN);
	float t = (*v - mn) / (mx - mn);
	if (t < 0)
		t = 0;
	if (t > 1)
		t = 1;
	dRect(x + 2, *y + 22, (int)((w - 4) * t), 6, COL_ACC);
	dRect(x + 2 + (int)((w - 4) * t) - 3, *y + 19, 6, 12, COL_TX);
	*y += 38;
	return ch;
}

static bool mInt(int x, int *y, const char *nm, int *v, int mn, int mx)
{
	int w = MW - 20;
	tx(x + 8, *y, COL_TX, nm);
	char b[24];
	snprintf(b, sizeof(b), "%d", *v);
	tx(x + w - 40, *y, COL_YEL, b);
	bool ch = false;
	if (hot(x, *y + 18, w, 14) && gClk)
	{
		float t = (float)(gMx - x) / (float)w;
		if (t < 0)
			t = 0;
		if (t > 1)
			t = 1;
		*v = mn + (int)floorf((float)(mx - mn) * t + 0.5f);
		ch = true;
	}
	dRect(x + 2, *y + 22, w - 4, 6, COL_PAN);
	float t = (float)(*v - mn) / (float)(mx - mn);
	dRect(x + 2, *y + 22, (int)((w - 4) * t), 6, COL_ACC);
	dRect(x + 2 + (int)((w - 4) * t) - 3, *y + 19, 6, 12, COL_TX);
	*y += 38;
	return ch;
}

static bool mSel(int x, int *y, const char *nm, int *v, const char **op, int cnt)
{
	int w = MW - 20;
	if (*v < 0 || *v >= cnt)
		*v = 0;
	tx(x + 8, *y, COL_TX, nm);
	bool hl = hot(x, *y, w / 2, 22);
	bool hr = hot(x + w / 2, *y, w / 2, 22);
	bool ch = false;
	if (hl && gClk)
	{
		*v = (*v - 1 + cnt) % cnt;
		ch = true;
	}
	if (hr && gClk)
	{
		*v = (*v + 1) % cnt;
		ch = true;
	}
	char b[64];
	snprintf(b, sizeof(b), "< %s >", op[*v]);
	tx(x + w - (int)strlen(b) * 7 - 6, *y, ch ? COL_ACC : COL_YEL, b);
	*y += 24;
	return ch;
}

static bool mBtn(int x, int *y, const char *nm)
{
	int w = MW - 20;
	bool h = hot(x, *y, w, 24);
	dRect(x, *y, w, 24, h ? COL_ACC : COL_PAN);
	tx(x + 8, *y + 3, h ? COL_BG : COL_TX, nm);
	*y += 28;
	return h && gClk;
}

// the menu, same layout idea as the big one but way less stuff in it
// getting the y and x almost made me rip my fucking guts out, fuck math and fuck my algebra teacher
static void menuDraw(void)
{
	dRect(MX, MY, MW, MH, COL_BG);
	dBox(MX, MY, MW, MH, COL_PAN);
	// title
	dRect(MX, MY, MW, 28, COL_PAN);
	tx(MX + 8, MY + 5, COL_ACC, "YimMenuV2 (smol)");
	// tabs
	int tx0 = MX + 6;
	for (int i = 0; i < (int)CNT(gTabs); i++)
	{
		int tw = (int)strlen(gTabs[i]) * 7 + 14;
		bool h = hot(tx0, MY + 32, tw, 22);
		if (i == gTab)
			dRect(tx0, MY + 32, tw, 22, COL_ACC);
		else if (h)
			dRect(tx0, MY + 32, tw, 22, COL_PAN);
		tx(tx0 + 6, MY + 35, i == gTab ? COL_BG : COL_TX, gTabs[i]);
		if (h && gClk)
			gTab = i;
		tx0 += tw + 4;
	}
	int x = MX + 8;
	int y = MY + 60;
	switch (gTab)
	{
	case 0: // self
		mChk(x, &y, "godmode", &cfg.god);
		mChk(x, &y, "vehicle god", &cfg.godVeh);
		mChk(x, &y, "no ragdoll", &cfg.noRagdoll);
		mSld(x, &y, "move speed", &cfg.speed, 1.0f, 3.0f, 0.05f);
		if (mBtn(x, &y, "tp to waypoint"))
			cfg.tpWay = true;
		if (mBtn(x, &y, "heal me"))
			cfg.heal = true;
		break;
	case 1: // veh
		mSel(x, &y, "vehicle", &cfg.veh, gVehs, (int)CNT(gVehs));
		if (mBtn(x, &y, "spawn it"))
			cfg.wantVeh = true;
		tx(x + 4, y + 2, COL_DIM, "spawns in front of u");
		break;
	case 2: // gun
		mChk(x, &y, "infinite ammo", &cfg.infAmmo);
		mChk(x, &y, "explosive ammo", &cfg.explAmmo);
		if (mBtn(x, &y, "give all weapons"))
			cfg.wantGuns = true;
		break;
	case 3: // world
		mChk(x, &y, "lock weather", &cfg.lockWeather);
		mSel(x, &y, "weather", &cfg.weather, gWeather, (int)CNT(gWeather));
		mChk(x, &y, "lock time", &cfg.lockTime);
		mInt(x, &y, "hour", &cfg.hour, 0, 23);
		mChk(x, &y, "no wanted level", &cfg.noWanted);
		break;
	case 4: // esp
		mChk(x, &y, "esp on", &cfg.esp);
		mChk(x, &y, "box", &cfg.espBox);
		mChk(x, &y, "name", &cfg.espName);
		mChk(x, &y, "distance", &cfg.espDist);
		mChk(x, &y, "line", &cfg.espLine);
		break;
	case 5: // cfg
		if (mBtn(x, &y, "save cfg"))
			cfgSave();
		if (mBtn(x, &y, "load cfg"))
			cfgLoad();
		tx(x + 4, y + 2, COL_DIM, "f5 saves too, ins closes the menu");
		break;
	}
	// footer with where 'i am'
	float p[3] = { 0, 0, 0 };
	getPos(me(), p);
	char fb[96];
	snprintf(fb, sizeof(fb), "pos %.0f %.0f %.0f   dist %.0f", p[0], p[1], p[2],
		sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]));
	tx(MX + 10, MY + MH - 24, COL_DIM, fb);
}

// esp, world - screen with the view matrix, gdi boxes over the players
static float *gMtx;

static bool w2s(const float *w, float *sx, float *sy)
{
	if (!gMtx)
		return false;
	float *m = gMtx;
	float x = m[0] * w[0] + m[4] * w[1] + m[8] * w[2] + m[12];
	float y = m[1] * w[0] + m[5] * w[1] + m[9] * w[2] + m[13];
	float z = m[3] * w[0] + m[7] * w[1] + m[11] * w[2] + m[15];
	if (z < 0.001f)
		return false;
	*sx = (gW * 0.5f) * (1.0f + x / z);
	*sy = (gH * 0.5f) * (1.0f - y / z);
	return true;
}

static void espDraw(void)
{
	uint64_t my = me();
	if (!my || !gMtx)
		return;
	float mp[3];
	getPos(my, mp);
	int mi = (int)Inv(H_PLAYER_ID, 0);
	for (int i = 0; i < 64; i++)
	{
		if (i == mi)
			continue;
		uint64_t ped = Inv(H_GET_PLAYER_PED, 1, (uint64_t)i);
		if (!ped || ped == my)
			continue;
		if (Inv(H_IS_PED_DEAD_OR_DYING, 2, ped, 1ULL))
			continue;
		float p[3];
		getPos(ped, p);
		float a[3] = { p[0], p[1], p[2] + 0.2f };
		float b[3] = { p[0], p[1], p[2] + 1.85f };
		float x1, y1, x2, y2;
		if (!w2s(a, &x1, &y1))
			continue;
		if (!w2s(b, &x2, &y2))
			continue;
		if (x1 < 0 || x1 > gW || y1 < 0 || y1 > gH)
			continue;
		float bh = y1 - y2;
		if (bh < 8 || bh > 1200)
			continue;
		float bw = bh * 0.4f;
		float dx = p[0] - mp[0], dy = p[1] - mp[1], dz = p[2] - mp[2];
		float dist = sqrtf(dx * dx + dy * dy + dz * dz);
		uint32_t col = dist < 50 ? COL_ON : (dist < 150 ? COL_YEL : COL_RED);
		int bx = (int)(x1 - bw * 0.5f), by = (int)y2;
		if (cfg.espBox)
			dBox(bx, by, (int)bw, (int)bh, col);
		if (cfg.espName)
		{
			char nm[64] = { 0 };
			Inv(H_PLAYER_NAME, 3, (uint64_t)i, (uint64_t)nm, 63ULL);
			if (!nm[0])
				snprintf(nm, sizeof(nm), "player %d", i);
			tx(bx, by - 17, col, nm);
		}
		if (cfg.espDist)
		{
			char db[32];
			snprintf(db, sizeof(db), "%.0fm", dist);
			tx(bx, by + (int)bh + 2, col, db);
		}
		if (cfg.espLine)
			dLine(gW / 2, gH, (int)x1, (int)y2, col);
	}
}

// per frame things; keys, mouse, redraw, etc.
static void frame(void)
{
	if (GetAsyncKeyState(VK_INSERT) & 1)
	{
		cfg.menuOpen = !cfg.menuOpen;
		// click thrue when the menu is closed so the game still gets my mouse input/info
		LONG_PTR ex = GetWindowLongPtrA(gWnd, GWL_EXSTYLE);
		if (cfg.menuOpen)
			ex &= ~(LONG_PTR)WS_EX_TRANSPARENT;
		else
			ex |= WS_EX_TRANSPARENT;
		SetWindowLongPtrA(gWnd, GWL_EXSTYLE, ex);
	}
	if (GetAsyncKeyState(VK_F5) & 1)
		cfgSave();
	bool need = cfg.menuOpen || cfg.esp;
	if (need != gShown)
	{
		gShown = need;
		ShowWindow(gWnd, need ? SW_SHOWNOACTIVATE : SW_HIDE);
	}
	if (!need)
		return;
	memset(gPix, 0, (size_t)gW * gH * 4);
	POINT p;
	GetCursorPos(&p);
	gMx = p.x;
	gMy = p.y;
	int dn = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
	gClk = dn && !gMDown;
	gMDown = dn;
	if (cfg.menuOpen)
		menuDraw();
	if (cfg.esp)
		espDraw();
	InvalidateRect(gWnd, 0, FALSE);
}

static LRESULT CALLBACK ovProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
	if (m == WM_PAINT)
	{
		PAINTSTRUCT ps;
		HDC dc = BeginPaint(h, &ps);
		if (gDC)
			BitBlt(dc, 0, 0, gW, gH, gDC, 0, 0, SRCCOPY);
		EndPaint(h, &ps);
		return 0;
	}
	if (m == WM_TIMER)
	{
		frame();
		return 0;
	}
	return DefWindowProcA(h, m, w, l);
}

static void ovMake(void)
{
	gW = GetSystemMetrics(SM_CXSCREEN);
	gH = GetSystemMetrics(SM_CYSCREEN);
	WNDCLASSEXA wc;
	memset(&wc, 0, sizeof(wc));
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = ovProc;
	wc.hInstance = GetModuleHandleA(0);
	wc.lpszClassName = "yimsmol";
	wc.hCursor = LoadCursorA(0, IDC_ARROW);
	RegisterClassExA(&wc);
	gWnd = CreateWindowExA(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT,
		"yimsmol", "yim", WS_POPUP, 0, 0, gW, gH, 0, 0, wc.hInstance, 0);
	BITMAPINFO bi;
	memset(&bi, 0, sizeof(bi));
	bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bi.bmiHeader.biWidth = gW;
	bi.bmiHeader.biHeight = -gH; // negative = top down
	bi.bmiHeader.biPlanes = 1;
	bi.bmiHeader.biBitCount = 32;
	bi.bmiHeader.biCompression = BI_RGB;
	HDC sdc = GetDC(gWnd);
	gDC = CreateCompatibleDC(sdc);
	void *bits = 0;
	gBmp = CreateDIBSection(gDC, &bi, DIB_RGB_COLORS, &bits, 0, 0);
	gPix = (uint32_t *)bits;
	SelectObject(gDC, gBmp);
	SetBkMode(gDC, TRANSPARENT);
	gFnt = CreateFontA(16, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
		CLEARTYPE_QUALITY, 0, "Segoe UI");
	SelectObject(gDC, gFnt);
	SetLayeredWindowAttributes(gWnd, RGB(0, 0, 0), 0, LWA_COLORKEY);
	SetTimer(gWnd, 1, 15, 0);
	ReleaseDC(gWnd, sdc);
	lg("overlay up %dx%d", gW, gH);
}

// init, hooks, entry
typedef bool (*RTFn)(uint32_t);
static RTFn gRT;

// hook for the game's script thread update, this is what ticks my fibers tbh
static bool hkRunThreads(uint32_t ops)
{
	if (!gMainFib)
		gMainFib = ConvertThreadToFiber(0);
	scrTick();
	return gRT(ops);
}

static void findInv(void)
{
	// the invoker function, same one the dump calls ScriptVM / native stuff
	// if natives stop doing anything after a game update its this pat
	uint8_t *p = patScan("40 53 48 83 EC 20 48 8B D9 48 8B 0D ? ? ? ? 48 85 C9 74", gBase, gSz);
	if (p)
	{
		gInv = (InvFn)p;
		lg("invoker at %p", (void *)p);
	}
	else
		lg("no invoker found, all native calls will do nuthin");
}

static void findMtx(void)
{
	// view matrix, the pat is the lea before the cam code stores it
	uint8_t *p = patScan("48 8D 0D ? ? ? ? 48 89 45 ? 0F 28 05", gBase, gSz);
	if (!p)
	{
		lg("no view matrix found, esp is gonna be blind");
		return;
	}
	int32_t d = *(int32_t *)(p + 3);
	gMtx = (float *)(p + 7 + d);
	lg("view matrix at %p", (void *)gMtx);
}

static DWORD WINAPI initThr(void *arg)
{
	(void)arg;
	lg("yim smol starting, the big one got shrunk lol");
	modInfo();
	findInv();
	findMtx();
	cfgDef();
	cfgLoad();
	// wait till the world is actually up so the scans dont hit garbage
	for (int i = 0; i < 1200 && !me(); i++)
		Sleep(500);
	lg("player is up, hooking the script thread");
	uint8_t *rt = patScan("45 8B F0 41 8B F9 48 8B 0D ? ? ? ? 8A 15", gBase, gSz);
	if (rt)
	{
		gRT = (RTFn)hookAt(rt, hkRunThreads);
		lg("script hook at %p", (void *)rt);
	}
	else
		lg("couldnt find RunScriptThreads, scripts wont tick");
	ovMake();
	scrAdd(mainScript, 1000);
	MSG msg;
	while (GetMessageA(&msg, 0, 0, 0))
	{
		TranslateMessage(&msg);
		DispatchMessageA(&msg);
	}
	return 0;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID res)
{
	(void)res;
	if (why == DLL_PROCESS_ATTACH)
	{
		DisableThreadLibraryCalls(h);
		gLog = fopen(LOGFILE, "a");
		CreateThread(0, 0, initThr, 0, 0, 0);
	}
	else if (why == DLL_PROCESS_DETACH)
	{
		if (gLog)
			fclose(gLog);
	}
	return TRUE;
}