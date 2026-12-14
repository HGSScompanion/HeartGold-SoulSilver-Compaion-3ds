#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stddef.h>
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>
#include <strings.h>
#include <time.h>
#include <sys/stat.h>
#include <3ds/services/pxidev.h>
#include <3ds/services/mcuhwc.h>
#include "phonesend.h"
/* ----- Professor Oak's Challenge (oak.h, oakdata.h) ----- */
#define HAVE_OAK 1
#define PH_OAKL 2                                      /* sync lists it adds: "oak" and "oak.tick" */
static int oakOpen = 0;
static void drawOakTop(void), drawOakBottom(void), oakInput(u32 down, u32 rep), oakOpenScreen(void);
static void phGenOak(PhBuf *o), phOakLists(PhBuf *b), phOakApplyEnd(void);
static void phOakApply(const char *list, unsigned long key, unsigned value, unsigned long time);
#include "fieldnote.h"
#include "abnote.h"
#include "pokemon_t3x.h"
#include "stroll_t3x.h"
#include "sprites0_t3x.h"
#include "sprites1_t3x.h"
#include "sprites2_t3x.h"
#include "sprites3_t3x.h"
#include "sprites4_t3x.h"
#include "sprites5_t3x.h"
#include "sprites6_t3x.h"
#include "sprites7_t3x.h"
#include "itemall_t3x.h"
#include "townmap_t3x.h"
#include "dungeon_t3x.h"
#include "wallpaper_t3x.h"
#include "dungeonm_t3x.h"
#include "dungeone_t3x.h"
#include "dungeonn_t3x.h"
#include "items_t3x.h"
#include "sprite_index.h"
#include "version.h"
#include "music_bin.h"
#include "sdseq.h"

#define VISIBLE_ROWS 28

/* group: 'A','B','C' for Pokemon, 0 for items.
   level: 0 for items.
   weight: 1-100, used for encounter-rate math. */
typedef struct {
    const char *name;
    int steps;
    int level;
    char group;
    int weight;
    const char *moves;   /* Pokemon only: comma-separated move list */
    const char *held;    /* Pokemon only: held item, or NULL */
} Entry;

typedef struct {
    const char *name;
    const char *unlock;
    const char *advTypes;
    const Entry *pokemon;
    int nPokemon;
    const Entry *items;
    int nItems;
} Course;

/* P(name, level, group, steps, weight, moves, held)   I(name, steps, weight) */
#define P(n, l, g, s, w, m, h) {n, s, l, g, w, m, h}
#define I(n, s, w)             {n, s, 0, 0, w, NULL, NULL}
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

/* ---------- Refreshing Field ---------- */
static const Entry c00_p[] = {
    P("Kangaskhan", 8, 'A', 3000, 50, "Comet Punch, Leer, Fake Out", NULL), P("Doduo", 8, 'A', 2000, 70, "Peck, Growl, Quick Attack", NULL),
    P("Nidoran (F)", 5, 'B', 500, 75, "Growl, Scratch", NULL), P("Nidoran (M)", 5, 'B', 500, 75, "Leer, Peck", NULL),
    P("Pidgey", 5, 'C', 0, 100, "Tackle, Sand-Attack", NULL), P("Sentret", 5, 'C', 0, 100, "Scratch, Foresight, Defense Curl", NULL)
};
static const Entry c00_i[] = {
    I("Revive", 2500, 20), I("Full Heal", 2000, 20), I("Burn Heal", 1000, 30),
    I("Ice Heal", 900, 30), I("Chesto Berry", 800, 30), I("Awakening", 700, 40),
    I("Cheri Berry", 600, 50), I("Parlyz Heal", 500, 50), I("Oran Berry", 300, 50),
    I("Potion", 0, 100)
};

/* ---------- Noisy Forest ---------- */
static const Entry c01_p[] = {
    P("Wobbuffet", 15, 'A', 4000, 30, "Counter, Mirror Coat, Safeguard, Destiny Bond", NULL), P("Bellsprout", 8, 'A', 3000, 70, "Vine Whip, Growth", NULL),
    P("Venonat", 6, 'B', 700, 89, "Tackle, Disable, Foresight, Supersonic", NULL), P("Paras", 6, 'B', 700, 89, "Scratch, Stun Spore, PoisonPowder", NULL),
    P("Oddish", 5, 'C', 0, 100, "Absorb, Sweet Scent", NULL), P("Spearow", 5, 'C', 0, 100, "Peck, Growl, Leer", NULL)
};
static const Entry c01_i[] = {
    I("Net Ball", 5000, 30), I("Revive", 2500, 20), I("Green Shard", 2000, 20),
    I("Ether", 1000, 5), I("Energy Root", 900, 10), I("EnergyPowder", 800, 50),
    I("Big Mushroom", 700, 10), I("Pecha Berry", 500, 50), I("TinyMushroom", 200, 50),
    I("Cheri Berry", 0, 100)
};

/* ---------- Rugged Road ---------- */
static const Entry c02_p[] = {
    P("Magby", 9, 'A', 5000, 50, "Smog, Leer, Ember, Sunny Day", NULL), P("Onix", 9, 'A', 4000, 80, "Harden, Bind, Screech, Rock Throw", NULL),
    P("Machop", 7, 'B', 1000, 92, "Low Kick, Leer, Focus Energy", NULL), P("Ponyta", 7, 'B', 1000, 92, "Growl, Tackle, Tail Whip", NULL),
    P("Hoothoot", 6, 'C', 0, 100, "Tackle, Growl, Foresight, Hypnosis", NULL), P("Geodude", 8, 'C', 0, 100, "Defense Curl, Mud-Slap, Rock Polish", NULL)
};
static const Entry c02_i[] = {
    I("PP Up", 7000, 3), I("Hard Stone", 5000, 10), I("Red Shard", 3000, 20),
    I("Star Piece", 2000, 20), I("Full Heal", 1500, 20), I("Super Repel", 1000, 20),
    I("Burn Heal", 800, 20), I("Antidote", 500, 40), I("Escape Rope", 100, 50),
    I("Repel", 0, 100)
};

/* ---------- Beautiful Beach ---------- */
static const Entry c03_p[] = {
    P("Psyduck", 10, 'A', 4000, 70, "Water Sport, Scratch, Tail Whip, Water Gun", NULL), P("Staryu", 10, 'A', 5000, 60, "Tackle, Harden, Water Gun, Rapid Spin", NULL),
    P("Slowpoke", 8, 'B', 1000, 87, "Curse, Yawn, Tackle, Growl", NULL), P("Poliwag", 8, 'B', 1500, 87, "Water Sport, Bubble, Hypnosis", NULL),
    P("Sunkern", 6, 'C', 0, 100, "Absorb, Growth, Mega Drain", NULL), P("Wooper", 6, 'C', 0, 100, "Water Gun, Tail Whip, Mud Sport", NULL)
};
static const Entry c03_i[] = {
    I("Dive Ball", 5000, 30), I("Big Pearl", 4000, 20), I("Blue Shard", 3000, 20),
    I("Heart Scale", 2000, 20), I("Leppa Berry", 1800, 20), I("Full Heal", 1500, 30),
    I("Aspear Berry", 1000, 20), I("Soda Pop", 800, 50), I("Rawst Berry", 100, 40),
    I("Fresh Water", 0, 100)
};

/* ---------- Suburban Area ---------- */
static const Entry c04_p[] = {
    P("Elekid", 11, 'A', 5000, 15, "Quick Attack, Leer, Low Kick, ThunderPunch", NULL), P("Magnemite", 11, 'A', 4000, 40, "Metal Sound, Tackle, ThunderShock, Supersonic", NULL),
    P("Magnemite", 8, 'B', 1000, 85, "Metal Sound, Tackle, ThunderShock", NULL), P("Murkrow", 11, 'B', 1000, 45, "Peck, Astonish, Pursuit, Haze", NULL),
    P("Hoothoot", 7, 'C', 0, 100, "Tackle, Growl, Foresight, Hypnosis", NULL), P("Rattata", 7, 'C', 0, 100, "Tackle, Tail Whip, Quick Attack, Focus Energy", NULL)
};
static const Entry c04_i[] = {
    I("PP Up", 5000, 3), I("Guard Spec.", 2000, 30), I("X Sp. Def", 1500, 30),
    I("X Special", 1250, 30), I("Dire Hit", 1000, 30), I("X Accuracy", 750, 30),
    I("X Speed", 500, 30), I("X Defend", 250, 30), I("X Attack", 100, 30),
    I("Potion", 0, 100)
};

/* ---------- Dim Cave ---------- */
static const Entry c05_p[] = {
    P("Smoochum", 12, 'A', 5000, 50, "Pound, Lick, Sweet Kiss, Avalanche", NULL), P("Gastly", 15, 'A', 5000, 20, "Hypnosis, Spite, Curse, Destiny Bond", NULL),
    P("Gastly", 10, 'B', 1000, 92, "Hypnosis, Lick, Spite, Mean Look", NULL), P("Onix", 10, 'B', 1000, 92, "Harden, Bind, Screech, Rock Throw", NULL),
    P("Zubat", 8, 'C', 0, 100, "Leech Life, Supersonic", NULL), P("Machop", 8, 'C', 0, 100, "Low Kick, Leer, Focus Energy", NULL)
};
static const Entry c05_i[] = {
    I("TM18 Rain Dance", 6000, 20), I("SilverPowder", 5000, 5), I("Yellow Shard", 4500, 20),
    I("Elixir", 3000, 5), I("Persim Berry", 2500, 20), I("Max Potion", 2000, 10),
    I("Max Ether", 1500, 5), I("Hyper Potion", 1000, 20), I("Ether", 500, 20),
    I("Sitrus Berry", 0, 100)
};

/* ---------- Blue Lake ---------- */
static const Entry c06_p[] = {
    P("Dratini", 10, 'A', 5000, 30, "Wrap, Leer, Thunder Wave", NULL), P("Poliwag", 15, 'A', 4000, 60, "Water Sport, Hypnosis, DoubleSlap, Belly Drum", NULL),
    P("Krabby", 12, 'B', 500, 72, "ViceGrip, Leer, Harden, Crabhammer", NULL), P("Shellder", 12, 'B', 500, 92, "Tackle, Withdraw, Supersonic", NULL),
    P("Goldeen", 9, 'C', 0, 100, "Peck, Tail Whip, Water Sport, Supersonic", NULL), P("Tentacool", 9, 'C', 0, 100, "Poison Sting, Supersonic, Constrict", NULL)
};
static const Entry c06_i[] = {
    I("TM11 Sunny Day", 5000, 20), I("Net Ball", 4000, 10), I("Dive Ball", 3500, 10),
    I("Lum Berry", 3000, 15), I("Star Piece", 2500, 5), I("Stardust", 2000, 20),
    I("Sitrus Berry", 1000, 20), I("Pearl", 500, 5), I("Leppa Berry", 100, 20),
    I("Fresh Water", 0, 100)
};

/* ---------- Town Outskirts ---------- */
static const Entry c07_p[] = {
    P("Abra", 15, 'A', 5000, 40, "Teleport", NULL), P("Voltorb", 15, 'A', 3000, 60, "Tackle, SonicBoom, Spark, Rollout", NULL),
    P("Koffing", 13, 'B', 1500, 75, "Tackle, Smog, SmokeScreen, Selfdestruct", NULL), P("Grimer", 13, 'B', 1500, 92, "Pound, Harden, Mud-Slap, Disable", NULL),
    P("Rattata", 16, 'C', 0, 100, "Focus Energy, Bite, Pursuit, Hyper Fang", NULL), P("Furret", 15, 'C', 0, 100, "Foresight, Defense Curl, Quick Attack, Fury Swipes", NULL)
};
static const Entry c07_i[] = {
    I("TM37 Sandstorm", 5000, 20), I("Guard Spec.", 3000, 20), I("X Sp. Def", 2500, 10),
    I("Ultra Ball", 2000, 20), I("Lum Berry", 1500, 20), I("X Attack", 1000, 20),
    I("Great Ball", 750, 10), I("X Accuracy", 500, 20), I("Dire Hit", 100, 20),
    I("Poke Ball", 0, 100)
};

/* ---------- Hoenn Field ---------- */
static const Entry c08_p[] = {
    P("Skitty", 30, 'A', 7500, 50, "Attract, Assist, Charm, Faint Attack", NULL), P("Linoone", 30, 'A', 5000, 75, "Sand-Attack, Odor Sleuth, Mud Sport, Fury Swipes", NULL),
    P("Illumise", 25, 'B', 2000, 84, "Charm, Moonlight, Wish, Encore", NULL), P("Volbeat", 25, 'B', 2000, 84, "Moonlight, Quick Attack, Tail Glow, Signal Beam", NULL),
    P("Zigzagoon", 17, 'C', 0, 100, "Tail Whip, Headbutt, Sand-Attack, Odor Sleuth", NULL), P("Wurmple", 15, 'C', 0, 100, "Tackle, String Shot, Poison Sting, Bug Bite", NULL)
};
static const Entry c08_i[] = {
    I("Ganlon Berry", 8000, 5), I("Wacan Berry", 3500, 10), I("Passho Berry", 3000, 10),
    I("Occa Berry", 2500, 20), I("Qualot Berry", 2000, 20), I("Kelpsy Berry", 1500, 20),
    I("Pomeg Berry", 1000, 20), I("Nanab Berry", 500, 20), I("Bluk Berry", 250, 20),
    I("Razz Berry", 0, 100)
};

/* ---------- Warm Beach ---------- */
static const Entry c09_p[] = {
    P("Wailmer", 31, 'A', 7000, 50, "Water Pulse, Mist, Rest, Brine", NULL), P("Azurill", 20, 'A', 5000, 50, "Tail Whip, Bubble, Slam, Water Gun", NULL),
    P("Horsea", 20, 'B', 1500, 84, "Leer, Water Gun, Focus Energy, BubbleBeam", NULL), P("Carvanha", 26, 'B', 1500, 84, "Ice Fang, Screech, Swagger, Assurance", NULL),
    P("Goldeen", 22, 'C', 0, 100, "Water Sport, Supersonic, Horn Attack, Aqua Tail", NULL), P("Magikarp", 15, 'C', 0, 100, "Splash, Tackle", NULL)
};
static const Entry c09_i[] = {
    I("Liechi Berry", 8000, 5), I("Fire Stone", 5000, 5), I("Yellow Shard", 4900, 20),
    I("Blue Shard", 4000, 20), I("Heart Scale", 3000, 5), I("Big Pearl", 2500, 5),
    I("Revive", 2000, 40), I("Pearl", 1000, 10), I("Wepear Berry", 100, 20),
    I("Fresh Water", 0, 100)
};

/* ---------- Volcano Path ---------- */
static const Entry c10_p[] = {
    P("Slugma", 31, 'A', 5000, 70, "Ember, Recover, AncientPower, Amnesia", NULL), P("Meditite", 32, 'A', 5000, 60, "Feint, Calm Mind, Force Palm, Hi Jump Kick", NULL),
    P("Houndour", 27, 'B', 2000, 85, "Roar, Bite, Odor Sleuth, Beat Up", NULL), P("Rhyhorn", 25, 'B', 2000, 85, "Stomp, Fury Attack, Scary Face, Rock Blast", NULL),
    P("Ponyta", 19, 'C', 0, 100, "Tail Whip, Ember, Flame Wheel, Stomp", NULL), P("Geodude", 29, 'C', 0, 100, "Selfdestruct, Rollout, Rock Blast, Earthquake", NULL)
};
static const Entry c10_i[] = {
    I("Apicot Berry", 8000, 5), I("Sun Stone", 5500, 5), I("Moon Stone", 5000, 20),
    I("Flame Orb", 4000, 5), I("Lava Cookie", 3000, 5), I("Revive", 2000, 30),
    I("Pinap Berry", 1000, 20), I("Red Shard", 500, 20), I("Ice Heal", 100, 50),
    I("Potion", 0, 100)
};

/* ---------- Treehouse ---------- */
static const Entry c11_p[] = {
    P("Kecleon", 30, 'A', 5000, 30, "Feint, Psybeam, Shadow Sneak, Slash", NULL), P("Castform", 30, 'A', 5000, 30, "Rain Dance, Sunny Day, Hail, Weather Ball", NULL),
    P("Girafarig", 28, 'B', 1000, 85, "Agility, Psybeam, Baton Pass, Assurance", NULL), P("Stantler", 28, 'B', 1000, 85, "Hypnosis, Stomp, Confuse Ray, Calm Mind", NULL),
    P("Gloom", 14, 'C', 0, 100, "Absorb, Sweet Scent, Acid, PoisonPowder", NULL), P("Weepinbell", 13, 'C', 0, 100, "Vine Whip, Growth, Wrap, Sleep Powder", NULL)
};
static const Entry c11_i[] = {
    I("Salac Berry", 8000, 5), I("Calcium", 4500, 10), I("Max Elixir", 4000, 3),
    I("Max Ether", 3000, 5), I("Max Potion", 3500, 20), I("Ether", 2000, 5),
    I("Revival Herb", 1000, 20), I("Heal Powder", 500, 20), I("Energy Root", 100, 20),
    I("EnergyPowder", 0, 100)
};

/* ---------- Scary Cave ---------- */
static const Entry c12_p[] = {
    P("Marowak", 30, 'A', 5000, 45, "Bonemerang, Rage, False Swipe, Thrash", NULL), P("Tauros", 30, 'A', 5000, 45, "Pursuit, Rest, Payback, Zen Headbutt", NULL),
    P("Golbat", 33, 'B', 500, 65, "Wing Attack, Confuse Ray, Air Cutter, Mean Look", NULL), P("Natu", 24, 'B', 1000, 55, "Teleport, Miracle Eye, Me First, Confuse Ray", NULL),
    P("Machop", 13, 'C', 0, 100, "Leer, Focus Energy, Karate Chop, Bullet Punch", NULL), P("Gastly", 15, 'C', 0, 100, "Mean Look, Curse, Night Shade, Spite", NULL)
};
static const Entry c12_i[] = {
    I("Petaya Berry", 8000, 5), I("Iron", 4900, 5), I("Thick Club", 4500, 5),
    I("Dusk Ball", 4000, 20), I("Blue Shard", 3900, 20), I("Old Gateau", 3500, 5),
    I("Green Shard", 2000, 20), I("Yellow Shard", 1500, 20), I("Red Shard", 1000, 20),
    I("Repel", 0, 100)
};

/* ---------- Sinnoh Field ---------- */
static const Entry c13_p[] = {
    P("Mime Jr.", 29, 'A', 7000, 40, "Light Screen, Reflect, Psybeam, Substitute", NULL), P("Combee", 30, 'A', 7000, 45, "Sweet Scent, Gust, Bug Bite", NULL),
    P("Shinx", 33, 'B', 3000, 55, "Roar, Swagger, Thunder Fang, Crunch", NULL), P("Budew", 30, 'B', 3000, 55, "Water Sport, Stun Spore, Mega Drain, Worry Seed", NULL),
    P("Bidoof", 13, 'C', 0, 100, "Tackle, Growl, Defense Curl, Rollout", NULL), P("Kricketot", 15, 'C', 0, 100, "Growl, Bide, Bug Bite", NULL)
};
static const Entry c13_i[] = {
    I("Rare Candy", 5000, 10), I("Full Restore", 4000, 10), I("Max Potion", 3800, 20),
    I("Repeat Ball", 3000, 20), I("Timer Ball", 2500, 20), I("Revive", 2000, 20),
    I("Hyper Potion", 1500, 20), I("Full Heal", 1000, 20), I("Nest Ball", 500, 20),
    I("Super Potion", 0, 100)
};

/* ---------- Icy Mountain Rd. ---------- */
static const Entry c14_p[] = {
    P("Snover", 31, 'A', 10000, 50, "Wood Hammer, Mist, Ice Shard, Ingrain", NULL), P("Snorunt", 28, 'A', 10000, 50, "Icy Wind, Headbutt, Protect, Ice Fang", NULL),
    P("Sneasel", 28, 'B', 3000, 55, "Faint Attack, Crush Claw, Agility, Icy Wind", NULL), P("Bronzor", 20, 'B', 3000, 75, "Hypnosis, Imprison, Confuse Ray, Extrasensory", NULL),
    P("Swinub", 16, 'C', 0, 100, "Mud Sport, Powder Snow, Mud-Slap, Endure", NULL), P("Mareep", 15, 'C', 0, 100, "Tackle, Growl, ThunderShock, Thunder Wave", NULL)
};
static const Entry c14_i[] = {
    I("TM07 Hail", 6000, 20), I("Yache Berry", 5000, 10), I("Rindo Berry", 4500, 10),
    I("Icy Rock", 4000, 5), I("Smooth Rock", 3500, 5), I("Heat Rock", 3000, 5),
    I("Damp Rock", 2500, 5), I("Max Repel", 1000, 30), I("Full Heal", 100, 40),
    I("X Defend", 0, 100)
};

/* ---------- Big Forest ---------- */
static const Entry c15_p[] = {
    P("Tropius", 35, 'A', 6000, 50, "Stomp, Sweet Scent, Whirlwind, Magical Leaf", NULL), P("Bonsly", 30, 'A', 5000, 40, "Mimic, Block, Faint Attack, Rock Tomb", NULL),
    P("Tangela", 30, 'B', 1000, 55, "Vine Whip, Bind, Mega Drain, Stun Spore", NULL), P("Bibarel", 30, 'B', 1000, 55, "Water Gun, Headbutt, Hyper Fang, Yawn", NULL),
    P("Mareep", 19, 'C', 0, 100, "Growl, ThunderShock, Thunder Wave, Cotton Spore", NULL), P("Exeggcute", 17, 'C', 0, 100, "Hypnosis, Reflect, Leech Seed, Bullet Seed", NULL)
};
static const Entry c15_i[] = {
    I("Hondew Berry", 5000, 10), I("Qualot Berry", 4500, 10), I("Bluk Berry", 4000, 10),
    I("Durin Berry", 3500, 20), I("Big Mushroom", 3000, 50), I("Belue Berry", 2500, 20),
    I("Honey", 2000, 20), I("Tamato Berry", 1000, 20), I("Grepa Berry", 500, 20),
    I("TinyMushroom", 0, 100)
};

/* ---------- White Lake ---------- */
static const Entry c16_p[] = {
    P("Chingling", 22, 'A', 5000, 50, "Astonish, Recover, Uproar, Last Resort", NULL), P("Misdreavus", 32, 'A', 6000, 50, "Destiny Bond, Psybeam, Pain Split, Payback", NULL),
    P("Haunter", 25, 'B', 500, 55, "Night Shade, Confuse Ray, Sucker Punch, Shadow Punch", NULL), P("Buizel", 28, 'B', 1000, 65, "Pursuit, Swift, Aqua Jet, Baton Pass", NULL),
    P("Remoraid", 19, 'C', 0, 100, "Lock-On, Psybeam, Aurora Beam, BubbleBeam", NULL), P("Chinchou", 17, 'C', 0, 100, "Thunder Wave, Flail, Water Gun, Confuse Ray", NULL)
};
static const Entry c16_i[] = {
    I("TM68 Giga Impact", 10000, 1), I("Kebia Berry", 5000, 10), I("Chople Berry", 4500, 10),
    I("Watmel Berry", 4000, 20), I("Pamtre Berry", 3500, 20), I("Spelon Berry", 3000, 20),
    I("Nomel Berry", 2500, 20), I("Rabuta Berry", 2000, 20), I("Magost Berry", 1000, 20),
    I("Cornn Berry", 0, 100)
};

/* ---------- Stormy Beach ---------- */
static const Entry c17_p[] = {
    P("Finneon", 26, 'A', 4000, 30, "Rain Dance, Gust, Water Pulse, Captivate", NULL), P("Shellos (West)", 30, 'A', 5000, 55, "Mud Bomb, Mirror Coat, Rain Dance, Body Slam", NULL),
    P("Magikarp", 30, 'B', 500, 65, "Splash, Tackle, Flail, Bounce", NULL), P("Seel", 27, 'B', 1500, 65, "Encore, Rest, Aqua Ring, Aurora Beam", NULL),
    P("Psyduck", 22, 'C', 0, 100, "Ice Punch, Disable, Confusion, Yawn", NULL), P("Shellder", 20, 'C', 0, 100, "Supersonic, Icicle Spear, Protect, Leer", NULL)
};
static const Entry c17_i[] = {
    I("PP Up", 5000, 10), I("Payapa Berry", 4500, 10), I("Coba Berry", 4000, 10),
    I("Shuca Berry", 3500, 10), I("Tanga Berry", 3000, 10), I("Charti Berry", 2500, 10),
    I("Heal Ball", 2000, 20), I("Quick Ball", 1500, 20), I("Heart Scale", 800, 40),
    I("Fresh Water", 0, 100)
};

/* ---------- Resort ---------- */
static const Entry c18_p[] = {
    P("Pachirisu", 33, 'A', 8000, 45, "Flail, Sweet Kiss, Discharge, Super Fang", NULL), P("Pikachu", 30, 'A', 8000, 45, "Double Team, Slam, Thunderbolt, Feint", NULL),
    P("Jigglypuff", 30, 'B', 4000, 55, "Rollout, DoubleSlap, Rest, Body Slam", NULL), P("Clefairy", 31, 'B', 4000, 55, "Wake-Up Slap, Cosmic Power, Lucky Chant, Metronome", NULL),
    P("Marill", 25, 'C', 0, 100, "Water Gun, Rollout, BubbleBeam, Aqua Ring", NULL), P("Hoppip", 25, 'C', 0, 100, "Sleep Powder, Bullet Seed, Leech Seed, Mega Drain", NULL)
};
static const Entry c18_i[] = {
    I("Luxury Ball", 6000, 10), I("Poke Doll", 5000, 10), I("Fluffy Tail", 3000, 20),
    I("Moomoo Milk", 2500, 20), I("Honey", 2000, 5), I("Soda Pop", 1000, 20),
    I("Max Repel", 800, 5), I("Lemonade", 500, 5), I("Green Shard", 200, 20),
    I("Fresh Water", 0, 100)
};

/* ---------- Quiet Cave ---------- */
static const Entry c19_p[] = {
    P("Spiritomb", 31, 'A', 10000, 5, "Hypnosis, Dream Eater, Ominous Wind, Sucker Punch", NULL), P("Munchlax", 33, 'A', 10000, 15, "Screech, Stockpile, Swallow, Body Slam", NULL),
    P("Chingling", 26, 'B', 500, 45, "Astonish, Confusion, Uproar, Last Resort", NULL), P("Feebas", 30, 'B', 500, 20, "Splash, Tackle, Flail", NULL),
    P("Noctowl", 30, 'C', 0, 100, "Hypnosis, Reflect, Confusion, Take Down", NULL), P("Golbat", 33, 'C', 0, 100, "Wing Attack, Confuse Ray, Air Cutter, Mean Look", NULL)
};
static const Entry c19_i[] = {
    I("TM15 Hyper Beam", 10000, 1), I("Nugget", 5500, 5), I("TM10 Hidden Power", 5000, 20),
    I("Max Elixir", 4500, 5), I("Big Pearl", 3000, 10), I("Heart Scale", 2500, 30),
    I("Dusk Ball", 2000, 20), I("Stardust", 1000, 20), I("Pearl", 500, 20),
    I("Elixir", 0, 100)
};

/* ---------- Beyond the Sea ---------- */
static const Entry c20_p[] = {
    P("Staryu", 18, 'A', 5000, 20, "Water Gun, Rapid Spin, Recover, Light Screen", "Water Stone"), P("Octillery", 19, 'A', 5000, 5, "Psybeam, Aurora Beam, BubbleBeam, Signal Beam", "Focus Band"),
    P("Horsea", 15, 'B', 2500, 55, "SmokeScreen, Leer, Water Gun, Focus Energy", NULL), P("Corsola", 16, 'B', 2500, 55, "Harden, Bubble, Recover, Refresh", NULL),
    P("Remoraid", 14, 'C', 0, 100, "Water Gun, Lock-On, Psybeam, Aurora Beam", NULL), P("Chinchou", 12, 'C', 0, 100, "Supersonic, Thunder Wave, Flail, Water Gun", NULL)
};
static const Entry c20_i[] = {
    I("Chilan Berry", 5000, 20), I("Babiri Berry", 4500, 20), I("Colbur Berry", 4000, 20),
    I("Haban Berry", 3500, 20), I("Kasib Berry", 3000, 20), I("Kelpsy Berry", 2500, 20),
    I("Pamtre Berry", 2000, 20), I("Spelon Berry", 1500, 20), I("Pomeg Berry", 1000, 20),
    I("Stardust", 0, 100)
};

/* ---------- Night Sky's Edge ---------- */
static const Entry c21_p[] = {
    P("Clefairy", 8, 'A', 5000, 55, "Pound, Encore, Sing, Moonlight", NULL), P("Jigglypuff", 10, 'A', 5000, 55, "Sing, Defense Curl, Pound", NULL),
    P("Zubat", 9, 'B', 2500, 75, "Leech Life, Supersonic, Astonish", NULL), P("Hoothoot", 6, 'B', 2500, 75, "Tackle, Growl, Foresight, Hypnosis", NULL),
    P("Geodude", 5, 'C', 0, 100, "Tackle, Defense Curl, Mud Sport", NULL), P("Onix", 5, 'C', 0, 100, "Mud Sport, Tackle, Harden, Rock Throw", NULL)
};
static const Entry c21_i[] = {
    I("TM29 Psychic", 10000, 1), I("Moon Stone", 5000, 30), I("Rare Bone", 4000, 20),
    I("Star Piece", 3500, 20), I("Green Shard", 3000, 20), I("Yellow Shard", 2500, 20),
    I("Red Shard", 2000, 20), I("Blue Shard", 1500, 20), I("Pearl", 1000, 10),
    I("Stardust", 0, 100)
};

/* ---------- Yellow Forest ---------- */
static const Entry c22_p[] = {
    P("Pikachu", 15, 'A', 10000, 2, "Fly, Thunder, Growl, Tail Whip", "Shuca Berry"), P("Pikachu", 14, 'A', 9500, 3, "Surf, Thunderbolt, Thunder Wave, Quick Attack", "Lum Berry"),
    P("Pikachu", 13, 'B', 2000, 35, "Flail, Helping Hand, Shock Wave, Thunder Wave", "Leppa Berry"), P("Pikachu", 12, 'B', 5000, 8, "Volt Tackle, Fake Out, ThunderShock, Growl", "Sitrus Berry"),
    P("Pikachu", 10, 'C', 0, 100, "ThunderShock, Growl, Tail Whip, Thunder Wave", "TinyMushroom"), P("Pikachu", 10, 'C', 0, 100, "ThunderShock, Growl, Tail Whip", "Oran Berry")
};
static const Entry c22_i[] = {
    I("Light Ball", 7000, 3), I("Thunderstone", 6000, 5), I("Miracle Seed", 5000, 10),
    I("Big Root", 4000, 10), I("Aspear Berry", 1000, 40), I("Rawst Berry", 900, 40),
    I("Pecha Berry", 800, 50), I("Chesto Berry", 700, 50), I("Cheri Berry", 600, 50),
    I("Big Mushroom", 0, 100)
};

/* ---------- Rally ---------- */
static const Entry c23_p[] = {
    P("Chatot", 15, 'A', 1000, 25, "Peck, Growl, Mirror Move, Sing", NULL), P("Sableye", 15, 'A', 1000, 25, "Foresight, Night Shade, Astonish, Fury Swipes", NULL),
    P("Pikachu", 10, 'B', 500, 55, "ThunderShock, Growl, Tail Whip, Thunder Wave", NULL), P("Croagunk", 10, 'B', 500, 55, "Astonish, Mud-Slap, Poison Sting, Taunt", NULL),
    P("Buneary", 5, 'C', 0, 100, "Splash, Pound, Defense Curl, Foresight", NULL), P("Pachirisu", 5, 'C', 0, 100, "Growl, Bide, Quick Attack", NULL)
};
static const Entry c23_i[] = {
    I("Yellow Flute", 1000, 5), I("Max Revive", 900, 10), I("Elixir", 800, 5),
    I("Pearl", 700, 20), I("Max Repel", 500, 30), I("Super Potion", 300, 70),
    I("Escape Rope", 200, 40), I("Parlyz Heal", 150, 40), I("Antidote", 100, 40),
    I("Potion", 0, 100)
};

/* ---------- Sightseeing ---------- */
static const Entry c24_p[] = {
    P("Torchic", 10, 'A', 10000, 1, "Scratch, Growl, Focus Energy, Ember", NULL), P("Eevee", 10, 'A', 7000, 10, "Tail Whip, Tackle, Helping Hand, Sand-Attack", NULL),
    P("Pelipper", 15, 'B', 3000, 35, "Water Sport, Wing Attack, Supersonic, Water Gun", NULL), P("Poliwhirl", 15, 'B', 2000, 35, "Bubble, Hypnosis, Water Gun, DoubleSlap", NULL),
    P("Meowth", 10, 'C', 0, 100, "Scratch, Growl, Bite, Fake Out", NULL), P("Pikachu", 8, 'C', 0, 100, "ThunderShock, Growl, Tail Whip, Thunder Wave", NULL)
};
static const Entry c24_i[] = {
    I("Rare Candy", 5000, 10), I("Old Gateau", 4500, 10), I("Energy Root", 3500, 15),
    I("EnergyPowder", 3000, 15), I("Moomoo Milk", 2600, 30), I("Fresh Water", 2200, 30),
    I("Soda Pop", 1800, 35), I("Lemonade", 1400, 35), I("Lava Cookie", 1000, 50),
    I("Honey", 0, 100)
};

/* ---------- Winner's Path ---------- */
static const Entry c25_p[] = {
    P("Munchlax", 5, 'A', 8000, 5, "Metronome, Tackle, Defense Curl, Selfdestruct", "Leftovers"), P("Beldum", 5, 'A', 8000, 20, "Take Down, Zen Headbutt, Iron Head, Iron Defense", "Shuca Berry"),
    P("Horsea", 5, 'B', 3000, 55, "Bubble, SmokeScreen, Muddy Water", "Dragon Scale"), P("Duskull", 5, 'B', 3000, 55, "Leer, Night Shade, Imprison", "Reaper Cloth"),
    P("Magikarp", 5, 'C', 0, 100, "Splash, Bounce", "Wacan Berry"), P("Bronzor", 5, 'C', 0, 100, "Tackle, Confusion, Trick Room", "Occa Berry")
};
static const Entry c25_i[] = {
    I("Focus Sash", 10000, 3), I("Choice Scarf", 9000, 3), I("Choice Band", 8000, 3),
    I("Choice Specs", 7000, 3), I("Power Herb", 6000, 3), I("White Herb", 5000, 3),
    I("Sitrus Berry", 2000, 20), I("Lum Berry", 1000, 20), I("Persim Berry", 500, 50),
    I("Chesto Berry", 0, 100)
};

/* ---------- Amity Meadow ---------- */
static const Entry c26_p[] = {
    P("Elekid", 5, 'A', 5000, 20, "Quick Attack, Leer, ThunderPunch", "Tamato Berry"), P("Magby", 5, 'A', 5000, 20, "Smog, Leer, Fire Punch", "Kelpsy Berry"),
    P("Smoochum", 5, 'B', 2000, 55, "Pound, Lick, Ice Punch", "Hondew Berry"), P("Happiny", 5, 'B', 2000, 55, "Pound, Charm, Copycat, Heal Bell", "Pomeg Berry"),
    P("Igglybuff", 5, 'C', 0, 100, "Sing, Charm, Defense Curl, Wish", "Grepa Berry"), P("Cleffa", 5, 'C', 0, 100, "Pound, Charm, Encore, Metronome", "Qualot Berry")
};
static const Entry c26_i[] = {
    I("Electirizer", 2550, 5), I("Magmarizer", 2500, 5), I("Sun Stone", 2050, 10),
    I("Moon Stone", 2000, 10), I("Oval Stone", 1500, 10), I("Star Piece", 1000, 50),
    I("Moomoo Milk", 700, 50), I("Lemonade", 600, 60), I("Soda Pop", 500, 70),
    I("Fresh Water", 0, 100)
};

#define DATA(n, u, a, p, i) {n, u, a, p, COUNT(p), i, COUNT(i)}

/* Course names, order, unlock info and data from altissimo1.github.io
   (saved copy), cross-checked against Bulbapedia / Pokemon Database. */
static const Course courses[] = {
    DATA("Refreshing Field", "Default (0 watts)", "Fire, Bug, Flying", c00_p, c00_i),
    DATA("Noisy Forest", "Default", "Fire, Ice, Flying", c01_p, c01_i),
    DATA("Rugged Road", "50 watts", "Water, Fighting, Ground", c02_p, c02_i),
    DATA("Beautiful Beach", "200 watts", "Grass, Electric, Dragon", c03_p, c03_i),
    DATA("Suburban Area", "500 watts", "Fighting, Normal, Psychic", c04_p, c04_i),
    DATA("Dim Cave", "1,000 watts", "Water, Dark, Rock", c05_p, c05_i),
    DATA("Blue Lake", "2,000 watts", "Grass, Electric, Dragon", c06_p, c06_i),
    DATA("Town Outskirts", "3,000 watts", "Fighting, Ghost, Normal", c07_p, c07_i),
    DATA("Hoenn Field", "5,000 watts + National Dex", "Fire, Bug, Flying", c08_p, c08_i),
    DATA("Warm Beach", "7,500 watts + National Dex", "Grass, Electric, Dragon", c09_p, c09_i),
    DATA("Volcano Path", "10,000 watts + National Dex", "Water, Fighting, Rock", c10_p, c10_i),
    DATA("Treehouse", "15,000 watts + National Dex", "Fire, Ice, Flying", c11_p, c11_i),
    DATA("Scary Cave", "20,000 watts + National Dex", "Dark, Ghost, Rock", c12_p, c12_i),
    DATA("Sinnoh Field", "25,000 watts + National Dex", "Fire, Ice, Flying", c13_p, c13_i),
    DATA("Icy Mountain Rd.", "30,000 watts + National Dex", "Fire, Ice, Ground", c14_p, c14_i),
    DATA("Big Forest", "40,000 watts + National Dex", "Fire, Ice, Flying", c15_p, c15_i),
    DATA("White Lake", "50,000 watts + National Dex", "Grass, Electric, Dragon", c16_p, c16_i),
    DATA("Stormy Beach", "65,000 watts + National Dex", "Grass, Electric, Dragon", c17_p, c17_i),
    DATA("Resort", "80,000 watts + National Dex", "Fighting, Normal, Psychic", c18_p, c18_i),
    DATA("Quiet Cave", "100,000 watts + National Dex", "Dark, Psychic, Ghost", c19_p, c19_i),
    DATA("Beyond the Sea", "Trade for a foreign Pokemon via GTS", "Grass, Electric, Dragon", c20_p, c20_i),
    DATA("Night Sky's Edge", "Event: obtain a Jirachi", "Water, Fighting, Ground", c21_p, c21_i),
    DATA("Yellow Forest", "Past Wi-Fi event", "Ground, Electric, Grass", c22_p, c22_i),
    DATA("Rally", "Past Nintendo event", "Ground, Psychic, Ice", c23_p, c23_i),
    DATA("Sightseeing", "Past Nintendo event", "Water, Electric, Fighting", c24_p, c24_i),
    DATA("Winner's Path", "Past event", "Dark, Electric, Fighting", c25_p, c25_i),
    DATA("Amity Meadow", "Past event", "Fighting, Ground, Fire", c26_p, c26_i)
};

#define NUM_COURSES ((int)(sizeof(courses) / sizeof(courses[0])))

/* ===================================================================
   App state
   =================================================================== */
enum { TAB_COURSES, TAB_ITEMS, TAB_POKEMON, TAB_WISH, TAB_PLAN, TAB_NEXT, NUM_TABS };
#define LIST_ROWS 10          /* rows of the bottom-screen list (rows 2..27) */
#define HIT_ROWS  10          /* rows of the top-screen search results */

static int tab = TAB_COURSES;
static int selected = 0;      /* selected course */
static int scroll = 0;

/* ---------- Saved data ----------
   caught[course][slot]  one flag per Pokemon slot per course (listed order)
   unlocked[course]      course is unlocked on the player's game
   advOn                 type-match bonus (Pokemon step requirements -25%)
   curRoute / seen[]     the route currently walking + which Pokemon of that
                         route were already seen during THIS visit
   File: "PWT3", course count, slots per course, caught, unlocked, then 8 bytes
   {advOn, curRoute (255 = none), seen[6]}. "PWT1"/"PWT2" files still load. */
#define MAX_POKE 6
#ifndef SAVE_ROOT
#define SAVE_ROOT "sdmc:"
#endif
#define SAVE_DIR  SAVE_ROOT "/3ds/pokewalker"
#define SAVE_PATH SAVE_DIR "/save.bin"

static unsigned char caught[NUM_COURSES][MAX_POKE];
static unsigned char unlocked[NUM_COURSES];
static unsigned char seen[MAX_POKE];
static int advOn = 0;
/* Planner inputs (saved) */
static long planWatts = 0;      /* watts stored on the HG/SS copy */
static int planStrat = 0;       /* 0..3: weaken the wild Pokemon to 1..4 HP before throwing */
static int planMode = 0;        /* steps per stroll: 0 = best per course, else strollOpts[] */
static int planSpd = 10;        /* steps per day in thousands (1..50); 0 = measured from the watts log */
static int planRow = 0;         /* selected row on the planner screen */
static int wattStepIdx = 2;     /* LEFT/RIGHT change the watts by wattSteps[wattStepIdx] */
static int planDirty = 0;
static int theme = 0;           /* 0 auto (follows the game), 1 HeartGold, 2 SoulSilver, 3 Classic */
static void themeApply(void);
static const char *themeLabel(void);
static int bigText = 0;         /* 1: larger text */
static int menuOpen = 0, menuRow = 0;
static int autoSync = 0;                              /* read the cartridge when the app starts */
#define FILT_ROWS 8
static unsigned char *svGen = NULL, *svSto = NULL;   /* cartridge save copies (NULL = none synced yet / no box data) */
static int mapOpen = 0;                              /* encounter map page */
static void drawMapTop(void), drawMapBottom(void), mapInput(u32 down, u32 rep), mapBuild(void);
static int infoOpen = 0;                              /* game save info page */
static void drawInfoTop(void), drawInfoBottom(void), infoInput(u32 down, u32 rep), infoBuild(void);
static int firstOpen = 0;   /* first launch: asks whether to import the cartridge save automatically */
static int homeOpen = 0, homeRow = 0, menuHome = 0;   /* HOME hub (START), and "menu was opened from HOME" */
static void drawHomeTop(void), drawHomeBottom(void), homeInput(u32 down, u32 rep);
static int dxOpen = 0;                                /* standalone Pokedex */
static void drawDexTop(void), drawDexBottom(void), dexInput(u32 down, u32 rep);
static int evRet = 0, evDet = 0, evDetLine = -1;
static void drawEvDetail(void);
static void showMapTag(const char *tag, const char *where, int ret);   /* ret 1: back to the event pages, 2: back to Game save info */                     /* evRet: the map was opened from an event page; evDet: the event detail screen is showing */
static int toolOpen = 0;                              /* companion tools */
static void drawToolTop(void), drawToolBottom(void), toolInput(u32 down, u32 rep), toolCloseScreen(void);
static int musOpen = 0;                               /* music explorer */
static void drawMusTop(void), drawMusBottom(void), musInput(u32 down, u32 rep), musCloseScreen(void);
static int filtOpen = 0, filtRow = 0, quitReq = 0;   /* filters page (START), exit request */
static int logOpen = 0, logSel = 0;
#define MAX_HIST 48
static long histT[MAX_HIST], histW[MAX_HIST];   /* watts log: unix time, watts */
static int nHist = 0;
static float curScrW = 400;     /* width of the screen being drawn */
/* hideCaught: 0 off, 1 hide when ALL versions are caught, 2 hide when ANY version is caught.
   (1 is what the old on/off button saved, so old saves keep working.) */
static int hideCaught = 0;
static char toastA[48], toastB[96];
static int toastT = 0;
static int musicOn = 1;        /* background music on/off (tap MUSIC on the bottom screen) */
static int curRoute = -1;
static int onlyUnlocked = 0;   /* search tabs: 1 = hide locked courses (default: show them, marked in red) */
static int cursor = 0;         /* Pokemon cursor inside a course */
static int showMoves = 0;      /* SELECT: rates view <-> moves view (courses tab) */
static int inDetail = 0;       /* 0: browsing a list, 1: inside the highlighted entry */
static const char *statusMsg = "";
static unsigned char dexOwned[0x40];   /* in-game Pokedex caught flags from the last cartridge sync */
static int dexHave = 0;                /* 1 once a cartridge has been synced */
static int strollSp = 0, strollCourse = -1, strollShiny = 0;   /* Pokemon + course on the stroll at the last cartridge sync */
static int dexMode = 0;                /* POKEMON tab: 0 off, 1 mark species missing from the game Pokedex, 2 show only those */
static int dexOf(const char *nm);
static int cryOn = 1;                                /* Menu > Pokemon cries */
static int volMus = 5, volCry = 5, volSfx = 5;       /* volumes 0-10 (music, cries, button sounds) */
static int menuScr = 0;
#define MENU_ROWS 14
#define MENU_PHONE 7         /* "Sync with phone"; the rows after it are numbered one lower in menuAct / menuVol */
static void phoneBar(float y);
static void phoneHelpTop(void);
static void volApply(int which), volLoad(void), volSave(void), menuVol(int row, int dir);
static void crySaveCfg(void), cryLoadCfg(void);
static void cryHi(int sp);                           /* a Pokemon is highlighted on screen: play its cry */
static int dexHasSpecies(const char *nm) {   /* 1 = in the game Pokedex (or unknown species) */
    int sp = dexOf(nm);
    if (!dexHave || sp < 1 || sp > 0x40 * 8) return 1;
    return (dexOwned[(sp - 1) >> 3] >> ((sp - 1) & 7)) & 1;
}
/* 1 only when a cartridge has been synced and the game Pokedex lists this species as caught */
static int dexOwns(const char *nm) {
    int sp = dexOf(nm);
    if (!dexHave || sp < 1 || sp > 0x40 * 8) return 0;
    return (dexOwned[(sp - 1) >> 3] >> ((sp - 1) & 7)) & 1;
}
static char syncMsg[80] = "", syncMsg2[80] = "";   /* result of the cartridge sync */

/* ---------- Names (every distinct item / Pokemon) + wishlist ---------- */
#define KIND_ITEM 0
#define KIND_POKE 1
#define MAX_NAMES 400
static const char *names[2][MAX_NAMES];
static int nNames[2];
static unsigned char wish[2][MAX_NAMES];    /* wishlist flags, indexed like names[][] */

static int findName(int k, const char *nm) {
    for (int i = 0; i != nNames[k]; i++)
        if (strcmp(names[k][i], nm) == 0) return i;
    return -1;
}

static int isWished(int k, const char *nm) {
    int i = findName(k, nm);
    return i >= 0 && wish[k][i];
}

static void toggleWish(int k, const char *nm) {
    int i = findName(k, nm);
    if (i >= 0) wish[k][i] = !wish[k][i];
}

static void initDefaults(void) {
    memset(wish, 0, sizeof(wish));
    hideCaught = 0;
    dexHave = 0; dexMode = 0; memset(dexOwned, 0, sizeof(dexOwned));
    strollSp = 0; strollCourse = -1; strollShiny = 0;
    planWatts = 0; planStrat = 0; planMode = 0; planSpd = 10;
    theme = 0; bigText = 0; nHist = 0;
    memset(caught, 0, sizeof(caught));
    memset(seen, 0, sizeof(seen));
    advOn = 0;
    musicOn = 1;
    curRoute = -1;
    for (int ci = 0; ci != NUM_COURSES; ci++)
        unlocked[ci] = (strncmp(courses[ci].unlock, "Default", 7) == 0) ? 1 : 0;
}

static void phStampWalker(void);
static void saveGame(void) {
    phStampWalker();
    mkdir(SAVE_ROOT "/3ds", 0777);
    mkdir(SAVE_DIR, 0777);
    FILE *f = fopen(SAVE_PATH, "wb");
    if (!f) { statusMsg = "FAILED: no SD"; return; }
    unsigned char hdr[6] = {'P', 'W', 'T', '9',
                            (unsigned char)NUM_COURSES, (unsigned char)MAX_POKE};
    unsigned char set[10];
    set[0] = (unsigned char)advOn;
    set[1] = (curRoute < 0) ? 255 : (unsigned char)curRoute;
    memcpy(set + 2, seen, MAX_POKE);
    set[8] = (unsigned char)musicOn;
    set[9] = (unsigned char)hideCaught;
    int ok = fwrite(hdr, 1, 6, f) == 6 &&
             fwrite(caught, 1, sizeof(caught), f) == sizeof(caught) &&
             fwrite(unlocked, 1, sizeof(unlocked), f) == sizeof(unlocked) &&
             fwrite(set, 1, 10, f) == 10;
    unsigned char plan[7] = { (unsigned char)(planWatts & 255), (unsigned char)((planWatts >> 8) & 255),
                              (unsigned char)((planWatts >> 16) & 255), (unsigned char)((planWatts >> 24) & 255),
                              (unsigned char)planStrat, (unsigned char)planMode, (unsigned char)planSpd };
    ok = ok && fwrite(plan, 1, 7, f) == 7;
    /* wishlist: count (2 bytes), then {kind, name length, name} per entry */
    int count = 0;
    for (int k = 0; k != 2; k++)
        for (int i = 0; i != nNames[k]; i++) count += wish[k][i] ? 1 : 0;
    unsigned char cnt[2] = { (unsigned char)(count & 255), (unsigned char)(count >> 8) };
    ok = ok && fwrite(cnt, 1, 2, f) == 2;
    for (int k = 0; ok && k != 2; k++)
        for (int i = 0; ok && i != nNames[k]; i++) {
            if (!wish[k][i]) continue;
            unsigned char kl[2] = { (unsigned char)k, (unsigned char)strlen(names[k][i]) };
            ok = fwrite(kl, 1, 2, f) == 2 && fwrite(names[k][i], 1, kl[1], f) == kl[1];
        }
    /* v7: theme, text size, watts log (count, then 4-byte time + 4-byte watts each) */
    unsigned char ext[3] = { (unsigned char)theme, (unsigned char)bigText, (unsigned char)nHist };
    ok = ok && fwrite(ext, 1, 3, f) == 3;
    for (int h = 0; ok && h != nHist; h++) {
        unsigned char rec[8];
        for (int b = 0; b != 4; b++) { rec[b] = (unsigned char)((histT[h] >> (8 * b)) & 255);
                                       rec[4 + b] = (unsigned char)((histW[h] >> (8 * b)) & 255); }
        ok = fwrite(rec, 1, 8, f) == 8;
    }
    /* v9: in-game Pokedex from the cartridge sync */
    { unsigned char dh[2] = { (unsigned char)dexHave, (unsigned char)dexMode };
      ok = ok && fwrite(dh, 1, 2, f) == 2 && fwrite(dexOwned, 1, sizeof(dexOwned), f) == sizeof(dexOwned);
      unsigned char sb[4] = { (unsigned char)(strollSp & 255), (unsigned char)(strollSp >> 8), (unsigned char)(strollCourse + 1), (unsigned char)strollShiny };
      ok = ok && fwrite(sb, 1, 4, f) == 4; }
    fclose(f);
    statusMsg = ok ? "Saved" : "FAILED";
}

static void loadGame(void) {
    initDefaults();
    FILE *f = fopen(SAVE_PATH, "rb");
    if (!f) { statusMsg = "No save yet"; return; }
    unsigned char hdr[6], set[10] = { 0 };
    int ok = fread(hdr, 1, 6, f) == 6 &&
             hdr[0] == 'P' && hdr[1] == 'W' && hdr[2] == 'T' &&
             hdr[4] == (unsigned char)NUM_COURSES && hdr[5] == (unsigned char)MAX_POKE &&
             (hdr[3] >= '1' && hdr[3] <= '9') &&
             fread(caught, 1, sizeof(caught), f) == sizeof(caught);
    if (ok && hdr[3] >= '2')
        ok = fread(unlocked, 1, sizeof(unlocked), f) == sizeof(unlocked);
    if (ok && hdr[3] >= '3') {
        int need = (hdr[3] == '3') ? 8 : (hdr[3] == '4') ? 9 : 10;
        ok = (int)fread(set, 1, (size_t)need, f) == need;
        if (ok) {
            advOn = set[0] ? 1 : 0;
            curRoute = (set[1] < NUM_COURSES) ? set[1] : -1;
            memcpy(seen, set + 2, MAX_POKE);
            for (int i = 0; i != MAX_POKE; i++) seen[i] = seen[i] ? 1 : 0;
            if (need >= 9)  musicOn = set[8] ? 1 : 0;
            if (need >= 10) hideCaught = set[9] <= 2 ? set[9] : 0;
        }
    }
    if (ok && hdr[3] >= '6') {
        unsigned char plan[7];
        ok = fread(plan, 1, 7, f) == 7;
        if (ok) {
            planWatts = (long)plan[0] | ((long)plan[1] << 8) | ((long)plan[2] << 16) | ((long)plan[3] << 24);
            if (planWatts < 0 || planWatts > 9999999) planWatts = 0;
            planStrat = plan[4] < 4 ? plan[4] : 0;
            planMode  = plan[5] < 7 ? plan[5] : 0;
            if (hdr[3] >= '8') planSpd = plan[6] <= 50 ? plan[6] : 10;
            else {                                   /* older saves stored an option index */
                static const unsigned char old[8] = { 2, 5, 8, 10, 15, 20, 30, 0 };
                planSpd = plan[6] < 8 ? old[plan[6]] : 10;
            }
        }
    }
    if (ok && hdr[3] >= '5') {
        unsigned char cnt[2];
        ok = fread(cnt, 1, 2, f) == 2;
        int count = ok ? cnt[0] + (cnt[1] << 8) : 0;
        for (int n = 0; ok && n != count; n++) {
            unsigned char kl[2];
            char nm[256];
            ok = fread(kl, 1, 2, f) == 2 && kl[0] < 2 &&
                 fread(nm, 1, kl[1], f) == kl[1];
            if (!ok) break;
            nm[kl[1]] = 0;
            int i = findName(kl[0], nm);
            if (i >= 0) wish[kl[0]][i] = 1;
        }
    }
    if (ok && hdr[3] >= '7') {
        unsigned char ext[3];
        ok = fread(ext, 1, 3, f) == 3 && ext[2] <= MAX_HIST;
        if (ok) {
            theme = ext[0] < 4 ? ext[0] : 0;
            bigText = ext[1] == 1 ? 1 : ext[1] == 2 ? 2 : 0;
            nHist = 0;
            for (int h = 0; h != ext[2]; h++) {
                unsigned char rec[8];
                if (fread(rec, 1, 8, f) != 8) { ok = 0; break; }
                long t = 0, w = 0;
                for (int b = 0; b != 4; b++) { t |= (long)rec[b] << (8 * b); w |= (long)rec[4 + b] << (8 * b); }
                histT[nHist] = t; histW[nHist] = w; nHist++;
            }
        }
    }
    if (ok && hdr[3] >= '9') {
        unsigned char dh[2];
        ok = fread(dh, 1, 2, f) == 2 && fread(dexOwned, 1, sizeof(dexOwned), f) == sizeof(dexOwned);
        if (ok) { dexHave = dh[0] ? 1 : 0; dexMode = dh[1] <= 2 ? dh[1] : 0; if (!dexHave) dexMode = 0; }
        unsigned char sb[3], sh = 0;
        if (ok && fread(sb, 1, 3, f) == 3) {     /* absent in files saved by v1.2.x */
            if (fread(&sh, 1, 1, f) != 1) sh = 0;
            strollShiny = sh ? 1 : 0;
            strollSp = sb[0] | (sb[1] << 8);
            strollCourse = (int)sb[2] - 1;
            if (strollSp < 0 || strollSp > 493 || strollCourse < -1 || strollCourse >= NUM_COURSES) { strollSp = 0; strollCourse = -1; strollShiny = 0; }
        }
    }
    fclose(f);
    if (ok) statusMsg = "Loaded save";
    else { initDefaults(); statusMsg = "bad file ignored"; }
}

/* Copies the current save to sdmc:/3ds/pokewalker/backup/save-DATE-TIME.bin */
static void backupSave(void) {
    saveGame();
    FILE *in = fopen(SAVE_PATH, "rb");
    if (!in) { statusMsg = "Backup FAILED (no save)"; return; }
    static unsigned char buf[8192];
    size_t n = fread(buf, 1, sizeof(buf), in);
    fclose(in);
    mkdir(SAVE_DIR "/backup", 0777);
    char path[160];
    time_t now = time(NULL);
    struct tm *tmv = localtime(&now);
    if (tmv) {
        char stamp[32];
        strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", tmv);
        snprintf(path, sizeof(path), SAVE_DIR "/backup/save-%s.bin", stamp);
    } else {
        snprintf(path, sizeof(path), SAVE_DIR "/backup/save-%ld.bin", (long)now);
    }
    FILE *out = fopen(path, "wb");
    int ok = out && n > 0 && fwrite(buf, 1, n, out) == n;
    if (out) fclose(out);
    statusMsg = ok ? "Backup saved" : "Backup FAILED";
}

static int countCaught(int ci) {
    int n = 0;
    for (int i = 0; i != courses[ci].nPokemon && i != MAX_POKE; i++) n += caught[ci][i] ? 1 : 0;
    return n;
}

static int countAllCaught(void) {
    int n = 0;
    for (int ci = 0; ci != NUM_COURSES; ci++) n += countCaught(ci);
    return n;
}

static int countAllPokemon(void) {
    int n = 0;
    for (int ci = 0; ci != NUM_COURSES; ci++) n += courses[ci].nPokemon;
    return n;
}

/* ---------- Current visit tracking ----------
   Each stroll the game picks one Pokemon from each group (A, B, C), so a visit
   can show at most 3 Pokemon. Marking one clears the other of its group. */
static void startVisit(int ci) {
    curRoute = ci;
    memset(seen, 0, sizeof(seen));
}

static void endVisit(void) {
    curRoute = -1;
    memset(seen, 0, sizeof(seen));
}

static void toggleSeen(int ci, int slot) {
    const Course *c = &courses[ci];
    if (slot < 0 || slot >= c->nPokemon || slot >= MAX_POKE) return;
    if (curRoute != ci) startVisit(ci);
    if (seen[slot]) { seen[slot] = 0; return; }
    for (int i = 0; i != c->nPokemon && i != MAX_POKE; i++)
        if (c->pokemon[i].group == c->pokemon[slot].group) seen[i] = 0;
    seen[slot] = 1;
}

static int visitCount(void) {
    int n = 0;
    for (int i = 0; i != MAX_POKE; i++) n += seen[i] ? 1 : 0;
    return n;
}

/* Pokemon step requirement after the optional type-match bonus (-25%). */
static int effSteps(const Entry *e) { return advOn ? e->steps * 3 / 4 : e->steps; }

/* ---------- Step thresholds (course screen) ---------- */
static int thresholds[32];
static int nThr = 0;
static int thrIdx = 0;

static void addThreshold(int v) {
    int i = 0;
    while (i != nThr && thresholds[i] < v) i++;
    if (i != nThr && thresholds[i] == v) return;
    for (int k = nThr; k != i; k--) thresholds[k] = thresholds[k - 1];
    thresholds[i] = v;
    nThr++;
}

static void buildThresholds(const Course *c) {
    nThr = 0;
    addThreshold(0);
    for (int i = 0; i != c->nPokemon; i++) addThreshold(effSteps(&c->pokemon[i]));
    for (int i = 0; i != c->nItems; i++)   addThreshold(c->items[i].steps);
    thrIdx = 0;
}

/* ---------- Encounter-rate math ----------
   Pokemon: the game picks one Pokemon from each group (A, B, C) per stroll.
   One random number 0-99 is rolled: Group A wins if unlocked and roll < its
   weight; otherwise Group B if unlocked and roll < its weight; otherwise C.
   Because the pick of A and B changes the result, we return a min/max range
   over every possible A/B companion. */
static void pokemonRate(const Course *c, const Entry *p, int S, int *lo, int *hi) {
    int first = 1;
    *lo = 0; *hi = 0;
    if (effSteps(p) > S) return;

    for (int i = 0; i != c->nPokemon; i++) {
        const Entry *a = &c->pokemon[i];
        if (p->group == 'A') { if (a != p) continue; }
        else if (a->group != 'A') continue;

        for (int j = 0; j != c->nPokemon; j++) {
            const Entry *b = &c->pokemon[j];
            if (p->group == 'B') { if (b != p) continue; }
            else if (b->group != 'B') continue;

            int wa = (effSteps(a) <= S) ? a->weight : 0;
            int wb = (effSteps(b) <= S) ? b->weight : 0;
            int r;
            if (p->group == 'A')      r = wa;
            else if (p->group == 'B') r = (wb > wa) ? (wb - wa) : 0;
            else                      r = 100 - ((wa > wb) ? wa : wb);

            if (first) { *lo = r; *hi = r; first = 0; }
            else {
                if (r < *lo) *lo = r;
                if (r > *hi) *hi = r;
            }
        }
    }
}

/* Items: each unlocked item (listed highest steps first) gets its own fresh
   roll against its weight, so each item's rate is its weight times the chance
   that every unlocked item above it failed. Returns tenths of a percent, or
   -1 if the item is not unlocked yet. (The type bonus does not affect items.) */
static int itemRateTenths(const Course *c, int idx, int S) {
    const Entry *it = &c->items[idx];
    if (it->steps > S) return -1;
    long long remaining = 100000000LL;   /* 100% */
    for (int j = 0; j != idx; j++) {
        if (c->items[j].steps <= S)
            remaining -= remaining * c->items[j].weight / 100;
    }
    long long p = remaining * it->weight / 100;
    return (int)((p + 50000) / 100000);
}

/* ===================================================================
   Search index: every distinct item / Pokemon name, sorted
   =================================================================== */
static int vis[2][MAX_NAMES];   /* indexes into names[] currently shown */
static int nVis[2];
static int sel2[2], scr2[2];    /* selection / scroll position per search tab */

static int lowerc(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }

static int cmpNoCase(const char *a, const char *b) {
    while (*a && *b && lowerc((unsigned char)*a) == lowerc((unsigned char)*b)) { a++; b++; }
    return lowerc((unsigned char)*a) - lowerc((unsigned char)*b);
}

static int cmpNames(const void *a, const void *b) {
    return cmpNoCase(*(const char *const *)a, *(const char *const *)b);
}

static void addName(int k, const char *n) {
    for (int i = 0; i != nNames[k]; i++)
        if (strcmp(names[k][i], n) == 0) return;
    if (nNames[k] != MAX_NAMES) names[k][nNames[k]++] = n;
}

static void buildNames(void) {
    for (int ci = 0; ci != NUM_COURSES; ci++) {
        const Course *c = &courses[ci];
        for (int i = 0; i != c->nItems; i++)   addName(KIND_ITEM, c->items[i].name);
        for (int i = 0; i != c->nPokemon; i++) addName(KIND_POKE, c->pokemon[i].name);
    }
    for (int k = 0; k != 2; k++)
        qsort(names[k], nNames[k], sizeof(names[k][0]), cmpNames);
}

/* Number of UNLOCKED courses that carry this item / Pokemon (ignores the filter). */
static int nameUnlockedCount(int k, const char *nm) {
    int n = 0;
    for (int ci = 0; ci != NUM_COURSES; ci++) {
        if (!unlocked[ci]) continue;
        const Course *c = &courses[ci];
        int found = 0;
        if (k == KIND_ITEM) {
            for (int i = 0; i != c->nItems; i++) if (strcmp(c->items[i].name, nm) == 0) found = 1;
        } else {
            for (int i = 0; i != c->nPokemon; i++) if (strcmp(c->pokemon[i].name, nm) == 0) found = 1;
        }
        n += found;
    }
    return n;
}

static int courseShown(int ci) { return !onlyUnlocked || unlocked[ci]; }

/* Number of (shown) courses that carry this item / Pokemon. */
static int nameCourseCount(int k, const char *nm) {
    int n = 0;
    for (int ci = 0; ci != NUM_COURSES; ci++) {
        if (!courseShown(ci)) continue;
        const Course *c = &courses[ci];
        int found = 0;
        if (k == KIND_ITEM) {
            for (int i = 0; i != c->nItems; i++) if (strcmp(c->items[i].name, nm) == 0) found = 1;
        } else {
            for (int i = 0; i != c->nPokemon; i++) if (strcmp(c->pokemon[i].name, nm) == 0) found = 1;
        }
        n += found;
    }
    return n;
}

/* caught / total entries for a Pokemon name across the shown courses */
static void speciesCaught(const char *nm, int *got, int *tot) {
    *got = 0; *tot = 0;
    for (int ci = 0; ci != NUM_COURSES; ci++) {
        if (!courseShown(ci)) continue;
        const Course *c = &courses[ci];
        for (int i = 0; i != c->nPokemon && i != MAX_POKE; i++) {
            if (strcmp(c->pokemon[i].name, nm) != 0) continue;
            (*tot)++;
            if (caught[ci][i]) (*got)++;
        }
    }
}

/* sort order of the ITEMS / POKEMON lists: 0 A-Z, 1 easiest first, 2 hardest first */
static int sortMode = 0;
static void applySort(int k);

static void rebuildVis(void) {
    for (int k = 0; k != 2; k++) {
        const char *keep = nVis[k] ? names[k][vis[k][sel2[k]]] : NULL;
        nVis[k] = 0;
        for (int i = 0; i != nNames[k]; i++)
            if (nameCourseCount(k, names[k][i])) {
                int hide = 0;
                if (hideCaught && k == KIND_POKE) {
                    int got, tot;
                    speciesCaught(names[k][i], &got, &tot);
                    hide = (hideCaught == 2) ? (got > 0) : (tot > 0 && got == tot);
                }
                if (dexMode == 2 && dexHave && k == KIND_POKE && dexHasSpecies(names[k][i])) hide = 1;
                if (!hide) vis[k][nVis[k]++] = i;
            }
        applySort(k);
        sel2[k] = 0;
        if (keep) {
            for (int j = 0; j != nVis[k]; j++)
                if (strcmp(names[k][vis[k][j]], keep) == 0) { sel2[k] = j; break; }
        }
        if (sel2[k] >= nVis[k]) sel2[k] = nVis[k] ? nVis[k] - 1 : 0;
    }
}

/* ---------- Step-count choices for the search tabs ---------- */
static int capList[128];
static int nCap = 0;
static int capIdx = 0;

static void addCap(int v) {
    int i = 0;
    while (i != nCap && capList[i] < v) i++;
    if (i != nCap && capList[i] == v) return;
    if (nCap == 128) return;
    for (int k = nCap; k != i; k--) capList[k] = capList[k - 1];
    capList[i] = v;
    nCap++;
}

static void buildCaps(void) {
    nCap = 0;
    addCap(0);
    for (int ci = 0; ci != NUM_COURSES; ci++) {
        const Course *c = &courses[ci];
        for (int i = 0; i != c->nPokemon; i++) addCap(effSteps(&c->pokemon[i]));
        for (int i = 0; i != c->nItems; i++)   addCap(c->items[i].steps);
    }
    capIdx = nCap - 1;      /* default: enough steps for everything */
}

/* ---------- Where can this item / Pokemon be found? ---------- */
typedef struct {
    int ci, idx;      /* course index, entry index in that course */
    int steps;
    int lo, hi;       /* odds in tenths of a percent (range for Pokemon) */
    int ok;           /* 1 if the step count is enough for it */
} Hit;

#define MAX_HITS 64
static Hit hits[MAX_HITS];
static int nHits = 0;
static int hitCur = 0;
static int hitScroll = 0;

static int cmpHit(const void *pa, const void *pb) {
    const Hit *a = (const Hit *)pa, *b = (const Hit *)pb;
    if (a->ok != b->ok)       return b->ok - a->ok;
    if (a->hi != b->hi)       return b->hi - a->hi;
    if (a->lo != b->lo)       return b->lo - a->lo;
    if (a->steps != b->steps) return a->steps - b->steps;
    if (a->ci != b->ci)       return a->ci - b->ci;
    return a->idx - b->idx;
}

/* Collects every course entry for one item / Pokemon, best odds first. */
static int collectHits(Hit *out, int k, const char *nm, int S) {
    int n = 0;
    for (int ci = 0; ci != NUM_COURSES; ci++) {
        if (!courseShown(ci)) continue;
        const Course *c = &courses[ci];
        if (k == KIND_ITEM) {
            for (int i = 0; i != c->nItems && n != MAX_HITS; i++) {
                if (strcmp(c->items[i].name, nm) != 0) continue;
                int t = itemRateTenths(c, i, S);
                Hit h = { ci, i, c->items[i].steps, t < 0 ? 0 : t, t < 0 ? 0 : t, t >= 0 };
                out[n++] = h;
            }
        } else {
            for (int i = 0; i != c->nPokemon && n != MAX_HITS; i++) {
                const Entry *e = &c->pokemon[i];
                if (strcmp(e->name, nm) != 0) continue;
                if (hideCaught && i < MAX_POKE && caught[ci][i]) continue;
                int lo, hi;
                pokemonRate(c, e, S, &lo, &hi);
                Hit h = { ci, i, effSteps(e), lo * 10, hi * 10, effSteps(e) <= S };
                out[n++] = h;
            }
        }
    }
    qsort(out, (size_t)n, sizeof(Hit), cmpHit);
    return n;
}

/* ---------- Wishlist (tab 4) ---------- */
#define MAX_WISH 160
static int wishK[MAX_WISH], wishIdx[MAX_WISH];
static int wishN = 0, selW = 0, scrW = 0;

static void rebuildWish(void) {
    int keepK = -1, keepI = -1;
    if (wishN) { keepK = wishK[selW]; keepI = wishIdx[selW]; }
    wishN = 0;
    for (int k = KIND_POKE; k >= KIND_ITEM; k--)
        for (int i = 0; i != nNames[k] && wishN != MAX_WISH; i++)
            if (wish[k][i]) { wishK[wishN] = k; wishIdx[wishN] = i; wishN++; }
    selW = 0;
    for (int j = 0; j != wishN; j++)
        if (wishK[j] == keepK && wishIdx[j] == keepI) selW = j;
    if (selW >= wishN) selW = wishN ? wishN - 1 : 0;
}

/* The item / Pokemon the top screen is describing, if any. */
static int currentTarget(int *k, const char **nm) {
    if (tab == TAB_WISH) {
        if (!wishN) return 0;
        *k = wishK[selW];
        *nm = names[*k][wishIdx[selW]];
        return 1;
    }
    if (tab == TAB_ITEMS || tab == TAB_POKEMON) {
        int kk = tab - 1;
        if (!nVis[kk]) return 0;
        *k = kk;
        *nm = names[kk][vis[kk][sel2[kk]]];
        return 1;
    }
    return 0;
}

static void buildHits(void) {
    int k;
    const char *nm;
    nHits = 0;
    if (!currentTarget(&k, &nm)) return;
    nHits = collectHits(hits, k, nm, capList[capIdx]);
    if (hitCur >= nHits) hitCur = nHits ? nHits - 1 : 0;
    if (hitCur < 0) hitCur = 0;
}

/* D-pad auto-repeat so long lists are quick to scroll. Returns the
   direction keys that should act this frame. */
static u32 repeatKeys(u32 down, u32 held) {
    static int cnt = 0;
    static u32 last = 0;
    const u32 mask = KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT;
    u32 h = held & mask;
    if (h != last) { last = h; cnt = 0; return down & mask; }
    if (!h) { cnt = 0; return 0; }
    cnt++;
    if (cnt >= 18 && ((cnt - 18) % 4) == 0) return h;
    return 0;
}

static int idxFor(const int *a, int n, int v) {
    int r = 0;
    for (int i = 0; i != n; i++) if (a[i] <= v) r = i;
    return r;
}

/* X: switch the type-match bonus on/off, keeping the chosen step count. */
static void toggleBonus(void) {
    int s1 = nThr ? thresholds[thrIdx] : 0;
    int s2 = nCap ? capList[capIdx] : 0;
    advOn = !advOn;
    buildThresholds(&courses[selected]);
    thrIdx = idxFor(thresholds, nThr, s1);
    buildCaps();
    capIdx = idxFor(capList, nCap, s2);
}

/* ===================================================================
   Graphics (citro2d)
   Top screen: 400x240   Bottom screen: 320x240
   =================================================================== */
#define Z_BG    0.10f
#define Z_PANEL 0.20f
#define Z_ROW   0.30f
#define Z_MARK  0.45f
#define Z_FG    0.50f
#define Z_TOP   0.60f

#define LIST_Y    40       /* first row of the bottom-screen list */
#define LIST_H    16       /* row height */
#define ROW_Y0    85       /* first Pokemon row on the top screen */
#define ROW_H     25
#define HIT_Y0    110      /* first result row of the search screen */
#define HIT_H     13

static C3D_RenderTarget *topT, *botT;
static C2D_TextBuf tbuf;
static C2D_SpriteSheet wpSheet;
static C2D_Image wpImg;
static int wpOk = 0;        /* wpSheet: the 24 box wallpapers, 168x160 each, 6 per row */
static C2D_SpriteSheet pokeSheet, itemSheet, strollSheet, iaSheet, tmSheet;
static C2D_SpriteSheet dgSheet;
static C2D_Image tmImg, dgImg;
static int dgOk = 0, dgBand = 0;   /* dgBand: which time of day is loaded (1 morning .. 4 night) */
           /* dgSheet: entrance pictures of 23 caves / towers / forests (192x144 cells, 5 per row) */
static int tmOk = 0;            /* tmSheet: the in-game Town Map (376x160 in a 512x256 texture) */
static C2D_Image strollBase, iaBase;
static int strollOk = 0, iaOk = 0;        /* iaSheet: an icon for every item id (32 px cells, cell = item id) */
static C2D_Image pokeBase, itemBase;
static int sheetsOk = 0;

static u32 cBg, cBg2, cPanel, cRow, cSel, cCursor, cRed, cRed2, cText, cDim,
           cGA, cGB, cGC, cGreen, cCyan, cGold, cDark, cLock, cOn, cInk, cHere;

#define RGB(r, g, b) C2D_Color32((r), (g), (b), 0xff)
static void initColors(void) {
    cOn  = RGB(0xf8, 0xf8, 0xf8);      /* text on red / green fills */
    cInk = RGB(0x14, 0x16, 0x1f);
    if (0) {
        cBg     = RGB(0xe9, 0xec, 0xf3);
        cBg2    = RGB(0xdf, 0xe3, 0xed);
        cPanel  = RGB(0xd2, 0xd7, 0xe4);
        cRow    = RGB(0xc4, 0xcb, 0xdc);
        cSel    = RGB(0x9f, 0xd8, 0xb8);
        cCursor = RGB(0xa9, 0xbb, 0xe8);
        cText   = RGB(0x1b, 0x1e, 0x2a);
        cDim    = RGB(0x58, 0x60, 0x78);
        cGA     = RGB(0xc0, 0x2f, 0x2f);
        cGB     = RGB(0xa8, 0x6f, 0x00);
        cGC     = RGB(0x1d, 0x86, 0x50);
        cGreen  = RGB(0x2a, 0x9d, 0x63);
        cCyan   = RGB(0x0b, 0x6a, 0xa3);
        cGold   = RGB(0x8a, 0x5f, 0x00);
        cDark   = RGB(0xb4, 0xbb, 0xcf);
        cLock   = RGB(0xb0, 0x3c, 0x3c);
        cHere   = RGB(0xf0, 0xd9, 0x8c);     /* the course you are visiting now */
    } else {
        cBg     = RGB(0x1b, 0x1e, 0x2a);
        cBg2    = RGB(0x22, 0x26, 0x36);
        cPanel  = RGB(0x25, 0x29, 0x3a);
        cRow    = RGB(0x2d, 0x32, 0x46);
        cSel    = RGB(0x3b, 0x6e, 0x5a);
        cCursor = RGB(0x4a, 0x5c, 0x96);
        cText   = RGB(0xf2, 0xf2, 0xf2);
        cDim    = RGB(0x80, 0x87, 0x9c);
        cGA     = RGB(0xff, 0x6b, 0x6b);
        cGB     = RGB(0xff, 0xd1, 0x66);
        cGC     = RGB(0x6b, 0xd4, 0x9a);
        cGreen  = RGB(0x3c, 0xb3, 0x71);
        cCyan   = RGB(0x5a, 0xc8, 0xfa);
        cGold   = RGB(0xff, 0xd7, 0x5e);
        cDark   = RGB(0x14, 0x16, 0x1f);
        cLock   = RGB(0xc2, 0x6a, 0x6a);   /* locked course / nothing unlocked has it */
        cHere   = RGB(0x6b, 0x55, 0x1f);   /* the course you are visiting now */
    }
    cRed  = RGB(0xd8, 0x2f, 0x3f);
    cRed2 = RGB(0x8e, 0x1c, 0x2b);
    themeApply();
}

static u32 groupCol(char g) { return g == 'A' ? cGA : (g == 'B' ? cGB : cGC); }

/* ---------- text ---------- */
/* align: 0 left, 1 right (x is the right edge), 2 centered.
   maxw > 0 shrinks the text so it never gets wider than maxw. */
static float txZ = Z_FG;                            /* depth of the text being drawn (raised for text on top of a Z_TOP panel) */
static void tx(int align, float x, float y, float s, float maxw, u32 col, const char *fmt, ...) {
    char b[200];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    C2D_Text t;
    C2D_TextParse(&t, tbuf, b);
    C2D_TextOptimize(&t);
    float w, h;
    if (col == cText && y < 21) col = cOn;          /* header bars are red in both themes */
    s *= bigText == 1 ? 1.28f : bigText == 2 ? 1.20f : 1.12f;                   /* everything is a little larger than the base sizes */
    C2D_TextGetDimensions(&t, s, s, &w, &h);
    float lim = maxw;
    {                                                 /* larger text must still fit its screen */
        float room = (align == 1) ? x : (align == 2) ? 2 * (x < curScrW - x ? x : curScrW - x) : curScrW - x;
        room -= 3;
        if (room < 8) room = 8;
        if (lim <= 0 || room < lim) lim = room;
    }
    if (lim > 0 && w > lim) { s = s * lim / w; h = h * lim / w; w = lim; }
    if (align == 1) x -= w;
    else if (align == 2) x -= w / 2;
    if (y > 150.0f && y + h > 239.0f) { y = 239.0f - h; }
    C2D_DrawText(&t, C2D_WithColor, x, y, txZ, s, s, col);
}
#define T(x, y, s, col, ...)        tx(0, (x), (y), (s), 0, (col), __VA_ARGS__)
#define TR(x, y, s, col, ...)       tx(1, (x), (y), (s), 0, (col), __VA_ARGS__)
#define TC(x, y, s, col, ...)       tx(2, (x), (y), (s), 0, (col), __VA_ARGS__)
#define TF(x, y, s, mw, col, ...)   tx(0, (x), (y), (s), (mw), (col), __VA_ARGS__)
#define TRF(x, y, s, mw, col, ...)  tx(1, (x), (y), (s), (mw), (col), __VA_ARGS__)

/* ---------- sprites ---------- */
static int findCell(const SpriteRef *t, int n, const char *name) {
    for (int i = 0; i != n; i++)
        if (strcmp(t[i].name, name) == 0) return t[i].cell;
    return -1;
}

static void drawCell(C2D_Image base, int cell, int cols, int csz,
                     float x, float y, float scale, float alpha) {
    if (cell < 0) return;
    float W = (float)base.tex->width, H = (float)base.tex->height;
    int cx = (cell % cols) * csz, cy = (cell / cols) * csz;
    Tex3DS_SubTexture sub;
    sub.width  = (u16)csz;
    sub.height = (u16)csz;
    sub.left   = cx / W;
    sub.right  = (cx + csz) / W;
    sub.top    = 1.0f - cy / H;
    sub.bottom = 1.0f - (cy + csz) / H;
    C2D_Image img = { base.tex, &sub };
    C2D_ImageTint tint;
    C2D_AlphaImageTint(&tint, alpha);
    C2D_DrawImageAt(img, x, y, Z_FG, &tint, scale, scale);
}

/* High-resolution Pokemon pictures (80x80 cells, 12 per row, 144 per sheet): sheets 0-3 normal, 4-7 shiny.
   They are loaded the first time they are needed, so the memory is only used when a big picture is shown. */
static C2D_SpriteSheet hrSheet[8];
static C2D_Image hrImg[8];
static unsigned char hrSt[8];
static int hrGet(int i) {
    if (hrSt[i] == 1) return 1;
    if (hrSt[i] == 2) return 0;
    hrSt[i] = 2;
    const void *d = NULL; size_t n = 0;
    switch (i) {
    case 0: d = sprites0_t3x; n = sprites0_t3x_size; break;
    case 1: d = sprites1_t3x; n = sprites1_t3x_size; break;
    case 2: d = sprites2_t3x; n = sprites2_t3x_size; break;
    case 3: d = sprites3_t3x; n = sprites3_t3x_size; break;
    case 4: d = sprites4_t3x; n = sprites4_t3x_size; break;
    case 5: d = sprites5_t3x; n = sprites5_t3x_size; break;
    case 6: d = sprites6_t3x; n = sprites6_t3x_size; break;
    default: d = sprites7_t3x; n = sprites7_t3x_size; break;
    }
    hrSheet[i] = C2D_SpriteSheetLoadFromMem(d, n);
    if (!hrSheet[i]) return 0;
    hrImg[i] = C2D_SpriteSheetGetImage(hrSheet[i], 0);
    if (!hrImg[i].tex) { C2D_SpriteSheetFree(hrSheet[i]); hrSheet[i] = NULL; return 0; }
    C3D_TexSetFilter(hrImg[i].tex, GPU_LINEAR, GPU_LINEAR);
    hrSt[i] = 1;
    return 1;
}
static int drawHiRes(int sp, int shiny, float x, float y, float size, float alpha) {
    if (sp < 1 || sp > 493) return 0;
    int idx = sp - 1, sheet = (shiny ? 4 : 0) + idx / 144;
    if (!hrGet(sheet)) return 0;
    drawCell(hrImg[sheet], idx % 144, 12, 80, x, y, size / 80.0f, alpha);
    return 1;
}
static int hrSpeciesFromName(const char *name);
static void drawPoke(const char *name, float x, float y, float size, float alpha) {
    if (size >= 40) {
        int sp = hrSpeciesFromName(name);
        if (sp && drawHiRes(sp, 0, x, y, size, alpha)) return;
    }
    if (!sheetsOk) return;
    drawCell(pokeBase, findCell(pokeSprites, (int)(sizeof(pokeSprites) / sizeof(pokeSprites[0])), name),
             POKE_COLS, POKE_CELL, x, y, size / POKE_CELL, alpha);
}

static void drawItem(const char *name, float x, float y, float size, float alpha) {
    if (!sheetsOk) return;
    drawCell(itemBase, findCell(itemSprites, (int)(sizeof(itemSprites) / sizeof(itemSprites[0])), name),
             ITEM_COLS, ITEM_CELL, x, y, size / ITEM_CELL, alpha);
}

static void chip(float x, float y, char g) {
    C2D_DrawRectSolid(x, y, Z_MARK, 12, 12, groupCol(g));
    char s[2] = { g, 0 };
    tx(2, x + 6, y - 1, 0.4f, 0, cInk, "%s", s);
}

static void pill(float x, float y, float w, u32 col, const char *label) {
    C2D_DrawRectSolid(x, y, Z_MARK, w, 15, col);
    tx(2, x + w / 2, y, 0.4f, 0, cText, "%s", label);
}

/* ---------- shared bits ---------- */
static void visitText(int ci, float x, float y) {
    const Course *c = &courses[ci];
    if (curRoute == ci) {
        int n = visitCount();
        if (n >= 3) {
            T(x, y, 0.42f, cGC, "Visit: 3/3 seen - all found this visit");
        } else {
            char need[8] = "";
            int k = 0;
            for (const char *g = "ABC"; *g; g++) {
                int has = 0, exists = 0;
                for (int i = 0; i != c->nPokemon && i != MAX_POKE; i++)
                    if (c->pokemon[i].group == *g) { exists = 1; if (seen[i]) has = 1; }
                if (exists && !has) { if (k) need[k++] = ','; need[k++] = *g; }
            }
            need[k] = 0;
            T(x, y, 0.42f, cGold, "Visit: %d/3 seen - still need group %s", n, need);
        }
    } else if (curRoute >= 0) {
        T(x, y, 0.42f, cDim, "Visit: now on %s  (L: start here)", courses[curRoute].name);
    } else {
        T(x, y, 0.42f, cDim, "Visit: none   (Y: mark seen, L: start here)");
    }
}

static const char *dexNameOf(int sp);
/* Pokemon on the Pokewalker stroll and its course, from the last cartridge sync */
static void strollBanner(void) {
    if (!strollSp) return;
    const char *nm = dexNameOf(strollSp);
    float tx0 = 148;
    if (strollOk) {
        drawCell(strollBase, (strollSp - 1) + (strollShiny ? 493 : 0), 32, 32, 148, 0, 25.0f / 32.0f, 1.0f);   /* sprites are cropped to fill their cell */
        tx0 = 176;
    }
    float xr = (tab == TAB_COURSES) ? 312.0f : 270.0f;       /* right edge: before the pills / "calculating" text */
    TF(tx0, 0, 0.42f, xr - tx0, cText, "%s%s", strollShiny ? "Shiny " : "", nm ? nm : "Stroll");
    if (strollCourse >= 0) TF(tx0, 12, 0.42f, xr - tx0, cText, "%s", courses[strollCourse].name);
}
static void headerBar(float h) {
    C2D_DrawRectangle(0, 0, Z_PANEL, 400, h, cRed, cRed, cRed2, cRed2);
}

/* Pokemon rows shown on the course screen (all, or uncaught only). */
static int rowIdx[MAX_POKE], nRows = 0;
static void buildRows(void) {
    const Course *c = &courses[selected];
    nRows = 0;
    for (int i = 0; i != c->nPokemon && i != MAX_POKE; i++)
        rowIdx[nRows++] = i;      /* caught ones stay in the list (dimmed when the filter is on) */
}

static void diamond(float cx, float cy, float r, u32 col) {
    C2D_DrawTriangle(cx - r, cy, col, cx + r, cy, col, cx, cy - r, col, Z_TOP);
    C2D_DrawTriangle(cx - r, cy, col, cx + r, cy, col, cx, cy + r, col, Z_TOP);
}

/* Short unlock cost for the course list, e.g. "50W" or "5,000W+". */
static void unlockCost(int ci, char *out, size_t n) {
    const char *u = courses[ci].unlock;
    if (strncmp(u, "Default", 7) == 0) {
        snprintf(out, n, "free");
    } else if (strstr(u, "watts")) {
        size_t len = strcspn(u, " ");
        if (len > n - 3) len = n - 3;
        memcpy(out, u, len);
        out[len] = 'W';
        out[len + 1] = strchr(u, '+') ? '+' : 0;
        out[len + 2] = 0;
    } else if (strstr(u, "Trade")) {
        snprintf(out, n, "trade");
    } else if (strstr(u, "vent")) {
        snprintf(out, n, "event");
    } else {
        snprintf(out, n, "special");
    }
}

/* ===================================================================
   Top screen: course
   =================================================================== */
static void drawTopCourse(void) {
    const Course *c = &courses[selected];
    int S = thresholds[thrIdx];

    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    TF(8, 1, 0.7f, 140, cText, "%s", c->name);
    strollBanner();
    pill(318, 5, 74, unlocked[selected] ? cGreen : cRed2, unlocked[selected] ? "UNLOCKED" : "LOCKED");
    if (curRoute == selected && !strollSp) pill(236, 5, 76, RGB(0x2b, 0x7f, 0xb8), "CURRENT");   /* the stroll banner takes this space */

    TF(8, 27, 0.4f, 384, cDim, "Unlock: %s", c->unlock);
    TF(8, 38, 0.4f, 384, cDim, "Adv. types: %s", c->advTypes);
    T(8, 48, 0.45f, cGold, "Steps: %d  (%d/%d)", S, thrIdx + 1, nThr);
    TR(392, 48, 0.45f, advOn ? cGC : cDim, "Type bonus: %s", advOn ? "ON" : "OFF");
    visitText(selected, 8, 60);

    C2D_DrawRectSolid(0, 72, Z_ROW, 400, 12, cDark);
    T(44, 72, 0.36f, cDim, "POKEMON");
    TR(182, 72, 0.36f, cDim, "Lv");
    T(190, 72, 0.36f, cDim, "G");
    if (showMoves) {
        TR(252, 72, 0.36f, cDim, "Steps");
        T(262, 72, 0.36f, cDim, "Held item / moves below");
    } else {
        TR(262, 72, 0.36f, cDim, advOn ? "Steps (bonus)" : "Steps");
        TR(318, 72, 0.36f, cDim, "Wt");
        TR(394, 72, 0.36f, cDim, "Rate");
    }

    for (int r = 0; r != nRows; r++) {
        int i = rowIdx[r];
        const Entry *e = &c->pokemon[i];
        float y = (float)(ROW_Y0 + r * ROW_H);
        int got = (i < MAX_POKE) && caught[selected][i];
        int sn  = (i < MAX_POKE) && seen[i] && curRoute == selected;
        int off = effSteps(e) > S;
        int cur = inDetail && r == cursor;
        if (cur) cryHi(dexOf(e->name));
        /* filter on: Pokemon already in the game Pokedex (after a cartridge sync) are shown darker;
           without a sync it falls back to the ticks you made yourself */
        int dim = hideCaught && (dexHave ? dexOwns(e->name) : got);

        C2D_DrawRectSolid(0, y, Z_ROW, 400, ROW_H - 1, cur ? cCursor : ((r & 1) ? cRow : cPanel));
        C2D_DrawRectSolid(0, y, Z_MARK, 3, ROW_H - 1, groupCol(e->group));
        if (got || dim) C2D_DrawCircleSolid(10, y + 7, Z_MARK, 4, cGreen);   /* green dot: caught / in the game Pokedex. Rows dimmed only by a low step count have none */
        if (sn)  C2D_DrawCircleSolid(10, y + 18, Z_MARK, 4, cCyan);
        drawPoke(e->name, 16, y, 24, (dim || (off && !showMoves)) ? 0.35f : 1.0f);

        u32 tc = (dim || (off && !showMoves)) ? cDim : cText;
        if (showMoves) {
            TF(44, y + 1, 0.45f, 105, cText, "%s", e->name);
            TR(182, y + 1, 0.42f, cText, "%d", e->level);
            chip(190, y + 2, e->group);
            TR(252, y + 1, 0.42f, advOn ? cGC : cDim, "%d", effSteps(e));
            if (e->held) TF(262, y + 1, 0.42f, 132, cGold, "%s", e->held);
            TF(44, y + 12, 0.34f, 350, cDim, "%s", e->moves ? e->moves : "");
        } else {
            int lo, hi;
            pokemonRate(c, e, S, &lo, &hi);
            TF(44, y + 4, 0.5f, 105, tc, "%s", e->name);
            TR(182, y + 5, 0.42f, tc, "%d", e->level);
            chip(190, y + 6, e->group);
            TR(262, y + 5, 0.42f, (advOn && !off) ? cGC : tc, "%d", effSteps(e));
            TR(318, y + 5, 0.42f, tc, "%d", e->weight);
            if (off)             TR(394, y + 5, 0.45f, cDim, "-");
            else if (lo == hi)   TR(394, y + 5, 0.45f, cGold, "%d%%", lo);
            else                 TR(394, y + 5, 0.45f, cGold, "%d-%d%%", lo, hi);
        }
    }
}

/* ===================================================================
   Top screen: item / Pokemon search results
   =================================================================== */
static void formatRate(char *out, int k, const Hit *h) {
    if (!h->ok) strcpy(out, "-");
    else if (k == KIND_ITEM) sprintf(out, "%d.%d%%", h->hi / 10, h->hi % 10);
    else if (h->lo == h->hi) sprintf(out, "%d%%", h->hi / 10);
    else sprintf(out, "%d-%d%%", h->lo / 10, h->hi / 10);
}

/* ===================================================================
   Planner: estimated steps to unlock every course and to catch everything.

   Assumptions (shown on the planner screen):
   - 20 steps = 1 watt. A Poke Radar encounter costs 10 watts (200 steps).
   - Courses unlock from TOTAL watts and unlocking spends nothing.
   - Each stroll the game picks one Pokemon per group (A, B, C), so every
     slot has a 50% chance to be in the line-up. You return home after each
     stroll, so a new line-up is drawn.
   - A step requirement is the minimum number of steps taken THAT DAY (the count
     resets at midnight) before something can appear. It is not paid per
     encounter: every radar try costs 200 steps whatever the requirement is.
     Encounter odds use the course weights and the requirements met at the
     day's step count S. Tries per stroll is a free choice (best one is found).
     At most 3 Pokemon fit on the Pokewalker.
   - A catch succeeds with a chance that depends only on the wild Pokemon's
     HP (91.27 / 49.30 / 28.75 / 17.56 % at 1 / 2 / 3 / 4 HP); radar mini-games
     are assumed to be won.
   =================================================================== */
#define PLAN_INF 1e30
#define PLAN_NS  13
static const int    planS[PLAN_NS]   = { 200, 400, 600, 800, 1000, 1500, 2000, 3000, 4000, 5000, 6500, 8000, 10000 };
static const double catchP[4]        = { 0.9127, 0.4930, 0.2875, 0.1756 };
static const int    strollOpts[7]    = { 0, 1, 2, 3, 5, 10, 20 };          /* radar tries per stroll (0 = best) */
static const int    triesAuto[11]    = { 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 50 };
static const long   wattSteps[5]     = { 1, 10, 100, 1000, 10000 };

/* ---------- watts log / measured pace ---------- */
static void histLog(void) {
    if (nHist == 0 && planWatts == 0) return;
    if (nHist && histW[nHist - 1] == planWatts) return;
    long now = (long)time(NULL);
    if (nHist && now - histT[nHist - 1] < 600) {            /* several quick edits = one entry */
        histT[nHist - 1] = now; histW[nHist - 1] = planWatts;
        return;
    }
    if (nHist == MAX_HIST) {
        memmove(histT, histT + 1, sizeof(long) * (MAX_HIST - 1));
        memmove(histW, histW + 1, sizeof(long) * (MAX_HIST - 1));
        nHist--;
    }
    histT[nHist] = now; histW[nHist] = planWatts; nHist++;
}

/* steps per day measured from the log (only watts increases count; spending is unknown).
   Returns -1 when the log is too short (< 2 entries or < 1 day). */
static double measuredPace(void) {
    if (nHist < 2) return -1;
    double span = (double)(histT[nHist - 1] - histT[0]);
    if (span < 86400.0) return -1;
    double gain = 0;
    for (int i = 1; i != nHist; i++)
        if (histW[i] > histW[i - 1]) gain += (double)(histW[i] - histW[i - 1]);
    if (gain <= 0) return -1;
    return gain * 20.0 / (span / 86400.0);
}

static double stepsPerDay(void) {
    if (planSpd > 0) return planSpd * 1000.0;
    double m = measuredPace();
    return m > 0 ? m : 5000.0;
}

static const char *dateAfter(double days, char *out, size_t n) {
    if (days < 0 || days > 36500) { snprintf(out, n, "never"); return out; }
    /* own calendar maths (64 bit): the C library date functions lose the year on some firmware/time_t setups */
    long long sec = (long long)time(NULL) + (long long)(days * 86400.0);
    long long z = sec / 86400 + 719468;
    long long era = (z >= 0 ? z : z - 146096) / 146097;
    long long doe = z - era * 146097;
    long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long long y = yoe + era * 400;
    long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long long mp = (5 * doy + 2) / 153;
    int d = (int)(doy - (153 * mp + 2) / 5 + 1);
    int m = (int)(mp < 10 ? mp + 3 : mp - 9);
    if (m <= 2) y++;
    static const char *const mn[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    snprintf(out, n, "%s %02d %d", mn[m - 1], d, (int)y);
    return out;
}

/* ---------- CSV export / import (sdmc:/3ds/pokewalker/export.csv) ---------- */
#define CSV_PATH SAVE_DIR "/export.csv"
static char csvMsg[48];

static void csvQ(FILE *f, const char *q) {
    fputc('"', f);
    for (; *q; q++) { if (*q == '"') fputc('"', f); fputc(*q, f); }
    fputc('"', f);
}

static void exportCsv(void) {
    mkdir(SAVE_ROOT "/3ds", 0777);
    mkdir(SAVE_DIR, 0777);
    FILE *f = fopen(CSV_PATH, "wb");
    if (!f) { statusMsg = "Export FAILED (no SD)"; return; }
    int rows = 0;
    fprintf(f, "type,course,name,value\r\n");
    fprintf(f, "watts,,,%ld\r\n", planWatts); rows++;
    for (int ci = 0; ci != NUM_COURSES; ci++) {
        fprintf(f, "unlocked,"); csvQ(f, courses[ci].name); fprintf(f, ",,%d\r\n", unlocked[ci] ? 1 : 0); rows++;
        for (int i = 0; i != courses[ci].nPokemon && i != MAX_POKE; i++) {
            fprintf(f, "caught,"); csvQ(f, courses[ci].name); fputc(',', f);
            csvQ(f, courses[ci].pokemon[i].name); fprintf(f, ",%d\r\n", caught[ci][i] ? 1 : 0); rows++;
        }
    }
    for (int k = 0; k != 2; k++)
        for (int i = 0; i != nNames[k]; i++)
            if (wish[k][i]) {
                fprintf(f, "wish,%s,", k ? "pokemon" : "item"); csvQ(f, names[k][i]); fprintf(f, ",1\r\n"); rows++;
            }
    for (int h = 0; h != nHist; h++) { fprintf(f, "log,,%ld,%ld\r\n", histT[h], histW[h]); rows++; }
    int ok = fclose(f) == 0;
    snprintf(csvMsg, sizeof(csvMsg), ok ? "Exported %d rows" : "Export FAILED (%d)", rows);
    statusMsg = csvMsg;
}

/* splits one CSV line in place into up to maxf fields; handles "quoted ""fields""" */
static int csvFields(char *p, char **f, int maxf) {
    int n = 0;
    while (n < maxf) {
        if (*p == '"') {
            p++; f[n++] = p;
            char *w = p;
            while (*p) {
                if (*p == '"') { if (p[1] == '"') { *w++ = '"'; p += 2; continue; } p++; break; }
                *w++ = *p++;
            }
            *w = 0;
            while (*p && *p != ',') p++;
        } else {
            f[n++] = p;
            while (*p && *p != ',' && *p != '\r' && *p != '\n') p++;
        }
        if (*p == ',') { *p++ = 0; continue; }
        if (*p == '\r' || *p == '\n') *p = 0;
        break;
    }
    int got = n;
    for (int i = n; i != maxf; i++) f[i] = (char *)"";
    return got;
}

static int csvCourse(const char *nm) {
    for (int ci = 0; ci != NUM_COURSES; ci++) if (strcmp(courses[ci].name, nm) == 0) return ci;
    return -1;
}

static void importCsv(void) {
    FILE *f = fopen(CSV_PATH, "rb");
    if (!f) { statusMsg = "No export.csv on the SD card"; return; }
    char line[512];
    if (!fgets(line, sizeof(line), f)) { fclose(f); statusMsg = "export.csv is empty"; return; }
    const char *h = line;
    if ((unsigned char)h[0] == 0xEF && (unsigned char)h[1] == 0xBB && (unsigned char)h[2] == 0xBF) h += 3;
    if (strncmp(h, "type,course,name,value", 22) != 0) { fclose(f); statusMsg = "Not a CSV exported by this app"; return; }
    backupSave();                                   /* safety net: nothing is lost if the file is wrong */
    memset(wish, 0, sizeof(wish));
    nHist = 0;
    int applied = 0, skipped = 0;
    while (fgets(line, sizeof(line), f)) {
        char *fl[4];
        if (csvFields(line, fl, 4) < 1 || !fl[0][0]) continue;
        const char *ty = fl[0];
        int v01 = (fl[3][0] == '0' || fl[3][0] == '1');
        if (strcmp(ty, "watts") == 0) {
            long v = atol(fl[3]);
            if (v >= 0 && v <= 9999999) { planWatts = v; applied++; } else skipped++;
        } else if (strcmp(ty, "unlocked") == 0) {
            int ci = csvCourse(fl[1]);
            if (ci >= 0 && v01) { unlocked[ci] = fl[3][0] == '1'; applied++; } else skipped++;
        } else if (strcmp(ty, "caught") == 0) {
            int ci = csvCourse(fl[1]), slot = -1;
            if (ci >= 0)
                for (int i = 0; i != courses[ci].nPokemon && i != MAX_POKE; i++)
                    if (strcmp(courses[ci].pokemon[i].name, fl[2]) == 0) { slot = i; break; }
            if (slot >= 0 && v01) { caught[ci][slot] = fl[3][0] == '1'; applied++; } else skipped++;
        } else if (strcmp(ty, "wish") == 0) {
            int k = strcmp(fl[1], "pokemon") == 0 ? 1 : (strcmp(fl[1], "item") == 0 ? 0 : -1);
            int i = k >= 0 ? findName(k, fl[2]) : -1;
            if (i >= 0 && fl[3][0] != '0') { wish[k][i] = 1; applied++; } else skipped++;
        } else if (strcmp(ty, "log") == 0) {
            long t = atol(fl[2]), w = atol(fl[3]);
            if (t > 0 && w >= 0 && nHist < MAX_HIST) { histT[nHist] = t; histW[nHist] = w; nHist++; applied++; }
            else skipped++;
        } else skipped++;
    }
    fclose(f);
    saveGame();
    rebuildVis(); rebuildWish(); buildRows();
    snprintf(csvMsg, sizeof(csvMsg), "Imported %d rows (%d skipped)", applied, skipped);
    statusMsg = csvMsg;
}

typedef struct {
    int walkable, req;          /* req: watts needed to unlock (0 for event / trade courses: unlocked by other means) */
    int mask, ver, valid;       /* uncaught slots this estimate was made for */
    int unreachable;
    double work, radar, bestS, bestM;  /* steps, radar uses, day's steps used, tries per stroll */
} CourseEst;
static CourseEst est[NUM_COURSES];
static int planCacheDirty = 0;

static int courseReq(int ci) {
    const char *u = courses[ci].unlock;
    if (strncmp(u, "Default", 7) == 0) return 0;
    if (!strstr(u, "watts")) return 0;          /* event / trade courses: no watts needed */
    long v = 0;
    for (const char *q = u; *q && *q != ' '; q++)
        if (*q >= '0' && *q <= '9') v = v * 10 + (*q - '0');
    return (int)v;
}

/* Expected number of strolls (each: walk S steps, then S/200 radar tries)
   until every slot in needMask is caught. */
/* Expected strolls for each tries-per-stroll value ms[0..nm-1] (ascending, <= 200):
   Eout[i] = expected number of strolls so that every slot in needMask is caught. */
static void expectedMulti(const Course *c, int needMask, int S, double pc, const int *ms, int nm, double *Eout) {
    for (int i = 0; i != nm; i++) Eout[i] = PLAN_INF;
    int gi[3][6], gn[3] = { 0, 0, 0 };
    for (int i = 0; i != c->nPokemon && i != MAX_POKE; i++) {
        int g = c->pokemon[i].group - 'A';
        if (g >= 0 && g < 3 && gn[g] < 2) gi[g][gn[g]++] = i;
    }
    if (!gn[0] || !gn[1] || !gn[2]) return;
    int ntrio = gn[0] * gn[1] * gn[2];

    static double res[12][8][8][8];     /* [m index][trio][needed trio members][still needed after the stroll] */
    int slot[8][3];
    int t = 0;
    for (int a = 0; a != gn[0]; a++)
    for (int b = 0; b != gn[1]; b++)
    for (int cc = 0; cc != gn[2]; cc++, t++) {
        slot[t][0] = gi[0][a]; slot[t][1] = gi[1][b]; slot[t][2] = gi[2][cc];
        const Entry *e0 = &c->pokemon[slot[t][0]], *e1 = &c->pokemon[slot[t][1]];
        int wa = (effSteps(e0) <= S) ? e0->weight : 0;
        int wb = (effSteps(e1) <= S) ? e1->weight : 0;
        double q[3];
        q[0] = wa / 100.0;
        q[1] = (wb > wa) ? (wb - wa) / 100.0 : 0.0;
        q[2] = (100 - (wa > wb ? wa : wb)) / 100.0;
        for (int x = 0; x != 3; x++) q[x] *= pc;
        for (int n = 0; n != 8; n++) {
            double dist[8] = { 0 }, nd[8];
            dist[n] = 1.0;
            int idx = 0;
            for (int at = 1; idx != nm; at++) {
                for (int k = 0; k != 8; k++) nd[k] = 0.0;
                for (int k = 0; k != 8; k++) {
                    double P = dist[k];
                    if (P == 0.0) continue;
                    double sum = 0.0;
                    for (int x = 0; x != 3; x++)
                        if ((k >> x) & 1) { nd[k & ~(1 << x)] += P * q[x]; sum += q[x]; }
                    nd[k] += P * (1.0 - sum);
                }
                for (int k = 0; k != 8; k++) dist[k] = nd[k];
                while (idx != nm && ms[idx] <= at) {
                    for (int k = 0; k != 8; k++) res[idx][t][n][k] = dist[k];
                    idx++;
                }
            }
        }
    }

    static double E[64];
    for (int i = 0; i != nm; i++) {
        E[0] = 0.0;
        for (int st = 1; st != 64; st++) {
            if (st & ~needMask) continue;
            double stay = 0.0, sum = 0.0;
            for (int tr = 0; tr != ntrio; tr++) {
                int n = 0;
                for (int x = 0; x != 3; x++) n |= ((st >> slot[tr][x]) & 1) << x;
                for (int k = 0; k != 8; k++) {
                    double pr = res[i][tr][n][k] / ntrio;
                    if (pr == 0.0) continue;
                    int s2 = st;
                    for (int x = 0; x != 3; x++)
                        if (((n >> x) & 1) && !((k >> x) & 1)) s2 &= ~(1 << slot[tr][x]);
                    if (s2 == st) stay += pr;
                    else          sum += pr * E[s2];
                }
            }
            E[st] = (1.0 - stay < 1e-12) ? PLAN_INF : (1.0 + sum) / (1.0 - stay);
            if (E[st] > PLAN_INF) E[st] = PLAN_INF;
        }
        Eout[i] = E[needMask];
    }
}

static int planVersion(void) { return 1 + planStrat + planMode * 8 + (advOn ? 1024 : 0); }

static int planMask(int ci) {
    int mask = 0;
    for (int i = 0; i != courses[ci].nPokemon && i != MAX_POKE; i++)
        if (!caught[ci][i]) mask |= 1 << i;
    return mask;
}

static void planCompute(int ci) {
    CourseEst *e = &est[ci];
    e->req = courseReq(ci);
    e->walkable = e->req >= 0;
    e->ver = planVersion();
    e->mask = planMask(ci);
    e->valid = 1;
    planCacheDirty = 1;
    e->work = 0; e->radar = 0; e->bestS = 0; e->bestM = 0; e->unreachable = 0;
    if (!e->walkable || !e->mask) return;

    /* The day's step count S decides who can appear; every radar try costs 200 steps
       whatever S is. Pick the best S and tries/stroll. (Steps per day is NOT a limit
       here: the total does not depend on it. The screen warns when S > steps per day.) */
    double best = PLAN_INF;
    int one[1] = { planMode ? strollOpts[planMode] : 1 };
    const int *ms = planMode ? one : triesAuto;
    int nm = planMode ? 1 : 11;
    for (int ci2 = 0; ci2 != PLAN_NS; ci2++) {
        double E[11];
        expectedMulti(&courses[ci], e->mask, planS[ci2], catchP[planStrat], ms, nm, E);
        for (int mi = 0; mi != nm; mi++) {
            double cost = E[mi] < PLAN_INF ? E[mi] * ms[mi] * 200.0 : PLAN_INF;
            if (cost < best) { best = cost; e->bestS = planS[ci2]; e->bestM = ms[mi]; e->radar = E[mi] * ms[mi]; e->work = cost; }
        }
    }
    if (best >= PLAN_INF) e->unreachable = 1;
}

/* Recomputes at most `budget` stale courses; returns how many are still stale. */
static int planStep(int budget) {
    int pending = 0;
    for (int ci = 0; ci != NUM_COURSES; ci++) {
        CourseEst *e = &est[ci];
        if (!e->valid || e->ver != planVersion() || e->mask != planMask(ci)) {
            if (budget > 0) { planCompute(ci); budget--; }
            else pending++;
        }
    }
    return pending;
}

/* The PLAN / NEXT estimates are kept on the SD card, so they are not calculated again at every launch.
   An entry is reused only when its settings and uncaught Pokemon still match (planStep checks that),
   and the file is ignored after an app update. */
#define PLAN_CACHE SAVE_DIR "/plan.cache"

static void planCacheSave(void) {
    mkdir(SAVE_ROOT "/3ds", 0777);
    mkdir(SAVE_DIR, 0777);
    FILE *f = fopen(PLAN_CACHE, "wb");
    if (!f) return;
    char hd[16] = "PLC1";
    snprintf(hd + 4, 12, "%s", APP_VERSION);
    int n = NUM_COURSES;
    fwrite(hd, 1, 16, f);
    fwrite(&n, sizeof(n), 1, f);
    fwrite(est, sizeof(est[0]), NUM_COURSES, f);
    fclose(f);
    planCacheDirty = 0;
}

static void planCacheLoad(void) {
    FILE *f = fopen(PLAN_CACHE, "rb");
    if (!f) return;
    char hd[16], want[16] = "PLC1";
    snprintf(want + 4, 12, "%s", APP_VERSION);
    int n = 0;
    static CourseEst tmp[NUM_COURSES];
    if (fread(hd, 1, 16, f) == 16 && memcmp(hd, want, 16) == 0 && fread(&n, sizeof(n), 1, f) == 1 && n == NUM_COURSES &&
        fread(tmp, sizeof(tmp[0]), NUM_COURSES, f) == (size_t)NUM_COURSES)
        memcpy(est, tmp, sizeof(tmp));
    fclose(f);
}

/* ---------- steps needed to obtain each Pokemon / item (for sorting) ----------
   Pokemon: best over the stroll lengths of the expected steps to meet AND catch it
   (same maths as the planner, your catch method, type bonus). Items: S steps per
   stroll gives the item its listed chance, so the expected cost is S / chance.
   Courses you have unlocked are used when possible; names found only on locked
   courses sort after the rest (easiest) or before them (hardest). */
static double slotCost[NUM_COURSES][MAX_POKE];
static int    slotKey[NUM_COURSES];
static double ncost[2][MAX_NAMES];
static unsigned char nlocked[2][MAX_NAMES];
static int costReady = 0, costVer = 0;

static int costKey(void) { return 1 + planStrat + (advOn ? 16 : 0); }
/* item costs also depend on the steps-per-day setting, Pokemon costs do not */
static int costFullKey(void) { return costKey() + ((int)(stepsPerDay() / 100)) * 32; }

static void slotCompute(int ci) {
    const Course *c = &courses[ci];
    for (int i = 0; i != c->nPokemon && i != MAX_POKE; i++) {
        double best = PLAN_INF;
        for (int j = 0; j != PLAN_NS; j++) {
            double E[11];
            expectedMulti(c, 1 << i, planS[j], catchP[planStrat], triesAuto, 11, E);
            for (int mi = 0; mi != 11; mi++)
                if (E[mi] < PLAN_INF && E[mi] * triesAuto[mi] * 200.0 < best) best = E[mi] * triesAuto[mi] * 200.0;
        }
        slotCost[ci][i] = best;
    }
    slotKey[ci] = costKey();
}

/* ASSUMPTION (not found in any source): the game rolls for an item once every
   ITEM_ROLL_STEPS steps; an item can only be found once the day's step count has
   reached its requirement. Cost = steps walked per day / expected finds per day. */
#define ITEM_ROLL_STEPS 500
static double itemCostIn(int ci, int i) {
    double day = stepsPerDay(), finds = 0;
    /* an item that needs a longer day than the steps-per-day setting is costed as a day just long
       enough to reach its requirement (so it ranks as hard instead of showing n/a) */
    double need = ceil(courses[ci].items[i].steps / (double)ITEM_ROLL_STEPS) * ITEM_ROLL_STEPS;
    if (day < need) day = need;
    for (double n = ITEM_ROLL_STEPS; n <= day + 0.5; n += ITEM_ROLL_STEPS) {
        int t = itemRateTenths(&courses[ci], i, (int)n);
        if (t > 0) finds += t / 1000.0;
    }
    return finds > 0 ? day / finds : PLAN_INF;
}

static void costFill(void) {
    for (int k = 0; k != 2; k++)
        for (int n = 0; n != nNames[k]; n++) {
            double bu = PLAN_INF, ba = PLAN_INF;       /* best over unlocked / over all courses */
            for (int ci = 0; ci != NUM_COURSES; ci++) {
                const Course *c = &courses[ci];
                if (k == KIND_POKE) {
                    for (int i = 0; i != c->nPokemon && i != MAX_POKE; i++)
                        if (strcmp(c->pokemon[i].name, names[k][n]) == 0) {
                            double v = slotCost[ci][i];
                            if (v < ba) ba = v;
                            if (unlocked[ci] && v < bu) bu = v;
                        }
                } else {
                    for (int i = 0; i != c->nItems; i++)
                        if (strcmp(c->items[i].name, names[k][n]) == 0) {
                            double v = itemCostIn(ci, i);
                            if (v < ba) ba = v;
                            if (unlocked[ci] && v < bu) bu = v;
                        }
                }
            }
            nlocked[k][n] = bu >= PLAN_INF;
            ncost[k][n] = nlocked[k][n] ? ba : bu;
        }
    costReady = 1;
    costVer = costFullKey();
}

/* computes a few courses per call; returns how many are still to do */
static int costStep(int budget) {
    if (costReady && costVer == costFullKey()) return 0;
    int pending = 0;
    for (int ci = 0; ci != NUM_COURSES; ci++)
        if (slotKey[ci] != costKey()) {
            if (budget > 0) { slotCompute(ci); budget--; } else pending++;
        }
    if (!pending) { costFill(); rebuildVis(); }
    return pending;
}

static int sortK = 0;
static int cmpVisCost(const void *a, const void *b) {
    int x = *(const int *)a, y = *(const int *)b;
    int r = 0;
    if (nlocked[sortK][x] != nlocked[sortK][y]) r = nlocked[sortK][x] ? 1 : -1;
    else if (ncost[sortK][x] != ncost[sortK][y]) r = ncost[sortK][x] < ncost[sortK][y] ? -1 : 1;
    if (sortMode == 2) r = -r;
    return r ? r : (x - y);
}

static void applySort(int k) {
    if (sortMode == 0 || !costReady || costVer != costFullKey() || nVis[k] < 2) return;
    sortK = k;
    qsort(vis[k], (size_t)nVis[k], sizeof(int), cmpVisCost);
}

static void fmtShort(char *out, size_t n, double v) {
    if (v >= PLAN_INF / 10) snprintf(out, n, "n/a");
    else if (v < 1000) snprintf(out, n, "%d", (int)(v + 0.5));
    else if (v < 10000) snprintf(out, n, "%.1fk", v / 1000);
    else if (v < 1e6) snprintf(out, n, "%.0fk", v / 1000);
    else snprintf(out, n, "%.1fM", v / 1e6);
}

typedef struct {
    double unlockWatts, unlockSteps;   /* to unlock every walkable course */
    int nextCourse; double nextWatts;  /* cheapest course still locked by watts */
    int nUncaught, nCourses;           /* uncaught Pokemon on walkable courses */
    double radar, encSteps, totalSteps, catchOnly;
    int unreachable, needMoreDay;
    int slowest; double slowestSteps;
} PlanTotals;

static int cmpReq(const void *a, const void *b) {
    const double *x = (const double *)a, *y = (const double *)b;
    return (x[0] > y[0]) - (x[0] < y[0]);
}

static void planTotals(PlanTotals *o) {
    memset(o, 0, sizeof(*o));
    o->nextCourse = -1; o->slowest = -1;
    int maxReq = 0;
    double jobs[NUM_COURSES][2];
    int nj = 0;
    for (int ci = 0; ci != NUM_COURSES; ci++) {
        const CourseEst *e = &est[ci];
        int need = 0;
        for (int i = 0; i != courses[ci].nPokemon && i != MAX_POKE; i++) need += caught[ci][i] ? 0 : 1;
        if (e->req > maxReq) maxReq = e->req;
        if (e->req > planWatts && (o->nextCourse < 0 || e->req < est[o->nextCourse].req)) o->nextCourse = ci;
        if (!need) continue;
        o->nUncaught += need; o->nCourses++;
        if (e->unreachable) { o->unreachable++; continue; }
        if (e->bestS > stepsPerDay()) o->needMoreDay++;
        o->radar += e->radar; o->encSteps += e->work;
        jobs[nj][0] = 20.0 * (e->req > planWatts ? e->req - planWatts : 0);
        jobs[nj][1] = e->work;
        nj++;
        if (e->work > o->slowestSteps) { o->slowestSteps = e->work; o->slowest = ci; }
    }
    o->unlockWatts = maxReq > planWatts ? maxReq - planWatts : 0;
    o->unlockSteps = o->unlockWatts * 20.0;
    if (o->nextCourse >= 0) o->nextWatts = est[o->nextCourse].req - planWatts;

    /* One walker, courses open up at release times: the finish time is
       max over k of (release_k + work of every course released at or after k). */
    qsort(jobs, (size_t)nj, sizeof(jobs[0]), cmpReq);
    double suffix = 0.0, T = 0.0;
    for (int k = nj - 1; k >= 0; k--) {
        suffix += jobs[k][1];
        if (jobs[k][0] + suffix > T) T = jobs[k][0] + suffix;
    }
    o->catchOnly = T;                           /* only courses that still have uncaught Pokemon */
    if (o->unlockSteps > T) T = o->unlockSteps; /* the total also covers unlocking every course */
    o->totalSteps = T;
}

static void fmtNum(char *out, size_t n, double v) {
    if (v >= PLAN_INF / 10) { snprintf(out, n, "n/a"); return; }
    long long x = (long long)(v + 0.5);
    char tmp[32];
    snprintf(tmp, sizeof(tmp), "%lld", x);
    int len = (int)strlen(tmp), o = 0;
    for (int i = 0; i != len && o + 2 < (int)n; i++) {
        if (i && (len - i) % 3 == 0) out[o++] = ',';
        out[o++] = tmp[i];
    }
    out[o] = 0;
}

static void drawTopPlan(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    T(8, 1, 0.7f, cText, "PLANNER");
    strollBanner();
    int pending = planStep(0);
    if (pending) TR(392, 6, 0.42f, cText, "calculating... %d left", pending);

    PlanTotals t;
    planTotals(&t);
    char a[32], b[32], c[32], d[32], e1[32];
    double spd = stepsPerDay();

    fmtNum(a, sizeof(a), (double)planWatts);
    T(8, 29, 0.5f, cGold, "Watts stored: %s", a);
    T(200, 31, 0.4f, cDim, "(20 steps = 1 W)");

    /* --- unlock everything --- */
    C2D_DrawRectSolid(0, 46, Z_ROW, 400, 12, cDark);
    T(8, 45, 0.4f, cCyan, "UNLOCK EVERY COURSE (WATTS NEEDED)");
    fmtNum(a, sizeof(a), t.unlockWatts); fmtNum(b, sizeof(b), t.unlockSteps);
    if (t.unlockWatts <= 0) T(8, 60, 0.45f, cGC, "Every course is already unlocked!");
    else {
        T(8, 60, 0.45f, cText, "Still need %s W  =  %s steps", a, b);
        T(8, 73, 0.4f, cDim, "about %.0f days at %d steps/day  (done ~%s)", t.unlockSteps / spd, (int)spd, dateAfter(t.unlockSteps / spd, e1, sizeof(e1)));
    }
    if (t.nextCourse >= 0) {
        fmtNum(a, sizeof(a), t.nextWatts); fmtNum(b, sizeof(b), t.nextWatts * 20);
        TF(8, 86, 0.4f, 384, cDim, "Next: %s in %s W (%s steps)", courses[t.nextCourse].name, a, b);
    }

    /* --- catch everything --- */
    C2D_DrawRectSolid(0, 102, Z_ROW, 400, 12, cDark);
    T(8, 101, 0.4f, cCyan, "CATCH EVERY UNCAUGHT POKEMON  (estimate)");
    T(8, 116, 0.45f, cText, "%d uncaught on %d courses", t.nUncaught, t.nCourses);
    if (t.nUncaught == 0) {
        T(8, 130, 0.45f, cGC, "Nothing left to catch!");
    } else {
        fmtNum(a, sizeof(a), t.radar); fmtNum(b, sizeof(b), t.radar * 10);
        fmtNum(c, sizeof(c), t.encSteps); fmtNum(d, sizeof(d), t.totalSteps);
        T(8, 130, 0.42f, cText, "Poke Radar uses: ~%s  (%s W)", a, b);
        T(8, 143, 0.42f, cText, "Steps spent on encounters: ~%s", c);
        T(8, 158, 0.5f, cGold, "TOTAL: ~%s steps", d);
        TR(392, 161, 0.42f, cDim, "done ~%s", dateAfter(t.totalSteps / spd, e1, sizeof(e1)));
        fmtNum(a, sizeof(a), t.unlockSteps + t.encSteps);
        TF(8, 172, 0.36f, 384, cDim, "~%.0f days at %d/day. Less than unlock + encounters (%s): both", t.totalSteps / spd, (int)spd, a);
        if (t.catchOnly + 1 < t.totalSteps) {
            char co[32];
            fmtNum(co, sizeof(co), t.catchOnly);
            TF(8, 181, 0.36f, 384, cDim, "Total = unlock every course. Catching alone needs only ~%s steps.", co);
        } else
            TF(8, 181, 0.36f, 384, cDim, "use the same steps, so catching on open courses happens while unlocking.");
        if (t.slowest >= 0) {
            fmtNum(a, sizeof(a), t.slowestSteps);
            TF(8, 192, 0.36f, 384, cDim, "Slowest course: %s (~%s steps)", courses[t.slowest].name, a);
        }
    }
    if (t.unreachable) T(8, 203, 0.38f, cLock, "%d course(s) can't be finished with these settings", t.unreachable);
    else if (t.needMoreDay) TF(8, 203, 0.38f, 384, cLock, "%d course(s) need a day of more than %d steps (the total still counts them)", t.needMoreDay, (int)spd);

    TF(8, 226, 0.34f, 384, cDim, "The day's steps decide who can appear. Each radar try = 10 W (200 steps). Rough estimate.");
}

static void footer(const char *l1, const char *l2);
/* ---------- NEXT tab: what to do next ---------- */
typedef struct { int ci, kind, need; double work, miss, score; } Sug;   /* kind: 0 walk, 1 unlock now, 2 save up, 3 locked event, 4 all caught, 5 can't finish */
static Sug sug[NUM_COURSES];
static int nSug = 0, selN = 0, scrN = 0;

/* event / trade courses: not unlocked with watts */
static int isEventCourse(int ci) {
    const char *u = courses[ci].unlock;
    return strncmp(u, "Default", 7) != 0 && !strstr(u, "watts");
}

static int popc(int m) { int n = 0; for (; m; m &= m - 1) n++; return n; }

static int cmpSug(const void *a, const void *b) {
    const Sug *x = (const Sug *)a, *y = (const Sug *)b;
    return (x->score < y->score) - (x->score > y->score);
}

static void buildNext(void) {
    int prev = nSug ? sug[selN].ci : -1;
    nSug = 0;
    for (int ci = 0; ci != NUM_COURSES; ci++) {
        const CourseEst *e = &est[ci];
        int mask = planMask(ci);
        Sug *g = &sug[nSug];
        memset(g, 0, sizeof(*g));
        g->ci = ci;
        if (isEventCourse(ci) && !unlocked[ci]) g->kind = 3;
        else if (!mask) g->kind = 4;
        else if (!e->valid || e->ver != planVersion() || e->mask != mask) continue;   /* still being calculated */
        else if (e->unreachable || e->work <= 0) g->kind = 5;
        else {
            g->need = popc(mask); g->work = e->work;
            g->kind = unlocked[ci] ? 0 : (planWatts >= e->req ? 1 : 2);
            g->miss = g->kind == 2 ? 20.0 * (e->req - planWatts) : 0;
            g->score = g->need * 1000.0 / (g->work + g->miss);
        }
        if (g->kind >= 3) g->score = -1.0 - g->kind;
        nSug++;
    }
    qsort(sug, (size_t)nSug, sizeof(Sug), cmpSug);
    selN = 0;
    for (int i = 0; i != nSug; i++) if (sug[i].ci == prev) selN = i;
    if (selN >= nSug) selN = nSug ? nSug - 1 : 0;
    if (selN < scrN) scrN = selN;
    if (selN >= scrN + LIST_ROWS) scrN = selN - LIST_ROWS + 1;
    if (scrN < 0) scrN = 0;
}

static void drawTopNext(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    T(8, 1, 0.7f, cText, "WHAT NEXT?");
    strollBanner();
    int pending = planStep(0);
    if (pending) TR(392, 6, 0.42f, cText, "calculating... %d left", pending);
    if (!nSug) {
        T(12, 50, 0.5f, cText, pending ? "Working out the best courses..." : "Nothing left to catch!");
        return;
    }
    const Sug *g = &sug[selN];
    const Course *c = &courses[g->ci];
    const CourseEst *e = &est[g->ci];
    char a[32], b[32], dt[32];
    double spd = stepsPerDay();
    static const char *tag[3] = { "WALK", "UNLOCK", "SAVE UP" };
    u32 tcol[3] = { cGreen, RGB(0x2b, 0x7f, 0xb8), cRed2 };

    TF(8, 29, 0.6f, 300, cText, "#%d  %s", selN + 1, c->name);
    if (g->kind >= 3) {
        static const char *tg2[3] = { "EVENT", "DONE", "STUCK" };
        pill(318, 31, 74, cLock, tg2[g->kind - 3]);
        if (g->kind == 3) TF(8, 50, 0.42f, 384, cDim, "Locked event course (%s).", c->unlock);
        else if (g->kind == 4) T(8, 50, 0.42f, cDim, "Everything here is already caught.");
        else TF(8, 50, 0.42f, 384, cDim, "Can't be finished with the current PLAN settings.");
        return;
    }
    pill(318, 31, 74, tcol[g->kind], tag[g->kind]);
    if (g->kind == 0)
        T(8, 50, 0.42f, cDim, "Unlocked. %d uncaught Pokemon here.", g->need);
    else if (g->kind == 1 && e->req == 0)
        T(8, 50, 0.42f, cDim, "Needs no watts (%s). %d uncaught Pokemon.", c->unlock, g->need);
    else if (g->kind == 1)
        T(8, 50, 0.42f, cDim, "You have enough watts (%d W needed). %d uncaught.", e->req, g->need);
    else {
        fmtNum(a, sizeof(a), (double)(e->req - planWatts)); fmtNum(b, sizeof(b), g->miss);
        T(8, 50, 0.42f, cDim, "Needs %s more W (%s steps) first. %d uncaught.", a, b, g->need);
    }

    fmtNum(a, sizeof(a), g->work + g->miss);
    T(8, 66, 0.46f, cGold, "~%s steps  (%.1f new Pokemon / 1,000 steps)", a, g->score);
    fmtNum(a, sizeof(a), e->radar); fmtNum(b, sizeof(b), e->radar * 10);
    TF(8, 81, 0.4f, 384, cText, "About %s radar tries (%s W): %d per stroll, after %d steps that day", a, b, (int)e->bestM, (int)e->bestS);
    double days = (g->work + g->miss) / spd;
    T(8, 94, 0.4f, cDim, "about %.1f days at %d steps/day  (done ~%s)", days, (int)spd, dateAfter(days, dt, sizeof(dt)));

    C2D_DrawRectSolid(0, 110, Z_ROW, 400, 12, cDark);
    T(8, 109, 0.4f, cCyan, "STILL UNCAUGHT HERE");
    int shown = 0;
    for (int i = 0; i != c->nPokemon && i != MAX_POKE; i++) {
        if (caught[g->ci][i]) continue;
        const Entry *pe = &c->pokemon[i];
        float x = (shown % 2) ? 204.0f : 8.0f;
        float y = 126.0f + (float)(shown / 2) * 25;
        drawPoke(pe->name, x, y, 22, 1.0f);
        chip(x + 25, y + 2, pe->group);
        TF(x + 41, y, 0.45f, 100, cText, "%s", pe->name);
        TF(x + 41, y + 12, 0.36f, 100, cDim, "%d steps  Lv%d", effSteps(pe), pe->level);
        shown++;
    }
    TF(8, 213, 0.36f, 384, cDim, "Ranked by new Pokemon per 1,000 steps (steps to save up for the unlock are included).");
    TF(8, 225, 0.36f, 384, cDim, "Uses your catch method and steps/day from the PLAN tab.");
}

static void drawBottomNext(void) {
    T(8, 24, 0.38f, cDim, "%d courses  (ranked by new Pokemon per 1,000 steps)", nSug);
    static const char *tg[6] = { "WALK", "UNLK", "SAVE", "EVNT", "DONE", "STCK" };
    for (int i = scrN; i < nSug && i < scrN + LIST_ROWS; i++) {
        float y = (float)(LIST_Y + (i - scrN) * LIST_H);
        const Sug *g = &sug[i];
        C2D_DrawRectSolid(2, y, Z_ROW, 316, LIST_H - 1, i == selN ? cSel : ((i & 1) ? cRow : cPanel));
        TC(24, y + 1, 0.36f, g->kind == 0 ? cGC : (g->kind == 1 ? cCyan : cLock), "%s", tg[g->kind]);
        TF(46, y + 1, 0.42f, 190, g->kind >= 3 ? cDim : cText, "%s", courses[g->ci].name);
        if (g->kind < 3) TRF(312, y + 1, 0.4f, 70, cGold, "%.1f/1k", g->score);
    }
    if (!nSug) T(10, 50, 0.45f, cDim, "Nothing to rank yet.");
    footer("up/down: pick   A: open the course", "WALK: open  UNLK: can unlock  SAVE: needs watts  EVNT/DONE/STCK: n/a");
}

static void drawBottomMenu(void) {
    static const char *lbl[MENU_ROWS] = { "Theme", "Text size", "Music", "Watts log", "Sync from game cart", "Auto-import on launch", "Backup save", "Sync with phone", "Export to CSV", "Import from CSV", "Pokemon cries", "Music volume", "Cry volume", "Button sound volume" };
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "MENU   v%s", APP_VERSION);
    char v[48];
    for (int r = menuScr; r < menuScr + 8 && r < MENU_ROWS; r++) {
        float y = (float)(27 + (r - menuScr) * 17);
        C2D_DrawRectSolid(2, y, Z_ROW, 316, 16, r == menuRow ? cCursor : cPanel);
        T(10, y, 0.42f, cText, "%s", lbl[r]);
        int rr = r == MENU_PHONE ? -1 : r > MENU_PHONE ? r - 1 : r;
        switch (rr) {
        case -1: snprintf(v, sizeof(v), "press A"); break;
        case 0: snprintf(v, sizeof(v), "< %s >", themeLabel()); break;
        case 1: snprintf(v, sizeof(v), "< %s >", bigText == 1 ? "Large" : bigText == 2 ? "Medium" : "Normal"); break;
        case 2: snprintf(v, sizeof(v), "< %s >", musicOn ? "ON" : "OFF"); break;
        case 3: snprintf(v, sizeof(v), "%d entries  >", nHist); break;
        case 4: snprintf(v, sizeof(v), "HG/SS cart in slot"); break;
        case 5: snprintf(v, sizeof(v), "< %s >", autoSync ? "ON" : "OFF"); break;
        case 6: snprintf(v, sizeof(v), "press A"); break;
        case 7: snprintf(v, sizeof(v), "press A"); break;
        case 9: snprintf(v, sizeof(v), "< %s >", cryOn ? "ON" : "OFF"); break;
        case 10: snprintf(v, sizeof(v), "< %d / 10 >", volMus); break;
        case 11: snprintf(v, sizeof(v), "< %d / 10 >", volCry); break;
        case 12: snprintf(v, sizeof(v), "< %d / 10 >", volSfx); break;
        default: snprintf(v, sizeof(v), "press A (backs up first)"); break;
        }
        TRF(310, y, 0.4f, 190, cGold, "%s", v);
    }
    if (MENU_ROWS > 8) C2D_DrawRectSolid(317, 27.0f + 136.0f * (float)menuScr / (float)MENU_ROWS, Z_MARK, 3, 136.0f * 8.0f / (float)MENU_ROWS, cDim);
    TF(6, 166, 0.36f, 308, cGC, "%s", statusMsg);
    if (syncMsg2[0]) TF(6, 182, 0.34f, 308, cGold, "%s", syncMsg2);
    phoneBar(195);
    TF(6, 200, 0.34f, 308, cText, "up/down: pick   A or left/right: change / run   B: close");
    TF(6, 214, 0.34f, 308, cDim, "CSV file: SD card /3ds/pokewalker/export.csv");
}

static void drawBottomLog(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.6f, cText, "WATTS LOG");
    double m = measuredPace();
    char a[32];
    if (m > 0) { fmtNum(a, sizeof(a), m); T(8, 28, 0.42f, cGold, "Measured pace: ~%s steps/day", a); }
    else       T(8, 28, 0.4f, cDim, "Pace needs 2+ entries at least a day apart.");
    int rows = 9, top = logSel - rows + 1;
    if (top < 0) top = 0;
    if (nHist == 0) T(10, 60, 0.42f, cDim, "No entries yet. Change the watts on the PLAN tab.");
    for (int j = top; j < nHist && j < top + rows; j++) {
        int idx = nHist - 1 - j;
        float y = (float)(44 + (j - top) * 16);
        C2D_DrawRectSolid(2, y, Z_ROW, 316, 15, j == logSel ? cCursor : ((j & 1) ? cRow : cPanel));
        char ds[32] = "?";
        time_t t = (time_t)histT[idx];
        struct tm *tmv = localtime(&t);
        if (tmv) strftime(ds, sizeof(ds), "%b %d %H:%M", tmv);
        fmtNum(a, sizeof(a), (double)histW[idx]);
        T(8, y + 1, 0.4f, cDim, "%s", ds);
        TR(200, y + 1, 0.42f, cText, "%s W", a);
        if (idx > 0) {
            long d = histW[idx] - histW[idx - 1];
            TR(310, y + 1, 0.4f, d >= 0 ? cGC : cLock, "%s%ld", d >= 0 ? "+" : "", d);
        } else TR(310, y + 1, 0.4f, cDim, "start");
    }
    TF(6, 198, 0.36f, 308, cDim, "Only watts increases count as walking. Spending watts in game is not seen.");
    TF(6, 216, 0.36f, 308, cText, "up/down: pick   Y: delete this entry   B: back");
    TF(6, 227, 0.36f, 308, cDim, "Choose 'Measured' in the PLAN tab's steps-per-day row to use this.");
}

static void drawTopSearch(void) {
    int k = KIND_ITEM;
    const char *nm = "";
    int have = currentTarget(&k, &nm);
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    if (tab == TAB_WISH) TF(8, 1, 0.7f, 138, cText, "WISHLIST");
    else if (strollSp)   TF(8, 1, 0.7f, 138, cText, "%s", k == KIND_ITEM ? "ITEMS" : "POKEMON");   /* shorter: the stroll banner is beside it */
    else                 TF(8, 1, 0.7f, 138, cText, "%s SEARCH", k == KIND_ITEM ? "ITEM" : "POKEMON");
    strollBanner();

    if (!have) {
        if (tab == TAB_WISH) {
            T(12, 50, 0.5f, cText, "Your wishlist is empty.");
            T(12, 70, 0.42f, cDim, "On the ITEMS or POKEMON tab, press Y on an entry");
            T(12, 84, 0.42f, cDim, "to add it here. Each wish shows its best course.");
        } else {
            T(12, 50, 0.5f, cText, "Nothing to show.");
            T(12, 70, 0.42f, cDim, "Press SELECT to show locked courses, or turn off");
            T(12, 84, 0.42f, cDim, "Uncaught only (bottom screen).");
        }
        return;
    }
    int S = capList[capIdx];

    C2D_DrawRectSolid(8, 30, Z_ROW, 68, 68, cPanel);
    if (k == KIND_POKE) drawPoke(nm, 6, 24, 72, 1.0f);
    else                drawItem(nm, 12, 34, 56, 1.0f);
    if (isWished(k, nm)) diamond(16, 38, 6, cGold);

    TF(88, 30, 0.8f, 300, cGold, "%s", nm);
    T(88, 58, 0.45f, cText, "Steps: %d  (%d/%d)", S, capIdx + 1, nCap);
    if (k == KIND_POKE) T(88, 71, 0.42f, advOn ? cGC : cDim, "Type bonus: %s", advOn ? "ON" : "OFF");
    T(88, 84, 0.42f, cDim, "Courses: %s  (%d found)", onlyUnlocked ? "unlocked only" : "all, locked in red", nHits);

    C2D_DrawRectSolid(0, 99, Z_ROW, 400, 11, cDark);
    T(20, 98, 0.36f, cDim, "COURSE");
    if (k == KIND_POKE) { T(212, 98, 0.36f, cDim, "Lv"); T(236, 98, 0.36f, cDim, "G"); }
    TR(310, 98, 0.36f, cDim, "Steps");
    TR(394, 98, 0.36f, cDim, k == KIND_ITEM ? "Best odds" : "Odds");

    if (hitCur < hitScroll) hitScroll = hitCur;
    if (hitCur >= hitScroll + HIT_ROWS) hitScroll = hitCur - HIT_ROWS + 1;
    if (hitScroll < 0) hitScroll = 0;
    int end = hitScroll + HIT_ROWS;
    if (end > nHits) end = nHits;
    for (int i = hitScroll; i != end; i++) {
        const Hit *h = &hits[i];
        const Course *c = &courses[h->ci];
        float y = (float)(HIT_Y0 + (i - hitScroll) * HIT_H);
        int locked = !unlocked[h->ci];
        int dim = !h->ok || locked;
        int cur = inDetail && i == hitCur;
        u32 tc = locked ? cLock : (!h->ok ? cDim : cText);
        char rate[24];
        formatRate(rate, k, h);

        C2D_DrawRectSolid(0, y, Z_ROW, 400, HIT_H - 1, cur ? cCursor : ((i & 1) ? cRow : cPanel));
        if (k == KIND_POKE) {
            const Entry *e = &c->pokemon[h->idx];
            if (h->idx < MAX_POKE && caught[h->ci][h->idx]) C2D_DrawCircleSolid(9, y + 6, Z_MARK, 3, cGreen);
            C2D_DrawRectSolid(0, y, Z_MARK, 3, HIT_H - 1, groupCol(e->group));
            TR(224, y, 0.38f, tc, "%d", e->level);
            tx(2, 242, y - 1, 0.38f, 0, dim ? tc : groupCol(e->group), "%c", e->group);
        }
        TF(20, y, 0.4f, 112, tc, "%s", c->name);
        if (locked) T(134, y, 0.34f, cLock, "LOCKED");
        if (h->ci == curRoute) T(166, y, 0.38f, cCyan, "@");
        TR(310, y, 0.38f, tc, "%d", h->steps);
        TR(394, y, 0.4f, dim ? tc : cGold, "%s", rate);
    }
    if (nHits > end || hitScroll > 0)
        TR(394, 99, 0.34f, cDim, "%d-%d of %d", hitScroll + 1, end, nHits);
}

/* ===================================================================
   Bottom screen
   =================================================================== */
static void drawTabBar(void) {
    static const char *lbl[NUM_TABS] = { "COURSES", "ITEMS", "POKEMON", "WISHES", "PLAN", "NEXT" };
    for (int t = 0; t != NUM_TABS; t++) {
        float x = (float)(2 + t * 46);
        C2D_DrawRectSolid(x, 2, Z_PANEL, 44, 20, t == tab ? cRed : cPanel);
        tx(2, x + 22, 6, 0.34f, 41, t == tab ? cText : cDim, "%s", lbl[t]);
    }
}

static void footer(const char *l1, const char *l2) {
    if (tab == TAB_ITEMS || tab == TAB_PLAN || tab == TAB_NEXT) {   /* no caught filter on these tabs: just the Menu button */
        C2D_DrawRectSolid(4, 201, Z_PANEL, 312, 13, cPanel);
        TC(160, 201, 0.36f, cText, "Menu: backup, CSV, theme");
        TF(6, 216, 0.36f, 308, cText, "%s", l1);
        TF(6, 227, 0.36f, 308, cText, "%s", l2);
        return;
    }
    C2D_DrawRectSolid(4, 201, Z_PANEL, tab == TAB_POKEMON ? 94 : 156, 13, hideCaught ? cGreen : cPanel);
    if (tab == TAB_POKEMON) {
        static const char *hl[3] = { "Caught: OFF", "Hide: all caught", "Hide: 1+ caught" };
        TC(51, 201, 0.34f, hideCaught ? cOn : cDim, "%s", hl[hideCaught > 2 ? 0 : hideCaught]);
    } else if (tab == TAB_COURSES)
        TC(82, 201, 0.36f, hideCaught ? cOn : cDim, "%s: %s", dexHave ? "Dim in Dex" : "Dim caught", hideCaught ? "ON" : "OFF");
    else
        TC(82, 201, 0.36f, hideCaught ? cOn : cDim, "Uncaught only: %s", hideCaught ? "ON" : "OFF");
    if (tab == TAB_POKEMON) {
        static const char *dl[3] = { "Dex: OFF", "Dex: mark missing", "Dex: only missing" };
        C2D_DrawRectSolid(102, 201, Z_PANEL, 74, 13, onlyUnlocked ? cGreen : cPanel);
        TC(139, 201, 0.34f, onlyUnlocked ? cOn : cDim, "Locked: %s", onlyUnlocked ? "hidden" : "shown");
        C2D_DrawRectSolid(180, 201, Z_PANEL, 82, 13, dexMode ? cGreen : cPanel);
        TC(221, 201, 0.34f, dexMode ? cOn : cDim, "%s", dexHave ? dl[dexMode] : "Dex: no sync");
        C2D_DrawRectSolid(266, 201, Z_PANEL, 50, 13, cPanel);
        TC(291, 201, 0.36f, cText, "Menu");
    } else {
        C2D_DrawRectSolid(164, 201, Z_PANEL, 152, 13, cPanel);
        TC(240, 201, 0.36f, cText, "Menu: backup, CSV, theme");
    }
    TF(6, 216, 0.36f, 308, cText, "%s", l1);
    TF(6, 227, 0.36f, 308, cText, "%s", l2);
}

static void drawBottomCourses(void) {
    if (!inDetail) {
        {
            int gc = countAllCaught(), ga = countAllPokemon(), nu = 0;
            for (int i = 0; i != NUM_COURSES; i++) nu += unlocked[i] ? 1 : 0;
            T(8, 22, 0.38f, cText, "Caught %d/%d (%d%%)   Unlocked %d/%d", gc, ga, ga ? gc * 100 / ga : 0, nu, NUM_COURSES);
            TRF(316, 22, 0.34f, 96, cDim, "%s", statusMsg);
            C2D_DrawRectSolid(8, 35, Z_ROW, 304, 3, cDark);
            if (ga) C2D_DrawRectSolid(8, 35, Z_MARK, (float)(304 * gc / ga), 3, cGreen);
        }
        int end = scroll + LIST_ROWS;
        if (end > NUM_COURSES) end = NUM_COURSES;
        for (int i = scroll; i != end; i++) {
            float y = (float)(LIST_Y + (i - scroll) * LIST_H);
            int got = countCaught(i), total = courses[i].nPokemon;
            u32 tc = !unlocked[i] ? cDim : (got == total && total) ? cCyan : cText;
            C2D_DrawRectSolid(2, y, Z_ROW, 316, LIST_H - 1,
                              i == selected ? cSel : (i == curRoute ? cHere : ((i & 1) ? cRow : cPanel)));
            if (i == curRoute && i == selected) C2D_DrawRectSolid(2, y, Z_MARK, 4, LIST_H - 1, cHere);   /* selected + current */
            TR(26, y + 1, 0.42f, cDim, "%d", i + 1);
            TF(32, y + 1, 0.45f, 150, tc, "%s", courses[i].name);
            TR(240, y + 1, 0.42f, tc, "%d/%d", got, total);
            if (!unlocked[i]) {
                char cost[24];
                unlockCost(i, cost, sizeof(cost));
                TR(314, y + 1, 0.38f, cLock, "%s", cost);
            }
        }
        footer("A: open   Y: lock / unlock   X: type bonus",
               "left/right: steps   SELECT: moves/rates");
    } else {
        const Course *c = &courses[selected];
        int S = thresholds[thrIdx];
        T(8, 24, 0.5f, cGold, "Steps: %d  (%d/%d)", S, thrIdx + 1, nThr);
        TR(312, 25, 0.42f, advOn ? cGC : cDim, "Type bonus: %s", advOn ? "ON" : "OFF");
        C2D_DrawRectSolid(0, 39, Z_ROW, 320, 11, cDark);
        T(26, 38, 0.36f, cDim, "ITEM");
        TR(212, 38, 0.36f, cDim, "Steps");
        TR(252, 38, 0.36f, cDim, "Wt");
        TR(314, 38, 0.36f, cDim, "Rate");
        for (int i = 0; i != c->nItems; i++) {
            const Entry *e = &c->items[i];
            float y = (float)(50 + i * 15);
            int t = itemRateTenths(c, i, S);
            u32 tc = t < 0 ? cDim : cText;
            C2D_DrawRectSolid(0, y, Z_ROW, 320, 14, (i & 1) ? cRow : cPanel);
            drawItem(e->name, 6, y, 14, t < 0 ? 0.35f : 1.0f);
            TF(26, y, 0.42f, 130, tc, "%s", e->name);
            TR(212, y, 0.4f, tc, "%d", e->steps);
            TR(252, y, 0.4f, tc, "%d", e->weight);
            if (t < 0) TR(314, y, 0.42f, cDim, "-");
            else       TR(314, y, 0.42f, cGold, "%d.%d%%", t / 10, t % 10);
        }
        footer("A: caught   Y: seen   left/right: steps   X: bonus   B: back",
               "L: new visit   R: end visit   SELECT: moves   Green dot: caught / in Dex");
    }
}

static void drawBottomSearch(int k) {
    {
        static const char *sn[3] = { "A-Z", "easiest first", "hardest first" };
        int busy = sortMode && !(costReady && costVer == costFullKey());
        T(8, 24, 0.38f, cDim, "Sort: %s%s   (X changes)", sn[sortMode], busy ? "  - calculating..." : "");
        if (sortMode && !busy) TR(312, 24, 0.34f, cDim, "~ = est. steps");
    }
    int end = scr2[k] + LIST_ROWS;
    if (end > nVis[k]) end = nVis[k];
    for (int i = scr2[k]; i != end; i++) {
        const char *nm = names[k][vis[k][i]];
        float y = (float)(LIST_Y + (i - scr2[k]) * LIST_H);
        int crs = nameCourseCount(k, nm);
        int lockedName = nameUnlockedCount(k, nm) == 0;
        u32 tc = lockedName ? cLock : cText;
        int got = 0, tot = 0;
        if (k == KIND_POKE) {
            speciesCaught(nm, &got, &tot);
            if (!lockedName && tot && got == tot) tc = cCyan;
        }
        C2D_DrawRectSolid(2, y, Z_ROW, 316, LIST_H - 1,
                          i == sel2[k] ? (inDetail ? cCursor : cSel) : ((i & 1) ? cRow : cPanel));
        if (k == KIND_POKE && dexMode && dexHave && !dexHasSpecies(nm)) C2D_DrawRectSolid(0, y, Z_ROW, 3, LIST_H - 1, cRed2);
        if (k == KIND_POKE && i == sel2[k]) cryHi(dexOf(nm));
        if (k == KIND_POKE) drawPoke(nm, 4, y - 1, 17, 1.0f);
        else                drawItem(nm, 4, y - 1, 16, 1.0f);
        TF(26, y + 1, 0.45f, 170, tc, "%s", nm);
        if (isWished(k, nm)) diamond(8, y + 4, 3.5f, cGold);
        if (sortMode && costReady && costVer == costFullKey()) {
            char cs[16];
            fmtShort(cs, sizeof(cs), ncost[k][vis[k][i]]);
            TR(262, y + 1, 0.4f, lockedName ? cLock : cGold, "~%s", cs);
        } else if (lockedName) TR(262, y + 1, 0.4f, cLock, "locked");
        else                   TR(262, y + 1, 0.4f, cDim, "%d crs", crs);
        if (k == KIND_POKE) TR(312, y + 1, 0.4f, tc, "%d/%d", got, tot);
    }
    if (nVis[k] == 0) T(10, 50, 0.45f, cDim, "Nothing to show - press SELECT to show locked courses.");
    if (inDetail) {
        if (k == KIND_POKE) footer("up/down: course   left/right: steps   A: caught", "Y: wish   B: back");
        else                footer("up/down: course   left/right: steps", "Y: wish   B: back");
    } else {
        footer("A: details   Y: wish   left/right: jump 10",
               "SELECT: hide/show locked   X: sort order");
    }
}

static void drawBottomPlan(void) {
    static const char *strats[4] = { "Weaken to 1 HP  (91% catch)", "Weaken to 2 HP  (49% catch)",
                                     "Weaken to 3 HP  (29% catch)", "Weaken to 4 HP  (18% catch)" };
    char buf[32], val[96];
    for (int r = 0; r != 4; r++) {
        float y = (float)(28 + r * 41);
        C2D_DrawRectSolid(2, y, Z_ROW, 316, 38, r == planRow ? cCursor : cPanel);
        if (r == 0) {
            fmtNum(buf, sizeof(buf), (double)planWatts);
            snprintf(val, sizeof(val), "%s W", buf);
            T(10, y + 2, 0.4f, cDim, "Watts stored on HG/SS  (change by %ld)", wattSteps[wattStepIdx]);
        } else if (r == 1) {
            snprintf(val, sizeof(val), "%s", strats[planStrat]);
            T(10, y + 2, 0.4f, cDim, "How you catch");
        } else if (r == 2) {
            if (planMode == 0) snprintf(val, sizeof(val), "Auto (best per course)");
            else               snprintf(val, sizeof(val), "%d radar tries", strollOpts[planMode]);
            T(10, y + 2, 0.4f, cDim, "Radar tries per stroll (10 W each)");
        } else {
            if (planSpd == 0) {
                double m = measuredPace();
                if (m > 0) { fmtNum(buf, sizeof(buf), m); snprintf(val, sizeof(val), "Measured: %s steps", buf); }
                else snprintf(val, sizeof(val), "Measured (need a log; using 5,000)");
            } else {
                fmtNum(buf, sizeof(buf), planSpd * 1000.0);
                snprintf(val, sizeof(val), "%s steps", buf);
            }
            T(10, y + 2, 0.4f, cDim, "Steps you walk per day");
        }
        TF(10, y + 17, 0.55f, 296, r == planRow ? cText : cGold, "< %s >", val);
    }
    footer("up/down: row   left/right: change   SELECT: watts step size", "Estimates only. Assumptions are on the top screen.");
}

static void drawBottomWish(void) {
    int end = scrW + LIST_ROWS;
    if (end > wishN) end = wishN;
    for (int i = scrW; i != end; i++) {
        int k = wishK[i];
        const char *nm = names[k][wishIdx[i]];
        float y = (float)(LIST_Y + (i - scrW) * LIST_H);
        C2D_DrawRectSolid(2, y, Z_ROW, 316, LIST_H - 1,
                          i == selW ? (inDetail ? cCursor : cSel) : ((i & 1) ? cRow : cPanel));
        if (k == KIND_POKE) drawPoke(nm, 4, y - 1, 17, 1.0f);
        else                drawItem(nm, 4, y - 1, 16, 1.0f);
        if (k == KIND_POKE && i == selW) cryHi(dexOf(nm));
        TF(26, y + 1, 0.45f, 110, cText, "%s", nm);

        Hit tmp[MAX_HITS];
        int n = collectHits(tmp, k, nm, capList[capIdx]);
        int best = n ? 0 : -1;
        for (int j = 0; j != n; j++)
            if (tmp[j].ok && unlocked[tmp[j].ci]) { best = j; break; }
        if (best < 0) {
            TR(312, y + 1, 0.38f, cDim, "not on any course");
        } else {
            char rate[24];
            formatRate(rate, k, &tmp[best]);
            u32 col = !unlocked[tmp[best].ci] ? cLock : (!tmp[best].ok ? cDim : cGold);
            TRF(312, y + 1, 0.38f, 170, col, "%s  %s", courses[tmp[best].ci].name, rate);
        }
    }
    if (!wishN) {
        T(10, 48, 0.45f, cText, "No wishes yet.");
        T(10, 64, 0.38f, cDim, "On the ITEMS / POKEMON tab, press Y to add one.");
    }
    if (inDetail) footer("up/down: course   left/right: steps   Y: remove wish", "B: back");
    else          footer("A: details   Y: remove   left/right: jump 10", "Best course shown is an unlocked one if possible");
}

static void drawBottomFilt(void) {
    static const char *tn[NUM_TABS] = { "COURSES", "ITEMS", "POKEMON", "WISHES", "PLAN", "NEXT" };
    static const char *lbl[FILT_ROWS] = { "Caught filter", "Hide locked courses", "Dex filter", "Music", "Game save info", "Encounter map", "Settings menu", "Exit app" };
    static const char *hl[3] = { "< OFF >", "< Hide: all caught >", "< Hide: 1+ caught >" };
    static const char *dl[3] = { "< OFF >", "< Mark missing >", "< Only missing >" };
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "FILTERS   (tab: %s)", tn[tab]);
    char v[48];
    for (int r = 0; r != FILT_ROWS; r++) {
        float y = (float)(28 + r * 20);
        C2D_DrawRectSolid(2, y, Z_ROW, 316, 18, r == filtRow ? cCursor : cPanel);
        T(10, y + 2, 0.45f, cText, "%s", lbl[r]);
        switch (r) {
        case 0:
            if (tab == TAB_POKEMON)       snprintf(v, sizeof(v), "%s", hl[hideCaught > 2 ? 0 : hideCaught]);
            else if (tab == TAB_COURSES)  snprintf(v, sizeof(v), "< %s: %s >", dexHave ? "Dim in Dex" : "Dim caught", hideCaught ? "ON" : "OFF");
            else if (tab == TAB_WISH)     snprintf(v, sizeof(v), "< Uncaught only: %s >", hideCaught ? "ON" : "OFF");
            else                          snprintf(v, sizeof(v), "not on this tab");
            break;
        case 1: snprintf(v, sizeof(v), "< %s >", onlyUnlocked ? "Hidden" : "Shown"); break;
        case 2: if (dexHave) snprintf(v, sizeof(v), "%s", dl[dexMode]); else snprintf(v, sizeof(v), "sync a cartridge first"); break;
        case 3: snprintf(v, sizeof(v), "< %s >", musicOn ? "ON" : "OFF"); break;
        case 4: snprintf(v, sizeof(v), svGen ? "trainer, dex, party, boxes  >" : "sync a cartridge first"); break;
        case 5: snprintf(v, sizeof(v), "Johto + Kanto wild Pokemon  >"); break;
        case 6: snprintf(v, sizeof(v), "backup, CSV, theme  >"); break;
        default: snprintf(v, sizeof(v), "press A"); break;
        }
        TRF(310, y + 2, 0.42f, 190, cGold, "%s", v);
    }
    TF(6, 190, 0.38f, 308, cGC, "%s", statusMsg);
    TF(6, 206, 0.36f, 308, cText, "up/down: pick   A or left/right: change / run   B or START: close");
    TF(6, 218, 0.36f, 308, cDim, "Locked / Dex / Caught filters apply to the tab you came from.");
}

static void drawFirstBottom(void);
static void drawBottom(void) {
    C2D_TargetClear(botT, cBg2);
    C2D_SceneBegin(botT); curScrW = 320;
    if (firstOpen) { drawFirstBottom(); return; }
    if (homeOpen) { drawHomeBottom(); return; }
    if (mapOpen) { drawMapBottom(); return; }
    if (toolOpen) { drawToolBottom(); return; }
    if (musOpen) { drawMusBottom(); return; }
    if (oakOpen) { drawOakBottom(); return; }
    if (infoOpen) { drawInfoBottom(); return; }
    if (dxOpen) { drawDexBottom(); return; }
    if (filtOpen) { drawBottomFilt(); return; }
    if (logOpen) { drawBottomLog(); return; }
    if (menuOpen) { drawBottomMenu(); return; }
    drawTabBar();
    if (tab == TAB_COURSES)    drawBottomCourses();
    else if (tab == TAB_NEXT)  drawBottomNext();
    else if (tab == TAB_WISH)  drawBottomWish();
    else if (tab == TAB_PLAN)  drawBottomPlan();
    else                       drawBottomSearch(tab - 1);
}

/* ===================================================================
   Button sounds (short synthesized blips played through the 3DS DSP).
   Needs the DSP firmware dump (sdmc:/3ds/dspfirm.cdc, made by DSP1); if it is
   missing the app simply stays silent. SND_VOLUME: 0.0 - 1.0
   =================================================================== */
#define SND_RATE   22050
#define SND_VOLUME 0.08f
enum { SND_MOVE, SND_OK, SND_BACK, NUM_SND };
static const float sndFreq[NUM_SND] = { 1250.0f, 1700.0f, 850.0f };
static const float sndLen[NUM_SND]  = { 0.022f,  0.040f,  0.040f };
static int sndOk = 0;
static s16 *sndData = NULL;
static int sndStart[NUM_SND], sndCount[NUM_SND];
static ndspWaveBuf sndWave;

static float sndAmp(void) { float x = (float)volSfx / 10.0f; return 0.5f * x * x; }   /* volume 4 = the old fixed level */
static void sndGen(void) {
    int total = sndStart[NUM_SND - 1] + sndCount[NUM_SND - 1];
    float amp = sndAmp();
    for (int i = 0; i != NUM_SND; i++) {
        int n = sndCount[i];
        for (int j = 0; j != n; j++) {
            float t = (float)j / (float)n;                  /* 0..1 over the blip */
            float env = (1.0f - t) * (1.0f - t);            /* quick decay */
            if (j < 30) env *= (float)j / 30.0f;            /* tiny fade-in: no pop */
            float v = sinf(6.2831853f * sndFreq[i] * (float)j / SND_RATE) * env * amp;
            sndData[sndStart[i] + j] = (s16)(v * 32767.0f);
        }
    }
    DSP_FlushDataCache(sndData, (u32)total * sizeof(s16));
}

static void soundInit(void) {
    if (R_FAILED(ndspInit())) return;
    int total = 0;
    for (int i = 0; i != NUM_SND; i++) {
        sndStart[i] = total;
        sndCount[i] = (int)(SND_RATE * sndLen[i]);
        total += sndCount[i];
    }
    sndData = (s16 *)linearAlloc((size_t)total * sizeof(s16));
    if (!sndData) { ndspExit(); return; }
    sndGen();
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, SND_RATE);
    ndspChnSetFormat(0, NDSP_FORMAT_MONO_PCM16);
    float mix[12] = { 0 };
    mix[0] = 1.0f;
    mix[1] = 1.0f;
    ndspChnSetMix(0, mix);
    memset(&sndWave, 0, sizeof(sndWave));
    sndOk = 1;
}

static void playSound(int which) {
    if (!sndOk) return;
    ndspChnWaveBufClear(0);
    memset(&sndWave, 0, sizeof(sndWave));
    sndWave.data_vaddr = sndData + sndStart[which];
    sndWave.nsamples = (u32)sndCount[which];
    sndWave.looping = false;
    ndspChnWaveBufAdd(0, &sndWave);
}

/* ---------- Background music (looping 16 kHz mono PCM, built into the app) ---------- */
#define MUS_RATE   16000
#define MUS_VOLUME 0.30f
static s16 *musData = NULL;
static ndspWaveBuf musWave;
static int musReady = 0;

static void musicApply(void) {
    if (!musReady) return;
    ndspChnWaveBufClear(1);
    if (!musicOn) return;
    memset(&musWave, 0, sizeof(musWave));
    musWave.data_vaddr = musData;
    musWave.nsamples = (u32)(music_bin_size / sizeof(s16));
    musWave.looping = true;
    ndspChnWaveBufAdd(1, &musWave);
}

static void musicInit(void) {
    if (!sndOk) return;
    musData = (s16 *)linearAlloc(music_bin_size);
    if (!musData) return;
    memcpy(musData, music_bin, music_bin_size);
    DSP_FlushDataCache(musData, (u32)music_bin_size);
    ndspChnReset(1);
    ndspChnSetInterp(1, NDSP_INTERP_LINEAR);
    ndspChnSetRate(1, MUS_RATE);
    ndspChnSetFormat(1, NDSP_FORMAT_MONO_PCM16);
    float mix[12] = { 0 };
    mix[0] = 0.6f * volMus / 10.0f;
    mix[1] = 0.6f * volMus / 10.0f;
    ndspChnSetMix(1, mix);
    musReady = 1;
    musicApply();
}

static void soundExit(void) {
    if (!sndOk) return;
    ndspChnWaveBufClear(0);
    ndspChnWaveBufClear(1);
    ndspExit();
    linearFree(sndData); sndData = NULL;
    if (musData) linearFree(musData);
    sndOk = 0;
    musReady = 0;
}

static void setTab(int t) {
    tab = t;
    inDetail = 0;
    if (t != TAB_COURSES) { rebuildVis(); rebuildWish(); hitCur = 0; hitScroll = 0; }
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

/* ---------- Sync from a HeartGold / SoulSilver cartridge ----------
   Reads the DS cartridge's save chip over the card SPI bus (read only: nothing is ever
   written to the cartridge), finds the newest copy of the game's "General" block and takes:
   watts, unlocked courses, Pokedex caught flags and the Pokemon / course on the current stroll.
   Offsets come from the PKHeX project's HG/SS save layout. */
#define HG_GEN       0xF628      /* size of the General block */
#define HG_PART      0x40000     /* the save holds two copies, one per 256 KB half */
#define HG_DEX       0x12B8      /* Pokedex: u32 magic, then the caught flags (0x40 bytes) */
#define HG_WSTATUS   0xE5DC      /* 2 = a Pokemon is on the Pokewalker (unconfirmed) */
#define HG_WPKM      0xE5E0      /* the Pokemon sent on the stroll (136 byte PK4) */
#define HG_WCOURSE   0xE6D4      /* course picked for the stroll (unconfirmed) */
#define HG_WALKER    0xE704      /* u32 steps, u32 watts, u32 unlocked-course flags */

typedef struct {
    long watts; unsigned long steps, bits;
    int shiny;
    unsigned char dex[0x40];
    int strollOn, species, course;     /* species 0 = none, course -1 = unknown */
    int copy;                          /* which save copy was used (0 or 1) */
} HgSave;

static unsigned crc16ccitt(const unsigned char *d, size_t n) {
    unsigned top = 0xFF, bot = 0xFF;
    for (size_t i = 0; i != n; i++) {
        unsigned x = d[i] ^ top;
        x ^= x >> 4;
        top = (bot ^ (x >> 3) ^ (x << 4)) & 0xFF;
        bot = (x ^ (x << 5)) & 0xFF;
    }
    return (top << 8) | bot;
}
static unsigned long rd32(const unsigned char *p) {
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24);
}
static unsigned rd16(const unsigned char *p) { return (unsigned)p[0] | ((unsigned)p[1] << 8); }

static int hgBlockOk(const unsigned char *g) {
    return crc16ccitt(g, HG_GEN - 0x10) == rd16(g + HG_GEN - 2);
}

/* 1 if counter a is newer than b, -1 if older, 0 if equal */
static int cmpCounter(unsigned long a, unsigned long b) {
    if (a == 0xFFFFFFFFul && b != 0xFFFFFFFEul) return -1;
    if (b == 0xFFFFFFFFul && a != 0xFFFFFFFEul) return 1;
    return (a > b) - (a < b);
}

/* species of an encrypted 136-byte Gen 4 Pokemon, 0 if it can't be read */
static int pk4Species(const unsigned char *p, int *shiny) {
    static const char *order[24] = { "ABCD","ABDC","ACBD","ACDB","ADBC","ADCB","BACD","BADC","BCAD","BCDA","BDAC","BDCA",
                                     "CABD","CADB","CBAD","CBDA","CDAB","CDBA","DABC","DACB","DBAC","DBCA","DCAB","DCBA" };
    unsigned long pid = rd32(p);
    unsigned cs = rd16(p + 6), seed = cs, sum = 0, w[64];
    unsigned long s = cs;
    for (int i = 0; i != 64; i++) {
        s = (s * 0x41C64E6Dul + 0x6073ul) & 0xFFFFFFFFul;
        w[i] = rd16(p + 8 + 2 * i) ^ (unsigned)(s >> 16);
        sum = (sum + w[i]) & 0xFFFF;
    }
    (void)seed;
    if (sum != cs) return 0;
    int sv = (int)(((pid >> 13) & 31) % 24);
    int pos = (int)(strchr(order[sv], 'A') - order[sv]);
    int sp = (int)w[pos * 16];
    if (shiny) *shiny = (((w[pos * 16 + 2] ^ w[pos * 16 + 3]) ^ (pid >> 16) ^ (pid & 0xFFFF)) & 0xFFFF) < 8;
    return (sp >= 1 && sp <= 493) ? sp : 0;
}

/* a = copy at offset 0, b = copy at 0x40000 (both HG_GEN bytes). Returns 1 on success */
static int hgParse(const unsigned char *a, const unsigned char *b, HgSave *o, const char **err) {
    memset(o, 0, sizeof(*o));
    o->course = -1;
    int first = cmpCounter(rd32(a + HG_GEN - 0x14), rd32(b + HG_GEN - 0x14));
    if (first == 0) first = cmpCounter(rd32(a + HG_GEN - 0x10), rd32(b + HG_GEN - 0x10));
    int pick = (first < 0) ? 1 : 0;
    const unsigned char *g[2] = { a, b };
    if (!hgBlockOk(g[pick])) pick ^= 1;
    if (!hgBlockOk(g[pick])) { *err = "Not a valid HG/SS save"; return 0; }
    const unsigned char *s = g[pick];
    o->copy = pick;
    o->steps = rd32(s + HG_WALKER);
    unsigned long w = rd32(s + HG_WALKER + 4);
    o->watts = (w > 9999999ul) ? 9999999 : (long)w;
    o->bits = rd32(s + HG_WALKER + 8);
    memcpy(o->dex, s + HG_DEX + 4, sizeof(o->dex));
    o->strollOn = s[HG_WSTATUS] == 2;
    o->species = pk4Species(s + HG_WPKM, &o->shiny);
    o->course = s[HG_WCOURSE];
    return 1;
}

static const struct { const char *name; short dex; } dexTab[] = {
    {"Abra",63},{"Azurill",298},{"Beldum",374},{"Bellsprout",69},{"Bibarel",400},{"Bidoof",399},{"Bonsly",438},
    {"Bronzor",436},{"Budew",406},{"Buizel",418},{"Buneary",427},{"Carvanha",318},{"Castform",351},{"Chatot",441},
    {"Chinchou",170},{"Chingling",433},{"Clefairy",35},{"Cleffa",173},{"Combee",415},{"Corsola",222},{"Croagunk",453},
    {"Doduo",84},{"Dratini",147},{"Duskull",355},{"Eevee",133},{"Elekid",239},{"Exeggcute",102},{"Feebas",349},
    {"Finneon",456},{"Furret",162},{"Gastly",92},{"Geodude",74},{"Girafarig",203},{"Gloom",44},{"Golbat",42},
    {"Goldeen",118},{"Grimer",88},{"Happiny",440},{"Haunter",93},{"Hoothoot",163},{"Hoppip",187},{"Horsea",116},
    {"Houndour",228},{"Igglybuff",174},{"Illumise",314},{"Jigglypuff",39},{"Kangaskhan",115},{"Kecleon",352},
    {"Koffing",109},{"Krabby",98},{"Kricketot",401},{"Linoone",264},{"Machop",66},{"Magby",240},{"Magikarp",129},
    {"Magnemite",81},{"Mareep",179},{"Marill",183},{"Marowak",105},{"Meditite",307},{"Meowth",52},{"Mime Jr.",439},
    {"Misdreavus",200},{"Munchlax",446},{"Murkrow",198},{"Natu",177},{"Nidoran (F)",29},{"Nidoran (M)",32},
    {"Noctowl",164},{"Octillery",224},{"Oddish",43},{"Onix",95},{"Pachirisu",417},{"Paras",46},{"Pelipper",279},
    {"Pidgey",16},{"Pikachu",25},{"Poliwag",60},{"Poliwhirl",61},{"Ponyta",77},{"Psyduck",54},{"Rattata",19},
    {"Remoraid",223},{"Rhyhorn",111},{"Sableye",302},{"Seel",86},{"Sentret",161},{"Shellder",90},{"Shellos (West)",422},
    {"Shinx",403},{"Skitty",300},{"Slowpoke",79},{"Slugma",218},{"Smoochum",238},{"Sneasel",215},{"Snorunt",361},
    {"Snover",459},{"Spearow",21},{"Spiritomb",442},{"Stantler",234},{"Staryu",120},{"Sunkern",191},{"Swinub",220},
    {"Tangela",114},{"Tauros",128},{"Tentacool",72},{"Torchic",255},{"Tropius",357},{"Venonat",48},{"Volbeat",313},
    {"Voltorb",100},{"Wailmer",320},{"Weepinbell",70},{"Wobbuffet",202},{"Wooper",194},{"Wurmple",265},
    {"Zigzagoon",263},{"Zubat",41},
};
#define DEXTAB_N ((int)(sizeof(dexTab) / sizeof(dexTab[0])))

/* English names of every Generation 1-4 species */
static const char *const speciesNames[493] = {
    "Bulbasaur", "Ivysaur", "Venusaur", "Charmander", "Charmeleon", "Charizard",
    "Squirtle", "Wartortle", "Blastoise", "Caterpie", "Metapod", "Butterfree",
    "Weedle", "Kakuna", "Beedrill", "Pidgey", "Pidgeotto", "Pidgeot",
    "Rattata", "Raticate", "Spearow", "Fearow", "Ekans", "Arbok",
    "Pikachu", "Raichu", "Sandshrew", "Sandslash", "Nidoran (F)", "Nidorina",
    "Nidoqueen", "Nidoran (M)", "Nidorino", "Nidoking", "Clefairy", "Clefable",
    "Vulpix", "Ninetales", "Jigglypuff", "Wigglytuff", "Zubat", "Golbat",
    "Oddish", "Gloom", "Vileplume", "Paras", "Parasect", "Venonat",
    "Venomoth", "Diglett", "Dugtrio", "Meowth", "Persian", "Psyduck",
    "Golduck", "Mankey", "Primeape", "Growlithe", "Arcanine", "Poliwag",
    "Poliwhirl", "Poliwrath", "Abra", "Kadabra", "Alakazam", "Machop",
    "Machoke", "Machamp", "Bellsprout", "Weepinbell", "Victreebel", "Tentacool",
    "Tentacruel", "Geodude", "Graveler", "Golem", "Ponyta", "Rapidash",
    "Slowpoke", "Slowbro", "Magnemite", "Magneton", "Farfetch'd", "Doduo",
    "Dodrio", "Seel", "Dewgong", "Grimer", "Muk", "Shellder",
    "Cloyster", "Gastly", "Haunter", "Gengar", "Onix", "Drowzee",
    "Hypno", "Krabby", "Kingler", "Voltorb", "Electrode", "Exeggcute",
    "Exeggutor", "Cubone", "Marowak", "Hitmonlee", "Hitmonchan", "Lickitung",
    "Koffing", "Weezing", "Rhyhorn", "Rhydon", "Chansey", "Tangela",
    "Kangaskhan", "Horsea", "Seadra", "Goldeen", "Seaking", "Staryu",
    "Starmie", "Mr. Mime", "Scyther", "Jynx", "Electabuzz", "Magmar",
    "Pinsir", "Tauros", "Magikarp", "Gyarados", "Lapras", "Ditto",
    "Eevee", "Vaporeon", "Jolteon", "Flareon", "Porygon", "Omanyte",
    "Omastar", "Kabuto", "Kabutops", "Aerodactyl", "Snorlax", "Articuno",
    "Zapdos", "Moltres", "Dratini", "Dragonair", "Dragonite", "Mewtwo",
    "Mew", "Chikorita", "Bayleef", "Meganium", "Cyndaquil", "Quilava",
    "Typhlosion", "Totodile", "Croconaw", "Feraligatr", "Sentret", "Furret",
    "Hoothoot", "Noctowl", "Ledyba", "Ledian", "Spinarak", "Ariados",
    "Crobat", "Chinchou", "Lanturn", "Pichu", "Cleffa", "Igglybuff",
    "Togepi", "Togetic", "Natu", "Xatu", "Mareep", "Flaaffy",
    "Ampharos", "Bellossom", "Marill", "Azumarill", "Sudowoodo", "Politoed",
    "Hoppip", "Skiploom", "Jumpluff", "Aipom", "Sunkern", "Sunflora",
    "Yanma", "Wooper", "Quagsire", "Espeon", "Umbreon", "Murkrow",
    "Slowking", "Misdreavus", "Unown", "Wobbuffet", "Girafarig", "Pineco",
    "Forretress", "Dunsparce", "Gligar", "Steelix", "Snubbull", "Granbull",
    "Qwilfish", "Scizor", "Shuckle", "Heracross", "Sneasel", "Teddiursa",
    "Ursaring", "Slugma", "Magcargo", "Swinub", "Piloswine", "Corsola",
    "Remoraid", "Octillery", "Delibird", "Mantine", "Skarmory", "Houndour",
    "Houndoom", "Kingdra", "Phanpy", "Donphan", "Porygon2", "Stantler",
    "Smeargle", "Tyrogue", "Hitmontop", "Smoochum", "Elekid", "Magby",
    "Miltank", "Blissey", "Raikou", "Entei", "Suicune", "Larvitar",
    "Pupitar", "Tyranitar", "Lugia", "Ho-Oh", "Celebi", "Treecko",
    "Grovyle", "Sceptile", "Torchic", "Combusken", "Blaziken", "Mudkip",
    "Marshtomp", "Swampert", "Poochyena", "Mightyena", "Zigzagoon", "Linoone",
    "Wurmple", "Silcoon", "Beautifly", "Cascoon", "Dustox", "Lotad",
    "Lombre", "Ludicolo", "Seedot", "Nuzleaf", "Shiftry", "Taillow",
    "Swellow", "Wingull", "Pelipper", "Ralts", "Kirlia", "Gardevoir",
    "Surskit", "Masquerain", "Shroomish", "Breloom", "Slakoth", "Vigoroth",
    "Slaking", "Nincada", "Ninjask", "Shedinja", "Whismur", "Loudred",
    "Exploud", "Makuhita", "Hariyama", "Azurill", "Nosepass", "Skitty",
    "Delcatty", "Sableye", "Mawile", "Aron", "Lairon", "Aggron",
    "Meditite", "Medicham", "Electrike", "Manectric", "Plusle", "Minun",
    "Volbeat", "Illumise", "Roselia", "Gulpin", "Swalot", "Carvanha",
    "Sharpedo", "Wailmer", "Wailord", "Numel", "Camerupt", "Torkoal",
    "Spoink", "Grumpig", "Spinda", "Trapinch", "Vibrava", "Flygon",
    "Cacnea", "Cacturne", "Swablu", "Altaria", "Zangoose", "Seviper",
    "Lunatone", "Solrock", "Barboach", "Whiscash", "Corphish", "Crawdaunt",
    "Baltoy", "Claydol", "Lileep", "Cradily", "Anorith", "Armaldo",
    "Feebas", "Milotic", "Castform", "Kecleon", "Shuppet", "Banette",
    "Duskull", "Dusclops", "Tropius", "Chimecho", "Absol", "Wynaut",
    "Snorunt", "Glalie", "Spheal", "Sealeo", "Walrein", "Clamperl",
    "Huntail", "Gorebyss", "Relicanth", "Luvdisc", "Bagon", "Shelgon",
    "Salamence", "Beldum", "Metang", "Metagross", "Regirock", "Regice",
    "Registeel", "Latias", "Latios", "Kyogre", "Groudon", "Rayquaza",
    "Jirachi", "Deoxys", "Turtwig", "Grotle", "Torterra", "Chimchar",
    "Monferno", "Infernape", "Piplup", "Prinplup", "Empoleon", "Starly",
    "Staravia", "Staraptor", "Bidoof", "Bibarel", "Kricketot", "Kricketune",
    "Shinx", "Luxio", "Luxray", "Budew", "Roserade", "Cranidos",
    "Rampardos", "Shieldon", "Bastiodon", "Burmy", "Wormadam", "Mothim",
    "Combee", "Vespiquen", "Pachirisu", "Buizel", "Floatzel", "Cherubi",
    "Cherrim", "Shellos", "Gastrodon", "Ambipom", "Drifloon", "Drifblim",
    "Buneary", "Lopunny", "Mismagius", "Honchkrow", "Glameow", "Purugly",
    "Chingling", "Stunky", "Skuntank", "Bronzor", "Bronzong", "Bonsly",
    "Mime Jr.", "Happiny", "Chatot", "Spiritomb", "Gible", "Gabite",
    "Garchomp", "Munchlax", "Riolu", "Lucario", "Hippopotas", "Hippowdon",
    "Skorupi", "Drapion", "Croagunk", "Toxicroak", "Carnivine", "Finneon",
    "Lumineon", "Mantyke", "Snover", "Abomasnow", "Weavile", "Magnezone",
    "Lickilicky", "Rhyperior", "Tangrowth", "Electivire", "Magmortar", "Togekiss",
    "Yanmega", "Leafeon", "Glaceon", "Gliscor", "Mamoswine", "Porygon-Z",
    "Gallade", "Probopass", "Dusknoir", "Froslass", "Rotom", "Uxie",
    "Mesprit", "Azelf", "Dialga", "Palkia", "Heatran", "Regigigas",
    "Giratina", "Cresselia", "Phione", "Manaphy", "Darkrai", "Shaymin",
    "Arceus",
};
static const char *dexNameOf(int sp) {
    return (sp >= 1 && sp <= 493) ? speciesNames[sp - 1] : NULL;
}
static int dexOf(const char *nm) {
    for (int i = 0; i != DEXTAB_N; i++) if (strcmp(dexTab[i].name, nm) == 0) return dexTab[i].dex;
    if (strncmp(nm, "Shellos", 7) == 0) return 422;
    return 0;
}
/* Generation 4 types of every species 1-493 (index into typeNames, 255 = none) */
static const unsigned char typeTab[493][2] = {
    {11,3}, {11,3}, {11,3}, {9,255}, {9,255}, {9,2}, {10,255}, {10,255},
    {10,255}, {6,255}, {6,255}, {6,2}, {6,3}, {6,3}, {6,3}, {0,2},
    {0,2}, {0,2}, {0,255}, {0,255}, {0,2}, {0,2}, {3,255}, {3,255},
    {12,255}, {12,255}, {4,255}, {4,255}, {3,255}, {3,255}, {3,4}, {3,255},
    {3,255}, {3,4}, {0,255}, {0,255}, {9,255}, {9,255}, {0,255}, {0,255},
    {3,2}, {3,2}, {11,3}, {11,3}, {11,3}, {6,11}, {6,11}, {6,3},
    {6,3}, {4,255}, {4,255}, {0,255}, {0,255}, {10,255}, {10,255}, {1,255},
    {1,255}, {9,255}, {9,255}, {10,255}, {10,255}, {10,1}, {13,255}, {13,255},
    {13,255}, {1,255}, {1,255}, {1,255}, {11,3}, {11,3}, {11,3}, {10,3},
    {10,3}, {5,4}, {5,4}, {5,4}, {9,255}, {9,255}, {10,13}, {10,13},
    {12,8}, {12,8}, {0,2}, {0,2}, {0,2}, {10,255}, {10,14}, {3,255},
    {3,255}, {10,255}, {10,14}, {7,3}, {7,3}, {7,3}, {5,4}, {13,255},
    {13,255}, {10,255}, {10,255}, {12,255}, {12,255}, {11,13}, {11,13}, {4,255},
    {4,255}, {1,255}, {1,255}, {0,255}, {3,255}, {3,255}, {4,5}, {4,5},
    {0,255}, {11,255}, {0,255}, {10,255}, {10,255}, {10,255}, {10,255}, {10,255},
    {10,13}, {13,255}, {6,2}, {14,13}, {12,255}, {9,255}, {6,255}, {0,255},
    {10,255}, {10,2}, {10,14}, {0,255}, {0,255}, {10,255}, {12,255}, {9,255},
    {0,255}, {5,10}, {5,10}, {5,10}, {5,10}, {5,2}, {0,255}, {14,2},
    {12,2}, {9,2}, {15,255}, {15,255}, {15,2}, {13,255}, {13,255}, {11,255},
    {11,255}, {11,255}, {9,255}, {9,255}, {9,255}, {10,255}, {10,255}, {10,255},
    {0,255}, {0,255}, {0,2}, {0,2}, {6,2}, {6,2}, {6,3}, {6,3},
    {3,2}, {10,12}, {10,12}, {12,255}, {0,255}, {0,255}, {0,255}, {0,2},
    {13,2}, {13,2}, {12,255}, {12,255}, {12,255}, {11,255}, {10,255}, {10,255},
    {5,255}, {10,255}, {11,2}, {11,2}, {11,2}, {0,255}, {11,255}, {11,255},
    {6,2}, {10,4}, {10,4}, {13,255}, {16,255}, {16,2}, {10,13}, {7,255},
    {13,255}, {13,255}, {0,13}, {6,255}, {6,8}, {0,255}, {4,2}, {8,4},
    {0,255}, {0,255}, {10,3}, {6,8}, {6,5}, {6,1}, {16,14}, {0,255},
    {0,255}, {9,255}, {9,5}, {14,4}, {14,4}, {10,5}, {10,255}, {10,255},
    {14,2}, {10,2}, {8,2}, {16,9}, {16,9}, {10,15}, {4,255}, {4,255},
    {0,255}, {0,255}, {0,255}, {1,255}, {1,255}, {14,13}, {12,255}, {9,255},
    {0,255}, {0,255}, {12,255}, {9,255}, {10,255}, {5,4}, {5,4}, {5,16},
    {13,2}, {9,2}, {13,11}, {11,255}, {11,255}, {11,255}, {9,255}, {9,1},
    {9,1}, {10,255}, {10,4}, {10,4}, {16,255}, {16,255}, {0,255}, {0,255},
    {6,255}, {6,255}, {6,2}, {6,255}, {6,3}, {10,11}, {10,11}, {10,11},
    {11,255}, {11,16}, {11,16}, {0,2}, {0,2}, {10,2}, {10,2}, {13,255},
    {13,255}, {13,255}, {6,10}, {6,2}, {11,255}, {11,1}, {0,255}, {0,255},
    {0,255}, {6,4}, {6,2}, {6,7}, {0,255}, {0,255}, {0,255}, {1,255},
    {1,255}, {0,255}, {5,255}, {0,255}, {0,255}, {16,7}, {8,255}, {8,5},
    {8,5}, {8,5}, {1,13}, {1,13}, {12,255}, {12,255}, {12,255}, {12,255},
    {6,255}, {6,255}, {11,3}, {3,255}, {3,255}, {10,16}, {10,16}, {10,255},
    {10,255}, {9,4}, {9,4}, {9,255}, {13,255}, {13,255}, {0,255}, {4,255},
    {4,15}, {4,15}, {11,255}, {11,16}, {0,2}, {15,2}, {0,255}, {3,255},
    {5,13}, {5,13}, {10,4}, {10,4}, {10,255}, {10,16}, {4,13}, {4,13},
    {5,11}, {5,11}, {5,6}, {5,6}, {10,255}, {10,255}, {0,255}, {0,255},
    {7,255}, {7,255}, {7,255}, {7,255}, {11,2}, {13,255}, {16,255}, {13,255},
    {14,255}, {14,255}, {14,10}, {14,10}, {14,10}, {10,255}, {10,255}, {10,255},
    {10,5}, {10,255}, {15,255}, {15,255}, {15,2}, {8,13}, {8,13}, {8,13},
    {5,255}, {14,255}, {8,255}, {15,13}, {15,13}, {10,255}, {4,255}, {15,2},
    {8,13}, {13,255}, {11,255}, {11,255}, {11,4}, {9,255}, {9,1}, {9,1},
    {10,255}, {10,255}, {10,8}, {0,2}, {0,2}, {0,2}, {0,255}, {0,10},
    {6,255}, {6,255}, {12,255}, {12,255}, {12,255}, {11,3}, {11,3}, {5,255},
    {5,255}, {5,8}, {5,8}, {6,255}, {6,11}, {6,2}, {6,2}, {6,2},
    {12,255}, {10,255}, {10,255}, {11,255}, {11,255}, {10,255}, {10,4}, {0,255},
    {7,2}, {7,2}, {0,255}, {0,255}, {7,255}, {16,2}, {0,255}, {0,255},
    {13,255}, {3,16}, {3,16}, {8,13}, {8,13}, {5,255}, {13,255}, {0,255},
    {0,2}, {7,16}, {15,4}, {15,4}, {15,4}, {0,255}, {1,255}, {1,8},
    {4,255}, {4,255}, {3,6}, {3,16}, {3,1}, {3,1}, {11,255}, {10,255},
    {10,255}, {10,2}, {11,14}, {11,14}, {16,14}, {12,8}, {0,255}, {4,5},
    {11,255}, {12,255}, {9,255}, {0,2}, {6,2}, {11,255}, {14,255}, {4,2},
    {14,4}, {0,255}, {13,1}, {5,8}, {7,255}, {14,7}, {12,7}, {13,255},
    {13,255}, {13,255}, {8,15}, {10,15}, {9,8}, {0,255}, {7,15}, {13,255},
    {10,255}, {10,255}, {16,255}, {11,255}, {0,255},
};
static const char *typeNames[17] = { "Normal", "Fighting", "Flying", "Poison", "Ground", "Rock", "Bug", "Ghost", "Steel", "Fire", "Water", "Grass", "Electric", "Psychic", "Ice", "Dragon", "Dark" };

/* 1 if the species shares a type with the course's adventure types (the type bonus) */
static int typeBonusFor(int species, int ci) {
    if (species < 1 || species > 493 || ci < 0 || ci >= NUM_COURSES) return 0;
    for (int j = 0; j != 2; j++) {
        int t = typeTab[species - 1][j];
        if (t < 17 && strstr(courses[ci].advTypes, typeNames[t])) return 1;
    }
    return 0;
}

/* copies what the cartridge knows into the app. Only ever adds: nothing is removed or locked. */
static void hgApply(const HgSave *o) {
    int nUnl = 0, nCaught = 0;
    planWatts = o->watts;
    histLog();
    for (int ci = 0; ci != NUM_COURSES && ci < 27; ci++)
        if (((o->bits >> ci) & 1) && !unlocked[ci]) { unlocked[ci] = 1; nUnl++; }
    memcpy(dexOwned, o->dex, sizeof(dexOwned));
    dexHave = 1;
    for (int k = 0; k != nNames[KIND_POKE]; k++) if (!dexHasSpecies(names[KIND_POKE][k])) nCaught++;
    rebuildVis();
    char w[24];
    fmtNum(w, sizeof(w), (double)o->watts);
    snprintf(syncMsg, sizeof(syncMsg), "Synced: %s W, +%d courses, %d not in Dex", w, nUnl, nCaught);
    syncMsg2[0] = 0;
    strollSp = o->species;
    strollShiny = o->species ? o->shiny : 0;
    strollCourse = (o->species && o->course >= 0 && o->course < NUM_COURSES && unlocked[o->course]) ? o->course : -1;
    if (o->species) {
        const char *nm = NULL;
        char tmp[16];
        nm = dexNameOf(o->species);
        if (!nm) { snprintf(tmp, sizeof(tmp), "#%d", o->species); nm = tmp; }
        if (o->course >= 0 && o->course < NUM_COURSES && unlocked[o->course]) {
            if (curRoute != o->course) startVisit(o->course);
            int bonus = typeBonusFor(o->species, o->course);
            if (bonus != advOn) toggleBonus();
            snprintf(syncMsg2, sizeof(syncMsg2), "On stroll: %s at %s (bonus %s)", nm, courses[o->course].name, bonus ? "ON" : "OFF");
        } else
            snprintf(syncMsg2, sizeof(syncMsg2), "On stroll: %s (course unknown)", nm);
    } else
        snprintf(syncMsg2, sizeof(syncMsg2), "No Pokemon is on a stroll");
    saveGame();
    statusMsg = syncMsg;
}

/* ----- card SPI read (flash save chips only) ----- */
static Result spiXfer(int ir, void *cmd, u32 cmdSize, void *ans, u32 ansSize) {
    u8 t4 = pxiDevMakeTransferOption(BAUDRATE_4MHZ, BUSMODE_1BIT), t1 = pxiDevMakeTransferOption(BAUDRATE_1MHZ, BUSMODE_1BIT);
    u64 waitOp = pxiDevMakeWaitOperation(WAIT_NONE, DEASSERT_NONE, 0);
    u64 hf = 0;
    PXIDEV_SPIBuffer head = { &hf, ir ? 1U : 0U, ir ? t1 : t4, waitOp };
    PXIDEV_SPIBuffer c = { cmd, cmdSize, t4, waitOp };
    PXIDEV_SPIBuffer a = { ans, ansSize, t4, waitOp };
    PXIDEV_SPIBuffer n = { NULL, 0U, t4, waitOp };
    PXIDEV_SPIBuffer foot = { &hf, 0U, t4, waitOp };
    return PXIDEV_SPIMultiWriteRead(&head, &c, &a, &n, &n, &foot);
}

static int spiWaitIdle(int ir) {
    for (int i = 0; i != 1000; i++) {
        u8 cmd = 5, sr = 0xFF;
        if (R_FAILED(spiXfer(ir, &cmd, 1, &sr, 1))) return 0;
        if (!(sr & 1)) return 1;
    }
    return 0;
}

static const char *const itemNames[537] = {
    "None", "Master Ball", "Ultra Ball", "Great Ball", "Poke Ball", "Safari Ball",
    "Net Ball", "Dive Ball", "Nest Ball", "Repeat Ball", "Timer Ball", "Luxury Ball",
    "Premier Ball", "Dusk Ball", "Heal Ball", "Quick Ball", "Cherish Ball", "Potion",
    "Antidote", "Burn Heal", "Ice Heal", "Awakening", "Paralyze Heal", "Full Restore",
    "Max Potion", "Hyper Potion", "Super Potion", "Full Heal", "Revive", "Max Revive",
    "Fresh Water", "Soda Pop", "Lemonade", "Moomoo Milk", "Energy Powder", "Energy Root",
    "Heal Powder", "Revival Herb", "Ether", "Max Ether", "Elixir", "Max Elixir",
    "Lava Cookie", "Berry Juice", "Sacred Ash", "HP Up", "Protein", "Iron",
    "Carbos", "Calcium", "Rare Candy", "PP Up", "Zinc", "PP Max",
    "Old Gateau", "Guard Spec.", "Dire Hit", "X Attack", "X Defense", "X Speed",
    "X Accuracy", "X Sp. Atk", "X Sp. Def", "Poke Doll", "Fluffy Tail", "Blue Flute",
    "Yellow Flute", "Red Flute", "Black Flute", "White Flute", "Shoal Salt", "Shoal Shell",
    "Red Shard", "Blue Shard", "Yellow Shard", "Green Shard", "Super Repel", "Max Repel",
    "Escape Rope", "Repel", "Sun Stone", "Moon Stone", "Fire Stone", "Thunder Stone",
    "Water Stone", "Leaf Stone", "Tiny Mushroom", "Big Mushroom", "Pearl", "Big Pearl",
    "Stardust", "Star Piece", "Nugget", "Heart Scale", "Honey", "Growth Mulch",
    "Damp Mulch", "Stable Mulch", "Gooey Mulch", "Root Fossil", "Claw Fossil", "Helix Fossil",
    "Dome Fossil", "Old Amber", "Armor Fossil", "Skull Fossil", "Rare Bone", "Shiny Stone",
    "Dusk Stone", "Dawn Stone", "Oval Stone", "Odd Keystone", "Griseous Orb", "Tea",
    "???", "Autograph", "Douse Drive", "Shock Drive", "Burn Drive", "Chill Drive",
    "???", "Pokemon Box Link", "Medicine Pocket", "TM Case", "Candy Jar", "Power-Up Pocket",
    "Clothing Trunk", "Catching Pocket", "Battle Pocket", "???", "???", "???",
    "???", "???", "Sweet Heart", "Adamant Orb", "Lustrous Orb", "Greet Mail",
    "Favored Mail", "RSVP Mail", "Thanks Mail", "Inquiry Mail", "Like Mail", "Reply Mail",
    "Bridge Mail S", "Bridge Mail D", "Bridge Mail T", "Bridge Mail V", "Bridge Mail M", "Cheri Berry",
    "Chesto Berry", "Pecha Berry", "Rawst Berry", "Aspear Berry", "Leppa Berry", "Oran Berry",
    "Persim Berry", "Lum Berry", "Sitrus Berry", "Figy Berry", "Wiki Berry", "Mago Berry",
    "Aguav Berry", "Iapapa Berry", "Razz Berry", "Bluk Berry", "Nanab Berry", "Wepear Berry",
    "Pinap Berry", "Pomeg Berry", "Kelpsy Berry", "Qualot Berry", "Hondew Berry", "Grepa Berry",
    "Tamato Berry", "Cornn Berry", "Magost Berry", "Rabuta Berry", "Nomel Berry", "Spelon Berry",
    "Pamtre Berry", "Watmel Berry", "Durin Berry", "Belue Berry", "Occa Berry", "Passho Berry",
    "Wacan Berry", "Rindo Berry", "Yache Berry", "Chople Berry", "Kebia Berry", "Shuca Berry",
    "Coba Berry", "Payapa Berry", "Tanga Berry", "Charti Berry", "Kasib Berry", "Haban Berry",
    "Colbur Berry", "Babiri Berry", "Chilan Berry", "Liechi Berry", "Ganlon Berry", "Salac Berry",
    "Petaya Berry", "Apicot Berry", "Lansat Berry", "Starf Berry", "Enigma Berry", "Micle Berry",
    "Custap Berry", "Jaboca Berry", "Rowap Berry", "Bright Powder", "White Herb", "Macho Brace",
    "Exp. Share", "Quick Claw", "Soothe Bell", "Mental Herb", "Choice Band", "King's Rock",
    "Silver Powder", "Amulet Coin", "Cleanse Tag", "Soul Dew", "Deep Sea Tooth", "Deep Sea Scale",
    "Smoke Ball", "Everstone", "Focus Band", "Lucky Egg", "Scope Lens", "Metal Coat",
    "Leftovers", "Dragon Scale", "Light Ball", "Soft Sand", "Hard Stone", "Miracle Seed",
    "Black Glasses", "Black Belt", "Magnet", "Mystic Water", "Sharp Beak", "Poison Barb",
    "Never-Melt Ice", "Spell Tag", "Twisted Spoon", "Charcoal", "Dragon Fang", "Silk Scarf",
    "Upgrade", "Shell Bell", "Sea Incense", "Lax Incense", "Lucky Punch", "Metal Powder",
    "Thick Club", "Leek", "Red Scarf", "Blue Scarf", "Pink Scarf", "Green Scarf",
    "Yellow Scarf", "Wide Lens", "Muscle Band", "Wise Glasses", "Expert Belt", "Light Clay",
    "Life Orb", "Power Herb", "Toxic Orb", "Flame Orb", "Quick Powder", "Focus Sash",
    "Zoom Lens", "Metronome", "Iron Ball", "Lagging Tail", "Destiny Knot", "Black Sludge",
    "Icy Rock", "Smooth Rock", "Heat Rock", "Damp Rock", "Grip Claw", "Choice Scarf",
    "Sticky Barb", "Power Bracer", "Power Belt", "Power Lens", "Power Band", "Power Anklet",
    "Power Weight", "Shed Shell", "Big Root", "Choice Specs", "Flame Plate", "Splash Plate",
    "Zap Plate", "Meadow Plate", "Icicle Plate", "Fist Plate", "Toxic Plate", "Earth Plate",
    "Sky Plate", "Mind Plate", "Insect Plate", "Stone Plate", "Spooky Plate", "Draco Plate",
    "Dread Plate", "Iron Plate", "Odd Incense", "Rock Incense", "Full Incense", "Wave Incense",
    "Rose Incense", "Luck Incense", "Pure Incense", "Protector", "Electirizer", "Magmarizer",
    "Dubious Disc", "Reaper Cloth", "Razor Claw", "Razor Fang", "TM01", "TM02",
    "TM03", "TM04", "TM05", "TM06", "TM07", "TM08",
    "TM09", "TM10", "TM11", "TM12", "TM13", "TM14",
    "TM15", "TM16", "TM17", "TM18", "TM19", "TM20",
    "TM21", "TM22", "TM23", "TM24", "TM25", "TM26",
    "TM27", "TM28", "TM29", "TM30", "TM31", "TM32",
    "TM33", "TM34", "TM35", "TM36", "TM37", "TM38",
    "TM39", "TM40", "TM41", "TM42", "TM43", "TM44",
    "TM45", "TM46", "TM47", "TM48", "TM49", "TM50",
    "TM51", "TM52", "TM53", "TM54", "TM55", "TM56",
    "TM57", "TM58", "TM59", "TM60", "TM61", "TM62",
    "TM63", "TM64", "TM65", "TM66", "TM67", "TM68",
    "TM69", "TM70", "TM71", "TM72", "TM73", "TM74",
    "TM75", "TM76", "TM77", "TM78", "TM79", "TM80",
    "TM81", "TM82", "TM83", "TM84", "TM85", "TM86",
    "TM87", "TM88", "TM89", "TM90", "TM91", "TM92",
    "HM01", "HM02", "HM03", "HM04", "HM05", "HM06",
    "???", "???", "Explorer Kit", "Loot Sack", "Rule Book", "Poke Radar",
    "Point Card", "Guidebook", "Sticker Case", "Fashion Case", "Sticker Bag", "Pal Pad",
    "Works Key", "Old Charm", "Galactic Key", "Red Chain", "Town Map", "Vs. Seeker",
    "Coin Case", "Old Rod", "Good Rod", "Super Rod", "Sprayduck", "Poffin Case",
    "Bike", "Suite Key", "Oak's Letter", "Lunar Feather", "Member Card", "Azure Flute",
    "S.S. Ticket", "Contest Pass", "Magma Stone", "Parcel", "Coupon 1", "Coupon 2",
    "Coupon 3", "Storage Key", "Secret Medicine", "Vs. Recorder", "Gracidea", "Secret Key",
    "Apricorn Box", "Unown Report", "Berry Pots", "Dowsing Machine", "Blue Card", "Slowpoke Tail",
    "Clear Bell", "Card Key", "Basement Key", "Squirt Bottle", "Red Scale", "Lost Item",
    "Pass", "Machine Part", "Silver Feather", "Rainbow Feather", "Mystery Egg", "Red Apricorn",
    "Blue Apricorn", "Yellow Apricorn", "Green Apricorn", "Pink Apricorn", "White Apricorn", "Black Apricorn",
    "Fast Ball", "Level Ball", "Lure Ball", "Heavy Ball", "Love Ball", "Friend Ball",
    "Moon Ball", "Sport Ball", "Park Ball", "Photo Album", "GB Sounds", "Tidal Bell",
    "Rage Candy Bar", "Data Card 01", "Data Card 02", "Data Card 03", "Data Card 04", "Data Card 05",
    "Data Card 06", "Data Card 07", "Data Card 08", "Data Card 09", "Data Card 10", "Data Card 11",
    "Data Card 12", "Data Card 13", "Data Card 14", "Data Card 15", "Data Card 16", "Data Card 17",
    "Data Card 18", "Data Card 19", "Data Card 20", "Data Card 21", "Data Card 22", "Data Card 23",
    "Data Card 24", "Data Card 25", "Data Card 26", "Data Card 27", "Jade Orb", "Lock Capsule",
    "Red Orb", "Blue Orb", "Enigma Stone",
};
static const char *const moveNames[468] = {
    "---", "Pound", "Karate Chop", "Double Slap", "Comet Punch", "Mega Punch",
    "Pay Day", "Fire Punch", "Ice Punch", "Thunder Punch", "Scratch", "Vise Grip",
    "Guillotine", "Razor Wind", "Swords Dance", "Cut", "Gust", "Wing Attack",
    "Whirlwind", "Fly", "Bind", "Slam", "Vine Whip", "Stomp",
    "Double Kick", "Mega Kick", "Jump Kick", "Rolling Kick", "Sand Attack", "Headbutt",
    "Horn Attack", "Fury Attack", "Horn Drill", "Tackle", "Body Slam", "Wrap",
    "Take Down", "Thrash", "Double-Edge", "Tail Whip", "Poison Sting", "Twineedle",
    "Pin Missile", "Leer", "Bite", "Growl", "Roar", "Sing",
    "Supersonic", "Sonic Boom", "Disable", "Acid", "Ember", "Flamethrower",
    "Mist", "Water Gun", "Hydro Pump", "Surf", "Ice Beam", "Blizzard",
    "Psybeam", "Bubble Beam", "Aurora Beam", "Hyper Beam", "Peck", "Drill Peck",
    "Submission", "Low Kick", "Counter", "Seismic Toss", "Strength", "Absorb",
    "Mega Drain", "Leech Seed", "Growth", "Razor Leaf", "Solar Beam", "Poison Powder",
    "Stun Spore", "Sleep Powder", "Petal Dance", "String Shot", "Dragon Rage", "Fire Spin",
    "Thunder Shock", "Thunderbolt", "Thunder Wave", "Thunder", "Rock Throw", "Earthquake",
    "Fissure", "Dig", "Toxic", "Confusion", "Psychic", "Hypnosis",
    "Meditate", "Agility", "Quick Attack", "Rage", "Teleport", "Night Shade",
    "Mimic", "Screech", "Double Team", "Recover", "Harden", "Minimize",
    "Smokescreen", "Confuse Ray", "Withdraw", "Defense Curl", "Barrier", "Light Screen",
    "Haze", "Reflect", "Focus Energy", "Bide", "Metronome", "Mirror Move",
    "Self-Destruct", "Egg Bomb", "Lick", "Smog", "Sludge", "Bone Club",
    "Fire Blast", "Waterfall", "Clamp", "Swift", "Skull Bash", "Spike Cannon",
    "Constrict", "Amnesia", "Kinesis", "Soft-Boiled", "High Jump Kick", "Glare",
    "Dream Eater", "Poison Gas", "Barrage", "Leech Life", "Lovely Kiss", "Sky Attack",
    "Transform", "Bubble", "Dizzy Punch", "Spore", "Flash", "Psywave",
    "Splash", "Acid Armor", "Crabhammer", "Explosion", "Fury Swipes", "Bonemerang",
    "Rest", "Rock Slide", "Hyper Fang", "Sharpen", "Conversion", "Tri Attack",
    "Super Fang", "Slash", "Substitute", "Struggle", "Sketch", "Triple Kick",
    "Thief", "Spider Web", "Mind Reader", "Nightmare", "Flame Wheel", "Snore",
    "Curse", "Flail", "Conversion 2", "Aeroblast", "Cotton Spore", "Reversal",
    "Spite", "Powder Snow", "Protect", "Mach Punch", "Scary Face", "Feint Attack",
    "Sweet Kiss", "Belly Drum", "Sludge Bomb", "Mud-Slap", "Octazooka", "Spikes",
    "Zap Cannon", "Foresight", "Destiny Bond", "Perish Song", "Icy Wind", "Detect",
    "Bone Rush", "Lock-On", "Outrage", "Sandstorm", "Giga Drain", "Endure",
    "Charm", "Rollout", "False Swipe", "Swagger", "Milk Drink", "Spark",
    "Fury Cutter", "Steel Wing", "Mean Look", "Attract", "Sleep Talk", "Heal Bell",
    "Return", "Present", "Frustration", "Safeguard", "Pain Split", "Sacred Fire",
    "Magnitude", "Dynamic Punch", "Megahorn", "Dragon Breath", "Baton Pass", "Encore",
    "Pursuit", "Rapid Spin", "Sweet Scent", "Iron Tail", "Metal Claw", "Vital Throw",
    "Morning Sun", "Synthesis", "Moonlight", "Hidden Power", "Cross Chop", "Twister",
    "Rain Dance", "Sunny Day", "Crunch", "Mirror Coat", "Psych Up", "Extreme Speed",
    "Ancient Power", "Shadow Ball", "Future Sight", "Rock Smash", "Whirlpool", "Beat Up",
    "Fake Out", "Uproar", "Stockpile", "Spit Up", "Swallow", "Heat Wave",
    "Hail", "Torment", "Flatter", "Will-O-Wisp", "Memento", "Facade",
    "Focus Punch", "Smelling Salts", "Follow Me", "Nature Power", "Charge", "Taunt",
    "Helping Hand", "Trick", "Role Play", "Wish", "Assist", "Ingrain",
    "Superpower", "Magic Coat", "Recycle", "Revenge", "Brick Break", "Yawn",
    "Knock Off", "Endeavor", "Eruption", "Skill Swap", "Imprison", "Refresh",
    "Grudge", "Snatch", "Secret Power", "Dive", "Arm Thrust", "Camouflage",
    "Tail Glow", "Luster Purge", "Mist Ball", "Feather Dance", "Teeter Dance", "Blaze Kick",
    "Mud Sport", "Ice Ball", "Needle Arm", "Slack Off", "Hyper Voice", "Poison Fang",
    "Crush Claw", "Blast Burn", "Hydro Cannon", "Meteor Mash", "Astonish", "Weather Ball",
    "Aromatherapy", "Fake Tears", "Air Cutter", "Overheat", "Odor Sleuth", "Rock Tomb",
    "Silver Wind", "Metal Sound", "Grass Whistle", "Tickle", "Cosmic Power", "Water Spout",
    "Signal Beam", "Shadow Punch", "Extrasensory", "Sky Uppercut", "Sand Tomb", "Sheer Cold",
    "Muddy Water", "Bullet Seed", "Aerial Ace", "Icicle Spear", "Iron Defense", "Block",
    "Howl", "Dragon Claw", "Frenzy Plant", "Bulk Up", "Bounce", "Mud Shot",
    "Poison Tail", "Covet", "Volt Tackle", "Magical Leaf", "Water Sport", "Calm Mind",
    "Leaf Blade", "Dragon Dance", "Rock Blast", "Shock Wave", "Water Pulse", "Doom Desire",
    "Psycho Boost", "Roost", "Gravity", "Miracle Eye", "Wake-Up Slap", "Hammer Arm",
    "Gyro Ball", "Healing Wish", "Brine", "Natural Gift", "Feint", "Pluck",
    "Tailwind", "Acupressure", "Metal Burst", "U-turn", "Close Combat", "Payback",
    "Assurance", "Embargo", "Fling", "Psycho Shift", "Trump Card", "Heal Block",
    "Wring Out", "Power Trick", "Gastro Acid", "Lucky Chant", "Me First", "Copycat",
    "Power Swap", "Guard Swap", "Punishment", "Last Resort", "Worry Seed", "Sucker Punch",
    "Toxic Spikes", "Heart Swap", "Aqua Ring", "Magnet Rise", "Flare Blitz", "Force Palm",
    "Aura Sphere", "Rock Polish", "Poison Jab", "Dark Pulse", "Night Slash", "Aqua Tail",
    "Seed Bomb", "Air Slash", "X-Scissor", "Bug Buzz", "Dragon Pulse", "Dragon Rush",
    "Power Gem", "Drain Punch", "Vacuum Wave", "Focus Blast", "Energy Ball", "Brave Bird",
    "Earth Power", "Switcheroo", "Giga Impact", "Nasty Plot", "Bullet Punch", "Avalanche",
    "Ice Shard", "Shadow Claw", "Thunder Fang", "Ice Fang", "Fire Fang", "Shadow Sneak",
    "Mud Bomb", "Psycho Cut", "Zen Headbutt", "Mirror Shot", "Flash Cannon", "Rock Climb",
    "Defog", "Trick Room", "Draco Meteor", "Discharge", "Lava Plume", "Leaf Storm",
    "Power Whip", "Rock Wrecker", "Cross Poison", "Gunk Shot", "Iron Head", "Magnet Bomb",
    "Stone Edge", "Captivate", "Stealth Rock", "Grass Knot", "Chatter", "Judgment",
    "Bug Bite", "Charge Beam", "Wood Hammer", "Aqua Jet", "Attack Order", "Defend Order",
    "Heal Order", "Head Smash", "Double Hit", "Roar of Time", "Spacial Rend", "Lunar Dance",
    "Crush Grip", "Magma Storm", "Dark Void", "Seed Flare", "Ominous Wind", "Shadow Force",
};

/* ---------- Game save info page ----------
   The newest copies of the cartridge's General and Storage blocks are kept in
   sdmc:/3ds/pokewalker/cart.sav after every cartridge sync, so this page works without the cartridge.
   Layouts: PKHeX / Project Pokemon HG/SS save structure. */
#define SV_STO_OFF   0xF700
#define SV_STO_SIZE  0x12310
#define SV_FILE      SAVE_DIR "/cart.sav"
#define SV_HOF_OFF   0x23000      /* Hall of Fame block (one copy per partition) */
#define SV_HOF_SIZE  0x2AC0
static int svBoxOk = 0;
static unsigned char *svHof = NULL;   /* Hall of Fame block, NULL when it could not be read */

static int hofBlockOk(const unsigned char *g) {
    return crc16ccitt(g, SV_HOF_SIZE - 0x10) == rd16(g + SV_HOF_SIZE - 2);
}

static int stoBlockOk(const unsigned char *g) {
    return crc16ccitt(g, SV_STO_SIZE - 0x10) == rd16(g + SV_STO_SIZE - 2);
}

static void svFree(void) { free(svGen); free(svSto); free(svHof); svGen = svSto = svHof = NULL; svBoxOk = 0; }

/* stores copies of the active blocks and writes them to the SD card */
static void svStore(const unsigned char *gen, const unsigned char *sto, const unsigned char *hof) {
    svFree();
    svGen = (unsigned char *)malloc(HG_GEN);
    if (!svGen) return;
    memcpy(svGen, gen, HG_GEN);
    if (sto) {
        svSto = (unsigned char *)malloc(SV_STO_SIZE);
        if (svSto) { memcpy(svSto, sto, SV_STO_SIZE); svBoxOk = 1; }
    }
    if (hof) {
        svHof = (unsigned char *)malloc(SV_HOF_SIZE);
        if (svHof) memcpy(svHof, hof, SV_HOF_SIZE);
    }
    mkdir(SAVE_ROOT "/3ds", 0777);
    mkdir(SAVE_DIR, 0777);
    FILE *f = fopen(SV_FILE, "wb");
    if (!f) return;
    unsigned char hd[8] = { 'P', 'W', 'C', '1', (unsigned char)svBoxOk, (unsigned char)(svHof != NULL), 0, 0 };
    int ok = fwrite(hd, 1, 8, f) == 8 && fwrite(svGen, 1, HG_GEN, f) == HG_GEN;
    if (ok && svBoxOk) ok = fwrite(svSto, 1, SV_STO_SIZE, f) == SV_STO_SIZE;
    if (ok && svHof) ok = fwrite(svHof, 1, SV_HOF_SIZE, f) == SV_HOF_SIZE;
    fclose(f);
    (void)ok;
}

static void svLoad(void) {
    svFree();
    FILE *f = fopen(SV_FILE, "rb");
    if (!f) return;
    unsigned char hd[8];
    unsigned char *g = (unsigned char *)malloc(HG_GEN);
    if (g && fread(hd, 1, 8, f) == 8 && memcmp(hd, "PWC1", 4) == 0 && fread(g, 1, HG_GEN, f) == HG_GEN && hgBlockOk(g)) {
        svGen = g;
        if (hd[4]) {
            unsigned char *s = (unsigned char *)malloc(SV_STO_SIZE);
            if (s && fread(s, 1, SV_STO_SIZE, f) == SV_STO_SIZE) { svSto = s; svBoxOk = 1; }
            else free(s);
        }
        if (hd[5] && svBoxOk) {
            unsigned char *h = (unsigned char *)malloc(SV_HOF_SIZE);
            if (h && fread(h, 1, SV_HOF_SIZE, f) == SV_HOF_SIZE) svHof = h;
            else free(h);
        }
    } else free(g);
    fclose(f);
}

static const char *const abilityNames[319] = {
    "",
    "Stench",
    "Drizzle",
    "Speed Boost",
    "Battle Armor",
    "Sturdy",
    "Damp",
    "Limber",
    "Sand Veil",
    "Static",
    "Volt Absorb",
    "Water Absorb",
    "Oblivious",
    "Cloud Nine",
    "Compound Eyes",
    "Insomnia",
    "Color Change",
    "Immunity",
    "Flash Fire",
    "Shield Dust",
    "Own Tempo",
    "Suction Cups",
    "Intimidate",
    "Shadow Tag",
    "Rough Skin",
    "Wonder Guard",
    "Levitate",
    "Effect Spore",
    "Synchronize",
    "Clear Body",
    "Natural Cure",
    "Lightning Rod",
    "Serene Grace",
    "Swift Swim",
    "Chlorophyll",
    "Illuminate",
    "Trace",
    "Huge Power",
    "Poison Point",
    "Inner Focus",
    "Magma Armor",
    "Water Veil",
    "Magnet Pull",
    "Soundproof",
    "Rain Dish",
    "Sand Stream",
    "Pressure",
    "Thick Fat",
    "Early Bird",
    "Flame Body",
    "Run Away",
    "Keen Eye",
    "Hyper Cutter",
    "Pickup",
    "Truant",
    "Hustle",
    "Cute Charm",
    "Plus",
    "Minus",
    "Forecast",
    "Sticky Hold",
    "Shed Skin",
    "Guts",
    "Marvel Scale",
    "Liquid Ooze",
    "Overgrow",
    "Blaze",
    "Torrent",
    "Swarm",
    "Rock Head",
    "Drought",
    "Arena Trap",
    "Vital Spirit",
    "White Smoke",
    "Pure Power",
    "Shell Armor",
    "Air Lock",
    "Tangled Feet",
    "Motor Drive",
    "Rivalry",
    "Steadfast",
    "Snow Cloak",
    "Gluttony",
    "Anger Point",
    "Unburden",
    "Heatproof",
    "Simple",
    "Dry Skin",
    "Download",
    "Iron Fist",
    "Poison Heal",
    "Adaptability",
    "Skill Link",
    "Hydration",
    "Solar Power",
    "Quick Feet",
    "Normalize",
    "Sniper",
    "Magic Guard",
    "No Guard",
    "Stall",
    "Technician",
    "Leaf Guard",
    "Klutz",
    "Mold Breaker",
    "Super Luck",
    "Aftermath",
    "Anticipation",
    "Forewarn",
    "Unaware",
    "Tinted Lens",
    "Filter",
    "Slow Start",
    "Scrappy",
    "Storm Drain",
    "Ice Body",
    "Solid Rock",
    "Snow Warning",
    "Honey Gather",
    "Frisk",
    "Reckless",
    "Multitype",
    "Flower Gift",
    "Bad Dreams",
    "Pickpocket",
    "Sheer Force",
    "Contrary",
    "Unnerve",
    "Defiant",
    "Defeatist",
    "Cursed Body",
    "Healer",
    "Friend Guard",
    "Weak Armor",
    "Heavy Metal",
    "Light Metal",
    "Multiscale",
    "Toxic Boost",
    "Flare Boost",
    "Harvest",
    "Telepathy",
    "Moody",
    "Overcoat",
    "Poison Touch",
    "Regenerator",
    "Big Pecks",
    "Sand Rush",
    "Wonder Skin",
    "Analytic",
    "Illusion",
    "Imposter",
    "Infiltrator",
    "Mummy",
    "Moxie",
    "Justified",
    "Rattled",
    "Magic Bounce",
    "Sap Sipper",
    "Prankster",
    "Sand Force",
    "Iron Barbs",
    "Zen Mode",
    "Victory Star",
    "Turboblaze",
    "Teravolt",
    "Aroma Veil",
    "Flower Veil",
    "Cheek Pouch",
    "Protean",
    "Fur Coat",
    "Magician",
    "Bulletproof",
    "Competitive",
    "Strong Jaw",
    "Refrigerate",
    "Sweet Veil",
    "Stance Change",
    "Gale Wings",
    "Mega Launcher",
    "Grass Pelt",
    "Symbiosis",
    "Tough Claws",
    "Pixilate",
    "Gooey",
    "Aerilate",
    "Parental Bond",
    "Dark Aura",
    "Fairy Aura",
    "Aura Break",
    "Primordial Sea",
    "Desolate Land",
    "Delta Stream",
    "Stamina",
    "Wimp Out",
    "Emergency Exit",
    "Water Compaction",
    "Merciless",
    "Shields Down",
    "Stakeout",
    "Water Bubble",
    "Steelworker",
    "Berserk",
    "Slush Rush",
    "Long Reach",
    "Liquid Voice",
    "Triage",
    "Galvanize",
    "Surge Surfer",
    "Schooling",
    "Disguise",
    "Battle Bond",
    "Power Construct",
    "Corrosion",
    "Comatose",
    "Queenly Majesty",
    "Innards Out",
    "Dancer",
    "Battery",
    "Fluffy",
    "Dazzling",
    "Soul-Heart",
    "Tangling Hair",
    "Receiver",
    "Power of Alchemy",
    "Beast Boost",
    "RKS System",
    "Electric Surge",
    "Psychic Surge",
    "Misty Surge",
    "Grassy Surge",
    "Full Metal Body",
    "Shadow Shield",
    "Prism Armor",
    "Neuroforce",
    "Intrepid Sword",
    "Dauntless Shield",
    "Libero",
    "Ball Fetch",
    "Cotton Down",
    "Propeller Tail",
    "Mirror Armor",
    "Gulp Missile",
    "Stalwart",
    "Steam Engine",
    "Punk Rock",
    "Sand Spit",
    "Ice Scales",
    "Ripen",
    "Ice Face",
    "Power Spot",
    "Mimicry",
    "Screen Cleaner",
    "Steely Spirit",
    "Perish Body",
    "Wandering Spirit",
    "Gorilla Tactics",
    "Neutralizing Gas",
    "Pastel Veil",
    "Hunger Switch",
    "Quick Draw",
    "Unseen Fist",
    "Curious Medicine",
    "Transistor",
    "Dragons Maw",
    "Chilling Neigh",
    "Grim Neigh",
    "As One",
    "As One",
    "Lingering Aroma",
    "Seed Sower",
    "Thermal Exchange",
    "Anger Shell",
    "Purifying Salt",
    "Well-Baked Body",
    "Wind Rider",
    "Guard Dog",
    "Rocky Payload",
    "Wind Power",
    "Zero to Hero",
    "Commander",
    "Electromorphosis",
    "Protosynthesis",
    "Quark Drive",
    "Good as Gold",
    "Vessel of Ruin",
    "Sword of Ruin",
    "Tablets of Ruin",
    "Beads of Ruin",
    "Orichalcum Pulse",
    "Hadron Engine",
    "Opportunist",
    "Cud Chew",
    "Sharpness",
    "Supreme Overlord",
    "Costar",
    "Toxic Debris",
    "Armor Tail",
    "Earth Eater",
    "Mycelium Might",
    "Hospitality",
    "Minds Eye",
    "Embody Aspect",
    "Embody Aspect",
    "Embody Aspect",
    "Embody Aspect",
    "Toxic Chain",
    "Supersweet Syrup",
    "Tera Shift",
    "Tera Shell",
    "Teraform Zero",
    "Poison Puppeteer",
    "Piercing Drill",
    "Dragonize",
    "Eelevate",
    "Mega Sol",
    "Fire Mane",
    "Spicy Spray",
    "Aura Guard",
    "Special Order"
};
static const char *const natureNames[25] = {
    "Hardy",
    "Lonely",
    "Brave",
    "Adamant",
    "Naughty",
    "Bold",
    "Docile",
    "Relaxed",
    "Impish",
    "Lax",
    "Timid",
    "Hasty",
    "Serious",
    "Jolly",
    "Naive",
    "Modest",
    "Mild",
    "Quiet",
    "Bashful",
    "Rash",
    "Calm",
    "Gentle",
    "Sassy",
    "Careful",
    "Quirky"
};
static const char *const locNames[235] = {
    "Mystery Zone",
    "Twinleaf Town",
    "Sandgem Town",
    "Floaroma Town",
    "Solaceon Town",
    "Celestic Town",
    "Jubilife City",
    "Canalave City",
    "Oreburgh City",
    "Eterna City",
    "Hearthome City",
    "Pastoria City",
    "Veilstone City",
    "Sunyshore City",
    "Snowpoint City",
    "Pokemon League",
    "Route 201",
    "Route 202",
    "Route 203",
    "Route 204",
    "Route 205",
    "Route 206",
    "Route 207",
    "Route 208",
    "Route 209",
    "Route 210",
    "Route 211",
    "Route 212",
    "Route 213",
    "Route 214",
    "Route 215",
    "Route 216",
    "Route 217",
    "Route 218",
    "Route 219",
    "Route 220",
    "Route 221",
    "Route 222",
    "Route 223",
    "Route 224",
    "Route 225",
    "Route 226",
    "Route 227",
    "Route 228",
    "Route 229",
    "Route 230",
    "Oreburgh Mine",
    "Valley Windworks",
    "Eterna Forest",
    "Fuego Ironworks",
    "Mt. Coronet",
    "Spear Pillar",
    "Great Marsh",
    "Solaceon Ruins",
    "Victory Road",
    "Pal Park",
    "Amity Square",
    "Ravaged Path",
    "Floaroma Meadow",
    "Oreburgh Gate",
    "Fullmoon Island",
    "Sendoff Spring",
    "Turnback Cave",
    "Flower Paradise",
    "Snowpoint Temple",
    "Wayward Cave",
    "Ruin Maniac Cave",
    "Maniac Tunnel",
    "Trophy Garden",
    "Iron Island",
    "Old Chateau",
    "Galactic HQ",
    "Verity Lakefront",
    "Valor Lakefront",
    "Acuity Lakefront",
    "Spring Path",
    "Lake Verity",
    "Lake Valor",
    "Lake Acuity",
    "Newmoon Island",
    "Battle Tower",
    "Fight Area",
    "Survival Area",
    "Resort Area",
    "Stark Mountain",
    "Seabreak Path",
    "Hall of Origin",
    "Verity Cavern",
    "Valor Cavern",
    "Acuity Cavern",
    "Jubilife TV",
    "Poketch Co.",
    "GTS",
    "Trainers School",
    "Mining Museum",
    "Flower Shop",
    "Cycle Shop",
    "Contest Hall",
    "Poffin House",
    "Foreign Building",
    "Pokemon Day Care",
    "Veilstone Store",
    "Game Corner",
    "Canalave Library",
    "Vista Lighthouse",
    "Sunyshore Market",
    "Pokemon Mansion",
    "Footstep House",
    "Cafe",
    "Grand Lake",
    "Restaurant",
    "Battle Park",
    "Battle Frontier",
    "Battle Factory",
    "Battle Castle",
    "Battle Arcade",
    "Battle Hall",
    "Distortion World",
    "Global Terminal",
    "Villa",
    "Battleground",
    "ROTOMs Room",
    "T.G. Eterna Bldg",
    "Iron Ruins",
    "Iceberg Ruins",
    "Rock Peak Ruins",
    "New Bark Town",
    "Cherrygrove City",
    "Violet City",
    "Azalea Town",
    "Cianwood City",
    "Goldenrod City",
    "Olivine City",
    "Ecruteak City",
    "Mahogany Town",
    "Lake of Rage",
    "Blackthorn City",
    "Mt. Silver",
    "Pallet Town",
    "Viridian City",
    "Pewter City",
    "Cerulean City",
    "Lavender Town",
    "Vermilion City",
    "Celadon City",
    "Fuchsia City",
    "Cinnabar Island",
    "Indigo Plateau",
    "Saffron City",
    "Route 1",
    "Route 2",
    "Route 3",
    "Route 4",
    "Route 5",
    "Route 6",
    "Route 7",
    "Route 8",
    "Route 9",
    "Route 10",
    "Route 11",
    "Route 12",
    "Route 13",
    "Route 14",
    "Route 15",
    "Route 16",
    "Route 17",
    "Route 18",
    "Route 19",
    "Route 20",
    "Route 21",
    "Route 22",
    "Route 23",
    "Route 24",
    "Route 25",
    "Route 26",
    "Route 27",
    "Route 28",
    "Route 29",
    "Route 30",
    "Route 31",
    "Route 32",
    "Route 33",
    "Route 34",
    "Route 35",
    "Route 36",
    "Route 37",
    "Route 38",
    "Route 39",
    "Route 40",
    "Route 41",
    "Route 42",
    "Route 43",
    "Route 44",
    "Route 45",
    "Route 46",
    "Route 47",
    "Route 48",
    "DIGLETTs Cave",
    "Mt. Moon",
    "Cerulean Cave",
    "Rock Tunnel",
    "Power Plant",
    "Safari Zone",
    "Seafoam Islands",
    "Sprout Tower",
    "Bell Tower",
    "Burned Tower",
    "National Park",
    "Radio Tower",
    "Ruins of Alph",
    "Union Cave",
    "SLOWPOKE Well",
    "Lighthouse",
    "Team Rocket HQ",
    "Ilex Forest",
    "Goldenrod Tunnel",
    "Mt. Mortar",
    "Ice Path",
    "Whirl Islands",
    "Mt. Silver Cave",
    "Dark Cave",
    "Victory Road",
    "Dragons Den",
    "Tohjo Falls",
    "Viridian Forest",
    "Pokeathlon Dome",
    "S.S. Aqua",
    "Safari Zone Gate",
    "Cliff Cave",
    "Frontier Access",
    "Bellchime Trail",
    "Sinjoh Ruins",
    "Embedded Tower",
    "Pokewalker",
    "Cliff Edge Gate"
};

/* --- Pokemon (PK4) --- */
typedef struct {
    int species, item, level, hp, maxhp, egg, shiny, ok;
    unsigned long exp, pid;
    int moves[4];
    char nick[24], ot[24];
    int nature, ability, friendship, iv[6], ev[6], tid, sid, ball, metLoc, metLv, gender;   /* gender: 0 male, 1 female, 2 none */
} Mon;

/* Gen 4 text -> plain ASCII (letters, digits and common punctuation; anything else becomes '?') */
static void g4text(const unsigned char *p, int nWords, char *out, int outN) {
    int n = 0;
    for (int i = 0; i != nWords && n < outN - 1; i++) {
        unsigned v = rd16(p + 2 * i);
        if (v == 0xFFFF || v == 0) break;
        char c = '?';
        if (v >= 0x121 && v <= 0x12A) c = (char)('0' + (v - 0x121));
        else if (v >= 0x12B && v <= 0x144) c = (char)('A' + (v - 0x12B));
        else if (v >= 0x145 && v <= 0x15E) c = (char)('a' + (v - 0x145));
        else if (v == 0x1DE) c = ' ';
        else if (v == 0x1AB) c = '!';
        else if (v == 0x1AC) c = '?';
        else if (v == 0x1AD) c = ',';
        else if (v == 0x1AE) c = '.';
        else if (v == 0x1B1) c = '/';
        else if (v == 0x1B3) c = '\'';
        else if (v == 0x1BE) c = '-';
        else if (v == 0x1BB || v == 0x246D) c = 'M';
        else if (v == 0x1BC || v == 0x246E) c = 'F';
        else if (v >= 0x160 && v <= 0x19F) c = 'e';
        out[n++] = c;
    }
    out[n] = 0;
}

static const char growthOf[] =
    "WWWWWWWWWMMMMMMWWWMMMMMMMMMMWWWWWWFFMMFFMMWWWMMMMMMMMMMMMSSW"
    "WWWWWWWWWWWSSWWWMMMMMMMMMMMMMSSWWWMMMMMMMSSMMMMMMMSSFMMMMMMS"
    "SMMMMMSSSSSMMMMMMMMMMSSSSSSSSSWWWWWWWWWWMMMMFFFFMSSMFFFFMMWW"
    "WWFFMWWWWFWWMMMMMWMFMMMMMMWMFFMMWSWMMMMSSFMMFSSSSMMMMSFMMMMM"
    "SFSSSSSSSSWWWWWWWWWWMMMMMMMMMWWWWWWWWMMSSSMMLLSSSEEEWWWLLFMF"
    "FWFSSSMMSSMMELWLLSSLLMMMFFFWWWWWEEELFFMMLLMMEEEEEEMWFFFFSFWM"
    "MMWWWEEESFSSSSSSSSSSSSSSSSWWWWWWWWWWWWMMWWWWWWWEEEEMMMWWMMMM"
    "MMMFLLMMFWFFFMMMMMMFWMSSSSWWSSSSMMSEESSSWMMSMMMFMMMWSMSMFMMS"
    "SSSSSSSSSSSWS";

/* experience needed for level n; g: S slow, M medium fast, F fast, W medium slow, E erratic, L fluctuating */
static long expForLevel(char g, long n) {
    long n3 = n * n * n;
    switch (g) {
    case 'F': return 4 * n3 / 5;
    case 'M': return n3;
    case 'W': return 6 * n3 / 5 - 15 * n * n + 100 * n - 140;
    case 'S': return 5 * n3 / 4;
    case 'E':
        if (n <= 50) return n3 * (100 - n) / 50;
        if (n <= 68) return n3 * (150 - n) / 100;
        if (n <= 98) return n3 * ((1911 - 10 * n) / 3) / 500;
        return n3 * (160 - n) / 100;
    default: /* L */
        if (n <= 15) return n3 * ((n + 1) / 3 + 24) / 50;
        if (n <= 35) return n3 * (n + 14) / 50;
        return n3 * (n / 2 + 32) / 50;
    }
}
static int levelFromExp(int species, unsigned long exp) {
    char g = (species >= 1 && species <= 493) ? growthOf[species - 1] : 'M';
    int lv = 1;
    for (int n = 2; n <= 100; n++) if ((long)exp >= expForLevel(g, n)) lv = n;
    return lv;
}

/* decodes a stored (136 byte) or party (236 byte) Pokemon. Returns 1 if it holds a valid Pokemon */
static int pk4Decode(const unsigned char *p, int party, Mon *m) {
    static const char *order[24] = { "ABCD","ABDC","ACBD","ACDB","ADBC","ADCB","BACD","BADC","BCAD","BCDA","BDAC","BDCA",
                                     "CABD","CADB","CBAD","CBDA","CDAB","CDBA","DABC","DACB","DBAC","DBCA","DCAB","DCBA" };
    memset(m, 0, sizeof(*m));
    unsigned long pid = rd32(p);
    unsigned cs = rd16(p + 6), sum = 0, w[64], pl[64];
    unsigned long s = cs;
    for (int i = 0; i != 64; i++) {
        s = (s * 0x41C64E6Dul + 0x6073ul) & 0xFFFFFFFFul;
        w[i] = rd16(p + 8 + 2 * i) ^ (unsigned)(s >> 16);
        sum = (sum + w[i]) & 0xFFFF;
    }
    if (sum != cs) return 0;
    int sv = (int)(((pid >> 13) & 31) % 24);
    for (int i = 0; i != 4; i++) {
        int b = order[sv][i] - 'A';
        for (int j = 0; j != 16; j++) pl[b * 16 + j] = w[i * 16 + j];
    }
    m->species = (int)pl[0];
    if (m->species < 1 || m->species > 493) return 0;
    m->item = (int)pl[1];
    m->shiny = (((pl[2] ^ pl[3]) ^ (pid >> 16) ^ (pid & 0xFFFF)) & 0xFFFF) < 8;
    m->exp = (unsigned long)pl[4] | ((unsigned long)pl[5] << 16);
    for (int i = 0; i != 4; i++) m->moves[i] = (int)pl[16 + i];
    m->egg = (int)((pl[25] >> 14) & 1);              /* bit 30 of the IV word */
    unsigned char nb[22];
    for (int i = 0; i != 11; i++) { nb[2 * i] = (unsigned char)(pl[32 + i] & 255); nb[2 * i + 1] = (unsigned char)(pl[32 + i] >> 8); }
    g4text(nb, 11, m->nick, sizeof(m->nick));
    m->level = levelFromExp(m->species, m->exp);
    {   /* details, by byte offset in the PK4 structure */
        unsigned char pb[128];
        for (int i = 0; i != 64; i++) { pb[2 * i] = (unsigned char)(pl[i] & 255); pb[2 * i + 1] = (unsigned char)(pl[i] >> 8); }
        #define PB(o) pb[(o) - 8]
        m->pid = pid; m->tid = (int)pl[2]; m->sid = (int)pl[3];
        m->friendship = PB(0x14); m->ability = PB(0x15);
        for (int i = 0; i != 6; i++) m->ev[i] = PB(0x18 + i);
        unsigned long ivw = (unsigned long)pl[24] | ((unsigned long)pl[25] << 16);
        for (int i = 0; i != 6; i++) m->iv[i] = (int)((ivw >> (5 * i)) & 31);
        m->nature = (int)(pid % 25);
        m->gender = (PB(0x40) & 4) ? 2 : ((PB(0x40) >> 1) & 1);
        m->ball = PB(0x86) ? PB(0x86) : PB(0x83);
        m->metLv = PB(0x84) & 0x7F;
        int game = PB(0x5F);
        m->metLoc = (game == 7 || game == 8 || game == 12) ? (PB(0x46) | (PB(0x47) << 8)) : (PB(0x80) | (PB(0x81) << 8));
        unsigned char ob[16];
        for (int i = 0; i != 8; i++) { ob[2 * i] = (unsigned char)(pl[48 + i] & 255); ob[2 * i + 1] = (unsigned char)(pl[48 + i] >> 8); }
        g4text(ob, 8, m->ot, sizeof(m->ot));
        #undef PB
    }
    if (party) {
        unsigned long q = pid;
        unsigned x[6];
        for (int i = 0; i != 6; i++) {
            q = (q * 0x41C64E6Dul + 0x6073ul) & 0xFFFFFFFFul;
            x[i] = rd16(p + 0x88 + 2 * i) ^ (unsigned)(q >> 16);
        }
        int lv = (int)(x[2] & 255);                 /* 0x8C */
        if (lv >= 1 && lv <= 100) m->level = lv;
        m->hp = (int)x[3]; m->maxhp = (int)x[4];    /* 0x8E, 0x90 */
    }
    m->ok = 1;
    return 1;
}

/* --- rows shown on the top screen --- */
typedef struct { char l[64]; char r[32]; u32 col; int hdr, sp, shiny, mon, ic, wp, sx; } IRow;   /* sx: Story entry number + 1 */
#define MAX_IROWS 560
static IRow ir[MAX_IROWS];
static int nIr = 0;
static int boxSearch = 0, boxFilter = 0, boxLetter = 0;   /* BOXES: search all boxes (Y), filter (X), letter (</>) */
static int extRet = 0, pwRet = 0;   /* extRet: Filters / Settings were opened from Game save tools; pwRet: the Pokewalker pages were opened from Game save tools */
static int infoMenu = 0, infoMenuRow = 0, dxFromSave = 0;   /* infoMenu: the section menu is showing; dxFromSave: Pokedex opened from the save dex */
static void dxOpenAt(int sp), dxOpenSave(void);
static int infoSec = 0, infoScr = 0, infoCur = 0, infoBox = 0, infoDexMode = 0, infoDetail = 0;
static int hofSel = 0;   /* Hall of Fame entry on show (0 = latest) */
static int rowWp = 0, infoWp = 0;   /* rowWp: box wallpaper (1-24) for the next row; infoWp: wallpaper being shown */
static int rowSx = 0, storyDet = 0, storyHide = 0;   /* storyDet: Story entry on show (number + 1); storyHide: hide finished rows */
static int rowSp = 0, rowShiny = 0, rowMon = 0, rowIc = 0;       /* picked up (and cleared) by the next addRow */
#define INFO_SECS 11
#define INFO_ROWS 10   /* menu rows: the sections, then Filters and music, Settings and backup */
#define MON_WALKER 0x200
static const char *const infoSecName[11] = { "TRAINER", "POKEDEX", "PARTY", "BOXES", "BAG", "POKEWALKER", "STORY", "RECORDS", "FILTERS AND MUSIC", "SETTINGS AND BACKUP", "HALL OF FAME" };

static void addRow(u32 col, int hdr, const char *l, const char *fmt, ...) {
    if (nIr >= MAX_IROWS) return;
    IRow *r = &ir[nIr++];
    snprintf(r->l, sizeof(r->l), "%s", l);
    r->r[0] = 0;
    if (fmt) {
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(r->r, sizeof(r->r), fmt, ap);
        va_end(ap);
    }
    r->col = col; r->hdr = hdr; r->sp = rowSp; r->shiny = rowShiny; r->mon = rowMon; r->ic = rowIc; r->wp = rowWp; r->sx = rowSx;
    rowSp = rowShiny = rowMon = rowIc = rowWp = rowSx = 0;
}

static const int infoOrd[INFO_ROWS] = { 6, 0, 1, 2, 3, 4, 5, 10, 7, 8 };
static int infoPos(int sec) { for (int i = 0; i != INFO_ROWS; i++) if (infoOrd[i] == sec) return i; return 0; }
static int infoPitch(void) { return (infoSec >= 1) ? 20 : 15; }
static int infoPage(void)  { return 210 / infoPitch(); }

/* mon codes: 1-6 party slot, 0x100 + box * 30 + slot, MON_WALKER the Pokemon on the Pokewalker */
static int monFromCode(int code, Mon *m) {
    if (!svGen) return 0;
    if (code == MON_WALKER) return pk4Decode(svGen + HG_WPKM, 0, m);
    if (code >= 1 && code <= 6) return pk4Decode(svGen + 0x98 + 236 * (code - 1), 1, m);
    if (code >= 0x100 && code < 0x100 + 18 * 30 && svBoxOk) return pk4Decode(svSto + (code - 0x100) / 30 * 0x1000 + (code - 0x100) % 30 * 136, 0, m);
    return 0;
}

static const char *monName(const Mon *m, char *buf, size_t n) {
    const char *sp = dexNameOf(m->species);
    if (m->egg) snprintf(buf, n, "Egg");
    else if (m->nick[0] && sp && strcasecmp(m->nick, sp) != 0) snprintf(buf, n, "%s (%s)", m->nick, sp);
    else snprintf(buf, n, "%s", sp ? sp : "?");
    return buf;
}

static void dexCounts(int from, int to, int *seen, int *caught) {
    const unsigned char *d = svGen + HG_DEX + 4;
    *seen = 0; *caught = 0;
    for (int sp = from; sp <= to; sp++) {
        int i = sp - 1;
        if ((d[0x40 + (i >> 3)] >> (i & 7)) & 1) (*seen)++;
        if ((d[i >> 3] >> (i & 7)) & 1) (*caught)++;
    }
}

static const char *const johtoBadge[8] = { "Zephyr", "Hive", "Plain", "Fog", "Storm", "Mineral", "Glacier", "Rising" };
static const char *const kantoBadge[8] = { "Boulder", "Cascade", "Thunder", "Rainbow", "Soul", "Marsh", "Volcano", "Earth" };

static void buildTrainer(void) {
    const unsigned char *g = svGen;
    char name[24], buf[40];
    g4text(g + 0x64, 8, name, sizeof(name));
    addRow(cGold, 1, "TRAINER", NULL);
    addRow(cText, 0, "Name", "%s", name);
    addRow(cText, 0, "Gender", "%s", g[0x7C] ? "Girl" : "Boy");
    addRow(cText, 0, "Trainer ID", "%05u", rd16(g + 0x74));
    addRow(cText, 0, "Secret ID", "%05u", rd16(g + 0x76));
    fmtNum(buf, sizeof(buf), (double)rd32(g + 0x78));
    addRow(cText, 0, "Money", "$%s", buf);
    addRow(cText, 0, "Play time", "%u:%02u:%02u", rd16(g + 0x86), g[0x88], g[0x89]);
    addRow(cText, 0, "Game Corner coins", "%u", rd16(g + 0x84));
    addRow(cText, 0, "Battle Points", "%u", rd16(g + 0x5BB8));
    addRow(g[0x81] & 1 ? cCyan : cText, 0, "Elite Four / Champion", "%s", g[0x81] & 1 ? "cleared" : "not yet");
    int jn = 0, kn = 0;
    for (int i = 0; i != 8; i++) { jn += (g[0x7E] >> i) & 1; kn += (g[0x83] >> i) & 1; }
    addRow(cGold, 1, "GYM BADGES", "Johto %d/8   Kanto %d/8", jn, kn);
    for (int i = 0; i != 8; i++) {
        char l[48];
        int jh = (g[0x7E] >> i) & 1, kh = (g[0x83] >> i) & 1;
        snprintf(l, sizeof(l), "%s %s", jh ? "[x]" : "[ ]", johtoBadge[i]);
        addRow(jh ? cGC : cDim, 0, l, "%s %s", kh ? "[x]" : "[ ]", kantoBadge[i]);
    }
    int se, ca;
    dexCounts(1, 493, &se, &ca);
    addRow(cGold, 1, "POKEDEX", NULL);
    addRow(cText, 0, "National Dex", "caught %d   seen %d / 493", ca, se);
    addRow(cGold, 1, "POKEWALKER", NULL);
    fmtNum(buf, sizeof(buf), (double)rd32(g + HG_WALKER));
    addRow(cText, 0, "Steps", "%s", buf);
    fmtNum(buf, sizeof(buf), (double)rd32(g + HG_WALKER + 4));
    addRow(cText, 0, "Watts", "%s W", buf);
    int nc = 0;
    for (int i = 0; i != 27; i++) nc += (int)((rd32(g + HG_WALKER + 8) >> i) & 1);
    addRow(cText, 0, "Courses unlocked", "%d / 27", nc);
}

static void buildDexForms(void);
static void buildDex(void) {
    const unsigned char *d = svGen + HG_DEX + 4;
    static const char *const rn[4] = { "Kanto", "Johto", "Hoenn", "Sinnoh" };
    static const int rs[4] = { 1, 152, 252, 387 }, re[4] = { 151, 251, 386, 493 };
    int se, ca;
    dexCounts(1, 493, &se, &ca);
    addRow(cGold, 1, "NATIONAL POKEDEX", "caught %d (%d%%)   seen %d", ca, ca * 100 / 493, se);
    for (int r = 0; r != 4; r++) {
        dexCounts(rs[r], re[r], &se, &ca);
        int tot = re[r] - rs[r] + 1;
        addRow(ca == tot ? cCyan : cText, 0, rn[r], "caught %d / %d   seen %d", ca, tot, se);
    }
    static const char *const fm[3] = { "all species", "not caught", "seen, not caught" };
    addRow(svGen[0x81] & 2 ? cCyan : cDim, 0, "National Dex mode", "%s", svGen[0x81] & 2 ? "unlocked" : "not yet");
    buildDexForms();
    addRow(cGold, 1, "SPECIES LIST", "filter (A): %s", fm[infoDexMode]);
    for (int sp = 1; sp <= 493; sp++) {
        int i = sp - 1;
        int caught = (d[i >> 3] >> (i & 7)) & 1, seen = (d[0x40 + (i >> 3)] >> (i & 7)) & 1;
        if (infoDexMode == 1 && caught) continue;
        if (infoDexMode == 2 && (caught || !seen)) continue;
        char l[48];
        snprintf(l, sizeof(l), "#%03d  %s", sp, dexNameOf(sp));
        rowSp = seen || caught ? sp : 0;
        addRow(caught ? cGC : (seen ? cText : cDim), 0, l, "%s", caught ? "caught" : (seen ? "seen" : "-"));
    }
}

static void monMoves(const Mon *m, char *mv, size_t n) {
    mv[0] = 0;
    for (int k = 0; k != 4; k++) {
        int id = m->moves[k];
        if (id < 1 || id > 467) continue;
        size_t len = strlen(mv);
        snprintf(mv + len, n - len, "%s%s", len ? ", " : "", moveNames[id]);
    }
}

/* forms seen, from the Pokedex block (Unown list, 2-4 bit form fields) */
static int dexFormCount(const unsigned char *d, int ofs, int bits, int n, int is32) {
    unsigned long v = is32 ? rd32(d + ofs) : d[ofs];
    int mask = 0xFF >> (8 - bits), c = 0;
    for (int i = 0; i != n; i++) if ((int)((v >> (i * bits)) & mask) != mask) c++;
    return c;
}

static void buildDexForms(void) {
    const unsigned char *d = svGen + HG_DEX + 4;
    int un = 0;
    for (int i = 0; i != 28; i++) un += d[0x104 + 4 + i] != 0xFF;
    unsigned dv = (unsigned)d[0x3F] | ((unsigned)d[0x7F] << 8);
    int deo = 0;
    for (int i = 0; i != 4; i++) deo += (int)((dv >> (i * 4)) & 15) != 15;
    addRow(cGold, 1, "FORMS SEEN", NULL);
    addRow(un >= 28 ? cCyan : cText, 0, "Unown", "%d / 28", un);
    addRow(deo >= 4 ? cCyan : cText, 0, "Deoxys", "%d / 4", deo);
    int f = dexFormCount(d, 0x334, 3, 6, 1);
    addRow(f >= 6 ? cCyan : cText, 0, "Rotom", "%d / 6", f);
    f = dexFormCount(d, 0x104 + 2, 2, 3, 0);
    addRow(f >= 3 ? cCyan : cText, 0, "Burmy", "%d / 3", f);
    f = dexFormCount(d, 0x104 + 3, 2, 3, 0);
    addRow(f >= 3 ? cCyan : cText, 0, "Wormadam", "%d / 3", f);
    f = dexFormCount(d, 0x334 + 6, 2, 3, 0);
    addRow(f >= 3 ? cCyan : cText, 0, "Pichu", "%d / 3", f);
}

static void buildParty(void) {
    int n = svGen[0x94];
    if (n > 6) n = 6;
    addRow(cGold, 1, "PARTY", "%d Pokemon   (A: details)", n);
    for (int i = 0; i != n; i++) {
        Mon m;
        char nm[48], l[64];
        rowMon = i + 1;
        if (!pk4Decode(svGen + 0x98 + 236 * i, 1, &m)) { addRow(cDim, 0, "(unreadable)", NULL); continue; }
        monName(&m, nm, sizeof(nm));
        snprintf(l, sizeof(l), "%d. %s%s", i + 1, m.shiny ? "* " : "", nm);
        rowSp = m.egg ? 0 : m.species; rowShiny = m.shiny; rowMon = i + 1;
        if (m.egg) addRow(cText, 0, l, NULL);
        else       addRow(cText, 0, l, "Lv %d   HP %d/%d", m.level, m.hp, m.maxhp);
        if (m.egg) continue;
        char mv[64], l2[72], rr[32] = "";
        monMoves(&m, mv, sizeof(mv));
        if (m.item > 0 && m.item <= 536) snprintf(rr, sizeof(rr), "%s", itemNames[m.item]);
        snprintf(l2, sizeof(l2), "%s", mv);
        rowMon = i + 1; rowIc = m.item;
        addRow(cDim, 0, l2, "%s", rr);
    }
}

static const char *const boxFilterName[5] = { "everything", "shiny", "eggs", "holding an item", "name starts with" };

static void buildBoxSearch(void) {
    char hd[40];
    if (boxFilter == 4) snprintf(hd, sizeof(hd), "%s %c", boxFilterName[4], 'A' + boxLetter);
    else snprintf(hd, sizeof(hd), "%s", boxFilterName[boxFilter]);
    addRow(cGold, 1, "SEARCH ALL BOXES", "X: %s", hd);
    int n = 0;
    for (int b = 0; b != 18; b++)
        for (int sl = 0; sl != 30; sl++) {
            Mon m;
            char l[64], nm[48];
            if (!pk4Decode(svSto + b * 0x1000 + sl * 136, 0, &m)) continue;
            monName(&m, nm, sizeof(nm));
            if (boxFilter == 1 && !m.shiny) continue;
            if (boxFilter == 2 && !m.egg) continue;
            if (boxFilter == 3 && m.item <= 0) continue;
            if (boxFilter == 4) {
                const char *sp = m.egg ? "" : dexNameOf(m.species);
                if (!sp || toupper((unsigned char)sp[0]) != 'A' + boxLetter) continue;
            }
            snprintf(l, sizeof(l), "B%02d-%02d  %s%s", b + 1, sl + 1, m.shiny ? "* " : "", nm);
            rowSp = m.egg ? 0 : m.species; rowShiny = m.shiny; rowMon = 0x100 + b * 30 + sl;
            if (m.egg) addRow(cText, 0, l, NULL);
            else       addRow(cText, 0, l, "Lv %d", m.level);
            n++;
        }
    if (!n) addRow(cDim, 0, "Nothing matches.", NULL);
}

static void buildBoxes(void) {
    if (!svBoxOk) { addRow(cDim, 0, "No box data (read the cartridge again).", NULL); return; }
    if (boxSearch) { buildBoxSearch(); return; }
    int total = 0, shinies = 0;
    for (int b = 0; b != 18; b++)
        for (int s = 0; s != 30; s++) { Mon m; if (pk4Decode(svSto + b * 0x1000 + s * 136, 0, &m)) { total++; shinies += m.shiny; } }
    char name[24];
    g4text(svSto + 0x12008 + infoBox * 40, 20, name, sizeof(name));
    int cnt = 0;
    for (int s = 0; s != 30; s++) { Mon m; cnt += pk4Decode(svSto + infoBox * 0x1000 + s * 136, 0, &m); }
    addRow(cGold, 1, "BOX", "< %d/18  %s  (%d/30) >", infoBox + 1, name[0] ? name : "-", cnt);
    {
        static const char *const wp[16] = { "Forest", "City", "Desert", "Savanna", "Crag", "Volcano", "Snow", "Cave", "Beach", "Seafloor", "River", "Sky", "Poke Center", "Machine", "Checks", "Simple" };
        static const char *const bw[8] = { "Heart", "Soul", "Big Brother", "Pokeathlon", "Trio", "Spiky-eared Pichu", "Kimono Girl", "Revival" };
        int v = svSto[0x122D8 + infoBox];
        const char *w = v < 16 ? wp[v] : (v - 16 < 8 ? bw[v - 16] : "?");
        rowWp = v < 24 ? v + 1 : 0;
        addRow(cDim, 0, "Wallpaper", "%s%s", w, v < 24 ? "  (A: view)" : "");
    }
    for (int s = 0; s != 30; s++) {
        Mon m;
        char l[64], nm[48];
        if (!pk4Decode(svSto + infoBox * 0x1000 + s * 136, 0, &m)) { snprintf(l, sizeof(l), "%02d  -", s + 1); addRow(cDim, 0, l, NULL); continue; }
        monName(&m, nm, sizeof(nm));
        snprintf(l, sizeof(l), "%02d  %s%s", s + 1, m.shiny ? "* " : "", nm);
        rowSp = m.egg ? 0 : m.species; rowShiny = m.shiny; rowMon = 0x100 + infoBox * 30 + s;
        if (m.egg) addRow(cText, 0, l, NULL);
        else       addRow(cText, 0, l, "Lv %d", m.level);
    }
    addRow(cDim, 0, "All boxes together", "%d Pokemon, %d shiny", total, shinies);
}

static void buildApricorns(void) {
    static const char *const an[7] = { "Red Apricorn", "Blue Apricorn", "Green Apricorn", "Pink Apricorn", "White Apricorn", "Black Apricorn", "Yellow Apricorn" };
    int n = 0;
    for (int i = 0; i != 7; i++) n += svGen[0xE558 + i];
    addRow(cGold, 1, "APRICORNS", "%d total", n);
    for (int i = 0; i != 7; i++) addRow(svGen[0xE558 + i] ? cText : cDim, 0, an[i], "x%d", svGen[0xE558 + i]);
}

static void buildBag(void) {
    static const struct { const char *name; int off, n; } pk[8] = {
        { "ITEMS", 0x644, 165 }, { "MEDICINE", 0xB64, 40 }, { "POKE BALLS", 0xD04, 24 }, { "TMs & HMs", 0x9A4, 100 },
        { "BERRIES", 0xC04, 64 }, { "MAIL", 0xB34, 12 }, { "BATTLE ITEMS", 0xD64, 31 }, { "KEY ITEMS", 0x8D8, 43 } };
    for (int p = 0; p != 8; p++) {
        int have = 0;
        for (int i = 0; i != pk[p].n; i++) {
            const unsigned char *e = svGen + pk[p].off + 4 * i;
            if (rd16(e) && rd16(e + 2)) have++;
        }
        addRow(cGold, 1, pk[p].name, "%d kinds", have);
        for (int i = 0; i != pk[p].n; i++) {
            const unsigned char *e = svGen + pk[p].off + 4 * i;
            unsigned id = rd16(e), c = rd16(e + 2);
            if (!id || !c) continue;
            rowIc = (int)id;
            addRow(cText, 0, id <= 536 ? itemNames[id] : "?", "x%u", c);
        }
    }
    buildApricorns();
}

static void buildWalker(void) {
    const unsigned char *g = svGen;
    char buf[40], l[64], nm[48];
    Mon m;
    static const char *const tn[6] = { "Courses", "Items", "Pokemon", "Wishes", "Planner", "Next courses" };
    static const char *const td[6] = { "wild Pokemon per course", "items per course", "Pokemon you have and need", "your wish list", "watts and step planner", "what to unlock next" };
    addRow(cGold, 1, "POKEWALKER TRACKER", "(A: open)");
    for (int t = 0; t != 6; t++) { rowSx = -(t + 1); addRow(cText, 0, tn[t], "%s", td[t]); }
    if (!g) { addRow(cDim, 0, "Load a game save to see the current stroll.", NULL); return; }
    addRow(cGold, 1, "CURRENT STROLL", "(A: details)");
    if (g[HG_WSTATUS] == 2 && monFromCode(MON_WALKER, &m)) {
        monName(&m, nm, sizeof(nm));
        snprintf(l, sizeof(l), "%s%s", m.shiny ? "* " : "", nm);
        rowSp = m.species; rowShiny = m.shiny; rowMon = MON_WALKER;
        addRow(cText, 0, l, "Lv %d", m.level);
        char mv[64], l2[72];
        monMoves(&m, mv, sizeof(mv));
        snprintf(l2, sizeof(l2), "%s", mv);
        rowMon = MON_WALKER;
        addRow(cDim, 0, l2, "%s", natureNames[m.nature]);
        snprintf(l2, sizeof(l2), "Ability: %s", m.ability < 319 ? abilityNames[m.ability] : "?");
        rowMon = MON_WALKER; rowIc = m.item;
        addRow(cDim, 0, l2, "%s", m.item > 0 && m.item <= 536 ? itemNames[m.item] : "no item");
    } else addRow(cDim, 0, "Nobody is on the Pokewalker", NULL);
    int c = strollCourse >= 0 && strollCourse < NUM_COURSES ? strollCourse : -1;
    addRow(cGold, 1, "COURSE", NULL);
    addRow(cText, 0, "Selected course", "%s", c >= 0 ? courses[c].name : "unknown");
    addRow(cText, 0, "Steps", "%s", (fmtNum(buf, sizeof(buf), (double)rd32(g + HG_WALKER)), buf));
    addRow(cText, 0, "Watts", "%s W", (fmtNum(buf, sizeof(buf), (double)rd32(g + HG_WALKER + 4)), buf));
    unsigned long bits = rd32(g + HG_WALKER + 8);
    int nc = 0;
    for (int i = 0; i != NUM_COURSES; i++) nc += (int)((bits >> i) & 1);
    addRow(cGold, 1, "COURSES", "%d / %d unlocked", nc, NUM_COURSES);
    for (int i = 0; i != NUM_COURSES; i++) {
        int on = (int)((bits >> i) & 1);
        snprintf(l, sizeof(l), "%s %s", on ? "[x]" : "[ ]", courses[i].name);
        addRow(i == c ? cGold : (on ? cGC : cDim), 0, l, "%s", courses[i].unlock);
    }
}

/* ---- RECORDS: phone book, Mom's savings, Pokeathlon points and the trainer statistics ---- */
static const char *const phoneName[75] = {
    "Mom", "Prof. Elm", "Prof. Oak", "Ethan", "Lyra", "Kurt", "Daycare Man", "Daycare Lady", "Buena", "Bill",
    "Joey", "Ralph", "Liz", "Wade", "Anthony", "Bike Shop", "Kenji", "Whitney", "Falkner", "Jack",
    "Chad", "Brent", "Todd", "Arnie", "Baoba", "Irwin", "Janine", "Clair", "Erika", "Misty",
    "Blaine", "Blue", "Chuck", "Brock", "Bugsy", "Sabrina", "Lt. Surge", "Morty", "Jasmine", "Pryce",
    "Huey", "Gaven", "Jamie", "Reena", "Vance", "Parry", "Erin", "Beverly", "Jose", "Gina",
    "Alan", "Dana", "Derek", "Tully", "Tiffany", "Wilton", "Krise", "Ian", "Walt", "Alfred",
    "Doug", "Rob", "Kyle", "Kyler", "Tim and Sue", "Kenny", "Tanner", "Josh", "Torin", "Hillary",
    "Billy", "Kay and Tia", "Reese", "Aiden", "Ernest" };

/* the statistics block (General 0x4B3C, 0x1C0 bytes): from the 3rd word on it is scrambled with a LCRNG */
static int gsDecode(unsigned char *b) {
    memcpy(b, svGen + 0x4B3C, 0x1C0);
    unsigned long seed = rd16(b + 0x1BC) + ((unsigned long)rd16(b + 0x1BE) << 16);
    unsigned sum = 0;
    for (int k = 0; k != 0x1B4 / 2; k++) {
        seed = (seed * 1103515245UL + 24691UL) & 0xFFFFFFFFUL;
        unsigned v = rd16(b + 8 + 2 * k) ^ (unsigned)(seed >> 16);
        b[8 + 2 * k] = (unsigned char)v; b[9 + 2 * k] = (unsigned char)(v >> 8);
        sum = (sum + (v & 0xFF) + (v >> 8)) & 0xFFFF;
    }
    return sum == rd16(b + 0x1BC);
}
static unsigned long gsVal(const unsigned char *b, int i) {
    return i < 72 ? rd32(b + 4 * i) : rd16(b + 0x120 + 2 * (i - 72));
}

/* generated from the decomp message files: Easy Chat words (concatenated banks 237, 751, 735, 721, 285-291) and mail templates (banks 294, 296, 292, 293, 295; %0 / %1 = Easy Chat field) */
#define EC_NWORDS 1495
static const char *const ecWordTxt[EC_NWORDS] = {
  "-----", "BULBASAUR", "IVYSAUR", "VENUSAUR", "CHARMANDER", "CHARMELEON",
  "CHARIZARD", "SQUIRTLE", "WARTORTLE", "BLASTOISE", "CATERPIE", "METAPOD",
  "BUTTERFREE", "WEEDLE", "KAKUNA", "BEEDRILL", "PIDGEY", "PIDGEOTTO",
  "PIDGEOT", "RATTATA", "RATICATE", "SPEAROW", "FEAROW", "EKANS",
  "ARBOK", "PIKACHU", "RAICHU", "SANDSHREW", "SANDSLASH", "NIDORAN(f)",
  "NIDORINA", "NIDOQUEEN", "NIDORAN(m)", "NIDORINO", "NIDOKING", "CLEFAIRY",
  "CLEFABLE", "VULPIX", "NINETALES", "JIGGLYPUFF", "WIGGLYTUFF", "ZUBAT",
  "GOLBAT", "ODDISH", "GLOOM", "VILEPLUME", "PARAS", "PARASECT",
  "VENONAT", "VENOMOTH", "DIGLETT", "DUGTRIO", "MEOWTH", "PERSIAN",
  "PSYDUCK", "GOLDUCK", "MANKEY", "PRIMEAPE", "GROWLITHE", "ARCANINE",
  "POLIWAG", "POLIWHIRL", "POLIWRATH", "ABRA", "KADABRA", "ALAKAZAM",
  "MACHOP", "MACHOKE", "MACHAMP", "BELLSPROUT", "WEEPINBELL", "VICTREEBEL",
  "TENTACOOL", "TENTACRUEL", "GEODUDE", "GRAVELER", "GOLEM", "PONYTA",
  "RAPIDASH", "SLOWPOKE", "SLOWBRO", "MAGNEMITE", "MAGNETON", "FARFETCH'D",
  "DODUO", "DODRIO", "SEEL", "DEWGONG", "GRIMER", "MUK",
  "SHELLDER", "CLOYSTER", "GASTLY", "HAUNTER", "GENGAR", "ONIX",
  "DROWZEE", "HYPNO", "KRABBY", "KINGLER", "VOLTORB", "ELECTRODE",
  "EXEGGCUTE", "EXEGGUTOR", "CUBONE", "MAROWAK", "HITMONLEE", "HITMONCHAN",
  "LICKITUNG", "KOFFING", "WEEZING", "RHYHORN", "RHYDON", "CHANSEY",
  "TANGELA", "KANGASKHAN", "HORSEA", "SEADRA", "GOLDEEN", "SEAKING",
  "STARYU", "STARMIE", "MR. MIME", "SCYTHER", "JYNX", "ELECTABUZZ",
  "MAGMAR", "PINSIR", "TAUROS", "MAGIKARP", "GYARADOS", "LAPRAS",
  "DITTO", "EEVEE", "VAPOREON", "JOLTEON", "FLAREON", "PORYGON",
  "OMANYTE", "OMASTAR", "KABUTO", "KABUTOPS", "AERODACTYL", "SNORLAX",
  "ARTICUNO", "ZAPDOS", "MOLTRES", "DRATINI", "DRAGONAIR", "DRAGONITE",
  "MEWTWO", "MEW", "CHIKORITA", "BAYLEEF", "MEGANIUM", "CYNDAQUIL",
  "QUILAVA", "TYPHLOSION", "TOTODILE", "CROCONAW", "FERALIGATR", "SENTRET",
  "FURRET", "HOOTHOOT", "NOCTOWL", "LEDYBA", "LEDIAN", "SPINARAK",
  "ARIADOS", "CROBAT", "CHINCHOU", "LANTURN", "PICHU", "CLEFFA",
  "IGGLYBUFF", "TOGEPI", "TOGETIC", "NATU", "XATU", "MAREEP",
  "FLAAFFY", "AMPHAROS", "BELLOSSOM", "MARILL", "AZUMARILL", "SUDOWOODO",
  "POLITOED", "HOPPIP", "SKIPLOOM", "JUMPLUFF", "AIPOM", "SUNKERN",
  "SUNFLORA", "YANMA", "WOOPER", "QUAGSIRE", "ESPEON", "UMBREON",
  "MURKROW", "SLOWKING", "MISDREAVUS", "UNOWN", "WOBBUFFET", "GIRAFARIG",
  "PINECO", "FORRETRESS", "DUNSPARCE", "GLIGAR", "STEELIX", "SNUBBULL",
  "GRANBULL", "QWILFISH", "SCIZOR", "SHUCKLE", "HERACROSS", "SNEASEL",
  "TEDDIURSA", "URSARING", "SLUGMA", "MAGCARGO", "SWINUB", "PILOSWINE",
  "CORSOLA", "REMORAID", "OCTILLERY", "DELIBIRD", "MANTINE", "SKARMORY",
  "HOUNDOUR", "HOUNDOOM", "KINGDRA", "PHANPY", "DONPHAN", "PORYGON2",
  "STANTLER", "SMEARGLE", "TYROGUE", "HITMONTOP", "SMOOCHUM", "ELEKID",
  "MAGBY", "MILTANK", "BLISSEY", "RAIKOU", "ENTEI", "SUICUNE",
  "LARVITAR", "PUPITAR", "TYRANITAR", "LUGIA", "HO-OH", "CELEBI",
  "TREECKO", "GROVYLE", "SCEPTILE", "TORCHIC", "COMBUSKEN", "BLAZIKEN",
  "MUDKIP", "MARSHTOMP", "SWAMPERT", "POOCHYENA", "MIGHTYENA", "ZIGZAGOON",
  "LINOONE", "WURMPLE", "SILCOON", "BEAUTIFLY", "CASCOON", "DUSTOX",
  "LOTAD", "LOMBRE", "LUDICOLO", "SEEDOT", "NUZLEAF", "SHIFTRY",
  "TAILLOW", "SWELLOW", "WINGULL", "PELIPPER", "RALTS", "KIRLIA",
  "GARDEVOIR", "SURSKIT", "MASQUERAIN", "SHROOMISH", "BRELOOM", "SLAKOTH",
  "VIGOROTH", "SLAKING", "NINCADA", "NINJASK", "SHEDINJA", "WHISMUR",
  "LOUDRED", "EXPLOUD", "MAKUHITA", "HARIYAMA", "AZURILL", "NOSEPASS",
  "SKITTY", "DELCATTY", "SABLEYE", "MAWILE", "ARON", "LAIRON",
  "AGGRON", "MEDITITE", "MEDICHAM", "ELECTRIKE", "MANECTRIC", "PLUSLE",
  "MINUN", "VOLBEAT", "ILLUMISE", "ROSELIA", "GULPIN", "SWALOT",
  "CARVANHA", "SHARPEDO", "WAILMER", "WAILORD", "NUMEL", "CAMERUPT",
  "TORKOAL", "SPOINK", "GRUMPIG", "SPINDA", "TRAPINCH", "VIBRAVA",
  "FLYGON", "CACNEA", "CACTURNE", "SWABLU", "ALTARIA", "ZANGOOSE",
  "SEVIPER", "LUNATONE", "SOLROCK", "BARBOACH", "WHISCASH", "CORPHISH",
  "CRAWDAUNT", "BALTOY", "CLAYDOL", "LILEEP", "CRADILY", "ANORITH",
  "ARMALDO", "FEEBAS", "MILOTIC", "CASTFORM", "KECLEON", "SHUPPET",
  "BANETTE", "DUSKULL", "DUSCLOPS", "TROPIUS", "CHIMECHO", "ABSOL",
  "WYNAUT", "SNORUNT", "GLALIE", "SPHEAL", "SEALEO", "WALREIN",
  "CLAMPERL", "HUNTAIL", "GOREBYSS", "RELICANTH", "LUVDISC", "BAGON",
  "SHELGON", "SALAMENCE", "BELDUM", "METANG", "METAGROSS", "REGIROCK",
  "REGICE", "REGISTEEL", "LATIAS", "LATIOS", "KYOGRE", "GROUDON",
  "RAYQUAZA", "JIRACHI", "DEOXYS", "TURTWIG", "GROTLE", "TORTERRA",
  "CHIMCHAR", "MONFERNO", "INFERNAPE", "PIPLUP", "PRINPLUP", "EMPOLEON",
  "STARLY", "STARAVIA", "STARAPTOR", "BIDOOF", "BIBAREL", "KRICKETOT",
  "KRICKETUNE", "SHINX", "LUXIO", "LUXRAY", "BUDEW", "ROSERADE",
  "CRANIDOS", "RAMPARDOS", "SHIELDON", "BASTIODON", "BURMY", "WORMADAM",
  "MOTHIM", "COMBEE", "VESPIQUEN", "PACHIRISU", "BUIZEL", "FLOATZEL",
  "CHERUBI", "CHERRIM", "SHELLOS", "GASTRODON", "AMBIPOM", "DRIFLOON",
  "DRIFBLIM", "BUNEARY", "LOPUNNY", "MISMAGIUS", "HONCHKROW", "GLAMEOW",
  "PURUGLY", "CHINGLING", "STUNKY", "SKUNTANK", "BRONZOR", "BRONZONG",
  "BONSLY", "MIME JR.", "HAPPINY", "CHATOT", "SPIRITOMB", "GIBLE",
  "GABITE", "GARCHOMP", "MUNCHLAX", "RIOLU", "LUCARIO", "HIPPOPOTAS",
  "HIPPOWDON", "SKORUPI", "DRAPION", "CROAGUNK", "TOXICROAK", "CARNIVINE",
  "FINNEON", "LUMINEON", "MANTYKE", "SNOVER", "ABOMASNOW", "WEAVILE",
  "MAGNEZONE", "LICKILICKY", "RHYPERIOR", "TANGROWTH", "ELECTIVIRE", "MAGMORTAR",
  "TOGEKISS", "YANMEGA", "LEAFEON", "GLACEON", "GLISCOR", "MAMOSWINE",
  "PORYGON-Z", "GALLADE", "PROBOPASS", "DUSKNOIR", "FROSLASS", "ROTOM",
  "UXIE", "MESPRIT", "AZELF", "DIALGA", "PALKIA", "HEATRAN",
  "REGIGIGAS", "GIRATINA", "CRESSELIA", "PHIONE", "MANAPHY", "DARKRAI",
  "SHAYMIN", "ARCEUS", "Egg", "Bad Egg", "-", "POUND",
  "KARATE CHOP", "DOUBLESLAP", "COMET PUNCH", "MEGA PUNCH", "PAY DAY", "FIRE PUNCH",
  "ICE PUNCH", "THUNDERPUNCH", "SCRATCH", "VICEGRIP", "GUILLOTINE", "RAZOR WIND",
  "SWORDS DANCE", "CUT", "GUST", "WING ATTACK", "WHIRLWIND", "FLY",
  "BIND", "SLAM", "VINE WHIP", "STOMP", "DOUBLE KICK", "MEGA KICK",
  "JUMP KICK", "ROLLING KICK", "SAND-ATTACK", "HEADBUTT", "HORN ATTACK", "FURY ATTACK",
  "HORN DRILL", "TACKLE", "BODY SLAM", "WRAP", "TAKE DOWN", "THRASH",
  "DOUBLE-EDGE", "TAIL WHIP", "POISON STING", "TWINEEDLE", "PIN MISSILE", "LEER",
  "BITE", "GROWL", "ROAR", "SING", "SUPERSONIC", "SONICBOOM",
  "DISABLE", "ACID", "EMBER", "FLAMETHROWER", "MIST", "WATER GUN",
  "HYDRO PUMP", "SURF", "ICE BEAM", "BLIZZARD", "PSYBEAM", "BUBBLEBEAM",
  "AURORA BEAM", "HYPER BEAM", "PECK", "DRILL PECK", "SUBMISSION", "LOW KICK",
  "COUNTER", "SEISMIC TOSS", "STRENGTH", "ABSORB", "MEGA DRAIN", "LEECH SEED",
  "GROWTH", "RAZOR LEAF", "SOLARBEAM", "POISONPOWDER", "STUN SPORE", "SLEEP POWDER",
  "PETAL DANCE", "STRING SHOT", "DRAGON RAGE", "FIRE SPIN", "THUNDERSHOCK", "THUNDERBOLT",
  "THUNDER WAVE", "THUNDER", "ROCK THROW", "EARTHQUAKE", "FISSURE", "DIG",
  "TOXIC", "CONFUSION", "PSYCHIC", "HYPNOSIS", "MEDITATE", "AGILITY",
  "QUICK ATTACK", "RAGE", "TELEPORT", "NIGHT SHADE", "MIMIC", "SCREECH",
  "DOUBLE TEAM", "RECOVER", "HARDEN", "MINIMIZE", "SMOKESCREEN", "CONFUSE RAY",
  "WITHDRAW", "DEFENSE CURL", "BARRIER", "LIGHT SCREEN", "HAZE", "REFLECT",
  "FOCUS ENERGY", "BIDE", "METRONOME", "MIRROR MOVE", "SELFDESTRUCT", "EGG BOMB",
  "LICK", "SMOG", "SLUDGE", "BONE CLUB", "FIRE BLAST", "WATERFALL",
  "CLAMP", "SWIFT", "SKULL BASH", "SPIKE CANNON", "CONSTRICT", "AMNESIA",
  "KINESIS", "SOFTBOILED", "HI JUMP KICK", "GLARE", "DREAM EATER", "POISON GAS",
  "BARRAGE", "LEECH LIFE", "LOVELY KISS", "SKY ATTACK", "TRANSFORM", "BUBBLE",
  "DIZZY PUNCH", "SPORE", "FLASH", "PSYWAVE", "SPLASH", "ACID ARMOR",
  "CRABHAMMER", "EXPLOSION", "FURY SWIPES", "BONEMERANG", "REST", "ROCK SLIDE",
  "HYPER FANG", "SHARPEN", "CONVERSION", "TRI ATTACK", "SUPER FANG", "SLASH",
  "SUBSTITUTE", "STRUGGLE", "SKETCH", "TRIPLE KICK", "THIEF", "SPIDER WEB",
  "MIND READER", "NIGHTMARE", "FLAME WHEEL", "SNORE", "CURSE", "FLAIL",
  "CONVERSION 2", "AEROBLAST", "COTTON SPORE", "REVERSAL", "SPITE", "POWDER SNOW",
  "PROTECT", "MACH PUNCH", "SCARY FACE", "FAINT ATTACK", "SWEET KISS", "BELLY DRUM",
  "SLUDGE BOMB", "MUD-SLAP", "OCTAZOOKA", "SPIKES", "ZAP CANNON", "FORESIGHT",
  "DESTINY BOND", "PERISH SONG", "ICY WIND", "DETECT", "BONE RUSH", "LOCK-ON",
  "OUTRAGE", "SANDSTORM", "GIGA DRAIN", "ENDURE", "CHARM", "ROLLOUT",
  "FALSE SWIPE", "SWAGGER", "MILK DRINK", "SPARK", "FURY CUTTER", "STEEL WING",
  "MEAN LOOK", "ATTRACT", "SLEEP TALK", "HEAL BELL", "RETURN", "PRESENT",
  "FRUSTRATION", "SAFEGUARD", "PAIN SPLIT", "SACRED FIRE", "MAGNITUDE", "DYNAMICPUNCH",
  "MEGAHORN", "DRAGONBREATH", "BATON PASS", "ENCORE", "PURSUIT", "RAPID SPIN",
  "SWEET SCENT", "IRON TAIL", "METAL CLAW", "VITAL THROW", "MORNING SUN", "SYNTHESIS",
  "MOONLIGHT", "HIDDEN POWER", "CROSS CHOP", "TWISTER", "RAIN DANCE", "SUNNY DAY",
  "CRUNCH", "MIRROR COAT", "PSYCH UP", "EXTREMESPEED", "ANCIENTPOWER", "SHADOW BALL",
  "FUTURE SIGHT", "ROCK SMASH", "WHIRLPOOL", "BEAT UP", "FAKE OUT", "UPROAR",
  "STOCKPILE", "SPIT UP", "SWALLOW", "HEAT WAVE", "HAIL", "TORMENT",
  "FLATTER", "WILL-O-WISP", "MEMENTO", "FACADE", "FOCUS PUNCH", "SMELLINGSALT",
  "FOLLOW ME", "NATURE POWER", "CHARGE", "TAUNT", "HELPING HAND", "TRICK",
  "ROLE PLAY", "WISH", "ASSIST", "INGRAIN", "SUPERPOWER", "MAGIC COAT",
  "RECYCLE", "REVENGE", "BRICK BREAK", "YAWN", "KNOCK OFF", "ENDEAVOR",
  "ERUPTION", "SKILL SWAP", "IMPRISON", "REFRESH", "GRUDGE", "SNATCH",
  "SECRET POWER", "DIVE", "ARM THRUST", "CAMOUFLAGE", "TAIL GLOW", "LUSTER PURGE",
  "MIST BALL", "FEATHERDANCE", "TEETER DANCE", "BLAZE KICK", "MUD SPORT", "ICE BALL",
  "NEEDLE ARM", "SLACK OFF", "HYPER VOICE", "POISON FANG", "CRUSH CLAW", "BLAST BURN",
  "HYDRO CANNON", "METEOR MASH", "ASTONISH", "WEATHER BALL", "AROMATHERAPY", "FAKE TEARS",
  "AIR CUTTER", "OVERHEAT", "ODOR SLEUTH", "ROCK TOMB", "SILVER WIND", "METAL SOUND",
  "GRASSWHISTLE", "TICKLE", "COSMIC POWER", "WATER SPOUT", "SIGNAL BEAM", "SHADOW PUNCH",
  "EXTRASENSORY", "SKY UPPERCUT", "SAND TOMB", "SHEER COLD", "MUDDY WATER", "BULLET SEED",
  "AERIAL ACE", "ICICLE SPEAR", "IRON DEFENSE", "BLOCK", "HOWL", "DRAGON CLAW",
  "FRENZY PLANT", "BULK UP", "BOUNCE", "MUD SHOT", "POISON TAIL", "COVET",
  "VOLT TACKLE", "MAGICAL LEAF", "WATER SPORT", "CALM MIND", "LEAF BLADE", "DRAGON DANCE",
  "ROCK BLAST", "SHOCK WAVE", "WATER PULSE", "DOOM DESIRE", "PSYCHO BOOST", "ROOST",
  "GRAVITY", "MIRACLE EYE", "WAKE-UP SLAP", "HAMMER ARM", "GYRO BALL", "HEALING WISH",
  "BRINE", "NATURAL GIFT", "FEINT", "PLUCK", "TAILWIND", "ACUPRESSURE",
  "METAL BURST", "U-TURN", "CLOSE COMBAT", "PAYBACK", "ASSURANCE", "EMBARGO",
  "FLING", "PSYCHO SHIFT", "TRUMP CARD", "HEAL BLOCK", "WRING OUT", "POWER TRICK",
  "GASTRO ACID", "LUCKY CHANT", "ME FIRST", "COPYCAT", "POWER SWAP", "GUARD SWAP",
  "PUNISHMENT", "LAST RESORT", "WORRY SEED", "SUCKER PUNCH", "TOXIC SPIKES", "HEART SWAP",
  "AQUA RING", "MAGNET RISE", "FLARE BLITZ", "FORCE PALM", "AURA SPHERE", "ROCK POLISH",
  "POISON JAB", "DARK PULSE", "NIGHT SLASH", "AQUA TAIL", "SEED BOMB", "AIR SLASH",
  "X-SCISSOR", "BUG BUZZ", "DRAGON PULSE", "DRAGON RUSH", "POWER GEM", "DRAIN PUNCH",
  "VACUUM WAVE", "FOCUS BLAST", "ENERGY BALL", "BRAVE BIRD", "EARTH POWER", "SWITCHEROO",
  "GIGA IMPACT", "NASTY PLOT", "BULLET PUNCH", "AVALANCHE", "ICE SHARD", "SHADOW CLAW",
  "THUNDER FANG", "ICE FANG", "FIRE FANG", "SHADOW SNEAK", "MUD BOMB", "PSYCHO CUT",
  "ZEN HEADBUTT", "MIRROR SHOT", "FLASH CANNON", "ROCK CLIMB", "DEFOG", "TRICK ROOM",
  "DRACO METEOR", "DISCHARGE", "LAVA PLUME", "LEAF STORM", "POWER WHIP", "ROCK WRECKER",
  "CROSS POISON", "GUNK SHOT", "IRON HEAD", "MAGNET BOMB", "STONE EDGE", "CAPTIVATE",
  "STEALTH ROCK", "GRASS KNOT", "CHATTER", "JUDGMENT", "BUG BITE", "CHARGE BEAM",
  "WOOD HAMMER", "AQUA JET", "ATTACK ORDER", "DEFEND ORDER", "HEAL ORDER", "HEAD SMASH",
  "DOUBLE HIT", "ROAR OF TIME", "SPACIAL REND", "LUNAR DANCE", "CRUSH GRIP", "MAGMA STORM",
  "DARK VOID", "SEED FLARE", "OMINOUS WIND", "SHADOW FORCE", "NORMAL", "FIGHTING",
  "FLYING", "POISON", "GROUND", "ROCK", "BUG", "GHOST",
  "STEEL", "???", "FIRE", "WATER", "GRASS", "ELECTRIC",
  "PSYCHIC", "ICE", "DRAGON", "DARK", " -", "STENCH",
  "DRIZZLE", "SPEED BOOST", "BATTLE ARMOR", "STURDY", "DAMP", "LIMBER",
  "SAND VEIL", "STATIC", "VOLT ABSORB", "WATER ABSORB", "OBLIVIOUS", "CLOUD NINE",
  "COMPOUNDEYES", "INSOMNIA", "COLOR CHANGE", "IMMUNITY", "FLASH FIRE", "SHIELD DUST",
  "OWN TEMPO", "SUCTION CUPS", "INTIMIDATE", "SHADOW TAG", "ROUGH SKIN", "WONDER GUARD",
  "LEVITATE", "EFFECT SPORE", "SYNCHRONIZE", "CLEAR BODY", "NATURAL CURE", "LIGHTNINGROD",
  "SERENE GRACE", "SWIFT SWIM", "CHLOROPHYLL", "ILLUMINATE", "TRACE", "HUGE POWER",
  "POISON POINT", "INNER FOCUS", "MAGMA ARMOR", "WATER VEIL", "MAGNET PULL", "SOUNDPROOF",
  "RAIN DISH", "SAND STREAM", "PRESSURE", "THICK FAT", "EARLY BIRD", "FLAME BODY",
  "RUN AWAY", "KEEN EYE", "HYPER CUTTER", "PICKUP", "TRUANT", "HUSTLE",
  "CUTE CHARM", "PLUS", "MINUS", "FORECAST", "STICKY HOLD", "SHED SKIN",
  "GUTS", "MARVEL SCALE", "LIQUID OOZE", "OVERGROW", "BLAZE", "TORRENT",
  "SWARM", "ROCK HEAD", "DROUGHT", "ARENA TRAP", "VITAL SPIRIT", "WHITE SMOKE",
  "PURE POWER", "SHELL ARMOR", "AIR LOCK", "TANGLED FEET", "MOTOR DRIVE", "RIVALRY",
  "STEADFAST", "SNOW CLOAK", "GLUTTONY", "ANGER POINT", "UNBURDEN", "HEATPROOF",
  "SIMPLE", "DRY SKIN", "DOWNLOAD", "IRON FIST", "POISON HEAL", "ADAPTABILITY",
  "SKILL LINK", "HYDRATION", "SOLAR POWER", "QUICK FEET", "NORMALIZE", "SNIPER",
  "MAGIC GUARD", "NO GUARD", "STALL", "TECHNICIAN", "LEAF GUARD", "KLUTZ",
  "MOLD BREAKER", "SUPER LUCK", "AFTERMATH", "ANTICIPATION", "FOREWARN", "UNAWARE",
  "TINTED LENS", "FILTER", "SLOW START", "SCRAPPY", "STORM DRAIN", "ICE BODY",
  "SOLID ROCK", "SNOW WARNING", "HONEY GATHER", "FRISK", "RECKLESS", "MULTITYPE",
  "FLOWER GIFT", "BAD DREAMS", "MATCH UP", "NO. 1", "PREPARATION", "WINS",
  "NO MATCH", "SPIRIT", "ACE CARD", "COME ON", "ATTACK", "SURRENDER",
  "COURAGE", "TALENT", "STRATEGY", "MATCH", "VICTORY", "SENSE",
  "VERSUS", "FIGHTS", "POWER", "CHALLENGE", "STRONG", "TAKE IT EASY",
  "FOE", "GENIUS", "LEGEND", "BATTLE", "FIGHT", "REVIVE",
  "POINTS", "SERIOUS", "LOSS", "PARTNER", "INVINCIBLE", "EASY",
  "WEAK", "EASY WIN", "MOVE", "TRAINER", "OPPONENT", "I",
  "YOU", "MOTHER", "GRANDFATHER", "UNCLE", "FATHER", "BOY",
  "ADULT", "BROTHER", "SISTER", "GRANDMOTHER", "AUNT", "PARENT",
  "OLD MAN", "ME", "GIRL", "GAL", "FAMILY", "HER",
  "HIM", "YOU", "SIBLINGS", "KIDS", "MR.", "MS.",
  "MYSELF", "WHO", "FRIEND", "ALLY", "PERSON", "KIDS",
  "I", "EVERYONE", "RIVAL", "I", "I", "BABY",
  "KONNICHIWA", "HELLO", "BONJOUR", "CIAO", "HALLO", "HOLA",
  "OH WELL", "AAH", "AHAHA", "HUH?", "THANKS", "NO PROBLEM",
  "NOPE", "YES", "HERE GOES", "LET'S GO", "HERE I COME", "YEAH",
  "WELCOME", "URGH", "LET ME THINK", "HMM", "WHOA", "WROOOAAR!",
  "WOW", "SNICKER", "CUTE LAUGH", "UNBELIEVABLE", "CRIES", "OK",
  "AGREE", "EH?", "BOO-HOO", "HEHEHE", "HEY", "OH, YEAH",
  "OH WOW!", "HEEEY", "GREETINGS", "OOPS", "WELL DONE", "OH MY",
  "EEK", "YAAAH", "GIGGLE", "GIVE ME", "GWAHAHAHA", "UGH",
  "SORRY", "FORGIVE ME", "I'M SORRY", "HEY!", "GOOD-BYE", "THANK YOU",
  "I'VE ARRIVED", "WEEP", "PARDON ME", "SO SORRY", "SEE YA", "EXCUSE ME",
  "OKAY THEN", "TUT", "BLUSH", "GO AHEAD", "CHEERS", "HEY?",
  "WHAT'S UP?", "HUH?", "NO", "SIGH", "HI", "YEP",
  "YEAH, YEAH", "BYE-BYE", "MEET YOU", "HAHAHA", "AIYEEH", "HIYAH",
  "MUHAHAHA", "LOL", "SNORT", "HUMPH", "HEY", "HE-HE-HE",
  "HEH", "HOHOHO", "THERE YOU GO", "OH, DEAR", "BYE FOR NOW", "ANGRY",
  "MUFUFU", "MMM", "HELLO?", "HI THERE", "NO WAY", "YAHOO",
  "YO", "WELCOME", "OK", "REGARDS", "LALALA", "YAY",
  "WAIL", "WOW", "BOO!", "WAHAHA", "...", "IDOL",
  "TOMORROW", "PLAYING", "ANIME", "JOB", "SONG", "HOME",
  "MOVIE", "SWEETS", "MONEY", "POCKET MONEY", "CHIT-CHAT", "TALK",
  "BATH", "PLAY HOUSE", "TOYS", "MUSIC", "CARDS", "SHOPPING",
  "CONVERSATION", "SCHOOL", "CAMERA", "VIEWING", "SPECTATE", "ANNIVERSARY",
  "YESTERDAY", "TODAY", "HABIT", "GROUP", "GOURMET", "GAME",
  "WORD", "COLLECTION", "STORE", "COMPLETE", "SERVICE", "MAGAZINE",
  "WALK", "WORK", "SYSTEM", "BICYCLE", "TRAINING", "CLASS",
  "LESSONS", "HOBBY", "INFORMATION", "SPORTS", "DAILY LIFE", "TEACHER",
  "SOFTWARE", "SONGS", "DIET", "TOURNAMENT", "TREASURE", "TRAVEL",
  "BIRTHDAY", "DANCE", "CHANNEL", "FISHING", "DATE", "LETTER",
  "EVENT", "DESIGN", "DIGITAL", "TEST", "DEPT. STORE", "TELEVISION",
  "TRAIN", "PHONE", "ITEM", "NAME", "NEWS", "POPULARITY",
  "STUFFED TOY", "PARTY", "COMPUTER", "FLOWERS", "HERO", "NAP",
  "HEROINE", "FASHION", "STUDY", "ADVENTURE", "BOARD", "BALL",
  "BOOK", "MACHINE", "FESTIVAL", "COMICS", "MAIL", "MESSAGE",
  "STORY", "PROMISE", "HOLIDAY", "DREAM", "KINDERGARTEN", "PLANS",
  "LIFE", "RADIO", "CRAZE", "VACATION", "LOOKS", "RENTAL",
  "WORLD", "BEAUTY", "DELIGHT", "STRANGENESS", "CLEVERNESS", "DISAPPOINTED",
  "COOLNESS", "SADNESS", "CUTENESS", "ANGER", "HEALTHY", "REGRET",
  "HAPPINESS", "DEPRESSED", "INCREDIBLE", "LIKES", "DISLIKE", "BORED",
  "IMPORTANT", "ALL RIGHT", "ADORE", "TOUGHNESS", "ENJOYMENT", "USELESS",
  "DROOLING", "EXCITED", "SKILLFUL", "TEARS", "HATE", "ROFL",
  "HAPPY", "ENERGETIC", "SURPRISE", "NERVOUS", "WANT", "SATISFIED",
  "RARE", "MESSED UP", "NO WAY", "DANGER", "LOVEY-DOVEY", "ANTICIPATION",
  "SMILE", "SUBTLE", "RECOMMEND", "SIMPLE", "NICE", "DIFFICULT",
  "EARTH TONES", "IMPLANT", "GOLDEN RATIO", "OMNIBUS", "STARBOARD", "MONEY RATE",
  "RESOLUTION", "CADENZA", "EDUCATION", "CUBISM", "CROSS-STITCH", "ARTERY",
  "BONE DENSITY", "GOMMAGE", "STREAMING", "CONDUCTIVITY", "COPYRIGHT", "TWO-STEP",
  "CONTOUR", "NEUTRINO", "HOWLING", "SPREADSHEET", "GMT", "IRRITABILITY",
  "FRACTALS", "FLAMBE", "STOCK PRICES", "PH BALANCE", "VECTOR", "POLYPHENOL",
  "UBIQUITOUS", "REM SLEEP", "SINGLE", "DOUBLE", "MIX BATTLE", "MULTI BATTLE",
  "LEVEL 50", "LEVEL 100", "COLOSSEUM", "POK?MON", "DRAWING", "RECORD",
  "GOTCHA", "CHAT", "FRIEND CODE", "CONNECTION", "VOICE CHAT", "WI-FI",
  "UNDERGROUND", "UNION", "POFFIN", "CONTEST", "BATTLE TOWER", "GTS",
  "SECRET BASE",
};
static const char *const mailTpl[5][20] = {
  { "Please!\n%0!", "Go! %0!", "I'll battle with\n%0!", "It's %0!", "%0, I'm going\nwith %1!", "Look at %0!", "I'll show you %0!", "Now!\n%0!", "I'll show you my\n%0 strategy!", "I'll %0!", "I'll shock you with\n%0!", "This is the beginning\nof %0!", "This battle is\n%0!", "I don't think I'll\never lose at %0!", "Team %0 is here!", "You think you can beat\n%0?", "%0!\n%1 power!", "This is the %0\nPok?mon!", "%0 won't lose!", "Please %0!\n%1!" },
  { "I win!\n%0!", "I won!\nI won with %0!", "%0 is strong,\nisn't it?", "It's %0\n%1 after all!", "%0, yay!", "Yay, %0!\n%1!", "Sorry, it's %0\n%1.", "%0!\nThank you!", "The way I feel now is\n%0!", "I wanted people to look at\nmy %0!", "It's all thanks to\n%0.", "I might have won with\n%0!", "I get the happiest with\n%0!", "%0 secured\nthe victory!", "This %0\nwas really good!", "%0\nwas fun, wasn't it?", "Huh?\n%0?!", "%0 is the toughest!", "Happy!\n%0 happy!", "How's that?!\n%0!" },
  { "You win...\n%0!", "%0 was the one\nthing I wanted to avoid...", "Waaah!\n%0!", "I want to go home with\n%0...", "%0!\n%1!", "Could it be...?\n%0...?", "%0!\nHow awful!", "I was confident about\n%0, too.", "You're %0,\naren't you?", "%0!\nCan't be anything else but.", "I feel so helplessly angry...\nIt's %0!", "%0 makes me sad...", "I feel sorry for\n%0!", "The way I feel now is\n%0...", "I lost, but I won at\n%0!", "I would've won if this\nwere %0...", "My head's filled with only\n%0 now!", "The way I lost...\nIt's like %0...", "Isn't %0\n%1?", "Aww... That's really\n%0..." },
  { "Hello!\n%0!", "I love %0!", "I love %0!\nI love %1, too!", "This %0 is\n%1, isn't it?", "I can do anything for\n%0!", "This %0 is\n%1!", "%0 is the real\n%1!", "It might be %0...", "There's only %0\nleft!", "It's %0!\nIt's %1!", "I prefer %0\nafter all!", "Is %0\n%1?", "Do you like %0?", "What do you think of\n%0?", "%0 is so\n%1!", "%0 are\n%1!", "%0, right?", "Did you know %0?\nIt's %1!", "Excuse me...\nIt's %0!", "%0, right?\n%1!" },
  { "%0!\nHello!", "Glad to meet you!\nI love %0!", "I'm a %0 Trainer!\nPlease battle me!", "Please trade!\nI'm offering %0!", "Please trade!\nI want a %0!", "I've entered the Union Room.", "Let's draw! I want to draw\n%0!", "I've got to go!\n%0!", "Please leave me alone...", "Anyone want to\n%0?", "Let's %0!", "Want to %0?", "I want to %0!", "OK!", "I don't want to\n%0.", "I'll go wait at the Colosseum\nnow.", "Please talk to me!", "Do you know where I am?", "I want to trade my %0.\nPlease talk to me.", "I want a %0 battle!\nPlease talk to me!" },
};

/* ---- mailbox (General 0x3FAC, 20 mails of 56 bytes) ---- */
static const char *const mailTypeName[12] = { "Grass Mail", "Flame Mail", "Bubble Mail", "Bloom Mail", "Tunnel Mail", "Steel Mail",
                                              "Heart Mail", "Snow Mail", "Space Mail", "Air Mail", "Mosaic Mail", "Brick Mail" };
static void mailExpand(char *out, size_t n, const char *tpl, const unsigned short *fld) {
    size_t o = 0;
    for (const char *p = tpl; *p && o + 1 < n; p++) {
        if (*p == '%' && (p[1] == '0' || p[1] == '1')) {
            unsigned w = fld[p[1] - '0'];
            const char *t = (w != 0xFFFF && (w & 0xFFF) < EC_NWORDS) ? ecWordTxt[w & 0xFFF] : "...";
            while (*t && o + 1 < n) out[o++] = *t++;
            p++;
        } else out[o++] = *p;
    }
    out[o] = 0;
}
static void buildMailbox(void) {
    int cnt = 0;
    for (int i = 0; i != 20; i++) {
        const unsigned char *m = svGen + 0x3FAC + 56 * i;
        if (m[7] < 12 && rd16(m + 8) && rd16(m + 8) != 0xFFFF) cnt++;
    }
    addRow(cGold, 1, "MAILBOX", "%d mails", cnt);
    if (!cnt) addRow(cDim, 0, "No mail saved.", NULL);
    for (int i = 0; i != 20; i++) {
        const unsigned char *m = svGen + 0x3FAC + 56 * i;
        if (!(m[7] < 12 && rd16(m + 8) && rd16(m + 8) != 0xFFFF)) continue;
        char who[24];
        g4text(m + 8, 8, who, sizeof(who));
        addRow(cText, 0, mailTypeName[m[7]], "from %s", who[0] ? who : "?");
        for (int k = 0; k != 3; k++) {
            const unsigned char *g = m + 32 + 8 * k;
            unsigned bank = rd16(g), no = rd16(g + 2);
            if (bank >= 5 || no >= 20) continue;
            unsigned short fld[2] = { (unsigned short)rd16(g + 4), (unsigned short)rd16(g + 6) };
            char t[200];
            mailExpand(t, sizeof(t), mailTpl[bank][no], fld);
            for (char *l = t; *l;) {
                char *e = strchr(l, '\n');
                if (e) *e = 0;
                if (*l) addRow(cDim, 0, l, NULL);
                if (!e) break;
                l = e + 1;
            }
        }
    }
}

static void buildRecords(void) {
    char buf[40];
    const unsigned char *g = svGen;
    int nreg = 0;
    for (int i = 0; i != 75; i++) if (g[0xC0EC + i] < 75) nreg++;
    addRow(cGold, 1, "PHONE BOOK", "%d numbers", nreg);
    for (int i = 0; i != 75; i++) {
        unsigned c = g[0xC0EC + i];
        if (c >= 75) continue;
        const unsigned char *rm = g + 0xBF98 + 4 * c;
        unsigned fl = rd16(rm), gift = rd16(rm + 2);
        char r[48] = "";
        if (fl & 2) snprintf(r, sizeof(r), "has a gift: %s", gift && gift <= 536 ? itemNames[gift] : "?");
        else if (fl & 1) snprintf(r, sizeof(r), "wants a rematch");
        addRow((fl & 3) ? cGreen : cText, 0, phoneName[c], "%s", r);
    }
    if (!nreg) addRow(cDim, 0, "No numbers registered yet.", NULL);
    buildMailbox();
    addRow(cGold, 1, "MOM'S SAVINGS", NULL);
    addRow(cText, 0, "Saved for you", "$%s", (fmtNum(buf, sizeof(buf), (double)rd32(g + 0xC0D8)), buf));
    unsigned long ap = rd32(g + 0xE548), dc = rd32(g + 0xE54C) & 0x7FFFFFFUL;
    int ndc = 0;
    for (int i = 0; i != 27; i++) ndc += (int)((dc >> i) & 1);
    addRow(cGold, 1, "POKEATHLON", NULL);
    addRow(cText, 0, "Athlete Points", "%s", (fmtNum(buf, sizeof(buf), (double)ap), buf));
    addRow(cText, 0, "Data cards received", "%d / 27", ndc);
    {   /* record tables: 10 events x 5 entries (u16 value, 6 more bytes); 0xFFFF = empty. Meaning of the values is not documented. */
        const unsigned char *pa = g + 0xE548 - 0xB74;
        addRow(cGold, 1, "POKEATHLON RECORDS", "raw values, best first");
        for (int pass = 0; pass != 2; pass++)
            for (int e = 0; e != 10; e++) {
                const unsigned char *t = pa + (pass ? 0x484 + e * 0xA4 : 0x2CC + e * 0x2C);
                char v[80] = "";
                int n = 0;
                for (int j = 0; j != 5; j++) {
                    unsigned x = rd16(t + j * 8);
                    if (x == 0xFFFF) continue;
                    size_t l = strlen(v);
                    snprintf(v + l, sizeof v - l, "%s%u", n ? " / " : "", x);
                    n++;
                }
                char l[32];
                snprintf(l, sizeof l, "%s event %d", pass ? "Link" : "Solo", e + 1);
                addRow(n ? cText : cDim, 0, l, "%s", n ? v : "-");
            }
    }
    unsigned char b[0x1C0];
    int ok = gsDecode(b);
    addRow(cGold, 1, "STATISTICS", ok ? NULL : "(could not be read)");
    if (!ok) return;
    static const struct { int idx; const char *name; } st[] = {
        { 0, "Steps walked" }, { 1, "Steps biked" }, { 8, "Wild encounters" }, { 9, "Trainer battles" }, { 10, "Pokemon caught" },
        { 11, "Fish landed" }, { 101, "Fish that got away" }, { 12, "Eggs hatched" }, { 120, "Eggs spun" }, { 5, "Berries planted" },
        { 116, "Fossils revived" }, { 41, "Sent to the Day-Care" }, { 42, "Opposing Pokemon fainted" }, { 97, "Your Pokemon fainted" },
        { 99, "Failed escapes" }, { 100, "Wild Pokemon that fled" }, { 74, "League wins" }, { 46, "Mail written" },
        { 50, "Nicknames given" }, { 51, "Premier Balls earned" }, { 95, "Ribbons earned" },
        { 91, "Contest entries (local)" }, { 92, "Contest entries (wireless)" }, { 93, "Contest wins (local)" }, { 94, "Contest wins (wireless)" },
        { 16, "Battle Tower battles" }, { 30, "Battle Tower wins" }, { 59, "Battle Frontier visits" },
        { 69, "Battle Points received" }, { 70, "Battle Points spent" }, { 36, "Money and points spent" },
        { 20, "Link trades" }, { 21, "Link battles" }, { 22, "Link wins" }, { 23, "Link losses" },
        { 25, "Wi-Fi trades" }, { 26, "Wi-Fi battles" }, { 27, "Wi-Fi wins" }, { 28, "Wi-Fi losses" },
        { 77, "Splashes" }, { 79, "Self-destructs" }, { 80, "Explosions" } };
    for (size_t i = 0; i != sizeof(st) / sizeof(st[0]); i++) {
        unsigned long v = gsVal(b, st[i].idx);
        addRow(v ? cText : cDim, 0, st[i].name, "%s", (fmtNum(buf, sizeof(buf), (double)v), buf));
    }
}

/* ---- STORY: event flags (Black/White-style bit array at 0x10C4 of the General block) ---- */
static int evFlag(int n) { return (svGen[0x10C4 + (n >> 3)] >> (n & 7)) & 1; }

static const struct { const char *leader, *city, *type; } johtoGym[8] = {
    { "Falkner", "Violet City", "Flying" }, { "Bugsy", "Azalea Town", "Bug" }, { "Whitney", "Goldenrod City", "Normal" },
    { "Morty", "Ecruteak City", "Ghost" }, { "Chuck", "Cianwood City", "Fighting" }, { "Jasmine", "Olivine City", "Steel" },
    { "Pryce", "Mahogany Town", "Ice" }, { "Clair", "Blackthorn City", "Dragon" } };
static const struct { const char *leader, *city, *type; } kantoGym[8] = {
    { "Brock", "Pewter City", "Rock" }, { "Misty", "Cerulean City", "Water" }, { "Lt. Surge", "Vermilion City", "Electric" },
    { "Erika", "Celadon City", "Grass" }, { "Janine", "Fuchsia City", "Poison" }, { "Sabrina", "Saffron City", "Psychic" },
    { "Blaine", "Cinnabar Island", "Fire" }, { "Blue", "Viridian City", "Mixed" } };
static const int kantoOrder[8] = { 2, 5, 3, 4, 1, 0, 6, 7 };

static void storyNext(char *a, size_t na, char *b, size_t nb) {
    const unsigned char *g = svGen;
    b[0] = 0;
    if (!evFlag(0x6A)) { snprintf(a, na, "Get your first Pokemon"); snprintf(b, nb, "Visit Prof. Elm in New Bark Town"); return; }
    for (int i = 0; i != 8; i++) {
        if ((g[0x7E] >> i) & 1) continue;
        snprintf(a, na, "%s Badge: %s", johtoBadge[i], johtoGym[i].city);
        const char *hint = "";
        if (i == 1 && !evFlag(0x7B)) hint = "   (Team Rocket is in Slowpoke Well)";
        else if (i == 4 && !evFlag(0xA2)) hint = "   (you need Surf, HM03)";
        else if (i == 5 && !evFlag(0xB9)) hint = "   (get the SecretPotion first)";
        else if (i == 6 && !evFlag(0xCA)) hint = "   (clear Team Rocket's hideout)";
        snprintf(b, nb, "%s uses %s%s", johtoGym[i].leader, johtoGym[i].type, hint);
        return;
    }
    int kn = 0;
    for (int i = 0; i != 8; i++) kn += (g[0x83] >> i) & 1;
    if (!(g[0x81] & 1) && kn == 0) {
        static const char *const e4[4] = { "Will", "Koga", "Bruno", "Karen" };
        const char *nx = "Lance";
        for (int i = 0; i != 4; i++) if (!evFlag(0xE4 + i)) { nx = e4[i]; break; }
        snprintf(a, na, "Beat the Elite Four at Indigo Plateau");
        snprintf(b, nb, "Through Victory Road (Route 26). Next up: %s", nx);
        return;
    }
    for (int k = 0; k != 8; k++) {
        int i = kantoOrder[k];
        if ((g[0x83] >> i) & 1) continue;
        snprintf(a, na, "%s Badge: %s", kantoBadge[i], kantoGym[i].city);
        snprintf(b, nb, "%s uses %s", kantoGym[i].leader, kantoGym[i].type);
        return;
    }
    if (evFlag(0x12B)) { snprintf(a, na, "Go to Mt. Silver and battle Red"); snprintf(b, nb, "Route 28, past Victory Road"); }
    else { snprintf(a, na, "Mt. Silver is next"); snprintf(b, nb, "It opens once all 16 badges are yours"); }
}

static const unsigned char *g_roam(int i) { return svGen + 0x68B4 + 0x14 * i; }

typedef struct { char k; const char *n; const char *w; int c; const char *rq; const char *ht; const char *mp; } StoryEnt;
static const StoryEnt storyList[] = {
    { 'S', "GETTING STARTED", "", 1, "", "", "" },
    { 'F', "Chose your starter Pokemon", "Elm Lab", 106, "", "Professor Elm offers Chikorita, Cyndaquil or|Totodile. Only one per save.", "New Bark Town" },
    { 'F', "Got the Pokedex", "Elm Lab", 107, "Pick a starter first.", "Elm gives it after the first errand.", "Cherrygrove City" },
    { 'F', "Got the PokeGear from Mom", "New Bark Town", 156, "", "Mom hands it over at home. The woman by Oak's|lab blocks the exit until then.", "New Bark Town" },
    { 'F', "Got the Apricorn Box", "Route 30", 109, "Reach Route 30.", "A man in the house on Route 30 gives it to you.", "Route 29" },
    { 'F', "Egg from Elm's assistant (Togepi)", "Violet City", 112, "Beat Falkner.", "Elm's assistant waits in the Violet Poke Mart and gives you the Egg.", "New Bark Town" },
    { 'F', "Got the Old Rod", "Route 32", 117, "Reach Route 32.", "The fisherman in the Route 32 Pokemon Center gives it.", "Violet City" },
    { 'S', "VIOLET CITY AND SPROUT TOWER", "", 1, "", "", "" },
    { 'J', "Zephyr Badge (Falkner)", "Violet City", 0, "Pass through Sprout Tower.", "Falkner uses Flying types. Rock Smash badge.", "Violet City|Violet Gym" },
    { 'F', "TM51 Roost from Falkner", "Violet City", 115, "Beat Falkner.", "Given with the badge.", "Violet City" },
    { 'F', "Traded Bellsprout for Onix", "Violet City", 113, "Own a Bellsprout.", "Trade in the Violet City house near the Gym.", "Violet City" },
    { 'F', "TM05 Roar (Route 32 man)", "Route 32", 110, "", "", "" },
    { 'S', "AZALEA TOWN AND ILEX FOREST", "", 1, "", "", "" },
    { 'F', "Beat the Rockets in Slowpoke Well", "Slowpoke Well", 123, "Reach Azalea Town.", "Beat Proton at the bottom. Kurt is freed.", "Slowpoke Well" },
    { 'F', "King's Rock from the Slowpoke Well man", "Slowpoke Well", 122, "", "", "" },
    { 'F', "HM01 Cut", "", 128, "Beat Bugsy and enter Ilex Forest.", "Find the charcoal maker's two Farfetch'd in Ilex Forest; he gives it.", "Ilex Forest" },
    { 'F', "Charcoal from the Azalea man", "Azalea Town", 129, "", "", "" },
    { 'J', "Hive Badge (Bugsy)", "Azalea Town", 1, "Clear Slowpoke Well.", "Bugsy uses Bug types. Cut badge.", "Azalea Town|Azalea Gym" },
    { 'F', "TM89 U-turn from Bugsy", "Azalea Town", 127, "", "", "" },
    { 'F', "TM12 Taunt from the Ilex Gate woman", "Ilex Forest Gate", 131, "", "", "" },
    { 'S', "GOLDENROD CITY AND ROUTE 35 TO 37", "", 1, "", "", "" },
    { 'J', "Plain Badge (Whitney)", "Goldenrod City", 2, "Cut through Ilex Forest.", "Whitney's Miltank hits hard with Rollout.", "Goldenrod City|Goldenrod Gym" },
    { 'F', "TM45 Attract from Whitney", "Goldenrod City", 133, "Beat Whitney.", "Given with the badge.", "Goldenrod City" },
    { 'F', "Got the Radio Card", "Goldenrod Radio Tower", 138, "Reach Goldenrod City.", "Answer the Radio Tower quiz on 1F.", "Goldenrod City|Goldenrod Radio Tower 1" },
    { 'F', "TM11 Sunny Day from the Radio Tower woman", "Radio Tower", 143, "", "", "" },
    { 'F', "Traded Drowzee for Machop", "Goldenrod City", 141, "", "", "" },
    { 'F', "BrightPowder from Mary", "", 145, "", "", "" },
    { 'F', "Eevee from Bill", "Goldenrod City", 149, "Reach Goldenrod City.", "Follow Bill back to his house.", "Goldenrod City|Goldenrod Bills House" },
    { 'F', "Dowsing Machine", "", 163, "", "", "" },
    { 'F', "Got a Magnet from Sunny", "Route 37", 165, "", "", "" },
    { 'S', "ECRUTEAK AND THE TOWERS", "", 1, "", "", "" },
    { 'F', "HM03 Surf", "", 162, "Reach Ecruteak City.", "Beat the Rocket Grunt at the Dance Theater; a bystander gives it.", "Ecruteak City" },
    { 'J', "Fog Badge (Morty)", "Ecruteak City", 3, "Pass the Burned Tower and Sudowoodo.", "Morty uses Ghost types. Surf badge.", "Ecruteak City|Ecruteak Gym" },
    { 'F', "TM30 Shadow Ball from Morty", "Ecruteak City", 166, "Beat Morty.", "Given with the badge.", "Ecruteak City" },
    { 'S', "OLIVINE, CIANWOOD AND ROUTE 38 TO 42", "", 1, "", "", "" },
    { 'F', "TM83 Natural Gift from the MooMoo Farm woman", "MooMoo Farm", 171, "", "", "" },
    { 'F', "Hard Stone from Arthur", "Route 36", 177, "", "", "" },
    { 'F', "Traded Krabby for Voltorb", "Olivine City", 190, "", "", "" },
    { 'F', "Got the Good Rod", "Olivine City", 189, "Reach Olivine City.", "The man in the green-roofed house gives it.", "Olivine City" },
    { 'F', "Borrowed a Shuckle", "Cianwood City", 191, "", "", "" },
    { 'F', "Returned (or kept) the loaned Shuckle", "", 193, "", "", "" },
    { 'F', "Got the SecretPotion", "Cianwood City", 185, "Reach Cianwood City.", "Given to heal Amphy in the Lighthouse.", "Cianwood City|Cianwood Pharmacy" },
    { 'F', "HM02 Fly", "", 187, "Beat Chuck.", "Chuck's wife meets you outside the Gym.", "Cianwood City" },
    { 'J', "Storm Badge (Chuck)", "Cianwood City", 4, "Reach Cianwood City.", "Chuck uses Fighting types. Fly badge.", "Cianwood City|Cianwood Gym" },
    { 'F', "TM01 Focus Punch from Chuck", "Cianwood City", 186, "", "", "" },
    { 'J', "Mineral Badge (Jasmine)", "Olivine City", 5, "Heal Amphy with the SecretPotion.", "Jasmine is back in the Olivine Gym. Steel types.", "Olivine City|Olivine Gym" },
    { 'F', "TM23 Iron Tail from Jasmine", "Olivine City", 194, "", "", "" },
    { 'S', "TEAM ROCKET AT GOLDENROD AND MAHOGANY", "", 1, "", "", "" },
    { 'F', "Beat the Rockets in the Radio Tower", "Goldenrod Radio Tower", 198, "Beat Pryce, then return to Goldenrod.", "Fight your way up the Radio Tower.", "Goldenrod City|Goldenrod Radio Tower 5" },
    { 'F', "TM10 Hidden Power (Lake of Rage man)", "Lake of Rage", 199, "", "", "" },
    { 'F', "Red Gyarados caught or beaten", "Lake of Rage", 362, "Reach Lake of Rage.", "Red Gyarados: catch it for the Red Scale.", "Lake of Rage" },
    { 'F', "Got the Red Scale", "Lake of Rage", 201, "", "", "" },
    { 'F', "Exchanged the Red Scale (Lake of Rage)", "Mahogany Town", 108, "", "", "" },
    { 'F', "Removed the first Electrode in the hideout", "Rocket Hideout", 203, "", "", "" },
    { 'F', "Removed the second Electrode in the hideout", "Rocket Hideout", 204, "", "", "" },
    { 'F', "Removed the third Electrode in the hideout", "Rocket Hideout", 205, "", "", "" },
    { 'F', "Cleared the Rocket Hideout", "Mahogany Town", 202, "Beat the Rockets at Mahogany Town.", "Go through the Rocket Hideout under Mahogany.", "Team Rocket HQ" },
    { 'F', "TM36 Sludge Bomb from the Route 43 guard", "Route 43", 206, "", "", "" },
    { 'J', "Glacier Badge (Pryce)", "Mahogany Town", 6, "Clear the Rocket Hideout.", "Pryce uses Ice types. Whirlpool needs this badge.", "Blackthorn City" },
    { 'F', "TM07 Hail from Pryce", "Mahogany Town", 210, "", "", "" },
    { 'F', "Traded Dragonair for Dodrio", "Blackthorn City", 208, "", "", "" },
    { 'S', "BLACKTHORN CITY AND THE DRAGON'S DEN", "", 1, "", "", "" },
    { 'F', "Dratini from the Dragon's Den master", "Dragon's Den", 220, "Answer the quiz questions correctly.", "Gift in the Dragon's Den shrine. Once per save.", "Dragon's Den" },
    { 'J', "Rising Badge (Clair)", "Blackthorn City", 7, "Pass the Dragon's Den quiz.", "Clair uses Dragon types.", "Blackthorn City|Blackthorn Gym" },
    { 'F', "TM59 Dragon Pulse from Clair", "Blackthorn City", 218, "", "", "" },
    { 'F', "BlackGlasses from the Dark Cave man", "Dark Cave", 223, "", "", "" },
    { 'S', "RUINS OF ALPH AND THE LEGENDARY BIRDS OF JOHTO", "", 1, "", "", "" },
    { 'F', "Solved the Kabuto puzzle", "Ruins of Alph", 2423, "Reach the Ruins of Alph.", "Slide the pieces to build the picture.", "Ruins of Alph" },
    { 'F', "Solved the Aerodactyl puzzle", "Ruins of Alph", 2424, "Reach the Ruins of Alph.", "Slide the pieces to build the picture.", "Ruins of Alph" },
    { 'F', "Solved the Omanyte puzzle", "Ruins of Alph", 2425, "Reach the Ruins of Alph.", "Slide the pieces to build the picture.", "Ruins of Alph" },
    { 'F', "Solved the Ho-Oh puzzle", "Ruins of Alph", 2426, "Reach the Ruins of Alph.", "Slide the pieces to build the picture.", "Ruins of Alph" },
    { 'F', "Opened the Escape Rope secret room", "Ruins of Alph", 539, "", "", "" },
    { 'F', "Opened the Flash secret room", "Ruins of Alph", 541, "", "", "" },
    { 'F', "Opened the Water Stone secret room", "Ruins of Alph", 543, "", "", "" },
    { 'F', "Opened the Ho-Oh secret room", "Ruins of Alph", 545, "", "", "" },
    { 'F', "Caught or beaten Sudowoodo", "Route 36", 361, "Reach Route 36.", "Use the SquirtBottle on the tree.", "Route 36" },
    { 'F', "Caught or beaten Snorlax", "Route 11", 371, "Reach Route 11 in Kanto.", "Play the PokeFlute channel on the PokeGear radio next to it.", "Route 11" },
    { 'F', "Tyrogue from the Karate King", "Mt. Mortar", 268, "Beat the Karate King in Mt. Mortar.", "Bring fewer than six Pokemon.", "Mt. Mortar" },
    { 'F', "TM37 Sandstorm from the Route 27 woman", "Route 27", 233, "", "", "" },
    { 'F', "Picked up HM07 Waterfall", "Ice Path", 1111, "Get through Route 44 to Ice Path.", "Item ball on Ice Path 1F, on the way to Blackthorn City.", "Ice Path" },
    { 'F', "Picked up TM18 Rain Dance", "Slowpoke Well", 1076, "Beat the Rockets in Slowpoke Well.", "Item ball on the lower floor, reached by Surfing.", "Slowpoke Well" },
    { 'S', "INDIGO PLATEAU", "", 1, "", "", "" },
    { 'F', "Beat Will", "Indigo Plateau", 228, "Win all eight Johto badges.", "Elite Four: Will (Psychic).", "Victory Road" },
    { 'F', "Beat Koga", "Indigo Plateau", 229, "Beat Will.", "Elite Four: Koga (Poison).", "Victory Road" },
    { 'F', "Beat Bruno", "Indigo Plateau", 230, "Beat Koga.", "Elite Four: Bruno (Fighting).", "Victory Road" },
    { 'F', "Beat Karen", "Indigo Plateau", 231, "Beat Bruno.", "Elite Four: Karen (Dark).", "Victory Road" },
    { 'C', "Beat Lance and became Champion", "Indigo Plateau", 0, "Beat all four.", "Champion Lance uses Dragon types.", "Victory Road" },
    { 'F', "Game cleared (credits)", "", 2404, "", "", "" },
    { 'S', "AFTER THE CREDITS", "", 2, "", "", "" },
    { 'F', "Everstone from Elm", "New Bark Town", 282, "", "", "" },
    { 'F', "Got the S.S. Ticket from Elm", "New Bark Town", 242, "Enter the Hall of Fame.", "Elm gives it back at his lab.", "New Bark Town" },
    { 'F', "Got the Expansion Card (Radio)", "Lavender Town", 287, "Reach Lavender Town.", "The Radio Station director gives it.", "" },
    { 'F', "S.S. Aqua docked", "Olivine City", 235, "", "", "" },
    { 'F', "Mystic Water from the Cherrygrove man", "Cherrygrove City", 243, "", "", "" },
    { 'F', "PP Max from the Vermilion man", "Vermilion City", 247, "", "", "" },
    { 'F', "Rare Candy from the Fan Club chairman", "Vermilion City", 248, "", "", "" },
    { 'F', "Got all four Frontier Prints", "", 253, "", "", "" },
    { 'F', "Quick Claw from the National Park woman", "National Park", 270, "", "", "" },
    { 'S', "KANTO (EAST) AND THE POWER PLANT", "", 2, "", "", "" },
    { 'K', "Thunder Badge (Lt. Surge)", "Vermilion City", 2, "Reach Vermilion City by S.S. Aqua.", "Surge uses Electric types.", "Vermilion City|Vermilion Gym" },
    { 'F', "TM34 Shock Wave from Lt. Surge", "Vermilion City", 385, "", "", "" },
    { 'F', "Restored the Power Plant's power", "Kanto Power Plant", 280, "Talk to Kanto Power Plant manager.", "Use the Machine Part from Cerulean.", "Kanto Power Plant" },
    { 'F', "Traded Dugtrio for Magneton", "Kanto Power Plant", 289, "", "", "" },
    { 'K', "Marsh Badge (Sabrina)", "Saffron City", 5, "Pass through Saffron City.", "Sabrina uses Psychic types.", "Saffron City|Saffron Gym" },
    { 'F', "TM48 Skill Swap from Sabrina", "Saffron City", 386, "", "", "" },
    { 'K', "Cascade Badge (Misty)", "Cerulean City", 1, "Reach Cerulean City.", "Misty uses Water types.", "Cerulean City" },
    { 'F', "TM03 Water Pulse from Misty", "Cerulean City", 384, "", "", "" },
    { 'K', "Boulder Badge (Brock)", "Pewter City", 0, "Reach Pewter City.", "Brock uses Rock types.", "Pewter City" },
    { 'F', "TM80 Rock Slide from Brock", "Pewter City", 383, "", "", "" },
    { 'F', "Traded Haunter for Xatu", "Pewter City", 307, "", "", "" },
    { 'F', "Upgrade from the Saffron guard", "Saffron City", 304, "", "", "" },
    { 'F', "TM29 Psychic from Mr. Psychic", "Saffron City", 303, "", "", "" },
    { 'F', "Cleanse Tag from the Route 5 grandma", "Route 5", 305, "", "", "" },
    { 'F', "Nugget from the Route 2 man", "Route 2", 308, "", "", "" },
    { 'F', "Sacred Ash from the Route 2 lab aide", "Route 2", 309, "", "", "" },
    { 'F', "TM47 Steel Wing from the Route 28 celebrity", "Route 28", 311, "", "", "" },
    { 'S', "KANTO (WEST) AND THE BADGES", "", 2, "", "", "" },
    { 'F', "West Kanto unlocked", "", 300, "Restore the Power Plant.", "Opens Lavender Town, Celadon and Fuchsia.", "Kanto Power Plant" },
    { 'K', "Rainbow Badge (Erika)", "Celadon City", 3, "Reach Celadon City.", "Erika uses Grass types.", "Celadon City|Celadon Gym" },
    { 'F', "TM19 Giga Drain from Erika", "Celadon City", 292, "", "", "" },
    { 'K', "Soul Badge (Janine)", "Fuchsia City", 4, "Reach Fuchsia City.", "Janine uses Poison types.", "Fuchsia City" },
    { 'F', "TM84 Poison Jab from Janine", "Fuchsia City", 301, "", "", "" },
    { 'K', "Volcano Badge (Blaine)", "Cinnabar Island", 6, "Reach Cinnabar Island.", "Blaine uses Fire types.", "Cinnabar Island" },
    { 'F', "TM50 Overheat from Blaine", "Cinnabar Island", 381, "", "", "" },
    { 'K', "Earth Badge (Blue)", "Viridian City", 7, "Win all other Kanto badges.", "Blue uses a balanced team.", "Viridian City|Viridian Gym" },
    { 'F', "TM92 Trick Room from Blue", "Viridian City", 382, "", "", "" },
    { 'F', "TM85 Dream Eater from the Viridian man", "Viridian City", 302, "", "", "" },
    { 'F', "Spell Tag from the Celadon man", "Celadon City", 344, "", "", "" },
    { 'F', "Lucky Punch from the Route 14 woman", "Route 14", 348, "", "", "" },
    { 'F', "Nugget from Ace Trainer Kevin", "", 290, "", "", "" },
    { 'F', "Traded the Pikachu with Lt. Surge", "Vermilion City", 354, "", "", "" },
    { 'F', "Traded Bonsly for Rhyhorn with Brock", "Diglett's Cave", 357, "", "", "" },
    { 'F', "Jasmine's Steelix trade", "Olivine City", 358, "", "", "" },
    { 'F', "Traded with Steven (Forretress / Beldum)", "", 359, "", "", "" },
    { 'S', "POST-GAME: LEGENDARY POKEMON", "", 3, "", "", "" },
    { 'F', "Caught Ho-Oh", "Bell Tower", 278, "HeartGold: Rainbow Wing.", "Bell Tower roof, HG only.", "Bell Tower" },
    { 'F', "Caught Lugia", "Whirl Islands", 279, "SoulSilver: Silver Wing.", "Whirl Islands, SS only.", "Whirl Islands" },
    { 'F', "Caught Suicune", "", 373, "Meet it at Ecruteak first.", "It runs from town to town.", "Roaming Johto" },
    { 'F', "Caught Zapdos", "Kanto Power Plant", 330, "Reach Kanto.", "Near the Kanto Power Plant.", "Kanto Power Plant" },
    { 'F', "Caught Articuno", "Seafoam Islands", 364, "Reach Kanto.", "Bottom of Seafoam Islands.", "Seafoam Islands" },
    { 'F', "Caught Moltres", "Mt. Silver", 365, "Reach Kanto.", "Mt. Silver summit area.", "Mt. Silver" },
    { 'F', "Caught Mewtwo", "Cerulean Cave", 363, "Beat Red.", "Deep in Cerulean Cave.", "Cerulean Cave" },
    { 'F', "Caught Groudon", "Embedded Tower", 377, "", "", "" },
    { 'F', "Caught Kyogre", "Embedded Tower", 378, "", "", "" },
    { 'F', "Caught Rayquaza", "Embedded Tower", 379, "", "", "" },
    { 'F', "Beat or escaped from Groudon / Kyogre", "Embedded Tower", 395, "", "", "" },
    { 'F', "Hoenn starter from Steven", "", 375, "Reach the Embedded Tower.", "Steven Stone gives it to you.", "Embedded Tower" },
    { 'S', "POST-GAME: MORE TO DO", "", 3, "", "", "" },
    { 'F', "Mt. Silver unlocked (all 16 badges)", "Route 28", 299, "Win all 16 badges.", "Route 28 opens the way to Mt. Silver.", "Route 28" },
    { 'N', "Beat Red at the top of Mt. Silver", "Mt. Silver", 0, "Win all 16 badges.", "Red waits at the top. Take strong Pokemon.", "Mt. Silver" },
    { 'F', "Eggs from Primo: Mareep", "Pokeathlon Dome", 345, "Visit the Pokeathlon Dome.", "Primo gives each Egg once.", "Pokeathlon Dome" },
    { 'F', "Eggs from Primo: Wooper", "Pokeathlon Dome", 346, "Visit the Pokeathlon Dome.", "Primo gives each Egg once.", "Pokeathlon Dome" },
    { 'F', "Eggs from Primo: Slugma", "Pokeathlon Dome", 347, "Visit the Pokeathlon Dome.", "Primo gives each Egg once.", "Pokeathlon Dome" },
    { 'F', "Saw the Johto Dex certificate", "New Bark Town", 323, "", "", "" },
    { 'F', "Saw the National Dex certificate", "New Bark Town", 324, "", "", "" },
    { 'F', "Oak acknowledged your Johto Dex", "", 2439, "", "", "" },
    { 'F', "Oak acknowledged your National Dex", "", 2440, "", "", "" },
    { 'F', "Met the Route 47 Embedded Tower hiker", "Route 47", 337, "", "", "" },
    { 'F', "Won a Bug-Catching Contest", "National Park", 321, "", "", "" },
    { 'F', "Lure Ball from the Route 32 Kurt fan", "Route 32", 372, "", "", "" },
    { 'S', "POKEMON FROM THE STORY", "", 0, "", "", "" },
    { 'D', "Have a starter Pokemon (any stage)", "Party or box", 0, "", "", "" },
    { 'D', "Have a Togepi or its evolutions", "Elm's Egg", 1, "", "", "" },
    { 'D', "Have an Eevee or its evolutions", "Bill", 2, "", "", "" },
    { 'D', "Have a Tyrogue or its evolutions", "Mt. Mortar", 3, "", "", "" },
    { 'D', "Have a Dratini or its evolutions", "Dragon's Den", 4, "", "", "" },
    { 'D', "Have a Shuckle", "Cianwood City", 5, "", "", "" },
    { 'D', "Have a fossil Pokemon", "Ruins of Alph", 6, "", "", "" },
    { 'D', "Have an Unown", "Ruins of Alph", 7, "", "", "" },
    { 'S', "ONE CHANCE PER SAVE", "", 0, "", "", "" },
    { 'M', "Starter: only one of the three", "", 0, "", "", "" },
    { 'M', "Eevee, Togepi Egg, Tyrogue: one each", "", 0, "", "", "" },
    { 'M', "Dratini: the Dragon's Den master gives one", "", 0, "", "", "" },
    { 'M', "Primo's Eggs: one of each, never again", "", 0, "", "", "" },
    { 'M', "Legendaries: save before every encounter", "", 0, "", "", "" },
    { 'S', "TOWNS VISITED (FLY POINTS)", "", 0, "", "", "" },
    { 'F', "Visited New Bark Town", "", 2491, "", "", "" },
    { 'F', "Visited Cherrygrove City", "", 2492, "", "", "" },
    { 'F', "Visited Violet City", "", 2493, "", "", "" },
    { 'F', "Visited Azalea Town", "", 2494, "", "", "" },
    { 'F', "Visited Goldenrod City", "", 2495, "", "", "" },
    { 'F', "Visited Ecruteak City", "", 2496, "", "", "" },
    { 'F', "Visited Olivine City", "", 2497, "", "", "" },
    { 'F', "Visited Cianwood City", "", 2498, "", "", "" },
    { 'F', "Visited Mahogany Town", "", 2499, "", "", "" },
    { 'F', "Visited Lake of Rage", "", 2500, "", "", "" },
    { 'F', "Visited Blackthorn City", "", 2501, "", "", "" },
    { 'F', "Visited Mt. Silver", "", 2502, "", "", "" },
    { 'F', "Visited Pallet Town", "", 2480, "", "", "" },
    { 'F', "Visited Viridian City", "", 2481, "", "", "" },
    { 'F', "Visited Pewter City", "", 2482, "", "", "" },
    { 'F', "Visited Cerulean City", "", 2483, "", "", "" },
    { 'F', "Visited Lavender Town", "", 2484, "", "", "" },
    { 'F', "Visited Vermilion City", "", 2485, "", "", "" },
    { 'F', "Visited Celadon City", "", 2486, "", "", "" },
    { 'F', "Visited Fuchsia City", "", 2487, "", "", "" },
    { 'F', "Visited Cinnabar Island", "", 2488, "", "", "" },
    { 'F', "Visited Indigo Plateau", "", 2489, "", "", "" },
    { 'F', "Visited Saffron City", "", 2490, "", "", "" },
    { 'F', "Visited Union Cave", "", 2507, "", "", "" },
    { 'F', "Visited Safari Zone", "", 2510, "", "", "" },
    { 'F', "Visited Battle Frontier", "", 2511, "", "", "" },
    { 'F', "Visited Victory Road", "", 2513, "", "", "" },
    { 'F', "Visited Pokeathlon Dome", "", 2515, "", "", "" },
    { 'F', "Visited Mt. Moon", "", 2516, "", "", "" },
    { 'F', "Visited Rock Tunnel", "", 2517, "", "", "" },
};

static int storyDone(const StoryEnt *e, int *known) {
    *known = 1;
    switch (e->k) {
    case 'F': return evFlag(e->c);
    case 'J': return (svGen[0x7E] >> e->c) & 1;
    case 'K': return (svGen[0x83] >> e->c) & 1;
    case 'C': return svGen[0x81] & 1;
    case 'D': {
        static const short grp[][12] = { {152,153,154,155,156,157,158,159,160,0}, {175,176,468,0}, {133,134,135,136,196,197,470,471,0}, {236,106,107,237,0},
                                         {147,148,149,0}, {213,0}, {138,139,140,141,142,0}, {201,0} };
        for (const short *p = grp[e->c]; *p; p++) if ((svGen[HG_DEX + 4 + ((*p - 1) >> 3)] >> ((*p - 1) & 7)) & 1) return 1;
        return 0;
    }
    default: *known = 0; return 0;
    }
}

static void buildStory(void) {
    char a[64], b[96];
    storyNext(a, sizeof(a), b, sizeof(b));
    addRow(cGold, 1, "SUGGESTED NEXT STEP", NULL);
    addRow(cText, 0, a, NULL);
    addRow(cDim, 0, b, NULL);
    addRow(cGold, 1, "GUIDES", NULL);
    rowSx = -2001; addRow(cText, 0, "Full walkthrough", "A: open at your chapter");
    rowSx = -2002; addRow(cText, 0, "Recommended next actions", "A: open");
    int n = (int)(sizeof(storyList) / sizeof(storyList[0])), tot = 0, got = 0, rt[4] = {0}, rg[4] = {0}, reg = 0;
    for (int i = 0; i != n; i++) {
        const StoryEnt *e = &storyList[i];
        if (e->k == 'S') { reg = e->c; continue; }
        int kn, d = storyDone(e, &kn);
        if (!kn) continue;
        tot++; got += d; rt[reg]++; rg[reg] += d;
    }
    static const char *const rn[4] = { "", "JOHTO", "KANTO", "POST-GAME" };
    for (int r = 1; r != 4; r++) {
        char bar[32];
        int pct = rt[r] ? rg[r] * 100 / rt[r] : 0, f = pct / 10;
        for (int j = 0; j != 10; j++) bar[j] = j < f ? '#' : '-';
        bar[10] = 0;
        char l[48];
        snprintf(l, sizeof l, "%s  %d / %d", rn[r], rg[r], rt[r]);
        addRow(pct == 100 ? cGC : cText, 0, l, "[%s] %d%%", bar, pct);
    }
    addRow(cGold, 1, storyHide ? "ALL EVENTS (Y: show finished)" : "ALL EVENTS (Y: hide finished)", "%d / %d", got, tot);
    for (int i = 0; i != n; i++) {
        const StoryEnt *e = &storyList[i];
        if (e->k == 'S') {
            int st = 0, sd = 0;
            for (int j = i + 1; j != n && storyList[j].k != 'S'; j++) {
                int kn, d = storyDone(&storyList[j], &kn);
                if (!kn) continue;
                st++; sd += d;
            }
            if (st) addRow(cGold, 1, e->n, "%d / %d", sd, st);
            else addRow(cGold, 1, e->n, NULL);
            continue;
        }
        int kn, d = storyDone(e, &kn);
        if (storyHide && d) continue;
        char l[64];
        if (e->k == 'M') { snprintf(l, sizeof(l), "- %s", e->n); addRow(cDim, 0, l, NULL); continue; }
        snprintf(l, sizeof(l), "%s %s", !kn ? "[?]" : d ? "[x]" : "[ ]", e->n);
        rowSx = i + 1;
        addRow(!kn ? cDim : d ? cGC : cText, 0, l, "%s", kn ? e->w : "not in save");
    }
    addRow(cGold, 1, "ROAMING POKEMON", NULL);
    int roam = 0;
    for (int i = 0; i != 4; i++) {
        const unsigned char *r = g_roam(i);
        int sp = (int)rd16(r + 0xC);
        if (sp < 1 || sp > 493) continue;
        char l[64];
        snprintf(l, sizeof(l), "%s", dexNameOf(sp));
        rowSp = sp;
        addRow(r[0x12] ? cGC : cDim, 0, l, "Lv %d  %s", r[0x10], r[0x12] ? "roaming" : "not roaming");
        roam++;
    }
    if (!roam) addRow(cDim, 0, "None yet", NULL);
    addRow(cGold, 1, "DAYCARE", NULL);
    int dc = 0;
    for (int i = 0; i != 2; i++) {
        Mon m;
        if (!pk4Decode(svGen + 0x15FC + 236 * i, 1, &m) || m.egg) continue;
        char l[64], nm[48];
        monName(&m, nm, sizeof(nm));
        snprintf(l, sizeof(l), "%s%s", m.shiny ? "* " : "", nm);
        rowSp = m.species; rowShiny = m.shiny;
        addRow(cText, 0, l, "+%lu exp", rd32(svGen + 0x15FC + 236 * i + 232));
        dc++;
    }
    if (!dc) addRow(cDim, 0, "Nobody is at the daycare", NULL);
    else addRow(rd32(svGen + 0x15FC + 472) ? cGC : cDim, 0, "Egg", "%s", rd32(svGen + 0x15FC + 472) ? "waiting to be picked up" : "not yet");
    addRow(cGold, 1, "HALL OF FAME", NULL);
    if (!svHof) addRow(cDim, 0, "Not read yet (read the cartridge again)", NULL);
    else {
        unsigned total = (unsigned)rd32(svHof + 0x2AAC), next = (unsigned)rd32(svHof + 0x2AA8);
        addRow(total ? cGC : cDim, 0, "Times entered", "%u", total);
        if (total && next < 30 + 1) {
            const unsigned char *t = svHof + ((next + 29) % 30) * 0x16C;
            addRow(cText, 0, "Latest entry", "%04u-%02u-%02u", rd16(t + 0x168), t[0x16A], t[0x16B]);
            for (int i = 0; i != 6; i++) {
                const unsigned char *m = t + i * 60;
                int sp = (int)rd16(m);
                if (sp < 1 || sp > 493) continue;
                char l[64], nick[24];
                g4text(m + 0xC, 11, nick, sizeof(nick));
                const char *nm = dexNameOf(sp);
                if (nick[0] && nm && strcasecmp(nick, nm) != 0) snprintf(l, sizeof(l), "%s (%s)", nick, nm);
                else snprintf(l, sizeof(l), "%s", nm ? nm : "?");
                rowSp = sp;
                addRow(cText, 0, l, "Lv %d", m[2]);
            }
        }
    }
    addRow(cDim, 0, "Ticks come from the save file event flags.", NULL);
    addRow(cDim, 0, "[?] = the game keeps no record of it.", NULL);
}

/* HALL OF FAME browser: one entry at a time (left/right), newest first */
static void buildHof(void) {
    if (!svHof) { addRow(cDim, 0, "Not read yet (read the cartridge again)", NULL); return; }
    unsigned total = (unsigned)rd32(svHof + 0x2AAC), next = (unsigned)rd32(svHof + 0x2AA8);
    int have = total > 30 ? 30 : (int)total;
    if (!have || next >= 30) { addRow(cDim, 0, "Nobody has entered the Hall of Fame yet", NULL); return; }
    if (hofSel >= have) hofSel = 0;
    if (hofSel < 0) hofSel = have - 1;
    const unsigned char *t = svHof + (((int)next + 29 - hofSel) % 30) * 0x16C;
    char h[64];
    snprintf(h, sizeof h, "ENTRY %d OF %d%s", hofSel + 1, have, hofSel == 0 ? "  (latest)" : "");
    addRow(cGold, 1, h, "%04u-%02u-%02u", rd16(t + 0x168), t[0x16A], t[0x16B]);
    addRow(cDim, 0, "Times entered", "%u", total);
    for (int i = 0; i != 6; i++) {
        const unsigned char *m = t + i * 60;
        int sp = (int)rd16(m);
        if (sp < 1 || sp > 493) continue;
        char l[64], nick[24], ot[24];
        g4text(m + 0xC, 11, nick, sizeof(nick));
        g4text(m + 0x22, 8, ot, sizeof(ot));
        const char *nm = dexNameOf(sp);
        unsigned pid = rd32(m + 4), oid = rd32(m + 8);
        int shiny = (((oid & 0xFFFF) ^ (oid >> 16) ^ (pid & 0xFFFF) ^ (pid >> 16)) < 8);
        if (nick[0] && nm && strcasecmp(nick, nm) != 0) snprintf(l, sizeof l, "%s%s (%s)", shiny ? "* " : "", nick, nm);
        else snprintf(l, sizeof l, "%s%s", shiny ? "* " : "", nm ? nm : "?");
        rowSp = sp; rowShiny = shiny;
        addRow(cText, 0, l, "Lv %d", m[2]);
        char mv[64] = ""; int len = 0;
        for (int j = 0; j != 4; j++) {
            unsigned id = rd16(m + 0x32 + 2 * j);
            if (id < 1 || id > 467) continue;
            len += snprintf(mv + len, sizeof mv - (size_t)len, "%s%s", len ? ", " : "", moveNames[id]);
        }
        addRow(cDim, 0, mv[0] ? mv : "No moves recorded", NULL);
        snprintf(l, sizeof l, "Trainer %s", ot[0] ? ot : "?");
        addRow(cDim, 0, l, "ID %05u", oid & 0xFFFF);
    }
}

static void infoBuild(void) {
    nIr = 0;
    rowSp = rowShiny = rowMon = rowIc = rowWp = rowSx = 0;
    if (!svGen && infoSec != 5) return;
    switch (infoSec) {
    case 0: buildTrainer(); break;
    case 1: buildDex(); break;
    case 2: buildParty(); break;
    case 3: buildBoxes(); break;
    case 4: buildBag(); break;
    case 5: buildWalker(); break;
    case 6: buildStory(); break;
    case 10: buildHof(); break;
    default: buildRecords(); break;
    }
    int pg = infoPage();
    if (infoCur >= nIr) infoCur = nIr - 1;
    if (infoCur < 0) infoCur = 0;
    int maxScr = nIr > pg ? nIr - pg : 0;
    if (infoCur < infoScr) infoScr = infoCur;
    if (infoCur >= infoScr + pg) infoScr = infoCur - pg + 1;
    if (infoScr > maxScr) infoScr = maxScr;
    if (infoScr < 0) infoScr = 0;
}

static void drawItemIcon(int id, float x, float y, float size) {
    if (iaOk && id >= 1 && id <= 536) drawCell(iaBase, id, 32, 32, x, y, size / 32.0f, 1.0f);
}
static void drawSpriteCell(int sp, int shiny, float x, float y, float size, float alpha) {
    if (size >= 40 && drawHiRes(sp, shiny, x, y, size, alpha)) return;
    if (strollOk && sp >= 1 && sp <= 493) drawCell(strollBase, (sp - 1) + (shiny ? 493 : 0), 32, 32, x, y, size / 32.0f, alpha);
}

static int hrSpeciesFromName(const char *name) {
    if (!name) return 0;
    for (int sp = 1; sp <= 493; sp++) {
        const char *n = dexNameOf(sp);
        if (n && !strcasecmp(n, name)) return sp;
    }
    return 0;
}

static void drawMonDetail(void) {
    Mon m;
    char nm[48], buf[64];
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    if (!monFromCode(infoDetail, &m)) { T(8, 1, 0.7f, cText, "Pokemon"); return; }
    monName(&m, nm, sizeof(nm));
    T(8, 1, 0.7f, cText, "%s%s", m.shiny ? "* " : "", nm);
    TR(392, 6, 0.45f, cText, "%s", m.gender == 2 ? "" : (m.gender ? "Female" : "Male"));
    if (m.egg) { T(12, 50, 0.5f, cText, "An egg."); return; }
    drawSpriteCell(m.species, m.shiny, 8, 30, 96, 1.0f);
    cryHi(m.species);
    float x = 116, y = 30, dy = 14;
    const char *sp = dexNameOf(m.species);
    TF(x, y, 0.42f, 276, cGold, "#%03d %s   Lv %d", m.species, sp ? sp : "?", m.level); y += dy;
    if (infoDetail <= 6 && m.maxhp) { TF(x, y, 0.4f, 276, cText, "HP %d / %d", m.hp, m.maxhp); y += dy; }
    TF(x, y, 0.4f, 276, cText, "Nature: %s", natureNames[m.nature]); y += dy;
    TF(x, y, 0.4f, 276, cText, "Ability: %s", m.ability < 319 ? abilityNames[m.ability] : "?"); y += dy;
    TF(x, y, 0.4f, 250, cText, "Item: %s", m.item > 0 && m.item <= 536 ? itemNames[m.item] : "none");
    drawItemIcon(m.item, 372, y - 3, 20); y += dy;
    TF(x, y, 0.4f, 276, cText, "OT: %s   ID %05d / %05d", m.ot, m.tid, m.sid); y += dy;
    TF(x, y, 0.4f, 250, cText, "Ball: %s", (m.ball >= 1 && m.ball <= 25) ? itemNames[m.ball <= 16 ? m.ball : m.ball + 475] : "?");
    if (m.ball >= 1 && m.ball <= 25) drawItemIcon(m.ball <= 16 ? m.ball : m.ball + 475, 372, y - 3, 20);
    y += dy;
    TF(x, y, 0.4f, 276, cText, "Met: %s, Lv %d", m.metLoc >= 0 && m.metLoc < 235 ? locNames[m.metLoc] : "?", m.metLv); y += dy;
    snprintf(buf, sizeof(buf), "%lu", m.exp);
    TF(x, y, 0.4f, 276, cDim, "Friendship %d   Exp %s", m.friendship, buf);
    char mv[8];
    for (int k = 0; k != 4; k++) {
        int id = m.moves[k];
        float mx = 8 + (k & 1) * 196, my = 134.0f + (float)(k >> 1) * 15;
        C2D_DrawRectSolid(mx, my, Z_ROW, 190, 14, cRow);
        snprintf(mv, sizeof(mv), "%d", k + 1);
        TF(mx + 4, my, 0.4f, 182, cText, "%s", id >= 1 && id <= 467 ? moveNames[id] : "-");
    }
    static const char *const sn[6] = { "HP", "Atk", "Def", "SpA", "SpD", "Spe" };
    static const int ix[6] = { 0, 1, 2, 4, 5, 3 };    /* stored order is HP Atk Def Spe SpA SpD */
    C2D_DrawRectSolid(0, 168, Z_ROW, 400, 13, cDark);
    T(8, 167, 0.4f, cCyan, "STATS");
    int ti = 0, te = 0;
    for (int i = 0; i != 6; i++) {
        float cx = 62.0f + (float)i * 56;
        TC(cx, 167, 0.4f, cGold, "%s", sn[i]);
        TC(cx, 184, 0.42f, m.iv[ix[i]] == 31 ? cGC : cText, "%d", m.iv[ix[i]]);
        TC(cx, 200, 0.42f, m.ev[ix[i]] ? cText : cDim, "%d", m.ev[ix[i]]);
        ti += m.iv[i]; te += m.ev[i];
    }
    T(8, 184, 0.4f, cDim, "IVs");
    T(8, 200, 0.4f, cDim, "EVs");
    TR(392, 184, 0.38f, cDim, "total %d", ti);
    TR(392, 200, 0.38f, cDim, "total %d", te);
    TF(8, 222, 0.34f, 384, cDim, "left/right: previous / next Pokemon     A or B: back");
}

static void drawWallpaper(int w) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    static const char *const nm[24] = { "Forest", "City", "Desert", "Savanna", "Crag", "Volcano", "Snow", "Cave", "Beach", "Seafloor", "River", "Sky",
        "Poke Center", "Machine", "Checks", "Simple", "Heart", "Soul", "Big Brother", "Pokeathlon", "Trio", "Spiky-eared Pichu", "Kimono Girl", "Revival" };
    T(8, 1, 0.7f, cText, "WALLPAPER: %s", nm[w % 24]);
    if (!wpOk) { TC(200, 110, 0.42f, cDim, "Wallpaper pictures are not in this build."); return; }
    Tex3DS_SubTexture sub;
    float W = (float)wpImg.tex->width, H = (float)wpImg.tex->height;
    int cx = (w % 6) * 168, cy = (w / 6) * 160;
    sub.width = 168; sub.height = 160;
    sub.left = cx / W; sub.right = (cx + 168) / W;
    sub.top = 1.0f - cy / H; sub.bottom = 1.0f - (cy + 160) / H;
    C2D_Image img = { wpImg.tex, &sub };
    C2D_DrawImageAt(img, 200 - 168 * 0.65f * 1.0f + 0.0f, 28, Z_ROW, NULL, 1.3f, 1.3f);
    TC(200, 226, 0.34f, cDim, "A or B: back");
}

static void drawStoryDet(void) {
    const StoryEnt *e = &storyList[storyDet - 1];
    int kn, d = storyDone(e, &kn);
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    TF(8, 1, 0.55f, 384, cText, "%s", e->n);
    float y = 30;
    TF(8, y, 0.4f, 384, !kn ? cDim : d ? cGC : cGold, "%s", !kn ? "The save does not record this one." : d ? "[x] Done" : "[ ] Not done yet");
    y += 18;
    if (e->w[0]) { TF(8, y, 0.4f, 384, cCyan, "Where: %s", e->w); y += 18; }
    const char *blocks[2] = { e->rq, e->ht };
    static const char *const bn[2] = { "NEEDS FIRST", "HOW" };
    for (int b = 0; b != 2; b++) {
        if (!blocks[b][0]) continue;
        C2D_DrawRectSolid(0, y - 1, Z_ROW, 396, 14, cDark);
        TF(8, y, 0.36f, 384, cGold, "%s", bn[b]);
        y += 16;
        const char *p = blocks[b];
        while (*p) {
            char line[80];
            size_t n = strcspn(p, "|");
            if (n > 79) n = 79;
            memcpy(line, p, n); line[n] = 0;
            TF(12, y, 0.38f, 380, b ? cText : cRed, "%s", line);
            y += 16;
            p += n; if (*p == '|') p++;
        }
        y += 4;
    }
    if (!e->rq[0] && !e->ht[0]) TF(12, y, 0.38f, 380, cDim, "No notes for this one yet.");
}
static void drawInfoTop(void) {
    if (infoWp) { drawWallpaper(infoWp - 1); return; }
    if (infoDetail) { drawMonDetail(); return; }
    if (storyDet) { drawStoryDet(); return; }
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    if (infoMenu) {
        T(8, 1, 0.7f, cText, "GAME SAVE INFO");
        if (svGen) {
            char a[64], b[96];
            storyNext(a, sizeof a, b, sizeof b);
            T(12, 40, 0.45f, cGold, "SUGGESTED NEXT STEP");
            TF(12, 64, 0.45f, 376, cText, "%s", a);
            TF(12, 84, 0.4f, 376, cDim, "%s", b);
            T(12, 130, 0.4f, cDim, "Pick a section on the lower screen.");
            T(12, 148, 0.4f, cDim, "Data is from the last cartridge sync.");
            return;
        }
    } else T(8, 1, 0.7f, cText, "SAVE: %s", infoSecName[infoSec]);
    if (!svGen) {
        T(12, 50, 0.5f, cText, "No save data yet.");
        T(12, 72, 0.42f, cDim, "Put a HeartGold / SoulSilver cartridge in the slot and");
        T(12, 86, 0.42f, cDim, "use Menu > Sync from game cart.");
        return;
    }
    int pg = infoPage(), pitch = infoPitch();
    for (int i = 0; i != pg; i++) {
        int k = infoScr + i;
        if (k >= nIr) break;
        float y = 28.0f + (float)(i * pitch), ty = y + (pitch - 13) / 2.0f;
        const IRow *r = &ir[k];
        C2D_DrawRectSolid(0, y, Z_ROW, 396, (float)(pitch - 1), k == infoCur ? cCursor : (r->hdr ? cDark : ((k & 1) ? cRow : cPanel)));
        float tx0 = 8;
        if (r->sp) drawSpriteCell(r->sp, r->shiny, 6, y, (float)(pitch - 1), (r->col == cDim) ? 0.5f : 1.0f);
        if (r->sp && k == infoCur) cryHi(r->sp);
        else if (r->ic) drawItemIcon(r->ic, 6, y, (float)(pitch - 1));
        if (pitch == 20 && !r->hdr) tx0 = 8 + (float)pitch;
        TF(tx0, ty, 0.4f, r->r[0] ? 250 - tx0 : 380 - tx0, r->col, "%s", r->l);
        if (r->r[0]) TRF(390, ty, 0.4f, 190, r->hdr ? cGold : r->col, "%s", r->r);
    }
    if (nIr > pg) {
        float h = 210.0f * (float)pg / (float)nIr, y0 = 28.0f + 210.0f * (float)infoScr / (float)nIr;
        C2D_DrawRectSolid(397, y0, Z_MARK, 3, h, cDim);
    }
}

static void drawInfoBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "GAME SAVE INFO");
    for (int i = 0; i != INFO_ROWS; i++) {
        float y = 27.0f + (float)i * 16;
        int on = infoMenu ? i == infoMenuRow : infoOrd[i] == infoSec;
        C2D_DrawRectSolid(2, y, Z_ROW, 316, 15, on ? (infoMenu ? cCursor : cSel) : cPanel);
        TC(160, y, 0.42f, on ? cText : cDim, "%s", infoSecName[infoOrd[i]]);
    }
    static const char *const hint[INFO_SECS] = { "up/down: scroll", "A: Pokedex page  Y: filter  left/right: page",
                                                 "up/down: pick   A: details", "left/right: box  A: details  Y: search all", "up/down: scroll   left/right: page",
                                                 "up/down: pick   A: open or details", "up/down  A: how  X: map  Y: hide done", "up/down: scroll   left/right: page", "", "", "left/right: entry   up/down: scroll" };
    TF(6, 205, 0.36f, 308, cText, "%s", infoMenu ? "up/down: pick   A: open" : storyDet ? "A or B: back   X: show on the map" : hint[infoSec]);
    TF(6, 217, 0.36f, 308, cDim, infoMenu ? "tap or A: open     B or START: back" : "B: back to the sections     START: home");
    TF(6, 228, 0.34f, 308, cDim, "* = shiny. Data is from the last cartridge sync.");
}

/* jump to the previous / next row that holds a Pokemon, and show it */
static void infoStepMon(int dir) {
    int k = infoCur;
    for (;;) {
        k += dir;
        if (k < 0 || k >= nIr) return;
        if (ir[k].mon && ir[k].mon != infoDetail) { infoCur = k; infoDetail = ir[k].mon; infoBuild(); return; }
    }
}

static unsigned char *gBin;
static int toolSel, toolScr, toolRead;
static int toolRet = 0;   /* the Companion tools were opened from the Story section */
static void toolOpenScreen(int mode);
static void toolGoPage(int pg);
static int toolLoad(void);
static void toolItems(void);
static void toolBuild(void);
static int gFind(const char *name);
static int storyChapter(void) {
    int nj = 0, nk = 0;
    for (int i = 0; i != 8; i++) { nj += (svGen[0x7E] >> i) & 1; nk += (svGen[0x83] >> i) & 1; }
    if (svGen[0x81] & 1 || nk) { if (nk >= 8) return 15; if (nk >= 4) return 14; if (nk >= 1) return 13; return 12; }
    static const char chap[9] = { 1, 3, 4, 5, 6, 6, 7, 9, 10 };
    if (nj == 7 && !evFlag(198)) return 8;
    if (nj >= 8 && evFlag(228)) return 11;
    return chap[nj > 8 ? 8 : nj];
}
static void storyOpenGuide(int walk) {
    infoOpen = 0; toolRet = 1;
    toolOpenScreen(0);
    if (!gBin) return;
    int pg = -1;
    if (walk) {
        static const char *const nm[16] = { "", "1. New Bark, Cherrygrove", "2. Violet City, Falkner", "3. Azalea, Slowpoke Well", "4. Goldenrod, Whitney", "5. Ecruteak, Morty",
            "6. Olivine, Cianwood", "7. Mahogany, Pryce", "8. Radio Tower, Ice Path", "9. Blackthorn, Clair", "10. Ho-Oh, Lugia, Elm", "11. Elite Four",
            "12. Kanto: Vermilion", "13. Kanto: Saffron etc", "14. Kanto: last 4 gyms", "15. Mt. Silver, after" };
        int ch = svGen ? storyChapter() : 1;
        pg = gFind(nm[ch]);
    } else pg = gFind("Recommended next actions");
    if (pg >= 0) toolGoPage(pg);
}
static void infoInput(u32 down, u32 rep) {
    if (infoWp) { if (down & (KEY_A | KEY_B)) infoWp = 0; return; }
    if (infoDetail) {
        if (down & (KEY_A | KEY_B)) infoDetail = 0;
        if (rep & (KEY_LEFT | KEY_UP)) infoStepMon(-1);
        if (rep & (KEY_RIGHT | KEY_DOWN)) infoStepMon(1);
        infoBuild();
        return;
    }
    if (storyDet) {
        if (down & (KEY_A | KEY_B)) storyDet = 0;
        else if (down & KEY_X) { const StoryEnt *e = &storyList[storyDet - 1]; showMapTag(e->mp, e->w, 2); storyDet = 0; }
        return;
    }
    if (infoMenu) {
        int go = 0;
        if (rep & KEY_DOWN) infoMenuRow = (infoMenuRow + 1) % INFO_ROWS;
        if (rep & KEY_UP) infoMenuRow = (infoMenuRow + INFO_ROWS - 1) % INFO_ROWS;
        if (down & KEY_A) go = 1;
        if (down & KEY_TOUCH) {
            touchPosition t;
            hidTouchRead(&t);
            if (t.py >= 27 && t.py < 27 + INFO_ROWS * 16) { infoMenuRow = (t.py - 27) / 16; go = 1; }
        }
        if (go && infoOrd[infoMenuRow] == 8) { infoOpen = 0; filtOpen = 1; filtRow = 0; extRet = 1; }
        else if (go && infoOrd[infoMenuRow] == 1 && svGen) { infoOpen = 0; dxOpenSave(); }
        else if (go) { infoSec = infoOrd[infoMenuRow]; infoMenu = 0; infoScr = 0; infoCur = 0; hofSel = 0; infoBuild(); }
        if (down & KEY_B) { infoOpen = 0; homeOpen = 1; }
        return;
    }
    if ((rep & KEY_DOWN) && nIr > 1 && infoCur >= nIr - 1) infoCur = -1;      /* one step past either end wraps around */
    if ((rep & KEY_UP) && nIr > 1 && infoCur <= 0) infoCur = nIr;
    if (rep & KEY_DOWN) infoCur++;
    if (rep & KEY_UP)   infoCur--;
    if (infoSec == 3 && boxSearch) {
        if (boxFilter == 4 && (rep & KEY_RIGHT)) { boxLetter = (boxLetter + 1) % 26; infoScr = infoCur = 0; }
        else if (boxFilter == 4 && (rep & KEY_LEFT)) { boxLetter = (boxLetter + 25) % 26; infoScr = infoCur = 0; }
        else if (rep & KEY_RIGHT) infoCur += infoPage();
        else if (rep & KEY_LEFT) infoCur -= infoPage();
        if (down & KEY_X) { boxFilter = (boxFilter + 1) % 5; infoScr = infoCur = 0; }
        if (down & KEY_Y) { boxSearch = 0; infoScr = infoCur = 0; }
    } else if (infoSec == 10) {
        if (rep & KEY_RIGHT) { hofSel++; infoScr = infoCur = 0; }
        if (rep & KEY_LEFT) { hofSel--; infoScr = infoCur = 0; }
    } else if (infoSec == 3) {
        if (down & KEY_Y) { boxSearch = 1; infoScr = infoCur = 0; }
        if (rep & KEY_RIGHT) { infoBox = (infoBox + 1) % 18; infoScr = infoCur = 0; }
        if (rep & KEY_LEFT)  { infoBox = (infoBox + 17) % 18; infoScr = infoCur = 0; }
    } else {
        if (rep & KEY_RIGHT) infoCur += infoPage();
        if (rep & KEY_LEFT)  infoCur -= infoPage();
    }
    if (infoSec == 5 && (down & KEY_A) && infoCur >= 0 && infoCur < nIr && ir[infoCur].sx < 0) {
        infoOpen = 0; homeOpen = 0; pwRet = 1; setTab(-ir[infoCur].sx - 1);
        return;
    }
    if (infoSec == 6) {
        if (down & KEY_Y) { storyHide = !storyHide; infoScr = infoCur = 0; }
        if ((down & KEY_A) && infoCur >= 0 && infoCur < nIr && ir[infoCur].sx <= -2001) { storyOpenGuide(ir[infoCur].sx == -2001); return; }
        if ((down & KEY_A) && infoCur >= 0 && infoCur < nIr && ir[infoCur].sx > 0) storyDet = ir[infoCur].sx;
        if ((down & KEY_X) && infoCur >= 0 && infoCur < nIr && ir[infoCur].sx > 0) { const StoryEnt *e = &storyList[ir[infoCur].sx - 1]; showMapTag(e->mp, e->w, 2); }
    }
    if (infoSec == 1) {
        int dsp = 0;
        if (infoCur >= 0 && infoCur < nIr && ir[infoCur].l[0] == '#') sscanf(ir[infoCur].l + 1, "%d", &dsp);
        if ((down & KEY_A) && dsp >= 1 && dsp <= 493) { dxFromSave = 1; infoOpen = 0; dxOpenAt(dsp); return; }
        if (down & KEY_Y) { infoDexMode = (infoDexMode + 1) % 3; infoScr = infoCur = 0; }
    }
    if (down & KEY_A) {
        if (infoSec == 1) { }
        else if (infoCur >= 0 && infoCur < nIr && ir[infoCur].mon) infoDetail = ir[infoCur].mon;
        else if (infoCur >= 0 && infoCur < nIr && ir[infoCur].wp) infoWp = ir[infoCur].wp;
    }
    if (down & KEY_B) { infoMenu = 1; infoMenuRow = infoPos(infoSec); return; }
    if (infoCur < 0) infoCur = 0;
    infoBuild();
}



/* generated from PokeAPI encounter data (HeartGold / SoulSilver) */
typedef struct { const char *name; short x, y; unsigned char kind, region; unsigned short first, n; } MapLoc;
typedef struct { unsigned short sp; unsigned char lo, hi, rate, method, vt, cond, area; } MapEnc;
#define NUM_MAPLOC 97
#define NUM_MAPENC 3561
static const char *const mapMethodName[17] = {"Grass / cave","Surfing","Old Rod","Good Rod","Super Rod","Rock Smash","Headbutt (common)","Headbutt (rare)","Headbutt (secret)","Roaming","Poke Flute","Squirt Bottle","Static","Gift","Gift egg","Trade","Ranger"};
static const char *const mapAreaName[62] = {"","Poke Mart","Pokemon Center","2F","3F","Interior A","Interior B","Interior C","Interior D","Outside","1F","B1F","B2F","Area","Bill's House","Department Store 5f","Game Corner","North Gate","10F","4F","5F","6F","7F","8F","9F","Roof","Gym","B3F","Kirk's House","Cave Gate","Inside Cave","Desert","Forest","Marshland","Meadow","Mountain","Peak","Plains","Rocky Beach","Savannah","Swamp","Wasteland","Wetland","Lower Cave","Upper Cave","Blackthorn City Entrance","Violet City Entrance","1f Top","Mountainside","Top","Groundon Room","Kyogre Room","Rayquaza Room","North Towards Pewter City","South Towards Viridian City","Pewter Museum Of Science","Mt Moon Square","Magnet Train Station","Silph Co","SS Anne Dock","Prize Corner","B4F"};
static const char *const mapCondName[107] = {"","Sinnoh Sound on radio","Hoenn Sound on radio","Swarm","Trade: bellsprout","After Zephyr Badge","Password (Ruins of Alph)","Friday","Trade: drowzee","700 coins","200 coins","2100 coins","Bug-Catching Contest, before National Dex","Bug-Catching Contest, after National Dex, Tuesday","Bug-Catching Contest, after National Dex, Thursday","Bug-Catching Contest, after National Dex, Saturday","Trade: krabby","Trade: any pokemon","Safari: 3+ plains blocks","Safari: 6+ peak blocks","Safari: 8+ water blocks","Safari: 14+ plains blocks","Safari: 49+ peak blocks","Safari: 49+ forest blocks","Safari: 35+ forest blocks","Safari: 42+ water blocks","Safari: 28+ peak blocks","Safari: 49+ plains blocks","Safari: 3+ water blocks","Safari: 4+ peak blocks","Safari: 4+ forest blocks","Safari: 24+ water blocks","Safari: 63+ peak blocks","Safari: 10+ water blocks","Safari: 24+ plains blocks","Safari: 35+ forest blocks, Safari: 56+ peak blocks","Safari: 2+ plains blocks","Safari: 5+ peak blocks","Safari: 5+ plains blocks","Safari: 8+ peak blocks","Safari: 35+ plains blocks","Safari: 42+ forest blocks","Safari: 16+ water blocks","Safari: 13+ water blocks","Safari: 2+ water blocks","Safari: 4+ water blocks","Safari: 5+ water blocks","Safari: 3+ peak blocks","Safari: 12+ plains blocks","Safari: 8+ forest blocks","Safari: 28+ forest blocks","Safari: 35+ peak blocks","Safari: 28+ forest blocks, Safari: 42+ peak blocks","Safari: 14+ water blocks","Safari: 7+ water blocks","Safari: 20+ forest blocks","Safari: 10+ plains blocks","Safari: 15+ peak blocks","Safari: 21+ peak blocks, Safari: 49+ water blocks","Safari: 56+ peak blocks","Safari: 10+ forest blocks","Safari: 5+ forest blocks","Safari: 3+ forest blocks","Safari: 10+ peak blocks","Safari: 56+ forest blocks, Safari: 28+ plains blocks","Safari: 24+ peak blocks","Safari: 35+ water blocks","Safari: 14+ forest blocks, Safari: 35+ peak blocks","Safari: 15+ forest blocks","Safari: 12+ water blocks","Safari: 28+ water blocks","Safari: 15+ plains blocks","Safari: 4+ plains blocks","Safari: 18+ forest blocks","Safari: 49+ peak blocks, Safari: 49+ plains blocks","Safari: 18+ water blocks","Safari: 15+ water blocks","Safari: 20+ water blocks","Safari: 35+ forest blocks, Safari: 12+ plains blocks","Safari: 6+ water blocks","Safari: 42+ peak blocks","Safari: 6+ plains blocks","Safari: 9+ water blocks","Trade: dragonair","After Claire's TM","After the beasts awaken","After Copycat","Event Arceus","After beating Red","Trade: haunter","Revive helix fossil","Revive dome fossil","Revive old amber","Revive root fossil","Revive claw fossil","Revive skull fossil","Revive armor fossil","Trade: pikachu","Kanto starter received, After beating Red","Trade: forretress","Trade: bonsly","After Power Plant","Trade: dugtrio","3333 coins","6666 coins","9999 coins","After the Elite Four"};
static const MapLoc mapLoc[NUM_MAPLOC] = {
  {"New Bark Town",150,116,0,0,0,23},
  {"Route 29",126,119,1,0,23,27},
  {"Cherrygrove City",116,116,0,0,50,23},
  {"Route 30",126,92,1,0,73,45},
  {"Route 31",112,89,1,0,118,42},
  {"Violet City",102,82,0,0,160,23},
  {"Sprout Tower",105,84,2,0,183,32},
  {"Ruins of Alph",117,80,2,0,215,27},
  {"Route 32",109,92,1,0,242,37},
  {"Union Cave",102,99,2,0,279,66},
  {"Route 33",99,126,1,0,345,21},
  {"Azalea Town",88,130,0,0,366,5},
  {"Slowpoke Well",91,119,2,0,371,45},
  {"Ilex Forest",85,116,2,0,416,43},
  {"Route 34",85,113,1,0,459,35},
  {"Goldenrod City",68,102,0,0,494,7},
  {"Route 35",82,85,1,0,501,30},
  {"National Park",75,75,2,0,531,68},
  {"Route 36",78,85,1,0,599,31},
  {"Route 37",85,72,1,0,630,30},
  {"Ecruteak City",82,62,0,0,660,16},
  {"Burned Tower",88,53,2,0,676,24},
  {"Bell Tower",78,53,2,0,700,137},
  {"Route 38",65,68,1,0,837,24},
  {"Route 39",61,65,1,0,861,21},
  {"Olivine City",61,82,0,0,882,15},
  {"Sea Route 40",54,85,3,0,897,13},
  {"Sea Route 41",48,102,3,0,910,15},
  {"Whirl Islands",53,102,2,0,925,75},
  {"Cianwood City",41,102,0,0,1000,17},
  {"Route 47",20,113,1,0,1017,81},
  {"Route 48",17,102,1,0,1098,32},
  {"Safari Zone Gate",20,89,4,0,1130,7},
  {"Johto Safari Zone",19,99,4,0,1137,538},
  {"Route 42",92,72,1,0,1675,36},
  {"Mt. Mortar",85,63,2,0,1711,80},
  {"Route 43",116,51,1,0,1791,32},
  {"Lake of Rage",109,41,2,0,1823,15},
  {"Team Rocket HQ",111,58,2,0,1838,4},
  {"Route 44",119,72,1,0,1842,31},
  {"Ice Path",130,72,2,0,1873,52},
  {"Blackthorn City",143,62,0,0,1925,10},
  {"Dragon's Den",146,75,2,0,1935,11},
  {"Route 45",150,79,1,0,1946,29},
  {"Route 46",136,106,1,0,1975,18},
  {"Dark Cave",131,73,2,0,1993,47},
  {"Route 26",204,92,1,1,2040,37},
  {"Route 27",162,113,1,1,2077,39},
  {"Tohjo Falls",178,105,2,1,2116,20},
  {"Route 28",180,89,1,1,2136,31},
  {"Mt. Silver",177,89,2,1,2167,225},
  {"Victory Road",197,82,2,1,2392,35},
  {"Roaming Johto",153,31,4,0,2427,4},
  {"Sinjoh Ruins",170,31,4,0,2431,3},
  {"Embedded Tower",196,31,4,0,2434,3},
  {"Pokeathlon Dome",213,31,4,0,2437,0},
  {"Battle Frontier",230,31,4,0,2437,0},
  {"Pallet Town",224,109,0,1,2437,23},
  {"Route 1",224,92,1,1,2460,23},
  {"Viridian City",218,82,0,1,2483,16},
  {"Route 22",201,89,1,1,2499,29},
  {"Route 2",221,72,1,1,2528,99},
  {"Viridian Forest",230,68,2,1,2627,37},
  {"Pewter City",224,48,0,1,2664,16},
  {"Route 3",235,55,1,1,2680,22},
  {"Mt. Moon",251,44,2,1,2702,35},
  {"Route 4",255,58,1,1,2737,32},
  {"Cerulean City",279,55,0,1,2769,15},
  {"Route 24",282,45,1,1,2784,28},
  {"Route 25",282,48,1,1,2812,39},
  {"Cerulean Cave",291,48,2,1,2851,105},
  {"Route 5",275,65,1,1,2956,21},
  {"Saffron City",279,75,0,1,2977,5},
  {"Route 6",275,85,1,1,2982,29},
  {"Vermilion City",279,96,0,1,3011,37},
  {"Route 11",296,92,1,1,3048,16},
  {"Diglett's Cave",299,80,2,1,3064,14},
  {"Route 9",289,62,1,1,3078,33},
  {"Route 10",303,72,1,1,3111,26},
  {"Rock Tunnel",308,67,2,1,3137,22},
  {"Kanto Power Plant",311,87,2,1,3159,1},
  {"Route 8",289,82,1,1,3160,24},
  {"Route 7",269,79,1,1,3184,23},
  {"Celadon City",258,82,0,1,3207,11},
  {"Route 16",241,89,1,1,3218,19},
  {"Route 17",252,92,1,1,3237,15},
  {"Route 18",241,123,1,1,3252,21},
  {"Fuchsia City",258,116,0,1,3273,15},
  {"Route 12",309,85,1,1,3288,21},
  {"Route 13",289,113,1,1,3309,31},
  {"Route 14",292,113,1,1,3340,20},
  {"Route 15",269,126,1,1,3360,20},
  {"Sea Route 19",258,126,3,1,3380,16},
  {"Sea Route 20",228,143,3,1,3396,13},
  {"Seafoam Islands",228,133,2,1,3409,106},
  {"Sea Route 21",228,113,3,1,3515,33},
  {"Cinnabar Island",224,136,0,1,3548,13}
};

/* generated: world views from the ROM (romfs/world/NNN.pww) with exact spots of trainers, items, doors, special battles, gifts and shops */
typedef struct { short px, py; unsigned char kind; unsigned short ref; const char *lab; } WorldPt;
typedef struct { short file; unsigned short w, h; int ox, oy; const char *lab; unsigned short pt0, ptn; } WorldEnt;
typedef struct { const char *cls, *name; unsigned char n, lv[6]; unsigned short sp[6]; } SpTr;
static const char *const shopList[] = {
    "Poke Ball, Great Ball (3b), Ultra Ball (5b), Potion, Super Potion (1b), Hyper Potion (5b), Max Potion (7b), Full Restore (8b), Revive (3b), Antidote, Parlyz Heal, Awakening (1b), Burn Heal (1b), Ice Heal (1b), Full Heal (5b), Escape Rope (1b), Repel (1b), Super Repel (3b), Max Repel (5b)",
    "Air Mail, Heal Ball",
    "Tunnel Mail, Heal Ball, Net Ball",
    "Bloom Mail, Heal Ball, Net Ball",
    "Heal Powder, Energy Powder, Energy Root, Revival Herb",
    "Potion, Super Potion, Hyper Potion, Max Potion, Revive, Antidote, Parlyz Heal, Burn Heal, Ice Heal, Awakening, Full Heal",
    "Poke Ball, Great Ball, Ultra Ball, Escape Rope, Poke Doll, Repel, Super Repel, Max Repel, Grass Mail, Flame Mail, Bubble Mail, Space Mail",
    "X Speed, X Attack, X Defense, Guard Spec., Dire Hit, X Accuracy, X Special, X Sp. Def",
    "Protein, Iron, Calcium, Zinc, Carbos, HP Up",
    "TM70, TM17, TM54, TM83, TM16, TM33, TM22, TM52, TM38, TM25, TM14, TM15",
    "Air Mail, Heal Ball, Net Ball",
    "Heart Mail, Heal Ball, Net Ball",
    "Potion, Super Potion, Hyper Potion, Full Heal, Revive",
    "Air Mail, Nest Ball, Dusk Ball, Quick Ball",
    "Air Mail, Net Ball, Dusk Ball",
    "Ultra Ball, Max Repel, Hyper Potion, Max Potion, Full Restore, Revive, Full Heal",
    "Steel Mail, Net Ball, Heal Ball",
    "Steel Mail, Nest Ball, Quick Ball",
    "Poke Doll, Fresh Water, Soda Pop, Lemonade, Repel, Heart Mail",
    "Air Mail, Quick Ball",
    "Air Mail, Dusk Ball, Quick Ball",
    "Potion, Super Potion, Hyper Potion, Max Potion, Revive, Antidote, Parlyz Heal, Burn Heal, Ice Heal, Awakening, Full Heal",
    "Poke Ball, Great Ball, Ultra Ball, Escape Rope, Poke Doll, Repel, Super Repel, Max Repel, Grass Mail, Flame Mail, Bubble Mail, Space Mail",
    "TM21, TM27, TM87, TM78, TM12, TM41, TM20, TM28, TM76, TM55, TM72, TM79",
    "Air Mail, Tunnel Mail, Bloom Mail",
    "X Speed, X Attack, X Defense, Guard Spec., Dire Hit, X Accuracy, X Special, X Sp. Def",
    "Protein, Iron, Calcium, Zinc, Carbos, HP Up",
    "Steel Mail, Dusk Ball, Quick Ball",
};
static const SpTr spTr[] = {
    { "Passerby", "Boy", 1, {5,0,0,0,0,0}, {155,0,0,0,0,0} },
    { "Passerby", "Boy", 1, {5,0,0,0,0,0}, {158,0,0,0,0,0} },
    { "Passerby", "Boy", 1, {5,0,0,0,0,0}, {152,0,0,0,0,0} },
    { "Leader Falkner", "Falkner", 2, {9,13,0,0,0,0}, {16,17,0,0,0,0} },
    { "Elder", "Li", 3, {7,7,10,0,0,0}, {69,69,163,0,0,0} },
    { "Rival", "Silver", 3, {14,16,18,0,0,0}, {92,41,156,0,0,0} },
    { "Rival", "Silver", 3, {14,16,18,0,0,0}, {92,41,159,0,0,0} },
    { "Rival", "Silver", 3, {14,16,18,0,0,0}, {92,41,153,0,0,0} },
    { "Leader Bugsy", "Bugsy", 3, {17,15,15,0,0,0}, {123,14,11,0,0,0} },
    { "Executive Proton", "Proton", 2, {8,12,0,0,0,0}, {41,109,0,0,0,0} },
    { "Ace Trainer F", "Irene", 2, {22,24,0,0,0,0}, {118,119,0,0,0,0} },
    { "Ace Trainer F", "Jenn", 2, {24,26,0,0,0,0}, {120,121,0,0,0,0} },
    { "Ace Trainer F", "Kate", 2, {26,28,0,0,0,0}, {90,91,0,0,0,0} },
    { "Team Rocket", "Grunt", 2, {24,24,0,0,0,0}, {20,20,0,0,0,0} },
    { "Team Rocket F", "Grunt", 4, {21,23,21,24,0,0}, {23,43,23,44,0,0} },
    { "Executive Petrel", "Petrel", 6, {30,30,30,32,30,30}, {109,109,109,110,109,109} },
    { "Executive Archer", "Archer", 3, {35,35,38,0,0,0}, {228,109,229,0,0,0} },
    { "Rival", "Silver", 5, {32,30,32,34,34,0}, {42,81,93,215,156,0} },
    { "Rival", "Silver", 5, {30,28,30,32,32,0}, {42,81,93,215,160,0} },
    { "Rival", "Silver", 5, {32,30,32,34,34,0}, {42,81,93,215,154,0} },
    { "Leader Whitney", "Whitney", 2, {17,19,0,0,0,0}, {35,241,0,0,0,0} },
    { "Leader Morty", "Morty", 4, {21,21,25,23,0,0}, {92,93,94,93,0,0} },
    { "Team Rocket", "Grunt", 1, {12,0,0,0,0,0}, {109,0,0,0,0,0} },
    { "Kimono Girl", "Zuki", 1, {38,0,0,0,0,0}, {197,0,0,0,0,0} },
    { "Kimono Girl", "Naoko", 1, {38,0,0,0,0,0}, {196,0,0,0,0,0} },
    { "Kimono Girl", "Miki", 1, {38,0,0,0,0,0}, {136,0,0,0,0,0} },
    { "Kimono Girl", "Sayo", 1, {38,0,0,0,0,0}, {135,0,0,0,0,0} },
    { "Kimono Girl", "Kuni", 1, {38,0,0,0,0,0}, {134,0,0,0,0,0} },
    { "Rival", "Silver", 4, {20,18,20,22,0,0}, {92,81,41,156,0,0} },
    { "Rival", "Silver", 4, {20,18,20,22,0,0}, {92,81,41,159,0,0} },
    { "Rival", "Silver", 4, {20,18,20,22,0,0}, {92,81,41,153,0,0} },
    { "Leader Jasmine", "Jasmine", 3, {30,30,35,0,0,0}, {81,81,208,0,0,0} },
    { "Beauty", "Charlotte", 1, {16,0,0,0,0,0}, {182,0,0,0,0,0} },
    { "Mystery Man", "Eusine", 3, {25,25,27,0,0,0}, {96,93,101,0,0,0} },
    { "Leader Chuck", "Chuck", 2, {29,31,0,0,0,0}, {57,62,0,0,0,0} },
    { "Black Belt", "Kiyo", 2, {34,34,0,0,0,0}, {106,107,0,0,0,0} },
    { "Team Rocket", "Grunt", 2, {17,19,0,0,0,0}, {96,41,0,0,0,0} },
    { "Team Rocket", "Grunt", 3, {16,17,18,0,0,0}, {41,88,19,0,0,0} },
    { "Executive Petrel", "Petrel", 3, {22,24,22,0,0,0}, {41,20,109,0,0,0} },
    { "Leader Clair", "Clair", 4, {38,38,38,41,0,0}, {130,148,148,230,0,0} },
    { "Pkmn Trainer Red", "Red", 6, {88,80,82,84,84,84}, {25,131,143,3,6,9} },
    { "Rival", "Silver", 6, {36,38,37,37,37,40}, {215,42,82,93,64,157} },
    { "Rival", "Silver", 6, {36,38,37,37,37,40}, {215,42,82,93,64,160} },
    { "Rival", "Silver", 6, {36,38,37,37,37,40}, {215,42,82,93,64,154} },
    { "Rival", "Silver", 6, {55,58,55,56,56,60}, {215,169,82,94,65,157} },
    { "Rival", "Silver", 6, {55,58,55,56,56,60}, {215,169,82,94,65,160} },
    { "Rival", "Silver", 6, {55,58,55,56,56,60}, {215,169,82,94,65,154} },
    { "Elite Four Will", "Will", 6, {58,60,59,60,61,62}, {437,124,326,80,282,178} },
    { "Elite Four Will", "Will", 5, {40,41,41,41,42,0}, {178,124,103,80,178,0} },
    { "Elite Four Koga", "Koga", 6, {61,63,60,62,64,62}, {435,49,454,89,169,317} },
    { "Elite Four Koga", "Koga", 5, {40,41,43,42,44,0}, {168,49,205,89,169,0} },
    { "Elite Four Bruno", "Bruno", 6, {62,61,61,62,64,64}, {237,106,107,297,68,448} },
    { "Elite Four Bruno", "Bruno", 5, {42,42,42,43,46,0}, {237,106,107,95,68,0} },
    { "Elite Four Karen", "Karen", 6, {62,62,62,64,63,64}, {461,442,359,430,229,197} },
    { "Elite Four Karen", "Karen", 5, {42,42,45,44,47,0}, {197,45,94,198,229,0} },
    { "Champion", "Lance", 6, {72,68,72,73,68,75}, {373,130,445,334,6,149} },
    { "Champion", "Lance", 6, {46,49,49,48,48,50}, {130,149,149,142,6,149} },
    { "Leader Blue", "Blue", 6, {55,58,58,52,56,60}, {103,59,112,130,68,18} },
    { "Leader Brock", "Brock", 5, {51,51,53,54,52,0}, {75,111,139,95,141,0} },
    { "Leader Misty", "Misty", 4, {49,49,52,54,0,0}, {55,195,131,121,0,0} },
    { "Team Rocket", "Grunt", 1, {39,0,0,0,0,0}, {42,0,0,0,0,0} },
    { "Ace Trainer M", "Kevin", 3, {48,46,46,0,0,0}, {111,5,8,0,0,0} },
    { "Leader Sabrina", "Sabrina", 3, {53,53,55,0,0,0}, {196,122,65,0,0,0} },
    { "Leader Whitney", "Whitney", 6, {52,50,54,54,52,58}, {203,463,400,301,36,241} },
    { "Leader Janine", "Janine", 6, {52,56,52,58,59,55}, {169,110,454,168,49,452} },
    { "Leader Clair", "Clair", 6, {56,52,52,56,52,60}, {130,148,142,230,6,149} },
    { "Leader Erika", "Erika", 6, {54,53,56,56,60,55}, {275,189,71,182,465,407} },
    { "Leader Misty", "Misty", 6, {60,56,56,54,54,60}, {121,195,131,171,419,350} },
    { "Leader Blaine", "Blaine", 6, {54,57,60,58,54,62}, {324,323,78,219,229,467} },
    { "Leader Blue", "Blue", 6, {67,69,70,68,70,72}, {103,68,464,59,248,18} },
    { "Leader Chuck", "Chuck", 6, {54,52,55,54,56,60}, {308,107,106,286,57,62} },
    { "Leader Brock", "Brock", 6, {55,54,56,61,55,57}, {76,369,139,95,141,409} },
    { "Leader Bugsy", "Bugsy", 6, {56,48,52,55,54,52}, {212,292,469,127,214,416} },
    { "Leader Sabrina", "Sabrina", 6, {60,58,56,54,53,53}, {65,196,122,124,202,475} },
    { "Leader Falkner", "Falkner", 6, {50,52,52,54,48,56}, {398,164,277,430,279,18} },
    { "Leader Lt Surge", "Lt. Surge", 6, {60,52,52,52,58,56}, {26,310,462,101,417,466} },
    { "Leader Morty", "Morty", 6, {52,52,52,54,57,57}, {426,477,302,429,94,94} },
    { "Leader Jasmine", "Jasmine", 6, {52,56,52,50,52,62}, {376,462,227,437,395,208} },
    { "Leader Pryce", "Pryce", 6, {56,58,52,52,54,60}, {460,87,362,478,365,473} },
    { "Leader Lt Surge", "Lt. Surge", 5, {51,47,47,47,53,0}, {26,101,82,101,125,0} },
    { "Leader Erika", "Erika", 4, {51,52,56,56,0,0}, {189,114,71,182,0,0} },
    { "Lass", "Linda", 3, {41,43,45,0,0,0}, {1,2,3,0,0,0} },
    { "Camper", "Barry", 1, {48,0,0,0,0,0}, {34,0,0,0,0,0} },
    { "Lass", "Alice", 3, {41,45,41,0,0,0}, {44,24,45,0,0,0} },
    { "Picnicker", "Cindy", 1, {48,0,0,0,0,0}, {31,0,0,0,0,0} },
    { "Leader Janine", "Janine", 5, {47,44,47,47,50,0}, {169,110,168,168,49,0} },
    { "Leader Blaine", "Blaine", 3, {54,54,59,0,0,0}, {219,126,78,0,0,0} },
    { "Super Nerd", "Cary", 1, {53,0,0,0,0,0}, {324,0,0,0,0,0} },
    { "Super Nerd", "Waldo", 1, {53,0,0,0,0,0}, {322,0,0,0,0,0} },
    { "Super Nerd", "Merle", 1, {53,0,0,0,0,0}, {219,0,0,0,0,0} },
    { "Scientist Gs", "Lowell", 1, {50,0,0,0,0,0}, {59,0,0,0,0,0} },
    { "Scientist Gs", "Linden", 1, {50,0,0,0,0,0}, {126,0,0,0,0,0} },
    { "Scientist Gs", "Daniel", 1, {50,0,0,0,0,0}, {38,0,0,0,0,0} },
};
static const WorldPt worldPt[] = {
    { 84, 64, 2, 0, "Potion" },
    { 132, 71, 3, 0, "New Bark Elms Lab 2f" },
    { 100, 78, 3, 0, "New Bark Elms Lab" },
    { 188, 99, 3, 0, "New Bark Player House" },
    { 60, 161, 3, 0, "New Bark Southwest House" },
    { 148, 175, 3, 0, "New Bark Rival House" },
    { 84, 64, 7, 0, "NPC: Gsrivel" },
    { 132, 71, 7, 4, "NPC: Var 1" },
    { 92, 120, 7, 1, "NPC: Gswoman1" },
    { 180, 126, 7, 4, "NPC: Var 1" },
    { 172, 127, 7, 3, "NPC: Follower Mon Stati" },
    { 188, 148, 7, 5, "NPC: Gsmiddleman1" },
    { 188, 168, 7, 3, "NPC: Follower Mon Stati" },
    { 108, 182, 7, 2, "NPC: Gsbigman" },
    { 84, 78, 8, 6, "Sign" },
    { 172, 99, 8, 7, "Sign" },
    { 108, 127, 8, 8, "Sign" },
    { 132, 175, 8, 7, "Sign" },
    { 628, 37, 1, 0, "Potion" },
    { -28, 68, 2, 0, "Nugget" },
    { 404, 58, 3, 0, "Route 29 Route 46 Gatehouse" },
    { 412, 58, 3, 0, "Route 29 Route 46 Gatehouse" },
    { 724, 127, 5, 0, "Gift: Poke Ball" },
    { 372, 78, 7, 10, "NPC: Gsbigman" },
    { 196, 99, 7, 11, "NPC: Gsman1" },
    { 260, 161, 7, 12, "NPC: Gswoman2" },
    { 428, 168, 7, 13, "NPC: Gswoman2" },
    { 404, 203, 7, 9, "NPC: Gsboy2" },
    { 44, 113, 8, 14, "Sign" },
    { 692, 113, 8, 15, "Sign" },
    { 84, 57, 2, 0, "Nugget" },
    { 484, 84, 2, 0, "Nugget" },
    { 348, 91, 3, 4, "Cherrygrove Poke Mart" },
    { 420, 91, 3, 0, "Cherrygrove Pokemon Center" },
    { 284, 147, 3, 0, "Cherrygrove Southwest House" },
    { 372, 161, 3, 0, "Cherrygrove Guide Gent House" },
    { 444, 188, 3, 0, "Cherrygrove Southeast House" },
    { 508, 153, 4, 0, "Passerby Boy" },
    { 508, 153, 4, 1, "Passerby Boy" },
    { 508, 153, 4, 2, "Passerby Boy" },
    { 436, 126, 7, 16, "NPC: Gsoldman1" },
    { 340, 147, 7, 17, "NPC: Gsboy1" },
    { 404, 168, 7, 5, "NPC: Gsmiddleman1" },
    { 148, 196, 7, 19, "NPC: Gsbigman" },
    { 396, 202, 7, 18, "NPC: Gswoman1" },
    { 340, 126, 8, 21, "Sign" },
    { 356, 161, 8, 20, "Sign" },
    { 36, 82, 3, 3, "Cherrygrove" },
    { 20, 34, 6, 1, "Shop: Special shop" },
    { 20, 48, 6, 0, "Shop: Poke Mart" },
    { 20, 34, 7, 22, "NPC: Shopm1 2" },
    { 60, 34, 7, 24, "NPC: Gsman3" },
    { 20, 48, 7, 22, "NPC: Shopm1 2" },
    { 60, 68, 7, 23, "NPC: Gsboy1" },
    { 52, 81, 0, 249, "Bug Catcher Don" },
    { 68, 267, 0, 47, "Youngster Mikey" },
    { 76, 320, 0, 8, "Youngster Joey" },
    { 84, 389, 1, 0, "Antidote" },
    { 164, 581, 1, 0, "Potion" },
    { 92, 226, 2, 0, "Potion" },
    { 196, 57, 3, 0, "Route 30 Mr Pokemon House" },
    { 92, 480, 3, 6, "Route 30 Apricorn House" },
    { 132, 473, 5, 0, "Gift: Apricorn Box" },
    { 36, 136, 7, 26, "NPC: Gsgirl2" },
    { 68, 299, 7, 27, "NPC: Gsboy2" },
    { 84, 341, 7, 25, "NPC: Gsman1" },
    { 108, 556, 7, 28, "NPC: Gsboy3" },
    { 180, 57, 8, 32, "Sign" },
    { 44, 227, 8, 31, "Sign" },
    { 140, 321, 8, 30, "Sign" },
    { 84, 535, 8, 29, "Sign" },
    { 36, 70, 3, 5, "Route 30" },
    { 44, 49, 5, 0, "Gift: Apricorn Box" },
    { 44, 49, 7, 33, "NPC: Gsmiddleman1" },
    { 228, 187, 0, 4, "Bug Catcher Wade" },
    { 364, 110, 1, 0, "Potion" },
    { 268, 201, 1, 0, "Poke Ball" },
    { 428, 109, 3, 0, "Dark Cave Route 31 Side" },
    { 52, 118, 3, 8, "Route 31 Violet Gatehouse" },
    { 52, 125, 3, 8, "Route 31 Violet Gatehouse" },
    { 132, 111, 7, 36, "NPC: Gsboy1" },
    { 228, 132, 7, 35, "NPC: Gsbigman" },
    { 420, 138, 7, 34, "NPC: Gsman1" },
    { 84, 111, 8, 37, "Sign" },
    { 412, 117, 8, 38, "Sign" },
    { 12, 56, 3, 0, "Violet" },
    { 84, 56, 3, 7, "Route 31" },
    { 44, 56, 5, 0, "Gift: Vs. Recorder" },
    { 52, 35, 7, 39, "NPC: Counterm" },
    { 92, 69, 1, 0, "PP Up" },
    { 452, 124, 1, 0, "Rare Candy" },
    { 268, 152, 2, 0, "Poke Ball" },
    { 460, 237, 2, 0, "Hyper Potion" },
    { 316, 62, 3, 0, "Sprout Tower" },
    { 52, 187, 3, 0, "Violet Route 36 Gatehouse" },
    { 52, 194, 3, 0, "Violet Route 36 Gatehouse" },
    { 92, 242, 3, 0, "Violet Northwest House" },
    { 172, 263, 3, 10, "Violet Poke Mart" },
    { 252, 263, 3, 11, "Violet Gym" },
    { 380, 263, 3, 0, "Violet Pokemon School" },
    { 508, 346, 3, 0, "Route 31 Violet Gatehouse" },
    { 508, 353, 3, 0, "Route 31 Violet Gatehouse" },
    { 396, 360, 3, 0, "Violet Pokemon Center" },
    { 292, 402, 3, 0, "Violet Bellsprout Onyx Trade House" },
    { 276, 152, 7, 47, "NPC: Gsbabyboy1" },
    { 212, 223, 7, 42, "NPC: Gsbigman" },
    { 332, 242, 7, 41, "NPC: Gsman1" },
    { 116, 277, 7, 44, "NPC: Gsboy2" },
    { 252, 305, 7, 43, "NPC: Gsoldwoman1" },
    { 468, 339, 7, 46, "NPC: Gswoman3" },
    { 420, 367, 7, 45, "NPC: Juggrer" },
    { 356, 388, 7, 40, "NPC: Gsgirl3" },
    { 300, 71, 8, 51, "Sign" },
    { 220, 263, 8, 50, "Sign" },
    { 348, 263, 8, 48, "Sign" },
    { 324, 305, 8, 49, "Sign" },
    { 36, 82, 3, 9, "Violet" },
    { 20, 34, 6, 2, "Shop: Special shop" },
    { 20, 48, 6, 0, "Shop: Poke Mart" },
    { 20, 34, 7, 22, "NPC: Shopm1 2" },
    { 60, 34, 7, 52, "NPC: Gsoldwoman1" },
    { 20, 48, 7, 22, "NPC: Shopm1 2" },
    { 52, 61, 7, 54, "NPC: Assistantm" },
    { 84, 75, 7, 53, "NPC: Gsman3" },
    { 148, -1, 0, 29, "Bird Keeper Gs Rod" },
    { 100, 27, 0, 50, "Bird Keeper Gs Abe" },
    { 124, 236, 3, 9, "Violet" },
    { 124, 197, 7, 57, "NPC: Sunglasses" },
    { 140, 223, 7, 56, "NPC: Sunglasses" },
    { 148, 222, 8, 58, "Sign" },
    { 100, 223, 8, 58, "Sign" },
    { 8, 40, 0, 43, "Sage Chow" },
    { 160, 26, 3, 13, "Sprout Tower 2f" },
    { 160, 33, 3, 13, "Sprout Tower 2f" },
    { 48, 68, 3, 13, "Sprout Tower 2f" },
    { 16, 75, 3, 13, "Sprout Tower 2f" },
    { 48, 75, 3, 13, "Sprout Tower 2f" },
    { 16, 82, 3, 13, "Sprout Tower 2f" },
    { 88, 166, 3, 0, "Violet" },
    { 56, 75, 7, 62, "NPC: Bozu" },
    { 56, 102, 7, 61, "NPC: Bozu" },
    { 88, 109, 7, 60, "NPC: Gswoman1" },
    { 104, 137, 7, 59, "NPC: Gsoldwoman1" },
    { 128, 60, 0, 51, "Sage Nico" },
    { 72, 157, 0, 52, "Sage Edmond" },
    { 16, 33, 1, 0, "X Accuracy" },
    { 160, 40, 3, 12, "Sprout Tower" },
    { 56, 75, 3, 12, "Sprout Tower" },
    { 16, 89, 3, 12, "Sprout Tower" },
    { 88, 157, 3, 14, "Sprout Tower 3f" },
    { 104, 102, 0, 54, "Sage Troy" },
    { 72, 123, 0, 55, "Sage Neal" },
    { 112, 143, 0, 53, "Sage Jin" },
    { 120, 25, 1, 0, "Escape Rope" },
    { 56, 157, 1, 0, "Potion" },
    { 88, 165, 3, 13, "Sprout Tower 2f" },
    { 64, 32, 4, 4, "Elder Li" },
    { 64, 32, 5, 0, "Gift: TM70" },
    { 64, 32, 7, 63, "NPC: Chourou" },
    { 42, 13, 3, 22, "Ruins Of Alph Northeast Entrance Second Room" },
    { 42, 116, 3, 0, "Ruins Of Alph" },
    { 42, 13, 7, 16, "NPC: Babyboy1 12" },
    { 58, 68, 7, 64, "NPC: Gswoman6" },
    { 148, 157, 3, 21, "Ruins Of Alph Hall Entrance" },
    { 148, 164, 3, 21, "Ruins Of Alph Hall Entrance" },
    { 36, 94, 7, 66, "NPC: Gsbigman" },
    { 188, 164, 7, 65, "NPC: Gswoman1" },
    { 124, 233, 7, 67, "NPC: Gsoldman1" },
    { 28, 33, 8, 68, "Sign" },
    { 60, 33, 8, 68, "Sign" },
    { 92, 33, 8, 68, "Sign" },
    { 124, 33, 8, 68, "Sign" },
    { 156, 33, 8, 68, "Sign" },
    { 188, 33, 8, 68, "Sign" },
    { 220, 33, 8, 68, "Sign" },
    { 28, 95, 8, 68, "Sign" },
    { 60, 95, 8, 68, "Sign" },
    { 92, 95, 8, 68, "Sign" },
    { 124, 95, 8, 68, "Sign" },
    { 156, 95, 8, 68, "Sign" },
    { 188, 95, 8, 68, "Sign" },
    { 220, 95, 8, 68, "Sign" },
    { 28, 158, 8, 68, "Sign" },
    { 220, 158, 8, 68, "Sign" },
    { 28, 220, 8, 68, "Sign" },
    { 60, 220, 8, 68, "Sign" },
    { 92, 220, 8, 68, "Sign" },
    { 124, 220, 8, 68, "Sign" },
    { 156, 220, 8, 68, "Sign" },
    { 188, 220, 8, 68, "Sign" },
    { 220, 220, 8, 68, "Sign" },
    { 28, 282, 8, 68, "Sign" },
    { 60, 282, 8, 68, "Sign" },
    { 92, 282, 8, 68, "Sign" },
    { 124, 282, 8, 68, "Sign" },
    { 156, 282, 8, 68, "Sign" },
    { 188, 282, 8, 68, "Sign" },
    { 220, 282, 8, 68, "Sign" },
    { 50, 57, 3, 17, "Ruins Of Alph Underground Hall" },
    { 50, 90, 3, 0, "Ruins Of Alph" },
    { 202, 175, 3, 0, "Ruins Of Alph Underground Hall Sinjoh Event" },
    { 202, 208, 3, 0, "Ruins Of Alph" },
    { 34, 63, 7, 5, "NPC: Gsmiddleman1" },
    { 186, 181, 7, 5, "NPC: Gsmiddleman1" },
    { 18, 22, 8, 68, "Sign" },
    { 82, 22, 8, 68, "Sign" },
    { 18, 34, 8, 68, "Sign" },
    { 82, 34, 8, 68, "Sign" },
    { 18, 57, 8, 68, "Sign" },
    { 82, 57, 8, 68, "Sign" },
    { 18, 69, 8, 68, "Sign" },
    { 82, 69, 8, 68, "Sign" },
    { 202, 127, 8, 69, "Sign" },
    { 170, 140, 8, 68, "Sign" },
    { 234, 140, 8, 68, "Sign" },
    { 170, 152, 8, 68, "Sign" },
    { 234, 152, 8, 68, "Sign" },
    { 170, 175, 8, 68, "Sign" },
    { 234, 175, 8, 68, "Sign" },
    { 170, 187, 8, 68, "Sign" },
    { 234, 187, 8, 68, "Sign" },
    { 24, 53, 1, 0, "Heal Powder" },
    { 56, 53, 1, 0, "Energy Powder" },
    { 24, 80, 1, 0, "Oran Berry" },
    { 56, 80, 1, 0, "Pecha Berry" },
    { 40, 114, 3, 15, "Ruins Of Alph Northeast Entrance First Room" },
    { 24, 12, 8, 68, "Sign" },
    { 56, 12, 8, 68, "Sign" },
    { 24, 24, 8, 68, "Sign" },
    { 56, 24, 8, 68, "Sign" },
    { 180, 299, 0, 49, "Youngster Albert" },
    { 148, 390, 0, 27, "Picnicker Liz" },
    { 108, 583, 0, 60, "Fisherman Henry" },
    { 124, 633, 0, 18, "Fisherman Justin" },
    { 36, 678, 0, 26, "Camper Roland" },
    { 164, 709, 0, 57, "Fisherman Ralph" },
    { 100, 821, 0, 56, "Youngster Gordon" },
    { 164, 1028, 0, 383, "Bird Keeper Gs Peter" },
    { 68, 355, 1, 0, "Repel" },
    { 92, 667, 1, 0, "Great Ball" },
    { 28, 798, 1, 0, "TM09" },
    { 220, 1064, 1, 0, "Shell Bell" },
    { 92, 161, 2, 0, "Super Potion" },
    { 220, 640, 2, 0, "Heart Scale" },
    { 100, 1021, 2, 0, "Great Ball" },
    { 52, 50, 3, 0, "Route 32 Ruins Of Alph Gatehouse" },
    { 52, 57, 3, 0, "Route 32 Ruins Of Alph Gatehouse" },
    { 164, 924, 3, 0, "Route 32 Pokemon Center" },
    { 116, 1007, 3, 0, "Union Cave" },
    { 236, 123, 7, 71, "NPC: Gsmiddleman1" },
    { 188, 182, 7, 70, "NPC: Gsbigman" },
    { 164, 793, 7, 5, "NPC: Gsmiddleman1" },
    { 188, 857, 7, 73, "NPC: Gsgirl1" },
    { 116, 911, 7, 72, "NPC: Gsbigman" },
    { 124, 37, 8, 74, "Sign" },
    { 172, 99, 8, 75, "Sign" },
    { 156, 1056, 8, 76, "Sign" },
    { 68, 199, 0, 390, "Firebreather Ray" },
    { 44, 351, 0, 384, "Hiker Daniel" },
    { 164, 372, 0, 25, "Hiker Russel" },
    { 188, 497, 0, 319, "Firebreather Bill" },
    { 100, 572, 0, 23, "Poke Maniac Larry" },
    { 28, 254, 1, 0, "X Attack" },
    { 36, 483, 1, 0, "Potion" },
    { 236, 517, 1, 0, "Great Ball" },
    { 188, 663, 1, 0, "Awakening" },
    { 244, 418, 2, 0, "Great Ball" },
    { 28, 528, 2, 0, "Big Pearl" },
    { 44, 39, 3, 26, "Union Cave B2f" },
    { 220, 39, 3, 26, "Union Cave B2f" },
    { 36, 40, 3, 0, "Ruins Of Alph" },
    { 212, 54, 3, 0, "Ruins Of Alph" },
    { 36, 192, 3, 25, "Union Cave B1f" },
    { 220, 309, 3, 0, "Route 32" },
    { 52, 656, 3, 25, "Union Cave B1f" },
    { 220, 657, 3, 0, "Route 33" },
    { 108, 46, 0, 203, "Hiker Phillip" },
    { 172, 150, 0, 204, "Hiker Leonard" },
    { 212, 420, 0, 202, "Poke Maniac Calvin" },
    { 60, 427, 0, 201, "Poke Maniac Andrew" },
    { 220, 226, 1, 0, "X Defense" },
    { 92, 309, 1, 0, "TM39" },
    { 196, 120, 2, 0, "Revive" },
    { 164, 314, 2, 0, "X Speed" },
    { 20, 39, 3, 26, "Union Cave B2f" },
    { 20, 102, 3, 26, "Union Cave B2f" },
    { 236, 316, 3, 24, "Union Cave" },
    { 220, 413, 3, 26, "Union Cave B2f" },
    { 20, 434, 3, 24, "Union Cave" },
    { 52, 444, 0, 206, "Ace Trainer F Gwen" },
    { 196, 552, 0, 205, "Ace Trainer M Nick" },
    { 36, 594, 0, 363, "Ace Trainer F Emma" },
    { 204, 316, 1, 0, "Elixir" },
    { 140, 520, 1, 0, "Hyper Potion" },
    { 36, 423, 2, 0, "Calcium" },
    { 28, 577, 2, 0, "Ultra Ball" },
    { 164, 39, 3, 24, "Union Cave" },
    { 220, 122, 3, 25, "Union Cave B1f" },
    { 20, 150, 3, 24, "Union Cave" },
    { 76, 206, 3, 25, "Union Cave B1f" },
    { 20, 316, 3, 25, "Union Cave B1f" },
    { 148, 630, 7, 16, "NPC: Rapurasu" },
    { 84, 147, 0, 61, "Hiker Anthony" },
    { 156, 104, 3, 0, "Union Cave" },
    { 172, 189, 7, 77, "NPC: Gsgirl1" },
    { 148, 126, 8, 78, "Sign" },
    { 300, 160, 2, 0, "Full Heal" },
    { 124, 57, 3, 0, "Azalea Kurt House" },
    { 396, 69, 3, 0, "Slowpoke Well Entrance" },
    { 284, 78, 3, 29, "Azalea Poke Mart" },
    { 212, 98, 3, 0, "Azalea Pokemon Center" },
    { 68, 112, 3, 0, "Azalea Ilex Forest Gatehouse" },
    { 68, 119, 3, 0, "Azalea Ilex Forest Gatehouse" },
    { 284, 154, 3, 0, "Azalea Charcoal Kiln" },
    { 172, 175, 3, 0, "Azalea Gym Entrance" },
    { 92, 126, 4, 5, "Rival Silver" },
    { 92, 126, 4, 6, "Rival Silver" },
    { 92, 126, 4, 7, "Rival Silver" },
    { 284, 98, 7, 80, "NPC: Gsoldman1" },
    { 108, 105, 7, 82, "NPC: Gsman1" },
    { 244, 105, 7, 83, "NPC: Follower Mon Stati" },
    { 380, 105, 7, 83, "NPC: Follower Mon Stati" },
    { 404, 105, 7, 16, "NPC: Rocketm" },
    { 404, 119, 7, 85, "NPC: Rocketm" },
    { 188, 126, 7, 84, "NPC: Gsmiddleman1" },
    { 220, 154, 7, 81, "NPC: Gswoman1" },
    { 172, 182, 7, 79, "NPC: Rocketm" },
    { 220, 182, 7, 83, "NPC: Follower Mon Stati" },
    { 108, 195, 7, 83, "NPC: Follower Mon Stati" },
    { 140, 98, 8, 86, "Sign" },
    { 84, 105, 8, 91, "Sign" },
    { 260, 105, 8, 89, "Sign" },
    { 388, 105, 8, 90, "Sign" },
    { 268, 154, 8, 88, "Sign" },
    { 204, 175, 8, 87, "Sign" },
    { 36, 82, 3, 28, "Azalea" },
    { 20, 34, 6, 3, "Shop: Special shop" },
    { 20, 48, 6, 0, "Shop: Poke Mart" },
    { 84, 27, 7, 92, "NPC: Gsman3" },
    { 20, 34, 7, 22, "NPC: Shopm1 2" },
    { 20, 48, 7, 22, "NPC: Shopm1 2" },
    { 52, 61, 7, 93, "NPC: Gsbabyboy1" },
    { 20, 78, 0, 10, "Twins Amy & Mimi" },
    { 124, 78, 0, 69, "Bug Catcher Josh" },
    { 60, 162, 0, 67, "Bug Catcher Benny" },
    { 124, 182, 0, 68, "Bug Catcher Al" },
    { 76, 286, 3, 0, "Azalea Gym Entrance" },
    { 76, 63, 4, 8, "Leader Bugsy" },
    { 76, 63, 7, 94, "NPC: Gsleader2" },
    { 84, 91, 2, 0, "Great Ball" },
    { 84, 70, 3, 0, "Azalea" },
    { 36, 76, 3, 32, "Slowpoke Well B1f" },
    { 84, 91, 7, 95, "NPC: Gantetsu" },
    { 76, 105, 7, 5, "NPC: Gsmiddleman1" },
    { 184, 67, 0, 13, "Team Rocket F Grunt" },
    { 104, 85, 0, 12, "Team Rocket Grunt" },
    { 224, 99, 0, 101, "Team Rocket Grunt" },
    { 160, 53, 1, 0, "Super Potion" },
    { 192, 128, 2, 0, "Super Potion" },
    { 176, 150, 2, 0, "Full Heal" },
    { 104, 165, 3, 33, "Slowpoke Well B2f" },
    { 224, 214, 3, 31, "Slowpoke Well Entrance" },
    { 104, 43, 4, 9, "Executive Proton" },
    { 104, 43, 7, 96, "NPC: Rkanbum3" },
    { 120, 43, 7, 98, "NPC: Yadon" },
    { 136, 64, 7, 97, "NPC: Yadon" },
    { 204, 77, 1, 0, "TM18" },
    { 108, 146, 3, 32, "Slowpoke Well B1f" },
    { 108, 153, 3, 32, "Slowpoke Well B1f" },
    { 84, 63, 7, 99, "NPC: Gsassistantm" },
    { 380, 120, 1, 0, "Ether" },
    { 164, 223, 1, 0, "Antidote" },
    { 220, 301, 1, 0, "X Attack" },
    { 340, 521, 1, 0, "Revive" },
    { 316, 98, 2, 0, "Full Heal" },
    { 268, 111, 2, 0, "Ether" },
    { 228, 190, 2, 0, "Repel" },
    { 292, 190, 2, 0, "Super Potion" },
    { 404, 217, 2, 0, "Tiny Mushroom" },
    { 84, 231, 2, 0, "Big Mushroom" },
    { 124, 271, 2, 0, "Antidote" },
    { 100, 133, 3, 0, "Route 34 Ilex Forest Gatehouse" },
    { 108, 133, 3, 0, "Route 34 Ilex Forest Gatehouse" },
    { 100, 140, 3, 0, "Route 34 Ilex Forest Gatehouse" },
    { 108, 140, 3, 0, "Route 34 Ilex Forest Gatehouse" },
    { 124, 569, 3, 0, "Azalea Ilex Forest Gatehouse" },
    { 124, 576, 3, 0, "Azalea Ilex Forest Gatehouse" },
    { 92, 181, 7, 5, "NPC: Gsmiddleman1" },
    { 292, 271, 7, 100, "NPC: Gsbigman" },
    { 92, 348, 7, 105, "NPC: Gsoldman1" },
    { 132, 375, 7, 104, "NPC: Follower Mon Stati" },
    { 108, 458, 7, 103, "NPC: Follower Mon Stati" },
    { 116, 458, 7, 103, "NPC: Follower Mon Stati" },
    { 124, 458, 7, 101, "NPC: Gsboy1" },
    { 92, 534, 7, 102, "NPC: Gsfighter" },
    { 116, 313, 8, 107, "Sign" },
    { 132, 396, 8, 106, "Sign" },
    { 108, 90, 0, 66, "Camper Todd" },
    { 100, 153, 0, 6, "Policeman Keith" },
    { 196, 250, 0, 64, "Youngster Ian" },
    { 116, 326, 0, 65, "Picnicker Gina" },
    { 236, 330, 0, 409, "Pokefan M Brandon" },
    { 188, 424, 0, 62, "Youngster Samuel" },
    { 164, 56, 1, 0, "TM63" },
    { 100, 389, 1, 0, "Nugget" },
    { 140, -9, 2, 0, "Super Potion" },
    { 236, 233, 2, 0, "Super Potion" },
    { 92, 375, 2, 0, "Rare Candy" },
    { 132, 195, 3, 0, "Route 34 Daycare" },
    { 164, 465, 3, 0, "Route 34 Ilex Forest Gatehouse" },
    { 172, 465, 3, 0, "Route 34 Ilex Forest Gatehouse" },
    { 148, 625, 4, 10, "Ace Trainer F Irene" },
    { 148, 625, 4, 11, "Ace Trainer F Jenn" },
    { 148, 632, 4, 12, "Ace Trainer F Kate" },
    { 100, 153, 7, 111, "NPC: Policeman" },
    { 92, 222, 7, 5, "NPC: Gsmiddleman1" },
    { 108, 625, 7, 109, "NPC: Gswoman3" },
    { 188, 625, 7, 108, "NPC: Gswoman3" },
    { 148, 652, 7, 110, "NPC: Gswoman3" },
    { 92, 84, 8, 114, "Sign" },
    { 116, 195, 8, 113, "Sign" },
    { 164, 424, 8, 112, "Sign" },
    { 652, 442, 2, 0, "Super Potion" },
    { 564, 61, 3, 0, "Route 35 Goldenrod Gatehouse" },
    { 572, 61, 3, 0, "Route 35 Goldenrod Gatehouse" },
    { 668, 110, 3, 0, "Goldenrod Flower Shop" },
    { 476, 114, 3, 0, "Goldenrod Tunnel" },
    { 516, 123, 3, 0, "Goldenrod Name Rater House" },
    { 628, 123, 3, 44, "Goldenrod Gym" },
    { 708, 130, 3, 0, "Goldenrod Northeast House" },
    { 228, 220, 3, 0, "Goldenrod Global Terminal" },
    { 436, 227, 3, 37, "Goldenrod Radio Tower" },
    { 484, 227, 3, 0, "Goldenrod Magnet Train Station" },
    { 508, 304, 3, 51, "Goldenrod Game Corner" },
    { 684, 317, 3, 0, "Goldenrod Friendship Checker House" },
    { 428, 345, 3, 46, "Goldenrod Bills House" },
    { 516, 359, 3, 0, "Goldenrod Pokemon Center" },
    { 620, 359, 3, 0, "Goldenrod Department Store" },
    { 476, 391, 3, 0, "Goldenrod Tunnel" },
    { 660, 401, 3, 45, "Goldenrod Bike Shop" },
    { 564, 68, 7, 123, "NPC: Rocketm" },
    { 572, 68, 7, 124, "NPC: Rocketm" },
    { 668, 117, 7, 125, "NPC: Rocketm" },
    { 628, 130, 7, 133, "NPC: Gswoman2" },
    { 628, 130, 7, 134, "NPC: Gswoman2" },
    { 548, 137, 7, 122, "NPC: Gsgirl1" },
    { 628, 137, 7, 132, "NPC: Rocketm" },
    { 708, 137, 7, 126, "NPC: Rocketm" },
    { 228, 227, 7, 130, "NPC: Rocketm" },
    { 468, 234, 7, 131, "NPC: Rocketm" },
    { 428, 241, 7, 119, "NPC: Rocketm" },
    { 516, 241, 7, 121, "NPC: Gswoman2" },
    { 660, 248, 7, 117, "NPC: Gsboy1" },
    { 460, 255, 7, 120, "NPC: Gsmiddleman1" },
    { 548, 262, 7, 118, "NPC: Gsboy1" },
    { 644, 290, 7, 127, "NPC: Rocketm" },
    { 652, 290, 7, 128, "NPC: Rocketm" },
    { 532, 311, 7, 129, "NPC: Rocketm" },
    { 452, 373, 7, 116, "NPC: Gsoldman1" },
    { 604, 387, 7, 115, "NPC: Gswoman2" },
    { 684, 117, 8, 145, "Sign" },
    { 540, 123, 8, 141, "Sign" },
    { 596, 123, 8, 137, "Sign" },
    { 468, 137, 8, 142, "Sign" },
    { 212, 234, 8, 144, "Sign" },
    { 420, 234, 8, 136, "Sign" },
    { 500, 234, 8, 135, "Sign" },
    { 596, 276, 8, 138, "Sign" },
    { 524, 311, 8, 140, "Sign" },
    { 492, 408, 8, 143, "Sign" },
    { 644, 408, 8, 139, "Sign" },
    { 188, 57, 3, 0, "Goldenrod Radio Tower 2f" },
    { 20, 119, 3, 36, "Goldenrod" },
    { 188, 57, 4, 13, "Team Rocket Grunt" },
    { 188, 57, 7, 151, "NPC: Rocketm" },
    { 148, 76, 7, 149, "NPC: Gsman1" },
    { 172, 76, 7, 150, "NPC: Gsgirl2" },
    { 44, 104, 7, 146, "NPC: Gswoman6" },
    { 68, 104, 7, 147, "NPC: Gswoman6" },
    { 108, 104, 7, 148, "NPC: Gswoman6" },
    { 124, 105, 7, 152, "NPC: Gsleader3" },
    { 28, 38, 8, 153, "Sign" },
    { 172, 38, 8, 154, "Sign" },
    { 68, 64, 0, 192, "Team Rocket Grunt" },
    { 188, 84, 0, 706, "Executive Proton" },
    { 36, 91, 0, 472, "Scientist Gs Trenton" },
    { 204, 77, 1, 0, "Ultra Ball" },
    { 28, 64, 3, 39, "Goldenrod Radio Tower 5f" },
    { 100, 64, 3, 0, "Goldenrod Radio Tower 3f" },
    { 156, 64, 3, 0, "Goldenrod Radio Tower 3f" },
    { 188, 64, 3, 39, "Goldenrod Radio Tower 5f" },
    { 196, 104, 4, 14, "Team Rocket F Grunt" },
    { 76, 104, 7, 158, "NPC: Gsbigman" },
    { 196, 104, 7, 155, "NPC: Rocketw" },
    { 172, 105, 7, 156, "NPC: Kurumi" },
    { 172, 111, 7, 157, "NPC: Follower Mon Stati" },
    { 196, 112, 7, 159, "NPC: Gsman2" },
    { 84, 45, 8, 160, "Sign" },
    { 124, 100, 8, 161, "Sign" },
    { 92, 47, 0, 478, "Executive Ariana" },
    { 108, 21, 3, 0, "Goldenrod Radio Tower Elevator" },
    { 156, 53, 3, 38, "Goldenrod Radio Tower 4f" },
    { 28, 54, 3, 38, "Goldenrod Radio Tower 4f" },
    { 44, 108, 4, 15, "Executive Petrel" },
    { 44, 108, 7, 162, "NPC: Gsgentleman" },
    { 44, 108, 7, 162, "NPC: Rkanbum2" },
    { 44, 35, 8, 163, "Sign" },
    { 140, 35, 8, 164, "Sign" },
    { 68, 117, 3, 0, "Goldenrod Radio Tower Elevator" },
    { 68, 68, 4, 16, "Executive Archer" },
    { 68, 68, 5, 0, "Gift: Rainbow Wing" },
    { 68, 68, 5, 0, "Gift: Silver Wing" },
    { 68, 68, 7, 165, "NPC: Rkanbum" },
    { 36, 94, 0, 392, "Poke Maniac Donald" },
    { 92, 108, 0, 393, "Super Nerd Teru" },
    { 36, 253, 0, 391, "Poke Maniac Issac" },
    { 84, 282, 0, 233, "Super Nerd Eric" },
    { 164, 62, 3, 41, "Goldenrod Tunnel B1f" },
    { 36, 67, 3, 0, "Goldenrod Tunnel" },
    { 36, 74, 3, 0, "Goldenrod Tunnel" },
    { 204, 242, 3, 0, "Goldenrod Tunnel" },
    { 36, 288, 3, 0, "Goldenrod Tunnel" },
    { 36, 295, 3, 0, "Goldenrod Tunnel" },
    { 20, 441, 3, 41, "Goldenrod Tunnel B1f" },
    { 84, 240, 6, 4, "Shop: Special shop" },
    { 124, 88, 7, 170, "NPC: Rocketm" },
    { 180, 94, 7, 171, "NPC: Mount 2" },
    { 180, 101, 7, 172, "NPC: Gsmiddleman1" },
    { 84, 164, 7, 166, "NPC: Gsoldman1" },
    { 84, 191, 7, 167, "NPC: Gsman3" },
    { 84, 198, 7, 168, "NPC: Gsman2" },
    { 84, 240, 7, 169, "NPC: Gsoldwoman1" },
    { 204, 242, 7, 173, "NPC: Babyboy1 8" },
    { 12, 399, 7, 174, "NPC: Mount 2" },
    { 188, 242, 8, 175, "Sign" },
    { 20, 373, 8, 176, "Sign" },
    { 44, 373, 8, 176, "Sign" },
    { 60, 373, 8, 176, "Sign" },
    { 76, 373, 8, 176, "Sign" },
    { 92, 373, 8, 176, "Sign" },
    { 108, 373, 8, 176, "Sign" },
    { 44, 415, 8, 176, "Sign" },
    { 60, 415, 8, 176, "Sign" },
    { 76, 415, 8, 176, "Sign" },
    { 92, 415, 8, 176, "Sign" },
    { 108, 415, 8, 176, "Sign" },
    { 28, 46, 0, 228, "Team Rocket Grunt" },
    { 140, 47, 0, 193, "Team Rocket Grunt" },
    { 44, 81, 0, 283, "Burglar Orson" },
    { 156, 81, 0, 195, "Team Rocket Grunt" },
    { 196, 122, 0, 199, "Team Rocket F Grunt" },
    { 60, 123, 0, 14, "Burglar Duncan" },
    { 60, 47, 1, 0, "Full Heal" },
    { 12, 123, 1, 0, "Smoke Ball" },
    { 220, 46, 3, 0, "Goldenrod Tunnel" },
    { 212, 104, 3, 43, "Goldenrod Tunnel Warehouse" },
    { 156, 54, 4, 17, "Rival Silver" },
    { 156, 54, 4, 18, "Rival Silver" },
    { 156, 54, 4, 19, "Rival Silver" },
    { 140, 64, 0, 227, "Team Rocket Grunt" },
    { 196, 105, 0, 197, "Team Rocket Grunt" },
    { 132, 167, 0, 196, "Team Rocket Grunt" },
    { 52, 77, 1, 0, "Ultra Ball" },
    { 172, 133, 1, 0, "TM82" },
    { 228, 188, 1, 0, "Max Ether" },
    { 100, 105, 2, 0, "Max Potion" },
    { 220, 119, 2, 0, "Revive" },
    { 228, 56, 3, 0, "Goldenrod Department Store Basement" },
    { 28, 154, 3, 42, "Goldenrod Tunnel B2f" },
    { 164, 119, 5, 0, "Gift: Card Key" },
    { 164, 119, 7, 177, "NPC: Gsgentleman" },
    { 52, 76, 0, 5, "Beauty Victoria" },
    { 116, 116, 0, 71, "Lass Cathy" },
    { 76, 137, 0, 22, "Lass Carrie" },
    { 196, 137, 0, 70, "Beauty Samantha" },
    { 52, 186, 3, 36, "Goldenrod" },
    { 108, 40, 4, 20, "Leader Whitney" },
    { 108, 40, 7, 178, "NPC: Gsleader3" },
    { 60, 172, 7, 179, "NPC: Sunglasses" },
    { 20, 179, 8, 180, "Sign" },
    { 68, 179, 8, 180, "Sign" },
    { 52, 93, 3, 36, "Goldenrod" },
    { 68, 59, 5, 0, "Gift: Bicycle" },
    { 68, 59, 7, 181, "NPC: Gsmiddleman1" },
    { 36, 31, 8, 182, "Sign" },
    { 52, 31, 8, 182, "Sign" },
    { 68, 31, 8, 182, "Sign" },
    { 36, 43, 8, 182, "Sign" },
    { 52, 43, 8, 182, "Sign" },
    { 68, 43, 8, 182, "Sign" },
    { 12, 47, 8, 182, "Sign" },
    { 20, 47, 8, 182, "Sign" },
    { 12, 60, 8, 182, "Sign" },
    { 20, 60, 8, 182, "Sign" },
    { 12, 77, 8, 182, "Sign" },
    { 20, 77, 8, 182, "Sign" },
    { 12, 91, 8, 182, "Sign" },
    { 20, 91, 8, 182, "Sign" },
    { 92, 91, 8, 182, "Sign" },
    { 100, 91, 8, 182, "Sign" },
    { 36, 70, 3, 36, "Goldenrod" },
    { 68, 50, 5, 0, "Gift: X Eevee Lv5" },
    { 44, 50, 7, 184, "NPC: Middlewoman1 2" },
    { 68, 50, 7, 183, "NPC: Masaki" },
    { 20, 57, 7, 185, "NPC: Gsbabygirl1" },
    { 156, 17, 3, 0, "Goldenrod Department Store Elevator" },
    { 108, 63, 3, 48, "Goldenrod Department Store 3f" },
    { 148, 63, 3, 0, "Goldenrod Department Store" },
    { 188, 50, 6, 6, "Shop: Special shop" },
    { 188, 63, 6, 5, "Shop: Special shop" },
    { 84, 43, 7, 187, "NPC: Gsgirl1" },
    { 188, 50, 7, 22, "NPC: Shopm1 2" },
    { 52, 63, 7, 188, "NPC: Gsgentleman" },
    { 188, 63, 7, 22, "NPC: Shopm1 2" },
    { 148, 84, 7, 186, "NPC: Campboy 2" },
    { 140, 17, 8, 189, "Sign" },
    { 156, 17, 3, 0, "Goldenrod Department Store Elevator" },
    { 108, 63, 3, 49, "Goldenrod Department Store 4f" },
    { 148, 63, 3, 47, "Goldenrod Department Store 2f" },
    { 188, 63, 6, 7, "Shop: Special shop" },
    { 84, 50, 7, 190, "NPC: Mania" },
    { 188, 63, 7, 22, "NPC: Shopm1 2" },
    { 44, 84, 7, 191, "NPC: Gsman2" },
    { 140, 17, 8, 192, "Sign" },
    { 156, 17, 3, 0, "Goldenrod Department Store Elevator" },
    { 108, 63, 3, 50, "Goldenrod Department Store 5f" },
    { 148, 63, 3, 48, "Goldenrod Department Store 3f" },
    { 188, 63, 6, 8, "Shop: Special shop" },
    { 12, 43, 7, 195, "NPC: Gsdsboy" },
    { 188, 63, 7, 22, "NPC: Shopm1 2" },
    { 76, 77, 7, 194, "NPC: Gsboy1" },
    { 156, 91, 7, 193, "NPC: Gsman2" },
    { 140, 17, 8, 196, "Sign" },
    { 156, 17, 3, 0, "Goldenrod Department Store Elevator" },
    { 108, 63, 3, 0, "Goldenrod Department Store 6f" },
    { 148, 63, 3, 49, "Goldenrod Department Store 4f" },
    { 188, 63, 6, 9, "Shop: Special shop" },
    { 100, 36, 7, 199, "NPC: Gsgirl3" },
    { 188, 50, 7, 200, "NPC: Gswoman1" },
    { 20, 57, 7, 198, "NPC: Gsbigman" },
    { 188, 63, 7, 22, "NPC: Shopm1 2" },
    { 156, 91, 7, 197, "NPC: Gsmiddleman1" },
    { 140, 17, 8, 201, "Sign" },
    { 60, 130, 3, 36, "Goldenrod" },
    { 60, 79, 5, 0, "Gift: Coin Case" },
    { 60, 79, 7, 202, "NPC: Suit" },
    { 108, 80, 7, 203, "NPC: Gsgentleman" },
    { 92, 81, 7, 204, "NPC: Gsgentleman" },
    { 52, 88, 8, 206, "Sign" },
    { 68, 88, 8, 206, "Sign" },
    { 52, 95, 8, 206, "Sign" },
    { 60, 95, 8, 205, "Sign" },
    { 68, 95, 8, 206, "Sign" },
    { 212, 88, 0, 78, "Bug Catcher Arnie" },
    { 108, 95, 0, 80, "Policeman Dirk" },
    { 76, 151, 0, 388, "Firebreather Walt" },
    { 100, 178, 0, 7, "Juggler Irwin" },
    { 76, 227, 0, 74, "Camper Ivan" },
    { 124, 234, 0, 76, "Picnicker Brooke" },
    { 132, 234, 0, 75, "Camper Elliot" },
    { 36, 362, 0, 77, "Picnicker Kim" },
    { 124, 414, 0, 72, "Bird Keeper Gs Bryan" },
    { 228, 441, 1, 0, "TM66" },
    { 44, 172, 2, 0, "Nugget" },
    { 84, 88, 3, 0, "Route 35 National Park Pokeathalon Gatehouse" },
    { 92, 88, 3, 0, "Route 35 National Park Pokeathalon Gatehouse" },
    { 52, 435, 3, 0, "Route 35 Goldenrod Gatehouse" },
    { 60, 435, 3, 0, "Route 35 Goldenrod Gatehouse" },
    { 108, 95, 7, 207, "NPC: Policeman" },
    { 164, 372, 7, 5, "NPC: Gsmiddleman1" },
    { 68, 85, 8, 208, "Sign" },
    { 76, 393, 8, 209, "Sign" },
    { 404, 186, 0, 181, "Pokefan M William" },
    { 300, 234, 0, 184, "Lass Krise" },
    { 532, 342, 0, 178, "School Kid M Jack" },
    { 420, 404, 0, 182, "Pokefan Beverly" },
    { 652, 121, 1, 0, "Shiny Stone" },
    { 620, 242, 1, 0, "Soothe Bell" },
    { 196, 420, 1, 0, "TM28" },
    { 332, 453, 2, 0, "Full Heal" },
    { 604, 294, 3, 0, "Route 36 National Park Gatehouse" },
    { 604, 301, 3, 0, "Route 36 National Park Gatehouse" },
    { 324, 619, 3, 0, "Route 35 National Park Pokeathalon Gatehouse" },
    { 332, 619, 3, 0, "Route 35 National Park Pokeathalon Gatehouse" },
    { 364, 134, 7, 211, "NPC: Middlewoman1 2" },
    { 516, 155, 7, 214, "NPC: Gsdsboy" },
    { 468, 294, 7, 218, "NPC: Gsleader2" },
    { 396, 356, 7, 210, "NPC: Gsgirl1" },
    { 436, 383, 7, 5, "NPC: Gsmiddleman1" },
    { 412, 508, 7, 217, "NPC: Gswoman2" },
    { 492, 548, 7, 216, "NPC: Follower Mon Stati" },
    { 500, 548, 7, 215, "NPC: Gswoman1" },
    { 324, 557, 7, 212, "NPC: Gsboy1" },
    { 332, 557, 7, 213, "NPC: Gsboy1" },
    { 420, 592, 7, 5, "NPC: Gsmiddleman1" },
    { 348, 134, 8, 221, "Sign" },
    { 508, 439, 8, 220, "Sign" },
    { 356, 585, 8, 219, "Sign" },
    { 228, 156, 0, 395, "Psychic M Mark" },
    { 396, 186, 0, 24, "School Kid M Alan" },
    { 332, 105, 1, 0, "Hyper Potion" },
    { 316, 151, 2, 0, "Awakening" },
    { 180, 113, 3, 0, "Route 36 National Park Gatehouse" },
    { 180, 120, 3, 0, "Route 36 National Park Gatehouse" },
    { 764, 168, 3, 0, "Violet Route 36 Gatehouse" },
    { 764, 175, 3, 0, "Violet Route 36 Gatehouse" },
    { 628, 209, 3, 0, "Route 36 Ruins Of Alph Gatehouse" },
    { 636, 209, 3, 0, "Route 36 Ruins Of Alph Gatehouse" },
    { 508, 162, 5, 0, "Gift: Berry Pots" },
    { 508, 162, 5, 0, "Gift: Oran Berry" },
    { 508, 162, 5, 0, "Gift: Pecha Berry" },
    { 596, 168, 5, 0, "Gift: HM06" },
    { 636, 154, 7, 226, "NPC: Gsboy1" },
    { 668, 161, 7, 223, "NPC: Gsgirl1" },
    { 508, 162, 7, 224, "NPC: Usokky" },
    { 596, 168, 7, 222, "NPC: Gsbigman" },
    { 508, 178, 7, 225, "NPC: Gsgirl1" },
    { 340, 20, 8, 230, "Sign" },
    { 204, 100, 8, 227, "Sign" },
    { 716, 154, 8, 229, "Sign" },
    { 604, 182, 8, 228, "Sign" },
    { 20, 93, 0, 679, "Beauty Callie" },
    { 92, 93, 0, 680, "Beauty Kassandra" },
    { 148, 135, 0, 386, "Psychic M Greg" },
    { 52, 147, 0, 81, "Twins Tori & Til" },
    { 164, 71, 7, 231, "NPC: Gsbabyboy1" },
    { 36, 56, 8, 232, "Sign" },
    { 84, 230, 8, 230, "Sign" },
    { 220, 132, 2, 0, "Ether" },
    { 436, 258, 2, 0, "Rare Candy" },
    { 108, 265, 2, 0, "Ultra Ball" },
    { 268, 306, 2, 0, "Hyper Potion" },
    { 196, 153, 3, 0, "Burned Tower" },
    { 324, 188, 3, 0, "Ecruteak Bell Tower Barrier Station" },
    { 52, 279, 3, 0, "Route 38 Ecruteak Gatehouse" },
    { 52, 285, 3, 0, "Route 38 Ecruteak Gatehouse" },
    { 188, 327, 3, 0, "Ecruteak Southwest House" },
    { 364, 327, 3, 59, "Ecruteak Dance Theater" },
    { 436, 327, 3, 57, "Ecruteak Poke Mart" },
    { 508, 341, 3, 0, "Route 42 Ecruteak Gatehouse" },
    { 508, 348, 3, 0, "Route 42 Ecruteak Gatehouse" },
    { 196, 396, 3, 58, "Ecruteak Gym" },
    { 276, 396, 3, 0, "Ecruteak Dowsing Machine House" },
    { 364, 396, 3, 0, "Ecruteak Pokemon Center" },
    { 180, 188, 7, 239, "NPC: Gsoldman1" },
    { 220, 202, 7, 233, "NPC: Gsgirl1" },
    { 308, 227, 7, 5, "NPC: Gsmiddleman1" },
    { 236, 251, 7, 234, "NPC: Gsboy1" },
    { 356, 251, 7, 236, "NPC: Gsoldman1" },
    { 324, 313, 7, 237, "NPC: Gsoldman1" },
    { 212, 348, 7, 235, "NPC: Gsbigman" },
    { 420, 410, 7, 238, "NPC: Gsgirl2" },
    { 212, 188, 8, 243, "Sign" },
    { 340, 195, 8, 244, "Sign" },
    { 292, 327, 8, 240, "Sign" },
    { 348, 334, 8, 242, "Sign" },
    { 212, 403, 8, 241, "Sign" },
    { 36, 82, 3, 56, "Ecruteak" },
    { 20, 34, 6, 10, "Shop: Special shop" },
    { 20, 48, 6, 0, "Shop: Poke Mart" },
    { 20, 34, 7, 22, "NPC: Shopm1 2" },
    { 76, 34, 7, 246, "NPC: Gsman1" },
    { 20, 48, 7, 22, "NPC: Shopm1 2" },
    { 60, 68, 7, 245, "NPC: Gsoldwoman1" },
    { 44, 110, 0, 46, "Medium Martha" },
    { 28, 179, 0, 493, "Medium Edith" },
    { 108, 186, 0, 89, "Medium Grace" },
    { 92, 249, 0, 494, "Medium Georgina" },
    { 84, 346, 3, 56, "Ecruteak" },
    { 36, 34, 4, 21, "Leader Morty" },
    { 36, 34, 7, 248, "NPC: Gsleader4" },
    { 100, 332, 7, 247, "NPC: Sunglasses" },
    { 60, 332, 8, 249, "Sign" },
    { 108, 332, 8, 249, "Sign" },
    { 60, 148, 3, 56, "Ecruteak" },
    { 60, 68, 4, 22, "Team Rocket Grunt" },
    { 60, 68, 4, 23, "Kimono Girl Zuki" },
    { 60, 68, 4, 24, "Kimono Girl Naoko" },
    { 60, 68, 4, 25, "Kimono Girl Miki" },
    { 60, 68, 4, 26, "Kimono Girl Sayo" },
    { 60, 68, 4, 27, "Kimono Girl Kuni" },
    { 60, 68, 5, 0, "Gift: Clear Bell" },
    { 60, 68, 5, 0, "Gift: Tidal Bell" },
    { 36, 61, 7, 255, "NPC: Dancer" },
    { 84, 61, 7, 255, "NPC: Dancer" },
    { 20, 68, 7, 254, "NPC: Dancer" },
    { 60, 68, 7, 257, "NPC: Rocketm" },
    { 60, 68, 7, 258, "NPC: Dancer" },
    { 84, 68, 7, 256, "NPC: Dancer" },
    { 100, 68, 7, 254, "NPC: Dancer" },
    { 84, 100, 7, 250, "NPC: Gsoldwoman1" },
    { 36, 114, 7, 251, "NPC: Gsman1" },
    { 68, 114, 7, 252, "NPC: Gsgentleman" },
    { 76, 114, 7, 253, "NPC: Follower Mon Stati" },
    { 52, 96, 8, 259, "Sign" },
    { 60, 96, 8, 259, "Sign" },
    { 172, 69, 0, 282, "Firebreather Ned" },
    { 44, 76, 0, 281, "Firebreather Richard" },
    { 116, 76, 1, 0, "Antidote" },
    { 52, 194, 1, 0, "HP Up" },
    { 84, 55, 2, 0, "Ether" },
    { 60, 180, 2, 0, "Ultra Ball" },
    { 172, 132, 3, 61, "Burned Tower B1f" },
    { 116, 195, 3, 0, "Ecruteak" },
    { 172, 145, 4, 28, "Rival Silver" },
    { 172, 145, 4, 29, "Rival Silver" },
    { 172, 145, 4, 30, "Rival Silver" },
    { 180, 173, 7, 260, "NPC: Minaki" },
    { 180, 194, 7, 261, "NPC: Gsleader4" },
    { 4, 21, 1, 0, "TM12" },
    { 44, 25, 2, 0, "Antidote" },
    { 84, 143, 2, 0, "Revive" },
    { 148, 83, 3, 60, "Burned Tower" },
    { 148, 90, 3, 60, "Burned Tower" },
    { 76, 21, 7, 262, "NPC: Follower Mon Stati" },
    { 60, 60, 3, 63, "Bell Tower 2f" },
    { 60, 68, 3, 63, "Bell Tower 2f" },
    { 108, 193, 3, 0, "Bellchime Tower" },
    { 52, 68, 7, 263, "NPC: Bozu" },
    { 60, 89, 3, 62, "Bell Tower" },
    { 108, 192, 3, 64, "Bell Tower 3f" },
    { 108, 199, 3, 64, "Bell Tower 3f" },
    { 36, 185, 1, 0, "Full Heal" },
    { 116, 66, 2, 0, "Max Potion" },
    { 180, 60, 3, 65, "Bell Tower 4f" },
    { 180, 68, 3, 65, "Bell Tower 4f" },
    { 108, 193, 3, 63, "Bell Tower 2f" },
    { 164, 137, 1, 0, "Ultra Ball" },
    { 36, 158, 1, 0, "Escape Rope" },
    { 188, 178, 1, 0, "PP Up" },
    { 36, 61, 3, 66, "Bell Tower 5f" },
    { 36, 68, 3, 66, "Bell Tower 5f" },
    { 180, 75, 3, 64, "Bell Tower 3f" },
    { 36, 178, 3, 66, "Bell Tower 5f" },
    { 180, 178, 3, 66, "Bell Tower 5f" },
    { 36, 185, 3, 66, "Bell Tower 5f" },
    { 180, 185, 3, 66, "Bell Tower 5f" },
    { 100, 144, 1, 0, "Rare Candy" },
    { 180, 151, 2, 0, "Full Restore" },
    { 36, 74, 3, 65, "Bell Tower 4f" },
    { 92, 178, 3, 67, "Bell Tower 6f" },
    { 92, 185, 3, 67, "Bell Tower 6f" },
    { 36, 192, 3, 65, "Bell Tower 4f" },
    { 180, 192, 3, 65, "Bell Tower 4f" },
    { 36, 61, 1, 0, "Full Heal" },
    { 92, 123, 1, 0, "Max Potion" },
    { 36, 137, 3, 68, "Bell Tower 7f" },
    { 36, 144, 3, 68, "Bell Tower 7f" },
    { 92, 192, 3, 66, "Bell Tower 5f" },
    { 172, 60, 1, 0, "Max Revive" },
    { 60, 81, 3, 68, "Bell Tower 7f" },
    { 84, 123, 3, 70, "Bell Tower 9f" },
    { 132, 123, 3, 68, "Bell Tower 7f" },
    { 36, 151, 3, 67, "Bell Tower 6f" },
    { 108, 192, 3, 69, "Bell Tower 8f" },
    { 36, 54, 1, 0, "Full Restore" },
    { 124, 109, 1, 0, "Max Elixir" },
    { 140, 178, 1, 0, "Nugget" },
    { 156, 53, 2, 0, "Carbos" },
    { 116, 75, 3, 70, "Bell Tower 9f" },
    { 44, 95, 3, 68, "Bell Tower 7f" },
    { 172, 130, 3, 70, "Bell Tower 9f" },
    { 76, 137, 3, 70, "Bell Tower 9f" },
    { 44, 151, 3, 70, "Bell Tower 9f" },
    { 180, 178, 3, 70, "Bell Tower 9f" },
    { 108, 53, 1, 0, "HP Up" },
    { 148, 60, 3, 69, "Bell Tower 8f" },
    { 36, 95, 3, 69, "Bell Tower 8f" },
    { 132, 116, 3, 69, "Bell Tower 8f" },
    { 180, 116, 3, 68, "Bell Tower 7f" },
    { 84, 123, 3, 72, "Bell Tower 10f" },
    { 84, 130, 3, 72, "Bell Tower 10f" },
    { 68, 172, 3, 69, "Bell Tower 8f" },
    { 100, 185, 3, 69, "Bell Tower 8f" },
    { 107, 156, 3, 72, "Bell Tower 10f" },
    { 107, 35, 7, 266, "NPC: Hou Obj01" },
    { 91, 104, 7, 265, "NPC: Dancer" },
    { 99, 104, 7, 265, "NPC: Dancer" },
    { 107, 104, 7, 264, "NPC: Dancer" },
    { 115, 104, 7, 265, "NPC: Dancer" },
    { 123, 104, 7, 265, "NPC: Dancer" },
    { 76, 137, 3, 70, "Bell Tower 9f" },
    { 108, 178, 3, 71, "Bell Tower Roof" },
    { 108, 185, 3, 71, "Bell Tower Roof" },
    { 92, 23, 0, 397, "School Kid M Chad" },
    { 268, 30, 0, 400, "Lass Dana" },
    { 388, 57, 0, 410, "Sailor Harry" },
    { 180, 71, 0, 398, "Beauty Valerie" },
    { 260, 106, 0, 82, "Bird Keeper Gs Toby" },
    { 332, 134, 1, 0, "Max Potion" },
    { 76, 196, 1, 0, "Lax Incense" },
    { 28, 120, 2, 0, "HP Up" },
    { 508, 58, 3, 0, "Route 38 Ecruteak Gatehouse" },
    { 508, 64, 3, 0, "Route 38 Ecruteak Gatehouse" },
    { 468, 51, 8, 267, "Sign" },
    { 108, 148, 8, 268, "Sign" },
    { 172, 134, 0, 389, "Psychic M Nelson" },
    { 140, 301, 0, 39, "Sailor Eugene" },
    { 180, 322, 0, 44, "Pokefan M Derek" },
    { 108, 343, 0, 45, "Pokefan Ruth" },
    { 12, 207, 1, 0, "TM60" },
    { 28, 127, 2, 0, "PP Up" },
    { 124, 154, 2, 0, "X Attack" },
    { 84, 235, 2, 0, "Nugget" },
    { 36, 44, 3, 75, "Route 39 Moomoo Farm Stable" },
    { 76, 44, 3, 0, "Route 39 Moomoo Farm House" },
    { 52, 99, 7, 5, "NPC: Gsmiddleman1" },
    { 68, 120, 7, 269, "NPC: Follower Mon Stati" },
    { 132, 134, 7, 269, "NPC: Follower Mon Stati" },
    { 100, 141, 7, 269, "NPC: Follower Mon Stati" },
    { 52, 161, 7, 269, "NPC: Follower Mon Stati" },
    { 60, 214, 7, 270, "NPC: Gsleader9" },
    { 116, 58, 8, 272, "Sign" },
    { 180, 85, 8, 271, "Sign" },
    { 180, 370, 8, 273, "Sign" },
    { 148, 46, 3, 0, "Route 39 Moomoo Farm House" },
    { 52, 60, 3, 74, "Route 39" },
    { 44, 32, 5, 0, "Gift: Seal Case" },
    { 20, 18, 7, 277, "NPC: Follower Mon Stati" },
    { 92, 18, 7, 277, "NPC: Follower Mon Stati" },
    { 100, 25, 7, 277, "NPC: Follower Mon Stati" },
    { 12, 32, 7, 277, "NPC: Follower Mon Stati" },
    { 44, 32, 7, 274, "NPC: Gsbabygirl1" },
    { 52, 32, 7, 275, "NPC: Follower Mon Stati" },
    { 60, 32, 7, 276, "NPC: Gsbabygirl1" },
    { 428, 212, 1, 0, "TM57" },
    { 236, 73, 2, 0, "Full Heal" },
    { 428, 246, 2, 0, "Rare Candy" },
    { 108, 128, 3, 85, "Olivine Gym" },
    { 252, 145, 3, 0, "Olivine North House" },
    { 292, 145, 3, 0, "Olivine Northeast House" },
    { 140, 191, 3, 0, "Olivine Northwest House" },
    { 76, 260, 3, 0, "Olivine Cafe" },
    { 132, 260, 3, 86, "Olivine Pokemon Center" },
    { 236, 260, 3, 84, "Olivine Poke Mart" },
    { 364, 290, 3, 77, "Olivine Lighthouse" },
    { 188, 388, 3, 0, "Ss Aqua Olivine Port Interior" },
    { 108, 128, 7, 16, "NPC: Gsrivel" },
    { 196, 156, 7, 279, "NPC: Gsboy1" },
    { 180, 260, 7, 5, "NPC: Gsmiddleman1" },
    { 164, 288, 7, 280, "NPC: Seaman 2" },
    { 388, 310, 7, 278, "NPC: Seaman 2" },
    { 76, 128, 8, 281, "Sign" },
    { 188, 191, 8, 282, "Sign" },
    { 372, 297, 8, 284, "Sign" },
    { 196, 322, 8, 283, "Sign" },
    { 68, 31, 3, 0, "Olivine Lighthouse Elevator" },
    { 20, 36, 3, 78, "Olivine Lighthouse 2f" },
    { 68, 133, 3, 76, "Olivine" },
    { 36, 50, 7, 286, "NPC: Seaman 2" },
    { 76, 98, 7, 285, "NPC: Middlewoman1 2" },
    { 12, 70, 0, 401, "Gentleman Alfred" },
    { 124, 105, 0, 211, "Sailor Huey" },
    { 44, 36, 3, 77, "Olivine Lighthouse" },
    { 108, 50, 3, 80, "Olivine Lighthouse 3f" },
    { 108, 57, 3, 80, "Olivine Lighthouse 3f" },
    { 20, 32, 1, 0, "Rare Candy" },
    { 68, 67, 3, 80, "Olivine Lighthouse 3f" },
    { 100, 50, 0, 73, "Bird Keeper Gs Theo" },
    { 12, 71, 0, 217, "Bird Keeper Gs Denis" },
    { 92, 112, 0, 213, "Sailor Kent" },
    { 116, 112, 1, 0, "Ether" },
    { 44, 118, 2, 0, "Hyper Potion" },
    { 52, 64, 3, 81, "Olivine Lighthouse 4f" },
    { 84, 64, 3, 81, "Olivine Lighthouse 4f" },
    { 52, 70, 3, 81, "Olivine Lighthouse 4f" },
    { 84, 70, 3, 81, "Olivine Lighthouse 4f" },
    { 108, 78, 3, 78, "Olivine Lighthouse 2f" },
    { 68, 146, 3, 79, "Olivine Lighthouse Exterior" },
    { 116, 64, 0, 37, "Gentleman Preston" },
    { 76, 112, 0, 215, "Lass Connie" },
    { 20, 112, 1, 0, "TM87" },
    { 28, 49, 3, 82, "Olivine Lighthouse 5f" },
    { 28, 57, 3, 82, "Olivine Lighthouse 5f" },
    { 52, 78, 3, 80, "Olivine Lighthouse 3f" },
    { 84, 78, 3, 80, "Olivine Lighthouse 3f" },
    { 108, 70, 0, 214, "Sailor Roberto" },
    { 52, 84, 0, 212, "Sailor Terrell" },
    { 92, 35, 1, 0, "Super Repel" },
    { 36, 64, 3, 81, "Olivine Lighthouse 4f" },
    { 84, 84, 3, 83, "Olivine Lighthouse Light Room" },
    { 84, 91, 3, 83, "Olivine Lighthouse Light Room" },
    { 20, 119, 7, 5, "NPC: Gsmiddleman1" },
    { 124, 102, 1, 0, "Super Potion" },
    { 68, 62, 3, 0, "Olivine Lighthouse Elevator" },
    { 76, 117, 3, 82, "Olivine Lighthouse 5f" },
    { 60, 102, 7, 287, "NPC: Gsleader6" },
    { 68, 102, 7, 288, "NPC: Follower Mon Stati" },
    { 68, 136, 7, 16, "NPC: Babyboy1 8" },
    { 36, 82, 3, 76, "Olivine" },
    { 20, 34, 6, 11, "Shop: Special shop" },
    { 20, 48, 6, 0, "Shop: Poke Mart" },
    { 20, 34, 7, 22, "NPC: Shopm1 2" },
    { 20, 48, 7, 22, "NPC: Shopm1 2" },
    { 92, 48, 7, 289, "NPC: Gsgirl3" },
    { 60, 75, 7, 290, "NPC: Gsgirl1" },
    { 44, 178, 3, 76, "Olivine" },
    { 44, 10, 4, 31, "Leader Jasmine" },
    { 44, 10, 7, 291, "NPC: Gsleader6" },
    { 68, 95, 7, 292, "NPC: Gsgirl1" },
    { 20, 150, 7, 293, "NPC: Gsgentleman" },
    { 68, 164, 7, 294, "NPC: Sunglasses" },
    { 28, 164, 8, 295, "Sign" },
    { 60, 164, 8, 295, "Sign" },
    { 116, 145, 3, 0, "Olivine Pokemon Center B1f" },
    { 68, 160, 3, 76, "Olivine" },
    { 100, 111, 4, 32, "Beauty Charlotte" },
    { 68, 104, 7, 296, "NPC: Pcwoman1" },
    { 100, 111, 7, 300, "NPC: Gswoman2" },
    { 52, 117, 7, 297, "NPC: Gsbigman" },
    { 36, 125, 7, 299, "NPC: Gswoman1" },
    { 44, 153, 7, 298, "NPC: Fishing 2" },
    { 140, 207, 0, 16, "Swimmer M Simon" },
    { 188, 269, 0, 9, "Swimmer F Elaine" },
    { 124, 360, 0, 86, "Swimmer M Randall" },
    { 100, 387, 0, 85, "Swimmer F Paula" },
    { 228, 323, 1, 0, "TM88" },
    { 228, 323, 2, 0, "Hyper Potion" },
    { 108, 87, 3, 0, "Route 40 Battle Frontier Gatehouse" },
    { 116, 87, 3, 0, "Route 40 Battle Frontier Gatehouse" },
    { 228, 122, 7, 302, "NPC: Gsmiddleman1" },
    { 116, 136, 7, 301, "NPC: Gswoman1" },
    { 132, 94, 8, 304, "Sign" },
    { 172, 129, 8, 303, "Sign" },
    { 124, 48, 0, 91, "Swimmer F Susie" },
    { 220, 62, 0, 96, "Swimmer M George" },
    { 460, 103, 0, 95, "Swimmer M Charlie" },
    { 220, 152, 0, 94, "Swimmer F Wendy" },
    { 244, 221, 0, 97, "Swimmer M Berke" },
    { 396, 221, 0, 99, "Swimmer M Matthew" },
    { 468, 242, 0, 90, "Swimmer F Kaylee" },
    { 276, 291, 0, 93, "Swimmer F Kara" },
    { 132, 401, 0, 92, "Swimmer F Denise" },
    { 260, 401, 0, 98, "Swimmer M Ronald" },
    { 92, 115, 2, 0, "Stardust" },
    { 364, 351, 2, 0, "Max Ether" },
    { 364, 142, 3, 0, "Whirl Islands" },
    { 132, 149, 3, 0, "Whirl Islands" },
    { 156, 350, 3, 0, "Whirl Islands" },
    { 396, 364, 3, 0, "Whirl Islands" },
    { 388, 146, 1, 0, "Ultra Ball" },
    { 380, 307, 2, 0, "Rare Candy" },
    { 452, 74, 3, 90, "Whirl Islands B1f" },
    { 68, 123, 3, 90, "Whirl Islands B1f" },
    { 92, 137, 3, 0, "Route 41" },
    { 412, 160, 3, 90, "Whirl Islands B1f" },
    { 300, 171, 3, 0, "Route 41" },
    { 420, 347, 3, 90, "Whirl Islands B1f" },
    { 52, 351, 3, 90, "Whirl Islands B1f" },
    { 220, 351, 3, 90, "Whirl Islands B1f" },
    { 68, 372, 3, 0, "Route 41" },
    { 420, 407, 3, 0, "Route 41" },
    { 260, 119, 1, 0, "Nugget" },
    { 140, 210, 1, 0, "Full Restore" },
    { 84, 272, 1, 0, "Carbos" },
    { 492, 289, 1, 0, "Calcium" },
    { 268, 362, 1, 0, "Escape Rope" },
    { 468, 75, 2, 0, "Super Repel" },
    { 156, 89, 2, 0, "Pearl" },
    { 508, 154, 2, 0, "Revive" },
    { 436, 332, 2, 0, "Ultra Ball" },
    { 516, 67, 3, 89, "Whirl Islands" },
    { 516, 74, 3, 89, "Whirl Islands" },
    { 116, 88, 3, 89, "Whirl Islands" },
    { 116, 95, 3, 89, "Whirl Islands" },
    { 444, 126, 3, 89, "Whirl Islands" },
    { 444, 133, 3, 89, "Whirl Islands" },
    { 364, 324, 3, 91, "Whirl Islands B2f" },
    { 180, 362, 3, 91, "Whirl Islands B2f" },
    { 460, 365, 3, 89, "Whirl Islands" },
    { 460, 372, 3, 89, "Whirl Islands" },
    { 164, 389, 3, 89, "Whirl Islands" },
    { 300, 389, 3, 89, "Whirl Islands" },
    { 164, 396, 3, 89, "Whirl Islands" },
    { 300, 396, 3, 89, "Whirl Islands" },
    { 204, 80, 1, 0, "Max Revive" },
    { 236, 136, 1, 0, "Full Restore" },
    { 204, 170, 1, 0, "Max Elixir" },
    { 236, 36, 2, 0, "Full Restore" },
    { 260, 53, 3, 90, "Whirl Islands B1f" },
    { 260, 59, 3, 90, "Whirl Islands B1f" },
    { 220, 149, 3, 90, "Whirl Islands B1f" },
    { 220, 156, 3, 90, "Whirl Islands B1f" },
    { 252, 177, 3, 93, "Whirl Islands B3f" },
    { 252, 332, 3, 92, "Whirl Islands B3f Lugia Cave" },
    { 292, 170, 7, 305, "NPC: Bozu" },
    { 132, 305, 3, 91, "Whirl Islands B2f" },
    { 132, 162, 7, 308, "NPC: Lug Obj01" },
    { 116, 263, 7, 306, "NPC: Dancer" },
    { 124, 263, 7, 306, "NPC: Dancer" },
    { 132, 263, 7, 307, "NPC: Dancer" },
    { 140, 263, 7, 306, "NPC: Dancer" },
    { 148, 263, 7, 306, "NPC: Dancer" },
    { 116, 158, 1, 0, "Rare Candy" },
    { 132, 171, 3, 91, "Whirl Islands B2f" },
    { 84, 100, 2, 0, "Revive" },
    { 236, 276, 2, 0, "Stardust" },
    { 60, 123, 3, 0, "Cianwood North House" },
    { 92, 207, 3, 0, "Cliff Edge Gate" },
    { 172, 255, 3, 0, "Cianwood Camerons House" },
    { 100, 276, 3, 95, "Cianwood Gym" },
    { 172, 310, 3, 0, "Cianwood Central House" },
    { 84, 345, 3, 0, "Cianwood Kirks House" },
    { 220, 359, 3, 96, "Cianwood Pokemon Center" },
    { 156, 366, 3, 97, "Cianwood Pharmacy" },
    { 132, 116, 4, 33, "Mystery Man Eusine" },
    { 116, 89, 7, 16, "NPC: Follower Mon Stati" },
    { 132, 179, 7, 16, "NPC: Minaki" },
    { 140, 200, 7, 311, "NPC: Gsmiddleman1" },
    { 148, 241, 7, 310, "NPC: Gsboy1" },
    { 108, 296, 7, 309, "NPC: Middlewoman1 2" },
    { 108, 373, 7, 312, "NPC: Gsgirl1" },
    { 172, 387, 7, 313, "NPC: Middlewoman1 2" },
    { 100, 186, 8, 318, "Sign" },
    { 156, 255, 8, 317, "Sign" },
    { 124, 283, 8, 315, "Sign" },
    { 132, 310, 8, 314, "Sign" },
    { 180, 366, 8, 316, "Sign" },
    { 124, 48, 0, 159, "Black Belt Lung" },
    { 60, 66, 0, 251, "Black Belt Nob" },
    { 148, 83, 0, 157, "Black Belt Lao" },
    { 52, 101, 0, 156, "Black Belt Yoshi" },
    { 108, 171, 3, 94, "Cianwood" },
    { 108, 112, 4, 34, "Leader Chuck" },
    { 108, 112, 7, 319, "NPC: Gsleader5" },
    { 84, 41, 8, 320, "Sign" },
    { 92, 164, 8, 321, "Sign" },
    { 124, 164, 8, 321, "Sign" },
    { 116, 145, 3, 0, "Cianwood Pokemon Center B1f" },
    { 68, 160, 3, 94, "Cianwood" },
    { 92, 153, 5, 0, "Gift: X Tentacool Lv15" },
    { 68, 104, 7, 296, "NPC: Pcwoman1" },
    { 84, 117, 7, 324, "NPC: Sunglasses" },
    { 36, 146, 7, 323, "NPC: Gsgirl1" },
    { 92, 153, 7, 322, "NPC: Gsman1" },
    { 44, 60, 3, 94, "Cianwood" },
    { 44, 32, 6, 12, "Shop: Special shop" },
    { 44, 32, 7, 325, "NPC: Sunglasses" },
    { 292, 78, 0, 729, "Young Couple Duff & Eda" },
    { 540, 217, 0, 730, "Double Team Thom & Kae" },
    { 428, 270, 0, 732, "Camper Grant" },
    { 572, 284, 0, 731, "Hiker Devin" },
    { 116, 71, 1, 0, "White Flute" },
    { 356, 224, 1, 0, "Lagging Tail" },
    { 428, 305, 1, 0, "Revive" },
    { 116, 369, 1, 0, "Wave Incense" },
    { 132, 333, 2, 0, "Stardust" },
    { 388, 341, 2, 0, "Pearl" },
    { 532, 189, 3, 0, "Cliff Cave" },
    { 684, 213, 3, 0, "Cliff Edge Gate" },
    { 532, 224, 3, 0, "Cliff Cave" },
    { 188, 252, 3, 0, "Embedded Tower Groudon Room" },
    { 188, 252, 3, 0, "Embedded Tower Kyogre Room" },
    { 188, 252, 3, 0, "Embedded Tower Rayquaza Room" },
    { 540, 277, 3, 0, "Cliff Cave" },
    { 132, 135, 7, 328, "NPC: Gsleader5" },
    { 284, 258, 7, 327, "NPC: Leader3" },
    { 180, 282, 7, 326, "NPC: Mount 2" },
    { 92, 105, 1, 0, "Nugget" },
    { 300, 154, 7, 5, "NPC: Gsmiddleman1" },
    { 316, 105, 8, 329, "Sign" },
    { 116, 334, 2, 0, "Tiny Mushroom" },
    { 196, 251, 3, 0, "Safari Zone Entrance Interior" },
    { 204, 251, 3, 0, "Safari Zone Entrance Interior" },
    { 148, 314, 3, 0, "Safari Zone Gate Pokemon Center" },
    { 148, 369, 6, 13, "Shop: Special shop" },
    { 252, 376, 6, 8, "Shop: Special shop" },
    { 244, 258, 7, 342, "NPC: Workman" },
    { 252, 258, 7, 343, "NPC: Workman" },
    { 116, 265, 7, 332, "NPC: Follower Mon Stati" },
    { 124, 265, 7, 331, "NPC: Gsgentleman" },
    { 260, 293, 7, 334, "NPC: Middlewoman1 2" },
    { 268, 293, 7, 333, "NPC: Follower Mon Stati" },
    { 188, 300, 7, 5, "NPC: Gsmiddleman1" },
    { 180, 321, 7, 341, "NPC: Gsbabygirl1" },
    { 252, 335, 7, 335, "NPC: Gsbabyboy1" },
    { 140, 369, 7, 339, "NPC: Follower Mon Stati" },
    { 148, 369, 7, 337, "NPC: Gswoman1" },
    { 252, 376, 7, 336, "NPC: Gsoldman1" },
    { 172, 390, 7, 330, "NPC: Gsman1" },
    { 268, 397, 7, 338, "NPC: Gswoman2" },
    { 276, 397, 7, 340, "NPC: Follower Mon Stati" },
    { 220, 258, 8, 344, "Sign" },
    { 636, 103, 0, 129, "Poke Maniac Shane" },
    { 540, 128, 0, 123, "Fisherman Tully" },
    { 684, 138, 0, 134, "Hiker Benjamin" },
    { 492, 65, 1, 0, "Dubious Disc" },
    { 116, 76, 1, 0, "TM65" },
    { 452, 135, 1, 0, "Super Potion" },
    { 516, 171, 2, 0, "Max Potion" },
    { 404, 39, 3, 0, "Mount Mortar 1f Entrance" },
    { 620, 95, 3, 0, "Mount Mortar 1f Entrance" },
    { 164, 99, 3, 0, "Mount Mortar 1f Entrance" },
    { 388, 127, 3, 0, "Mount Mortar 1f Entrance" },
    { 52, 128, 3, 0, "Route 42 Ecruteak Gatehouse" },
    { 52, 135, 3, 0, "Route 42 Ecruteak Gatehouse" },
    { 148, 121, 5, 0, "Gift: HM04" },
    { 132, 100, 8, 346, "Sign" },
    { 604, 103, 8, 346, "Sign" },
    { 708, 103, 8, 347, "Sign" },
    { 92, 142, 8, 345, "Sign" },
    { 244, 137, 1, 0, "Ether" },
    { 508, 230, 1, 0, "Revive" },
    { 188, 331, 2, 0, "Hyper Potion" },
    { 436, 346, 2, 0, "Revive" },
    { 332, 15, 3, 118, "Mount Mortar 2f" },
    { 180, 103, 3, 117, "Mount Mortar 1f Back" },
    { 524, 110, 3, 117, "Mount Mortar 1f Back" },
    { 620, 236, 3, 117, "Mount Mortar 1f Back" },
    { 244, 252, 3, 117, "Mount Mortar 1f Back" },
    { 420, 252, 3, 117, "Mount Mortar 1f Back" },
    { 332, 351, 3, 119, "Mount Mortar B1f" },
    { 132, 355, 3, 0, "Route 42" },
    { 532, 355, 3, 0, "Route 42" },
    { 332, 383, 3, 0, "Route 42" },
    { 444, 391, 3, 0, "Route 42" },
    { 292, 335, 0, 539, "Super Nerd Markus" },
    { 372, 556, 0, 537, "Poke Maniac Harrison" },
    { 108, 123, 1, 0, "Iron" },
    { 412, 182, 1, 0, "Nugget" },
    { 284, 195, 1, 0, "Iron Ball" },
    { 60, 234, 1, 0, "Max Revive" },
    { 284, 298, 1, 0, "Max Potion" },
    { 460, 314, 1, 0, "Full Incense" },
    { 172, 353, 1, 0, "Ultra Ball" },
    { 412, 371, 1, 0, "Escape Rope" },
    { 180, 520, 1, 0, "Protector" },
    { 220, 123, 2, 0, "Ether" },
    { 356, 246, 2, 0, "Ultra Ball" },
    { 308, 471, 2, 0, "Max Repel" },
    { 364, 478, 2, 0, "Nugget" },
    { 148, 510, 2, 0, "Rare Candy" },
    { 100, 67, 3, 118, "Mount Mortar 2f" },
    { 100, 74, 3, 118, "Mount Mortar 2f" },
    { 156, 259, 3, 119, "Mount Mortar B1f" },
    { 92, 420, 3, 116, "Mount Mortar 1f Entrance" },
    { 92, 427, 3, 116, "Mount Mortar 1f Entrance" },
    { 436, 427, 3, 116, "Mount Mortar 1f Entrance" },
    { 436, 434, 3, 116, "Mount Mortar 1f Entrance" },
    { 532, 553, 3, 116, "Mount Mortar 1f Entrance" },
    { 156, 569, 3, 116, "Mount Mortar 1f Entrance" },
    { 332, 569, 3, 116, "Mount Mortar 1f Entrance" },
    { 156, 284, 0, 538, "Super Nerd Hugh" },
    { 220, 62, 1, 0, "Dragon Scale" },
    { 364, 69, 1, 0, "Escape Rope" },
    { 132, 136, 1, 0, "Elixir" },
    { 236, 201, 1, 0, "TM40" },
    { 364, 229, 1, 0, "Max Potion" },
    { 52, 351, 1, 0, "Rare Candy" },
    { 132, 91, 2, 0, "Full Heal" },
    { 428, 168, 2, 0, "Full Restore" },
    { 276, 228, 2, 0, "HP Up" },
    { 340, 299, 2, 0, "Hyper Potion" },
    { 76, 88, 3, 117, "Mount Mortar 1f Back" },
    { 220, 350, 3, 116, "Mount Mortar 1f Entrance" },
    { 324, 266, 1, 0, "Hyper Potion" },
    { 372, 308, 1, 0, "Max Ether" },
    { 92, 398, 1, 0, "Carbos" },
    { 420, 436, 1, 0, "Full Restore" },
    { 292, 453, 1, 0, "PP Up" },
    { 268, 82, 2, 0, "Max Revive" },
    { 140, 500, 2, 0, "Ultra Ball" },
    { 172, 66, 3, 117, "Mount Mortar 1f Back" },
    { 172, 73, 3, 117, "Mount Mortar 1f Back" },
    { 260, 477, 3, 116, "Mount Mortar 1f Entrance" },
    { 260, 484, 3, 116, "Mount Mortar 1f Entrance" },
    { 332, 121, 4, 35, "Black Belt Kiyo" },
    { 332, 121, 5, 0, "Gift: X Tyrogue Lv10" },
    { 332, 121, 7, 348, "NPC: Gsfighter" },
    { 148, 70, 0, 132, "Poke Maniac Ron" },
    { 204, 119, 0, 130, "Poke Maniac Beckett" },
    { 68, 133, 0, 122, "Fisherman Marvin" },
    { 156, 195, 0, 131, "Poke Maniac Brent" },
    { 116, 230, 0, 402, "Picnicker Tiffany" },
    { 116, 383, 0, 403, "Camper Spencer" },
    { 164, 306, 1, 0, "Max Ether" },
    { 204, 279, 3, 0, "Route 43 Gatehouse" },
    { 212, 279, 3, 0, "Route 43 Gatehouse" },
    { 204, 341, 3, 0, "Route 43 Gatehouse" },
    { 212, 341, 3, 0, "Route 43 Gatehouse" },
    { 100, 431, 3, 0, "Route 43 Mahogany Gatehouse" },
    { 108, 431, 3, 0, "Route 43 Mahogany Gatehouse" },
    { 164, 26, 8, 351, "Sign" },
    { 164, 362, 8, 350, "Sign" },
    { 124, 412, 8, 349, "Sign" },
    { 564, 176, 0, 116, "Ace Trainer F Lois" },
    { 132, 280, 0, 109, "Ace Trainer M Alton" },
    { 508, 314, 0, 127, "Fisherman Raymond" },
    { 444, 349, 0, 126, "Fisherman Andre" },
    { 212, 30, 1, 0, "TM43" },
    { 484, 51, 1, 0, "Choice Specs" },
    { 76, 300, 1, 0, "Red Flute" },
    { 500, 51, 2, 0, "Max Potion" },
    { 540, 332, 2, 0, "Rare Candy" },
    { 252, 357, 2, 0, "Full Restore" },
    { 140, 85, 3, 0, "Lake Of Rage Hidden Power House" },
    { 452, 411, 3, 0, "Lake Of Rage Fishing Guru House" },
    { 492, 122, 7, 359, "NPC: Monstarball" },
    { 124, 129, 7, 357, "NPC: Gsman1" },
    { 164, 205, 7, 359, "NPC: Monstarball" },
    { 564, 238, 7, 354, "NPC: Gsman1" },
    { 364, 288, 7, 355, "NPC: Rgyaradosu" },
    { 348, 344, 7, 359, "NPC: Monstarball" },
    { 188, 349, 7, 360, "NPC: Gsleader7" },
    { 388, 349, 7, 352, "NPC: Gsoldman1" },
    { 388, 370, 7, 356, "NPC: Wataru" },
    { 396, 370, 7, 358, "NPC: Follower Mon Stati" },
    { 428, 383, 7, 353, "NPC: Gswoman1" },
    { 388, 363, 8, 361, "Sign" },
    { 436, 411, 8, 362, "Sign" },
    { 100, 78, 0, 216, "Team Rocket Grunt" },
    { 292, 195, 0, 470, "Scientist Gs Gregg" },
    { 420, 119, 1, 0, "Hyper Potion" },
    { 324, 195, 1, 0, "Guard Spec." },
    { 244, 237, 1, 0, "Nugget" },
    { 428, 153, 2, 0, "Revive" },
    { 412, 71, 3, 0, "Mahogany Souvenir Shop" },
    { 84, 244, 3, 123, "Team Rocket Headquarters B2f" },
    { 148, 78, 4, 36, "Team Rocket Grunt" },
    { 148, 78, 4, 37, "Team Rocket Grunt" },
    { 356, 78, 4, 36, "Team Rocket Grunt" },
    { 356, 78, 4, 37, "Team Rocket Grunt" },
    { 356, 126, 4, 36, "Team Rocket Grunt" },
    { 356, 126, 4, 37, "Team Rocket Grunt" },
    { 148, 251, 4, 36, "Team Rocket Grunt" },
    { 148, 251, 4, 37, "Team Rocket Grunt" },
    { 356, 251, 4, 36, "Team Rocket Grunt" },
    { 356, 251, 4, 37, "Team Rocket Grunt" },
    { 276, 36, 7, 16, "NPC: Rocketm" },
    { 148, 63, 7, 363, "NPC: Aji Peru" },
    { 356, 63, 7, 363, "NPC: Aji Peru" },
    { 356, 111, 7, 363, "NPC: Aji Peru" },
    { 356, 236, 7, 363, "NPC: Aji Peru" },
    { 148, 237, 7, 363, "NPC: Aji Peru" },
    { 300, 183, 8, 364, "Sign" },
    { 108, 37, 0, 219, "Team Rocket Grunt" },
    { 308, 190, 0, 220, "Team Rocket Grunt" },
    { 388, 190, 0, 218, "Team Rocket Grunt" },
    { 100, 142, 1, 0, "TM46" },
    { 388, 114, 2, 0, "X Sp. Def" },
    { 164, 218, 2, 0, "Full Heal" },
    { 84, 45, 3, 124, "Team Rocket Headquarters B3f" },
    { 412, 45, 3, 124, "Team Rocket Headquarters B3f" },
    { 84, 86, 3, 124, "Team Rocket Headquarters B3f" },
    { 84, 218, 3, 122, "Team Rocket Headquarters B1f" },
    { 412, 218, 3, 124, "Team Rocket Headquarters B3f" },
    { 172, 99, 5, 0, "Gift: HM05" },
    { 172, 113, 5, 0, "Gift: HM05" },
    { 172, 127, 5, 0, "Gift: HM05" },
    { 172, 99, 7, 366, "NPC: Follower Mon Stati" },
    { 172, 113, 7, 366, "NPC: Follower Mon Stati" },
    { 172, 127, 7, 366, "NPC: Follower Mon Stati" },
    { 244, 169, 7, 365, "NPC: Babyboy1 9" },
    { 252, 169, 7, 365, "NPC: Babyboy1 9" },
    { 244, 121, 8, 367, "Sign" },
    { 252, 121, 8, 367, "Sign" },
    { 236, 123, 8, 367, "Sign" },
    { 260, 123, 8, 367, "Sign" },
    { 228, 127, 8, 367, "Sign" },
    { 268, 127, 8, 367, "Sign" },
    { 308, 127, 0, 404, "Team Rocket F Grunt" },
    { 340, 148, 0, 468, "Scientist Gs Ross" },
    { 124, 196, 0, 222, "Team Rocket Grunt" },
    { 180, 217, 0, 469, "Scientist Gs Mitch" },
    { 260, 51, 1, 0, "TM49" },
    { 396, 127, 1, 0, "Full Heal" },
    { 220, 148, 1, 0, "Ultra Ball" },
    { 92, 189, 1, 0, "Protein" },
    { 84, 51, 3, 123, "Team Rocket Headquarters B2f" },
    { 412, 51, 3, 123, "Team Rocket Headquarters B2f" },
    { 84, 92, 3, 123, "Team Rocket Headquarters B2f" },
    { 412, 224, 3, 123, "Team Rocket Headquarters B2f" },
    { 196, 106, 4, 38, "Executive Petrel" },
    { 156, 51, 7, 369, "NPC: Follower Mon Stati" },
    { 188, 127, 7, 370, "NPC: Babyboy1 9" },
    { 196, 127, 7, 370, "NPC: Babyboy1 9" },
    { 356, 203, 7, 368, "NPC: Rocketm" },
    { 476, 52, 0, 406, "Poke Maniac Zach" },
    { 412, 59, 0, 124, "Fisherman Wilton" },
    { 684, 109, 0, 137, "Bird Keeper Gs Vance" },
    { 116, 149, 0, 405, "Psychic M Phil" },
    { 260, 197, 0, 125, "Fisherman Edgar" },
    { 484, 204, 0, 407, "Ace Trainer M Allen" },
    { 388, 211, 0, 408, "Ace Trainer F Cybil" },
    { 508, 35, 1, 0, "Ultra Ball" },
    { 364, 120, 1, 0, "Max Revive" },
    { 164, 149, 1, 0, "Max Repel" },
    { 556, 102, 2, 0, "Elixir" },
    { 716, 80, 3, 0, "Ice Path" },
    { 724, 95, 8, 371, "Sign" },
    { 68, 156, 8, 372, "Sign" },
    { 428, 125, 1, 0, "Protein" },
    { 428, 268, 1, 0, "PP Up" },
    { 388, 53, 2, 0, "Ice Heal" },
    { 140, 147, 2, 0, "Max Potion" },
    { 444, 81, 3, 127, "Ice Path B1f" },
    { 444, 172, 3, 127, "Ice Path B1f" },
    { 444, 296, 3, 0, "Blackthorn" },
    { 92, 421, 3, 0, "Route 44" },
    { 380, 70, 7, 373, "NPC: Gsmiddleman1" },
    { 308, 171, 7, 5, "NPC: Gsmiddleman1" },
    { 444, 227, 7, 374, "NPC: Dancer" },
    { 108, 351, 1, 0, "Iron" },
    { 124, 341, 2, 0, "Revive" },
    { 204, 81, 3, 128, "Ice Path B2f" },
    { 52, 157, 3, 126, "Ice Path" },
    { 52, 164, 3, 126, "Ice Path" },
    { 52, 303, 3, 126, "Ice Path" },
    { 220, 303, 3, 128, "Ice Path B2f" },
    { 52, 309, 3, 126, "Ice Path" },
    { 44, 102, 1, 0, "Max Potion" },
    { 124, 122, 1, 0, "Full Heal" },
    { 460, 185, 1, 0, "TM72" },
    { 212, 196, 2, 0, "Carbos" },
    { 404, 61, 3, 129, "Ice Path B3f" },
    { 212, 88, 3, 127, "Ice Path B1f" },
    { 212, 95, 3, 127, "Ice Path B1f" },
    { 132, 140, 3, 129, "Ice Path B3f" },
    { 348, 164, 3, 127, "Ice Path B1f" },
    { 348, 171, 3, 127, "Ice Path B1f" },
    { 156, 88, 7, 375, "NPC: Rock" },
    { 100, 109, 7, 375, "NPC: Rock" },
    { 92, 164, 7, 375, "NPC: Rock" },
    { 164, 171, 7, 375, "NPC: Rock" },
    { 100, 102, 1, 0, "Never-Melt Ice" },
    { 44, 81, 3, 128, "Ice Path B2f" },
    { 44, 88, 3, 128, "Ice Path B2f" },
    { 196, 88, 3, 128, "Ice Path B2f" },
    { 196, 95, 3, 128, "Ice Path B2f" },
    { 260, 42, 3, 0, "Dragons Den Entrance" },
    { 460, 125, 3, 0, "Ice Path" },
    { 228, 175, 3, 132, "Blackthorn Gym" },
    { 164, 272, 3, 0, "Blackthorn West House" },
    { 356, 292, 3, 0, "Blackthorn East House" },
    { 148, 348, 3, 0, "Blackthorn Move Tutor House" },
    { 220, 348, 3, 131, "Blackthorn Poke Mart" },
    { 276, 348, 3, 0, "Blackthorn Pokemon Center" },
    { 260, 50, 7, 377, "NPC: Gsoldman1" },
    { 268, 50, 7, 383, "NPC: Gsoldman1" },
    { 228, 182, 7, 376, "NPC: Gsman1" },
    { 236, 182, 7, 382, "NPC: Gsman1" },
    { 172, 202, 7, 380, "NPC: Gsboy1" },
    { 452, 216, 7, 381, "NPC: Gswoman3" },
    { 276, 258, 7, 384, "NPC: Gsboy2" },
    { 356, 341, 7, 5, "NPC: Gsmiddleman1" },
    { 196, 348, 7, 379, "NPC: Gswoman3" },
    { 284, 382, 7, 378, "NPC: Gsfighter" },
    { 252, 57, 8, 388, "Sign" },
    { 212, 188, 8, 386, "Sign" },
    { 420, 306, 8, 385, "Sign" },
    { 108, 313, 8, 389, "Sign" },
    { 172, 348, 8, 387, "Sign" },
    { 36, 82, 3, 130, "Blackthorn" },
    { 20, 34, 6, 14, "Shop: Special shop" },
    { 20, 48, 6, 0, "Shop: Poke Mart" },
    { 84, 27, 7, 390, "NPC: Gsfighter" },
    { 20, 34, 7, 22, "NPC: Shopm1 2" },
    { 20, 48, 7, 22, "NPC: Shopm1 2" },
    { 84, 61, 7, 391, "NPC: Gsman3" },
    { 100, 296, 0, 111, "Ace Trainer M Mike" },
    { 164, 331, 0, 119, "Ace Trainer F Fran" },
    { 156, 393, 0, 112, "Ace Trainer M Cody" },
    { 60, 442, 0, 117, "Ace Trainer F Lola" },
    { 84, 476, 0, 110, "Ace Trainer M Paulo" },
    { 100, 622, 3, 130, "Blackthorn" },
    { 92, 40, 4, 39, "Leader Clair" },
    { 92, 40, 7, 392, "NPC: Gsleader8" },
    { 116, 587, 7, 393, "NPC: Sunglasses" },
    { 84, 615, 8, 394, "Sign" },
    { 116, 615, 8, 394, "Sign" },
    { 52, 54, 3, 134, "Dragons Den" },
    { 52, 68, 3, 0, "Blackthorn" },
    { 244, 85, 0, 500, "Ace Trainer M Kobe" },
    { 100, 158, 0, 501, "Ace Trainer F Piper" },
    { 52, 231, 0, 502, "Twins Clea & Gil" },
    { 340, 130, 1, 0, "Calcium" },
    { 404, 251, 1, 0, "Dragon Fang" },
    { 60, 252, 1, 0, "Max Elixir" },
    { 116, 96, 2, 0, "Revive" },
    { 68, 169, 2, 0, "Max Potion" },
    { 260, 365, 2, 0, "Max Elixir" },
    { 228, 46, 3, 133, "Dragons Den Entrance" },
    { 228, 53, 3, 133, "Dragons Den Entrance" },
    { 228, 372, 3, 135, "Dragons Den Shrine" },
    { 196, 116, 7, 395, "NPC: Gsleader8" },
    { 204, 310, 7, 396, "NPC: Gsrivel" },
    { 252, 310, 8, 397, "Sign" },
    { 44, 129, 3, 134, "Dragons Den" },
    { 44, 60, 5, 0, "Gift: X Dratini Lv15" },
    { 44, 60, 7, 398, "NPC: Chourou" },
    { 20, 88, 7, 399, "NPC: Gsoldman1" },
    { 68, 88, 7, 400, "NPC: Gsoldman1" },
    { 36, 95, 7, 5, "NPC: Gsmiddleman1" },
    { 132, 224, 0, 143, "Hiker Erik" },
    { 204, 241, 0, 108, "Ace Trainer M Ryan" },
    { 60, 373, 0, 145, "Hiker Parry" },
    { 140, 446, 0, 121, "Ace Trainer F Kelly" },
    { 180, 620, 0, 17, "Black Belt Kenji" },
    { 140, 776, 0, 146, "Hiker Timothy" },
    { 204, 783, 0, 144, "Hiker Michael" },
    { 44, 251, 1, 0, "Elixir" },
    { 180, 366, 1, 0, "Max Potion" },
    { 108, 557, 1, 0, "Full Heal" },
    { 60, 647, 1, 0, "Nugget" },
    { 44, 785, 1, 0, "Revive" },
    { 76, 699, 2, 0, "PP Up" },
    { 4, 1048, 2, 0, "PP Max" },
    { 84, 56, 3, 0, "Dark Cave Route 45 Side" },
    { 68, 481, 7, 5, "NPC: Gsmiddleman1" },
    { 68, 912, 7, 401, "NPC: Gsman1" },
    { 100, 64, 8, 38, "Sign" },
    { 196, 64, 8, 402, "Sign" },
    { 60, 194, 0, 147, "Camper Ted" },
    { 60, 221, 0, 151, "Picnicker Erin" },
    { 164, 256, 0, 154, "Hiker Bailey" },
    { 28, 188, 1, 0, "X Speed" },
    { 260, 181, 2, 0, "PP Max" },
    { 164, 89, 3, 0, "Dark Cave Route 31 Side" },
    { 148, 447, 3, 0, "Route 29 Route 46 Gatehouse" },
    { 156, 447, 3, 0, "Route 29 Route 46 Gatehouse" },
    { 84, 350, 7, 403, "NPC: Gsman1" },
    { 180, 97, 8, 38, "Sign" },
    { 164, 378, 8, 404, "Sign" },
    { 340, 330, 1, 0, "Revive" },
    { 116, 369, 1, 0, "TM54" },
    { 116, 81, 2, 0, "Max Revive" },
    { 388, 136, 2, 0, "Elixir" },
    { 76, 387, 2, 0, "Hyper Potion" },
    { 484, 43, 3, 0, "Route 45" },
    { 52, 424, 3, 139, "Dark Cave Route 31 Side" },
    { 132, 105, 7, 405, "NPC: Sunglasses" },
    { 84, 117, 1, 0, "Potion" },
    { 412, 130, 1, 0, "Hyper Potion" },
    { 140, 199, 1, 0, "Black Flute" },
    { 452, 332, 1, 0, "Full Heal" },
    { 372, 392, 1, 0, "Dire Hit" },
    { 100, 100, 2, 0, "Poke Ball" },
    { 476, 204, 2, 0, "Max Ether" },
    { 212, 53, 3, 138, "Dark Cave Route 45 Side" },
    { 44, 200, 3, 0, "Route 31" },
    { 444, 420, 3, 0, "Route 46" },
    { 140, 112, 0, 113, "Ace Trainer F Jamie" },
    { 204, 262, 0, 28, "Ace Trainer M Jake" },
    { 244, 322, 0, 102, "Ace Trainer M Gaven" },
    { 172, 423, 0, 36, "Ace Trainer F Joyce" },
    { 220, 630, 0, 411, "Psychic M Vernon" },
    { 140, 832, 0, 413, "Fisherman Scott" },
    { 116, 195, 1, 0, "Max Elixir" },
    { 220, 219, 2, 0, "Tiny Mushroom" },
    { 108, 70, 3, 0, "Route 22 Pokemon League Reception Gate" },
    { 116, 70, 3, 0, "Route 22 Pokemon League Reception Gate" },
    { 220, 430, 3, 0, "Route 26 North House" },
    { 92, 568, 3, 0, "Route 26 Week Siblings House" },
    { 148, 741, 7, 5, "NPC: Gsmiddleman1" },
    { 124, 84, 8, 406, "Sign" },
    { 164, 402, 8, 407, "Sign" },
    { 428, 126, 0, 115, "Ace Trainer F Megan" },
    { 596, 132, 0, 103, "Ace Trainer M Blake" },
    { 812, 146, 0, 104, "Ace Trainer M Brian" },
    { 1204, 154, 0, 412, "Psychic M Eli" },
    { 1364, 174, 0, 114, "Ace Trainer F Reena" },
    { 684, 209, 0, 414, "Bird Keeper Gs Jose" },
    { 1116, 103, 1, 0, "Destiny Knot" },
    { 636, 197, 1, 0, "Rare Candy" },
    { 716, 202, 1, 0, "TM02" },
    { 1236, 99, 2, 0, "Revive" },
    { 1428, 124, 2, 0, "Big Mushroom" },
    { 1492, 209, 2, 0, "Nugget" },
    { 412, 111, 3, 0, "Tohjo Falls" },
    { 292, 125, 3, 0, "Tohjo Falls" },
    { 380, 154, 3, 0, "Route 27 House" },
    { 284, 175, 7, 408, "NPC: Gsbigman" },
    { 916, 140, 8, 410, "Sign" },
    { 284, 147, 8, 409, "Sign" },
    { 188, 86, 1, 0, "Moon Stone" },
    { 220, 84, 3, 143, "Tohjo Falls Hidden Room" },
    { 364, 175, 3, 0, "Route 27" },
    { 244, 189, 3, 0, "Route 27" },
    { 52, 80, 3, 142, "Tohjo Falls" },
    { 60, 32, 8, 411, "Sign" },
    { 268, 67, 1, 0, "TM35" },
    { 340, 47, 2, 0, "Rare Candy" },
    { 156, 64, 3, 0, "Route 28 House" },
    { 444, 84, 3, 0, "Route 22 Pokemon League Reception Gate" },
    { 444, 91, 3, 0, "Route 22 Pokemon League Reception Gate" },
    { 404, 84, 8, 412, "Sign" },
    { 68, 153, 1, 0, "Reaper Cloth" },
    { 220, 51, 2, 0, "Full Restore" },
    { 92, 30, 3, 146, "Mount Silver Cave" },
    { 164, 65, 3, 0, "Mount Silver Pokemon Center" },
    { 164, 107, 7, 5, "NPC: Gsmiddleman1" },
    { 84, 44, 8, 413, "Sign" },
    { 436, 82, 1, 0, "Full Restore" },
    { 364, 101, 2, 0, "Revive" },
    { 84, 254, 2, 0, "Ultra Ball" },
    { 364, 303, 2, 0, "Dire Hit" },
    { 260, 24, 3, 151, "Mount Silver Cave 2f" },
    { 124, 56, 3, 150, "Mount Silver Cave Moltres Chamber" },
    { 444, 138, 3, 148, "Mount Silver Cave Lower Mountainside" },
    { 428, 263, 3, 148, "Mount Silver Cave Lower Mountainside" },
    { 412, 306, 3, 148, "Mount Silver Cave Lower Mountainside" },
    { 276, 319, 3, 149, "Mount Silver Cave Expert Belt Chamber" },
    { 324, 430, 3, 145, "Mount Silver" },
    { 100, 264, 7, 5, "NPC: Gsmiddleman1" },
    { 84, 274, 1, 0, "Dawn Stone" },
    { 252, 288, 1, 0, "Pure Incense" },
    { 188, 107, 2, 0, "Max Ether" },
    { 164, 274, 2, 0, "Hyper Potion" },
    { 228, 284, 2, 0, "Rare Candy" },
    { 196, 110, 3, 151, "Mount Silver Cave 2f" },
    { 316, 158, 3, 151, "Mount Silver Cave 2f" },
    { 316, 241, 3, 151, "Mount Silver Cave 2f" },
    { 116, 272, 3, 152, "Mount Silver Cave 3f" },
    { 316, 324, 3, 151, "Mount Silver Cave 2f" },
    { 148, 379, 3, 151, "Mount Silver Cave 2f" },
    { 260, 379, 3, 151, "Mount Silver Cave 2f" },
    { 124, 330, 1, 0, "TM76" },
    { 220, 361, 1, 0, "Escape Rope" },
    { 156, 164, 3, 146, "Mount Silver Cave" },
    { 188, 291, 3, 146, "Mount Silver Cave" },
    { 220, 333, 3, 146, "Mount Silver Cave" },
    { 44, 46, 1, 0, "Expert Belt" },
    { 44, 74, 3, 146, "Mount Silver Cave" },
    { 20, 23, 2, 0, "Hyper Potion" },
    { 148, 23, 2, 0, "Ultra Ball" },
    { 84, 171, 3, 146, "Mount Silver Cave" },
    { 84, 105, 7, 414, "NPC: Follower Mon Stati" },
    { 204, 67, 1, 0, "Max Revive" },
    { 140, 103, 1, 0, "Max Elixir" },
    { 300, 128, 1, 0, "Protein" },
    { 140, 267, 1, 0, "Calcium" },
    { 308, 22, 2, 0, "Iron" },
    { 20, 139, 2, 0, "Max Potion" },
    { 164, 11, 3, 147, "Mount Silver Cave Upper Mountainside" },
    { 308, 59, 3, 147, "Mount Silver Cave Upper Mountainside" },
    { 308, 142, 3, 147, "Mount Silver Cave Upper Mountainside" },
    { 164, 195, 3, 146, "Mount Silver Cave" },
    { 308, 225, 3, 147, "Mount Silver Cave Upper Mountainside" },
    { 164, 267, 3, 147, "Mount Silver Cave Upper Mountainside" },
    { 276, 267, 3, 147, "Mount Silver Cave Upper Mountainside" },
    { 196, 14, 2, 0, "Max Revive" },
    { 108, 3, 3, 153, "Mount Silver Cave Summit" },
    { 276, 160, 3, 147, "Mount Silver Cave Upper Mountainside" },
    { 188, 292, 3, 152, "Mount Silver Cave 3f" },
    { 188, 111, 4, 40, "Pkmn Trainer Red" },
    { 188, 111, 7, 415, "NPC: Red" },
    { 116, 100, 2, 0, "Rare Candy" },
    { 132, 34, 3, 158, "Pokemon League Entrance" },
    { 132, 167, 3, 157, "Victory Road 3f" },
    { 148, 48, 8, 416, "Sign" },
    { 276, 120, 1, 0, "Max Revive" },
    { 284, 252, 1, 0, "Full Heal" },
    { 340, 301, 1, 0, "Potion" },
    { 148, 249, 2, 0, "Max Potion" },
    { 212, 254, 2, 0, "Full Heal" },
    { 156, 53, 3, 156, "Victory Road 2f" },
    { 156, 60, 3, 156, "Victory Road 2f" },
    { 372, 420, 3, 0, "Route 22 Pokemon League Reception Gate" },
    { 356, 186, 1, 0, "Full Restore" },
    { 108, 190, 1, 0, "TM26" },
    { 252, 265, 1, 0, "HP Up" },
    { 124, 204, 2, 0, "Max Revive" },
    { 228, 278, 2, 0, "PP Up" },
    { 460, 310, 2, 0, "Ultra Ball" },
    { 60, 129, 3, 157, "Victory Road 3f" },
    { 60, 136, 3, 157, "Victory Road 3f" },
    { 452, 157, 3, 157, "Victory Road 3f" },
    { 452, 164, 3, 157, "Victory Road 3f" },
    { 60, 246, 3, 155, "Victory Road" },
    { 412, 275, 3, 157, "Victory Road 3f" },
    { 412, 282, 3, 157, "Victory Road 3f" },
    { 220, 320, 3, 157, "Victory Road 3f" },
    { 220, 327, 3, 157, "Victory Road 3f" },
    { 204, 119, 1, 0, "Rare Candy" },
    { 372, 143, 1, 0, "Ultra Ball" },
    { 268, 265, 1, 0, "TM79" },
    { 348, 134, 2, 0, "Zinc" },
    { 476, 290, 2, 0, "Hyper Potion" },
    { 308, 99, 3, 154, "Indigo Plateau" },
    { 308, 105, 3, 154, "Indigo Plateau" },
    { 44, 155, 3, 156, "Victory Road 2f" },
    { 436, 175, 3, 156, "Victory Road 2f" },
    { 396, 293, 3, 156, "Victory Road 2f" },
    { 204, 335, 3, 156, "Victory Road 2f" },
    { 308, 161, 4, 41, "Rival Silver" },
    { 308, 161, 4, 42, "Rival Silver" },
    { 308, 161, 4, 43, "Rival Silver" },
    { 268, 216, 7, 16, "NPC: Gsrivel" },
    { 92, 71, 3, 159, "Pokemon League Will Room" },
    { 164, 213, 3, 0, "Pokemon League Entrance Wifi Room" },
    { 92, 220, 3, 154, "Indigo Plateau" },
    { 92, 132, 4, 44, "Rival Silver" },
    { 92, 132, 4, 45, "Rival Silver" },
    { 92, 132, 4, 46, "Rival Silver" },
    { 132, 179, 6, 15, "Shop: Special shop" },
    { 92, 78, 7, 420, "NPC: Counterm" },
    { 68, 132, 7, 419, "NPC: Follower Mon Stati" },
    { 76, 132, 7, 417, "NPC: Gsoldman1" },
    { 52, 179, 7, 296, "NPC: Pcwoman1" },
    { 132, 179, 7, 22, "NPC: Shopm1 2" },
    { 124, 206, 7, 418, "NPC: Gsfighter" },
    { 124, 118, 8, 421, "Sign" },
    { 52, 7, 3, 160, "Pokemon League Koga Room" },
    { 44, 8, 3, 160, "Pokemon League Koga Room" },
    { 60, 8, 3, 160, "Pokemon League Koga Room" },
    { 52, 176, 3, 158, "Pokemon League Entrance" },
    { 52, 92, 4, 47, "Elite Four Will" },
    { 52, 92, 4, 48, "Elite Four Will" },
    { 52, 92, 7, 422, "NPC: Gsbigfour1" },
    { 44, 22, 3, 161, "Pokemon League Bruno Room" },
    { 60, 22, 3, 161, "Pokemon League Bruno Room" },
    { 52, 30, 3, 161, "Pokemon League Bruno Room" },
    { 52, 199, 3, 158, "Pokemon League Entrance" },
    { 52, 122, 4, 49, "Elite Four Koga" },
    { 52, 122, 4, 50, "Elite Four Koga" },
    { 52, 122, 7, 423, "NPC: Gsbigfour2" },
    { 52, 7, 3, 162, "Pokemon League Karen Room" },
    { 44, 8, 3, 162, "Pokemon League Karen Room" },
    { 60, 8, 3, 162, "Pokemon League Karen Room" },
    { 52, 176, 3, 158, "Pokemon League Entrance" },
    { 52, 92, 4, 51, "Elite Four Bruno" },
    { 52, 92, 4, 52, "Elite Four Bruno" },
    { 52, 92, 7, 424, "NPC: Gsbigfour3" },
    { 52, 7, 3, 163, "Pokemon League Lance Room" },
    { 44, 8, 3, 163, "Pokemon League Lance Room" },
    { 60, 8, 3, 163, "Pokemon League Lance Room" },
    { 52, 175, 3, 158, "Pokemon League Entrance" },
    { 52, 92, 4, 53, "Elite Four Karen" },
    { 52, 92, 4, 54, "Elite Four Karen" },
    { 52, 92, 7, 425, "NPC: Gsbigfour4" },
    { 52, 14, 3, 0, "Pokemon League Hall Of Fame" },
    { 52, 231, 3, 162, "Pokemon League Karen Room" },
    { 52, 104, 4, 55, "Champion Lance" },
    { 52, 104, 4, 56, "Champion Lance" },
    { 108, 79, 3, 165, "Sinjoh Ruins Mystri Stage" },
    { 164, 220, 3, 0, "Sinjoh Ruins Cabin" },
    { 116, 122, 7, 426, "NPC: Mount 2" },
    { 100, 109, 8, 427, "Sign" },
    { 91, 246, 3, 164, "Sinjoh Ruins Exterior" },
    { 91, 89, 5, 0, "Gift: X Dialga Lv1" },
    { 91, 89, 5, 0, "Gift: X Palkia Lv1" },
    { 59, 137, 5, 0, "Gift: X Dialga Lv1" },
    { 59, 137, 5, 0, "Gift: X Palkia Lv1" },
    { 123, 138, 5, 0, "Gift: X Dialga Lv1" },
    { 123, 138, 5, 0, "Gift: X Palkia Lv1" },
    { 91, 170, 7, 428, "NPC: Champion" },
    { 80, 247, 3, 0, "Route 47" },
    { 80, 123, 7, 429, "NPC: Follower Mon Stati" },
    { 80, 247, 3, 0, "Route 47" },
    { 80, 123, 7, 430, "NPC: Follower Mon Stati" },
    { 80, 247, 3, 0, "Route 47" },
    { 80, 123, 7, 431, "NPC: Follower Mon Stati" },
    { 420, 126, 2, 0, "PP Up" },
    { 164, 251, 2, 0, "Protein" },
    { 332, 168, 3, 170, "Pokeathlon Dome Interior" },
    { 340, 168, 3, 170, "Pokeathlon Dome Interior" },
    { 348, 168, 3, 170, "Pokeathlon Dome Interior" },
    { 340, 390, 3, 0, "Route 35 National Park Pokeathalon Gatehouse" },
    { 164, 85, 7, 435, "NPC: Gsman3" },
    { 148, 99, 7, 437, "NPC: Follower Mon Stati" },
    { 180, 106, 7, 445, "NPC: Follower Mon Stati" },
    { 148, 112, 7, 436, "NPC: Follower Mon Stati" },
    { 236, 175, 7, 434, "NPC: Follower Mon Stati" },
    { 244, 175, 7, 433, "NPC: Gsgirl1" },
    { 284, 175, 7, 438, "NPC: Follower Mon Stati" },
    { 292, 175, 7, 432, "NPC: Gsboy2" },
    { 180, 182, 7, 446, "NPC: Shopm1 2" },
    { 332, 209, 7, 5, "NPC: Gsmiddleman1" },
    { 156, 223, 7, 5, "NPC: Gsmiddleman1" },
    { 212, 244, 7, 440, "NPC: Follower Mon Stati" },
    { 220, 244, 7, 439, "NPC: Middlewoman1 2" },
    { 92, 293, 7, 443, "NPC: Gsman3" },
    { 92, 300, 7, 444, "NPC: Follower Mon Stati" },
    { 172, 348, 7, 441, "NPC: Gswoman1" },
    { 188, 355, 7, 442, "NPC: Follower Mon Stati" },
    { 156, 169, 8, 447, "Sign" },
    { 164, 169, 8, 447, "Sign" },
    { 172, 169, 8, 447, "Sign" },
    { 148, 176, 8, 448, "Sign" },
    { 372, 188, 8, 449, "Sign" },
    { 236, 28, 3, 173, "Pokeathlon Dome Interior B1f Solidarity Room" },
    { 132, 29, 3, 172, "Pokeathlon Dome Interior 2f Entrance" },
    { 188, 160, 3, 169, "Pokeathlon Dome" },
    { 324, 49, 7, 456, "NPC: Gsbigman" },
    { 260, 53, 7, 455, "NPC: Gsman1" },
    { 204, 56, 7, 451, "NPC: Pcwoman1" },
    { 292, 56, 7, 450, "NPC: Pcwoman1" },
    { 124, 84, 7, 454, "NPC: Gswoman1" },
    { 44, 88, 7, 457, "NPC: Gsoldman1" },
    { 332, 88, 7, 458, "NPC: Gsman2" },
    { 268, 91, 7, 453, "NPC: Gsmiddleman1" },
    { 124, 153, 7, 452, "NPC: Gsboy1" },
    { 44, 49, 8, 459, "Sign" },
    { 212, 59, 8, 470, "Sign" },
    { 116, 112, 8, 461, "Sign" },
    { 148, 112, 8, 463, "Sign" },
    { 228, 112, 8, 466, "Sign" },
    { 260, 112, 8, 468, "Sign" },
    { 100, 133, 8, 460, "Sign" },
    { 132, 133, 8, 462, "Sign" },
    { 164, 133, 8, 464, "Sign" },
    { 212, 133, 8, 465, "Sign" },
    { 244, 133, 8, 467, "Sign" },
    { 276, 133, 8, 469, "Sign" },
    { 188, 127, 3, 172, "Pokeathlon Dome Interior 2f Entrance" },
    { 108, 106, 7, 484, "NPC: Follower Mon Stati" },
    { 156, 106, 7, 476, "NPC: Gswoman2" },
    { 116, 107, 7, 473, "NPC: Gsboy2" },
    { 132, 107, 7, 475, "NPC: Gsgirl1" },
    { 140, 107, 7, 485, "NPC: Follower Mon Stati" },
    { 180, 107, 7, 474, "NPC: Gsbabygirl1" },
    { 188, 107, 7, 478, "NPC: Gsbabygirl1" },
    { 260, 107, 7, 481, "NPC: Gsboy1" },
    { 236, 113, 7, 479, "NPC: Gsoldwoman1" },
    { 84, 114, 7, 482, "NPC: Gsmiddleman1" },
    { 92, 114, 7, 483, "NPC: Gsbabyboy1" },
    { 212, 114, 7, 471, "NPC: Instructor" },
    { 244, 114, 7, 480, "NPC: Gsoldman1" },
    { 156, 120, 7, 486, "NPC: Follower Mon Stati" },
    { 164, 121, 7, 477, "NPC: Middlewoman1 2" },
    { 116, 127, 7, 472, "NPC: Gsman1" },
    { 220, 127, 7, 487, "NPC: Gsman3" },
    { 20, 13, 3, 171, "Pokeathlon Dome Interior 2f" },
    { 28, 132, 3, 170, "Pokeathlon Dome Interior" },
    { 28, 11, 3, 174, "Pokeathlon Dome Interior B1f Trust Room" },
    { 116, 84, 3, 170, "Pokeathlon Dome Interior" },
    { 28, 29, 7, 490, "NPC: Pcwoman2" },
    { 84, 36, 7, 494, "NPC: Follower Mon Stati" },
    { 92, 36, 7, 493, "NPC: Gsgirl1" },
    { 44, 56, 7, 491, "NPC: Gsboy2" },
    { 44, 63, 7, 492, "NPC: Follower Mon Stati" },
    { 92, 63, 7, 489, "NPC: Pcwoman2" },
    { 20, 70, 7, 488, "NPC: Gsman1" },
    { 52, 10, 8, 498, "Sign" },
    { 76, 10, 8, 497, "Sign" },
    { 108, 12, 8, 496, "Sign" },
    { 100, 25, 8, 496, "Sign" },
    { 116, 25, 8, 496, "Sign" },
    { 52, 45, 8, 495, "Sign" },
    { 60, 45, 8, 495, "Sign" },
    { 68, 45, 8, 495, "Sign" },
    { 76, 45, 8, 495, "Sign" },
    { 84, 45, 8, 495, "Sign" },
    { 20, 73, 8, 499, "Sign" },
    { 28, 17, 3, 175, "Pokeathlon Dome Interior B1f Potential Room" },
    { 28, 97, 3, 173, "Pokeathlon Dome Interior B1f Solidarity Room" },
    { 28, 35, 7, 501, "NPC: Pcwoman2" },
    { 116, 42, 7, 503, "NPC: Gsman3" },
    { 124, 42, 7, 506, "NPC: Follower Mon Stati" },
    { 116, 76, 7, 502, "NPC: Gsfighter" },
    { 12, 97, 7, 500, "NPC: Pcwoman2" },
    { 84, 97, 7, 505, "NPC: Follower Mon Stati" },
    { 92, 97, 7, 504, "NPC: Gswoman3" },
    { 52, 28, 8, 509, "Sign" },
    { 60, 28, 8, 509, "Sign" },
    { 76, 28, 8, 507, "Sign" },
    { 84, 28, 8, 507, "Sign" },
    { 108, 28, 8, 508, "Sign" },
    { 116, 28, 8, 508, "Sign" },
    { 100, 35, 8, 508, "Sign" },
    { 44, 75, 8, 510, "Sign" },
    { 52, 75, 8, 510, "Sign" },
    { 60, 75, 8, 510, "Sign" },
    { 68, 75, 8, 510, "Sign" },
    { 76, 75, 8, 510, "Sign" },
    { 92, 75, 8, 511, "Sign" },
    { 60, 17, 3, 176, "Pokeathlon Dome Interior B1f Friendship Room" },
    { 28, 99, 3, 174, "Pokeathlon Dome Interior B1f Trust Room" },
    { 60, 24, 7, 512, "NPC: Pcwoman2" },
    { 92, 51, 7, 514, "NPC: Gsbigman" },
    { 100, 51, 7, 515, "NPC: Follower Mon Stati" },
    { 12, 100, 7, 513, "NPC: Pcwoman2" },
    { 28, 19, 8, 516, "Sign" },
    { 84, 19, 8, 517, "Sign" },
    { 92, 19, 8, 517, "Sign" },
    { 60, 65, 8, 518, "Sign" },
    { 52, 79, 8, 518, "Sign" },
    { 68, 79, 8, 518, "Sign" },
    { 60, 104, 3, 175, "Pokeathlon Dome Interior B1f Potential Room" },
    { 60, 77, 7, 519, "NPC: Thlonowner" },
    { 60, 36, 8, 521, "Sign" },
    { 60, 57, 8, 520, "Sign" },
    { 36, 70, 8, 521, "Sign" },
    { 84, 70, 8, 521, "Sign" },
    { 388, 162, 3, 0, "Battle Tower" },
    { 396, 162, 3, 0, "Battle Tower" },
    { 188, 258, 3, 180, "Battle Frontier Battle Hall" },
    { 588, 258, 3, 179, "Battle Frontier Battle Factory" },
    { 156, 278, 3, 180, "Battle Frontier Battle Hall" },
    { 620, 278, 3, 179, "Battle Frontier Battle Factory" },
    { 156, 285, 3, 180, "Battle Frontier Battle Hall" },
    { 620, 285, 3, 179, "Battle Frontier Battle Factory" },
    { 388, 403, 3, 178, "Battle Frontier Frontier Access Gatehouse" },
    { 396, 403, 3, 178, "Battle Frontier Frontier Access Gatehouse" },
    { 292, 452, 3, 181, "Battle Frontier Battle Castle" },
    { 484, 452, 3, 182, "Battle Frontier Battle Arcade" },
    { 516, 472, 3, 182, "Battle Frontier Battle Arcade" },
    { 268, 476, 3, 181, "Battle Frontier Battle Castle" },
    { 516, 479, 3, 182, "Battle Frontier Battle Arcade" },
    { 268, 483, 3, 181, "Battle Frontier Battle Castle" },
    { 404, 142, 7, 527, "NPC: Gsbabyboy1" },
    { 476, 147, 7, 533, "NPC: Gsbigman" },
    { 308, 182, 7, 530, "NPC: Gsfighter" },
    { 484, 223, 7, 532, "NPC: Gsmiddleman1" },
    { 212, 230, 7, 528, "NPC: Idol" },
    { 540, 293, 7, 529, "NPC: Badman" },
    { 564, 293, 7, 5, "NPC: Gsmiddleman1" },
    { 308, 299, 7, 534, "NPC: Gsgentleman" },
    { 484, 299, 7, 538, "NPC: Fishing 2" },
    { 252, 300, 7, 543, "NPC: Fishing 2" },
    { 444, 306, 7, 535, "NPC: Gsbabyboy1" },
    { 340, 327, 7, 542, "NPC: Gsman3" },
    { 364, 327, 7, 531, "NPC: Bfsw2" },
    { 420, 327, 7, 531, "NPC: Bfsw2" },
    { 476, 346, 7, 526, "NPC: Gsboy1" },
    { 364, 361, 7, 539, "NPC: Picnicgirl 2" },
    { 532, 369, 7, 537, "NPC: Cowgirl" },
    { 436, 382, 7, 536, "NPC: Gsman2" },
    { 356, 389, 7, 522, "NPC: Gswoman1" },
    { 332, 417, 7, 525, "NPC: Gsbabygirl1" },
    { 436, 431, 7, 541, "NPC: Gswoman1" },
    { 356, 445, 7, 540, "NPC: Gswoman1" },
    { 388, 466, 7, 524, "NPC: Gsoldman1" },
    { 396, 466, 7, 523, "NPC: Gsoldwoman1" },
    { 380, 142, 8, 547, "Sign" },
    { 204, 244, 8, 549, "Sign" },
    { 580, 244, 8, 548, "Sign" },
    { 412, 285, 8, 546, "Sign" },
    { 420, 285, 8, 546, "Sign" },
    { 404, 292, 8, 546, "Sign" },
    { 428, 292, 8, 546, "Sign" },
    { 404, 293, 8, 546, "Sign" },
    { 428, 293, 8, 546, "Sign" },
    { 428, 305, 8, 546, "Sign" },
    { 404, 306, 8, 546, "Sign" },
    { 404, 312, 8, 546, "Sign" },
    { 428, 312, 8, 546, "Sign" },
    { 412, 313, 8, 546, "Sign" },
    { 420, 313, 8, 546, "Sign" },
    { 372, 369, 8, 544, "Sign" },
    { 380, 369, 8, 544, "Sign" },
    { 404, 369, 8, 545, "Sign" },
    { 412, 369, 8, 545, "Sign" },
    { 372, 381, 8, 544, "Sign" },
    { 380, 381, 8, 544, "Sign" },
    { 404, 381, 8, 545, "Sign" },
    { 412, 381, 8, 545, "Sign" },
    { 284, 417, 8, 550, "Sign" },
    { 500, 417, 8, 551, "Sign" },
    { 52, 18, 3, 177, "Battle Frontier" },
    { 60, 18, 3, 177, "Battle Frontier" },
    { 68, 18, 3, 177, "Battle Frontier" },
    { 52, 155, 3, 183, "Battle Frontier Frontier Access" },
    { 60, 155, 3, 183, "Battle Frontier Frontier Access" },
    { 68, 155, 3, 183, "Battle Frontier Frontier Access" },
    { 92, 36, 7, 561, "NPC: Gswoman2" },
    { 28, 43, 7, 554, "NPC: Explore" },
    { 36, 57, 7, 552, "NPC: Gsman1" },
    { 92, 57, 7, 553, "NPC: Gsoldman1" },
    { 44, 106, 7, 555, "NPC: Bfsw2" },
    { 76, 106, 7, 558, "NPC: Bfsw2" },
    { 44, 120, 7, 556, "NPC: Bfsw2" },
    { 76, 120, 7, 559, "NPC: Bfsw2" },
    { 76, 133, 7, 560, "NPC: Bfsw2" },
    { 44, 134, 7, 557, "NPC: Bfsw2" },
    { 5, 32, 3, 177, "Battle Frontier" },
    { 5, 39, 3, 177, "Battle Frontier" },
    { 5, 46, 3, 177, "Battle Frontier" },
    { 125, 50, 7, 563, "NPC: Gsboy2" },
    { 165, 57, 7, 562, "NPC: Bfsm" },
    { 181, 57, 7, 562, "NPC: Bfsw1" },
    { 5, 67, 7, 567, "NPC: Gswoman1" },
    { 5, 74, 7, 566, "NPC: Seaman 2" },
    { 141, 77, 7, 568, "NPC: Gsgentleman" },
    { 197, 77, 7, 565, "NPC: Policeman" },
    { 173, 91, 7, 569, "NPC: Gorggeousw" },
    { 117, 98, 7, 564, "NPC: Gswoman2" },
    { 196, 50, 3, 177, "Battle Frontier" },
    { 196, 57, 3, 177, "Battle Frontier" },
    { 196, 64, 3, 177, "Battle Frontier" },
    { 196, 23, 7, 579, "NPC: Gsboy3" },
    { 156, 31, 7, 575, "NPC: Gsgirl1" },
    { 76, 40, 7, 577, "NPC: Gsoldman1" },
    { 116, 46, 7, 573, "NPC: Gsbabygirl1" },
    { 116, 53, 7, 574, "NPC: Follower Mon Stati" },
    { 12, 54, 7, 571, "NPC: Gswoman2" },
    { 28, 61, 7, 581, "NPC: Var 2" },
    { 44, 61, 7, 578, "NPC: Idol" },
    { 20, 67, 7, 572, "NPC: Middlewoman1 2" },
    { 180, 71, 7, 576, "NPC: Mount 2" },
    { 60, 74, 7, 582, "NPC: Bfsm" },
    { 140, 79, 7, 580, "NPC: Var 10" },
    { 44, 81, 7, 570, "NPC: Bfsm" },
    { 44, 88, 7, 570, "NPC: Bfsw1" },
    { 172, 50, 3, 177, "Battle Frontier" },
    { 172, 57, 3, 177, "Battle Frontier" },
    { 172, 64, 3, 177, "Battle Frontier" },
    { 164, 30, 7, 588, "NPC: Gsmiddleman1" },
    { 116, 38, 7, 589, "NPC: Lady" },
    { 100, 47, 7, 587, "NPC: Gsbigman" },
    { 76, 67, 7, 590, "NPC: Gswoman1" },
    { 44, 81, 7, 583, "NPC: Bfsm" },
    { 44, 88, 7, 583, "NPC: Bfsw1" },
    { 116, 93, 7, 584, "NPC: Badman" },
    { 68, 102, 7, 586, "NPC: Gsgentleman" },
    { 20, 116, 7, 585, "NPC: Gsfighter" },
    { 8, 30, 3, 177, "Battle Frontier" },
    { 8, 37, 3, 177, "Battle Frontier" },
    { 8, 43, 3, 177, "Battle Frontier" },
    { 96, 40, 7, 596, "NPC: Workman" },
    { 112, 53, 7, 591, "NPC: Bfsm" },
    { 120, 53, 7, 591, "NPC: Bfsw1" },
    { 152, 61, 7, 599, "NPC: Gswoman3" },
    { 104, 74, 7, 600, "NPC: Mount 2" },
    { 152, 80, 7, 592, "NPC: Mystery 2" },
    { 104, 81, 7, 601, "NPC: Mount 2" },
    { 56, 103, 7, 597, "NPC: Gsboy3" },
    { 16, 109, 7, 593, "NPC: Gswoman2" },
    { 16, 123, 7, 594, "NPC: Campboy 2" },
    { 32, 123, 7, 595, "NPC: Gswoman2" },
    { 168, 132, 7, 598, "NPC: Gsbabygirl1" },
    { 196, 169, 2, 0, "Rare Candy" },
    { 116, 58, 3, 178, "Battle Frontier Frontier Access Gatehouse" },
    { 124, 58, 3, 178, "Battle Frontier Frontier Access Gatehouse" },
    { 68, 120, 3, 184, "Frontier Access Pokemon Center" },
    { 156, 120, 3, 186, "Frontier Access Poke Mart" },
    { 36, 183, 3, 187, "Frontier Access Move Tutor House" },
    { 116, 259, 3, 0, "Route 40 Battle Frontier Gatehouse" },
    { 124, 259, 3, 0, "Route 40 Battle Frontier Gatehouse" },
    { 4, 14, 7, 602, "NPC: Gsmiddleman1" },
    { 108, 134, 7, 5, "NPC: Gsmiddleman1" },
    { 20, 162, 7, 603, "NPC: Gsman1" },
    { 180, 169, 7, 604, "NPC: Mount 2" },
    { 76, 176, 7, 605, "NPC: Gsgirl2" },
    { 100, 93, 8, 606, "Sign" },
    { 116, 145, 3, 185, "Frontier Access Pokemon Center B1f" },
    { 68, 160, 3, 183, "Battle Frontier Frontier Access" },
    { 68, 104, 7, 296, "NPC: Pcwoman1" },
    { 52, 117, 7, 608, "NPC: Gsbabygirl1" },
    { 92, 139, 7, 609, "NPC: Gsoldwoman1" },
    { 36, 146, 7, 607, "NPC: Gsfighter" },
    { 116, 85, 3, 184, "Frontier Access Pokemon Center" },
    { 36, 82, 3, 183, "Battle Frontier Frontier Access" },
    { 20, 34, 6, 14, "Shop: Special shop" },
    { 20, 48, 6, 0, "Shop: Poke Mart" },
    { 20, 34, 7, 22, "NPC: Shopm1 2" },
    { 20, 48, 7, 22, "NPC: Shopm1 2" },
    { 68, 48, 7, 610, "NPC: Gsdsboy" },
    { 60, 68, 7, 611, "NPC: Mount 2" },
    { 36, 70, 3, 183, "Battle Frontier Frontier Access" },
    { 44, 50, 7, 16, "NPC: Gsmiddleman1" },
    { 68, 50, 7, 16, "NPC: Gsmiddleman1" },
    { 68, 57, 7, 16, "NPC: Gsmiddleman1" },
    { 76, 91, 3, 0, "Pallet Town Reds House" },
    { 164, 91, 3, 0, "Pallet Town Blues House" },
    { 172, 161, 3, 189, "Pallet Town Oaks Lab" },
    { 132, 119, 7, 612, "NPC: Gswoman1" },
    { 60, 147, 7, 5, "NPC: Gsmiddleman1" },
    { 164, 209, 7, 613, "NPC: Gsbigman" },
    { 60, 91, 8, 615, "Sign" },
    { 148, 91, 8, 614, "Sign" },
    { 100, 133, 8, 617, "Sign" },
    { 172, 195, 8, 616, "Sign" },
    { 68, 91, 3, 188, "Pallet" },
    { 68, 42, 5, 0, "Gift: Jade Orb" },
    { 68, 42, 5, 0, "Gift: Hm08" },
    { 68, 42, 7, 618, "NPC: Ookido" },
    { 92, 56, 7, 620, "NPC: Assistantm" },
    { 52, 70, 7, 619, "NPC: Assistantm" },
    { 100, 84, 7, 621, "NPC: Assistantm" },
    { 60, 21, 8, 625, "Sign" },
    { 68, 21, 8, 626, "Sign" },
    { 76, 21, 8, 624, "Sign" },
    { 92, 21, 8, 623, "Sign" },
    { 44, 22, 8, 622, "Sign" },
    { 100, 22, 8, 623, "Sign" },
    { 108, 22, 8, 623, "Sign" },
    { 116, 22, 8, 623, "Sign" },
    { 12, 77, 8, 623, "Sign" },
    { 20, 77, 8, 623, "Sign" },
    { 28, 77, 8, 623, "Sign" },
    { 36, 77, 8, 623, "Sign" },
    { 92, 77, 8, 623, "Sign" },
    { 100, 77, 8, 623, "Sign" },
    { 108, 77, 8, 623, "Sign" },
    { 116, 77, 8, 623, "Sign" },
    { 124, 150, 0, 546, "School Kid M Sherman" },
    { 76, 187, 0, 327, "School Kid M Danny" },
    { 108, 279, 0, 545, "Ace Trainer M French" },
    { 140, 348, 0, 362, "Ace Trainer F Quinn" },
    { 100, 15, 3, 0, "Viridian Route 1 Gatehouse" },
    { 108, 15, 3, 0, "Viridian Route 1 Gatehouse" },
    { 100, 240, 7, 5, "NPC: Gsmiddleman1" },
    { 108, 369, 8, 627, "Sign" },
    { 492, 163, 2, 0, "Nugget" },
    { 428, 118, 3, 193, "Viridian Gym" },
    { 340, 153, 3, 0, "Viridian Northeast House" },
    { 356, 215, 3, 0, "Viridian Trainer House" },
    { 404, 215, 3, 192, "Viridian Poke Mart" },
    { 324, 278, 3, 0, "Viridian Pokemon Center" },
    { 356, 402, 3, 0, "Viridian Route 1 Gatehouse" },
    { 364, 402, 3, 0, "Viridian Route 1 Gatehouse" },
    { 292, 91, 7, 629, "NPC: Gsoldman1" },
    { 428, 125, 7, 628, "NPC: Gsoldman1" },
    { 444, 125, 7, 632, "NPC: Gsoldman1" },
    { 284, 229, 7, 631, "NPC: Gsboy1" },
    { 364, 264, 7, 5, "NPC: Gsmiddleman1" },
    { 132, 286, 7, 630, "NPC: Gsbigman" },
    { 300, 46, 8, 636, "Sign" },
    { 396, 118, 8, 633, "Sign" },
    { 372, 222, 8, 635, "Sign" },
    { 260, 236, 8, 634, "Sign" },
    { 36, 82, 3, 191, "Viridian" },
    { 20, 34, 6, 16, "Shop: Special shop" },
    { 20, 48, 6, 0, "Shop: Poke Mart" },
    { 20, 34, 7, 22, "NPC: Shopm1 2" },
    { 84, 34, 7, 638, "NPC: Gsgirl1" },
    { 20, 48, 7, 22, "NPC: Shopm1 2" },
    { 60, 68, 7, 637, "NPC: Gsman3" },
    { 44, 87, 0, 684, "Double Team Elan & Ida" },
    { 20, 170, 0, 682, "Ace Trainer M Bonita" },
    { 20, 267, 0, 683, "Ace Trainer F Salma" },
    { 44, 274, 0, 681, "Ace Trainer M Arabella" },
    { 44, 337, 3, 191, "Viridian" },
    { 44, 19, 4, 57, "Leader Blue" },
    { 44, 19, 7, 640, "NPC: Gsleader16" },
    { 60, 330, 7, 639, "NPC: Sunglasses" },
    { 28, 323, 8, 641, "Sign" },
    { 60, 323, 8, 641, "Sign" },
    { 68, 84, 3, 0, "Route 22 Pokemon League Reception Gate" },
    { 68, 91, 3, 0, "Route 22 Pokemon League Reception Gate" },
    { 196, 127, 7, 5, "NPC: Gsmiddleman1" },
    { 84, 71, 8, 642, "Sign" },
    { 60, 110, 0, 140, "Bug Catcher Doug" },
    { 116, 159, 0, 48, "Bug Catcher Rob" },
    { 172, 173, 1, 0, "Elixir" },
    { 84, 35, 3, 0, "Route 2 Viridian Forest South Gatehouse" },
    { 92, 35, 3, 0, "Route 2 Viridian Forest South Gatehouse" },
    { 212, 35, 3, 0, "Route 2 Southeast Gatehouse" },
    { 220, 35, 3, 0, "Route 2 Southeast Gatehouse" },
    { 44, 215, 8, 643, "Sign" },
    { 300, 132, 0, 698, "Bug Catcher Ellis" },
    { 116, 208, 0, 699, "Bug Catcher Abner" },
    { 380, 275, 0, 697, "Bug Catcher Stacey" },
    { 380, 388, 0, 696, "Bug Catcher Dion" },
    { 388, 514, 0, 695, "Bug Catcher Dane" },
    { 188, 132, 1, 0, "Dire Hit" },
    { 340, 232, 1, 0, "Blue Flute" },
    { 164, 344, 1, 0, "Leaf Stone" },
    { 404, 434, 1, 0, "TM77" },
    { 396, 134, 2, 0, "Tiny Mushroom" },
    { 212, 289, 2, 0, "Full Restore" },
    { 100, 325, 2, 0, "Big Mushroom" },
    { 92, 492, 2, 0, "Max Ether" },
    { 100, 118, 3, 0, "Route 2 Viridian Forest North Gatehouse" },
    { 108, 118, 3, 0, "Route 2 Viridian Forest North Gatehouse" },
    { 100, 125, 3, 0, "Route 2 Viridian Forest North Gatehouse" },
    { 108, 125, 3, 0, "Route 2 Viridian Forest North Gatehouse" },
    { 260, 548, 3, 0, "Route 2 Viridian Forest South Gatehouse" },
    { 268, 548, 3, 0, "Route 2 Viridian Forest South Gatehouse" },
    { 204, 492, 7, 644, "NPC: Gsleader2" },
    { 44, 196, 1, 0, "Wise Glasses" },
    { 92, 267, 2, 0, "PP Up" },
    { 356, 314, 2, 0, "Guard Spec." },
    { 116, 385, 2, 0, "Max Revive" },
    { 196, 107, 3, 0, "Pewter Museum Of Science" },
    { 356, 173, 3, 0, "Pewter Northeast House" },
    { 188, 204, 3, 199, "Pewter Gym" },
    { 292, 242, 3, 198, "Pewter Poke Mart" },
    { 196, 305, 3, 0, "Pewter Pokemon Center" },
    { 108, 339, 3, 0, "Pewter Southwest House" },
    { 164, 132, 7, 648, "NPC: Daigo" },
    { 124, 146, 7, 649, "NPC: Follower Mon Stati" },
    { 124, 146, 7, 649, "NPC: Follower Mon Stati" },
    { 188, 159, 7, 5, "NPC: Gsmiddleman1" },
    { 260, 187, 7, 646, "NPC: Gswoman3" },
    { 364, 218, 7, 645, "NPC: Gsoldman1" },
    { 212, 339, 7, 647, "NPC: Gsbabyboy1" },
    { 220, 132, 8, 653, "Sign" },
    { 172, 229, 8, 651, "Sign" },
    { 324, 294, 8, 652, "Sign" },
    { 172, 346, 8, 650, "Sign" },
    { 36, 82, 3, 197, "Pewter" },
    { 20, 34, 6, 17, "Shop: Special shop" },
    { 20, 48, 6, 0, "Shop: Poke Mart" },
    { 20, 34, 7, 22, "NPC: Shopm1 2" },
    { 20, 48, 7, 22, "NPC: Shopm1 2" },
    { 52, 68, 7, 654, "NPC: Gsboy1" },
    { 84, 68, 7, 655, "NPC: Gsman1" },
    { 68, 104, 0, 685, "Hiker Edwin" },
    { 52, 146, 0, 308, "Camper Jerry" },
    { 60, 194, 3, 197, "Pewter" },
    { 60, 26, 4, 58, "Leader Brock" },
    { 60, 26, 7, 657, "NPC: Gsleader14" },
    { 92, 180, 7, 656, "NPC: Sunglasses" },
    { 36, 180, 8, 658, "Sign" },
    { 84, 180, 8, 658, "Sign" },
    { 212, 41, 0, 379, "Youngster Jimmy" },
    { 180, 48, 0, 378, "Youngster Warren" },
    { 124, 71, 0, 552, "Youngster Regis" },
    { 132, 104, 0, 549, "Double Team Zac & Jen" },
    { 276, 131, 0, 15, "Firebreather Otis" },
    { 372, 141, 0, 547, "Hiker Bruce" },
    { 620, 144, 0, 318, "Firebreather Burt" },
    { 444, 176, 0, 548, "Black Belt Manford" },
    { 564, 211, 0, 550, "Black Belt Ander" },
    { 612, 217, 0, 551, "Hiker Dwight" },
    { 356, 186, 1, 0, "Big Root" },
    { 580, 79, 2, 0, "Hyper Potion" },
    { 100, 174, 2, 0, "Star Piece" },
    { 676, 60, 3, 0, "Mount Moon" },
    { 636, 89, 3, 0, "Route 3 Pokemon Center" },
    { 44, 166, 8, 660, "Sign" },
    { 116, 166, 8, 662, "Sign" },
    { 644, 196, 8, 659, "Sign" },
    { 52, 208, 8, 661, "Sign" },
    { 100, 215, 8, 663, "Sign" },
    { 196, 64, 2, 0, "Revive" },
    { 36, 39, 3, 0, "Route 3" },
    { 140, 39, 3, 202, "Mount Moon Square Entrance" },
    { 140, 46, 3, 202, "Mount Moon Square Entrance" },
    { 180, 122, 3, 202, "Mount Moon Square Entrance" },
    { 180, 129, 3, 202, "Mount Moon Square Entrance" },
    { 180, 171, 3, 0, "Route 4" },
    { 44, 53, 3, 203, "Mount Moon Square" },
    { 44, 54, 3, 201, "Mount Moon" },
    { 76, 64, 3, 0, "Mount Moon Square Clefairy Event" },
    { 44, 184, 3, 203, "Mount Moon Square" },
    { 44, 185, 3, 201, "Mount Moon" },
    { 76, 196, 3, 0, "Mount Moon Square Clefairy Event" },
    { 292, 47, 2, 0, "Max Revive" },
    { 228, 93, 3, 202, "Mount Moon Square Entrance" },
    { 148, 108, 3, 204, "Mount Moon Square Shop" },
    { 260, 176, 3, 202, "Mount Moon Square Entrance" },
    { 156, 61, 7, 664, "NPC: Stop" },
    { 180, 107, 8, 665, "Sign" },
    { 44, 60, 3, 203, "Mount Moon Square" },
    { 44, 32, 6, 18, "Shop: Special shop" },
    { 44, 32, 7, 667, "NPC: Gsoldman1" },
    { 76, 40, 7, 666, "NPC: Gsgirl1" },
    { 532, 134, 0, 153, "Picnicker Sharon" },
    { 244, 151, 0, 152, "Picnicker Hope" },
    { 420, 162, 0, 299, "Bird Keeper Gs Hank" },
    { 564, 100, 1, 0, "HP Up" },
    { 284, 110, 2, 0, "Ultra Ball" },
    { 540, 205, 2, 0, "Big Mushroom" },
    { 92, 125, 3, 0, "Mount Moon" },
    { 108, 140, 8, 659, "Sign" },
    { 148, 123, 2, 0, "Nugget" },
    { 84, 104, 3, 0, "Cerulean Cave" },
    { 204, 159, 3, 0, "Cerulean North House" },
    { 316, 208, 3, 0, "Cerulean East House" },
    { 196, 263, 3, 0, "Cerulean West House" },
    { 236, 263, 3, 0, "Cerulean Pokemon Center" },
    { 308, 284, 3, 208, "Cerulean Gym" },
    { 148, 353, 3, 0, "Cerulean Bike Maniac House" },
    { 228, 353, 3, 207, "Cerulean Poke Mart" },
    { 364, 104, 7, 5, "NPC: Gsmiddleman1" },
    { 84, 112, 7, 674, "NPC: Gsman1" },
    { 164, 118, 7, 673, "NPC: Gsboy1" },
    { 372, 159, 7, 672, "NPC: Gsman2" },
    { 220, 180, 7, 668, "NPC: Gsman1" },
    { 132, 235, 7, 670, "NPC: Follower Mon Stati" },
    { 140, 235, 7, 669, "NPC: Gswoman1" },
    { 276, 298, 7, 671, "NPC: Gsbigman" },
    { 356, 90, 8, 675, "Sign" },
    { 300, 208, 8, 678, "Sign" },
    { 332, 291, 8, 676, "Sign" },
    { 236, 305, 8, 677, "Sign" },
    { 124, 353, 8, 679, "Sign" },
    { 36, 82, 3, 206, "Cerulean" },
    { 20, 34, 6, 19, "Shop: Special shop" },
    { 20, 48, 6, 0, "Shop: Poke Mart" },
    { 20, 34, 7, 22, "NPC: Shopm1 2" },
    { 84, 34, 7, 681, "NPC: Gswoman3" },
    { 20, 48, 7, 22, "NPC: Shopm1 2" },
    { 84, 68, 7, 680, "NPC: Gsman3" },
    { 156, 88, 0, 677, "Sailor Eddie" },
    { 116, 106, 0, 298, "Swimmer F Briana" },
    { 52, 127, 0, 678, "Swimmer F Joy" },
    { 60, 147, 0, 297, "Swimmer F Diana" },
    { 148, 158, 0, 676, "Sailor Parker" },
    { 84, 206, 3, 206, "Cerulean" },
    { 84, 3, 4, 59, "Leader Misty" },
    { 84, 3, 7, 683, "NPC: Gsleader11" },
    { 28, 99, 7, 684, "NPC: Stop" },
    { 36, 99, 7, 684, "NPC: Stop" },
    { 108, 178, 7, 682, "NPC: Sunglasses" },
    { 68, 178, 8, 685, "Sign" },
    { 100, 178, 8, 686, "Sign" },
    { 132, 125, 4, 60, "Team Rocket Grunt" },
    { 108, 118, 7, 687, "NPC: Gsman1" },
    { 108, 125, 7, 688, "NPC: Gswoman2" },
    { 132, 125, 7, 689, "NPC: Rocketm" },
    { 444, 53, 0, 148, "Camper Lloyd" },
    { 580, 93, 0, 366, "Super Nerd Pat" },
    { 420, 104, 0, 330, "School Kid M Joe" },
    { 484, 109, 0, 354, "Lass Laura" },
    { 188, 114, 0, 329, "School Kid M Dudley" },
    { 276, 135, 0, 419, "Lass Ellen" },
    { 516, 135, 0, 355, "Lass Shannon" },
    { 548, 45, 1, 0, "Protein" },
    { 124, 80, 2, 0, "Revive" },
    { 764, 59, 3, 0, "Route 25 Sea Cottage" },
    { 644, 107, 4, 61, "Ace Trainer M Kevin" },
    { 876, 44, 7, 691, "NPC: Follower Mon Stati" },
    { 884, 65, 7, 692, "NPC: Minaki" },
    { 780, 86, 7, 692, "NPC: Minaki" },
    { 884, 106, 7, 693, "NPC: Gsleader11" },
    { 644, 107, 7, 690, "NPC: Gsman3" },
    { 748, 59, 8, 694, "Sign" },
    { 196, 32, 1, 0, "Sea Incense" },
    { 348, 115, 1, 0, "Max Elixir" },
    { 76, 123, 1, 0, "Nugget" },
    { 172, 296, 1, 0, "Full Restore" },
    { 196, 249, 2, 0, "Revive" },
    { 36, 277, 2, 0, "Hyper Potion" },
    { 484, 292, 2, 0, "Rare Candy" },
    { 444, 68, 3, 212, "Cerulean Cave 2f" },
    { 76, 72, 3, 212, "Cerulean Cave 2f" },
    { 444, 75, 3, 212, "Cerulean Cave 2f" },
    { 76, 79, 3, 212, "Cerulean Cave 2f" },
    { 116, 109, 3, 212, "Cerulean Cave 2f" },
    { 116, 116, 3, 212, "Cerulean Cave 2f" },
    { 52, 142, 3, 213, "Cerulean Cave B1f" },
    { 444, 158, 3, 213, "Cerulean Cave B1f" },
    { 364, 165, 3, 212, "Cerulean Cave 2f" },
    { 364, 172, 3, 212, "Cerulean Cave 2f" },
    { 60, 179, 3, 212, "Cerulean Cave 2f" },
    { 60, 186, 3, 212, "Cerulean Cave 2f" },
    { 276, 198, 3, 212, "Cerulean Cave 2f" },
    { 276, 205, 3, 212, "Cerulean Cave 2f" },
    { 396, 286, 3, 0, "Cerulean" },
    { 445, 92, 1, 0, "TM24" },
    { 61, 148, 1, 0, "PP Up" },
    { 93, 196, 1, 0, "Ultra Ball" },
    { 309, 203, 1, 0, "Odd Incense" },
    { 45, 99, 2, 0, "Protein" },
    { 349, 134, 2, 0, "Ultra Ball" },
    { 445, 141, 2, 0, "Full Heal" },
    { 421, 182, 2, 0, "Zinc" },
    { 357, 244, 2, 0, "Big Pearl" },
    { 437, 249, 2, 0, "PP Up" },
    { 445, 72, 3, 211, "Cerulean Cave" },
    { 77, 76, 3, 211, "Cerulean Cave" },
    { 117, 114, 3, 211, "Cerulean Cave" },
    { 365, 169, 3, 211, "Cerulean Cave" },
    { 61, 183, 3, 211, "Cerulean Cave" },
    { 277, 211, 3, 211, "Cerulean Cave" },
    { 252, 43, 1, 0, "Max Revive" },
    { 468, 57, 1, 0, "Electirizer" },
    { 228, 186, 1, 0, "Dusk Stone" },
    { 44, 219, 1, 0, "Ultra Ball" },
    { 460, 275, 1, 0, "Black Sludge" },
    { 316, 79, 2, 0, "Nugget" },
    { 116, 85, 2, 0, "Max Revive" },
    { 212, 137, 2, 0, "Ultra Ball" },
    { 60, 108, 3, 211, "Cerulean Cave" },
    { 60, 115, 3, 211, "Cerulean Cave" },
    { 452, 129, 3, 211, "Cerulean Cave" },
    { 452, 136, 3, 211, "Cerulean Cave" },
    { 452, 164, 7, 695, "NPC: Follower Mon Stati" },
    { 140, 94, 3, 0, "Route 5 House" },
    { 212, 199, 3, 0, "Route 5 Underground Path Gate" },
    { 164, 227, 3, 0, "Route 5 Saffron Gatehouse" },
    { 172, 227, 3, 0, "Route 5 Saffron Gatehouse" },
    { 212, 206, 7, 696, "NPC: Gsmiddleman1" },
    { 228, 206, 8, 697, "Sign" },
    { 164, 57, 3, 0, "Route 5 Saffron Gatehouse" },
    { 172, 57, 3, 0, "Route 5 Saffron Gatehouse" },
    { 332, 106, 3, 218, "Saffron Fighting Dojo" },
    { 388, 106, 3, 217, "Saffron Gym" },
    { 84, 134, 3, 0, "Saffron Magnet Train Station" },
    { 140, 203, 3, 0, "Saffron Copycat House" },
    { 308, 203, 3, 216, "Saffron Poke Mart" },
    { 228, 279, 3, 0, "Saffron Silph Co Hq" },
    { 236, 279, 3, 0, "Saffron Silph Co Hq" },
    { 4, 355, 3, 0, "Route 7 Saffron Gatehouse" },
    { 460, 355, 3, 0, "Route 8 Saffron Gatehouse" },
    { 4, 362, 3, 0, "Route 7 Saffron Gatehouse" },
    { 460, 362, 3, 0, "Route 8 Saffron Gatehouse" },
    { 116, 369, 3, 0, "Saffron Pokemon Center" },
    { 348, 369, 3, 0, "Saffron Mr Psychic House" },
    { 164, 445, 3, 0, "Route 6 Saffron Gatehouse" },
    { 172, 445, 3, 0, "Route 6 Saffron Gatehouse" },
    { 364, 154, 7, 698, "NPC: Gsboy1" },
    { 156, 161, 7, 699, "NPC: Gsgirl2" },
    { 60, 182, 7, 5, "NPC: Gsmiddleman1" },
    { 108, 217, 7, 700, "NPC: Gswoman2" },
    { 356, 217, 7, 701, "NPC: Gsbigman" },
    { 172, 244, 7, 703, "NPC: Gsboy2" },
    { 252, 313, 7, 704, "NPC: Gswoman1" },
    { 220, 328, 7, 5, "NPC: Gsmiddleman1" },
    { 420, 328, 7, 702, "NPC: Gsman1" },
    { 268, 373, 7, 705, "NPC: Gsmiddleman1" },
    { 348, 134, 8, 710, "Sign" },
    { 404, 134, 8, 711, "Sign" },
    { 100, 147, 8, 708, "Sign" },
    { 188, 147, 8, 709, "Sign" },
    { 212, 314, 8, 707, "Sign" },
    { 332, 369, 8, 706, "Sign" },
    { 36, 82, 3, 215, "Saffron" },
    { 20, 34, 6, 20, "Shop: Special shop" },
    { 20, 48, 6, 0, "Shop: Poke Mart" },
    { 20, 34, 7, 22, "NPC: Shopm1 2" },
    { 84, 34, 7, 712, "NPC: Gsman3" },
    { 20, 48, 7, 22, "NPC: Shopm1 2" },
    { 60, 68, 7, 713, "NPC: Gswoman3" },
    { 44, 42, 0, 369, "Medium Darcy" },
    { 204, 42, 0, 415, "Psychic M Jared" },
    { 44, 166, 0, 230, "Psychic M Franklin" },
    { 204, 166, 0, 368, "Medium Rebecca" },
    { 20, 28, 3, 217, "Saffron Gym" },
    { 68, 28, 3, 217, "Saffron Gym" },
    { 108, 28, 3, 217, "Saffron Gym" },
    { 140, 28, 3, 217, "Saffron Gym" },
    { 180, 28, 3, 217, "Saffron Gym" },
    { 228, 28, 3, 217, "Saffron Gym" },
    { 20, 48, 3, 217, "Saffron Gym" },
    { 68, 48, 3, 217, "Saffron Gym" },
    { 108, 48, 3, 217, "Saffron Gym" },
    { 140, 48, 3, 217, "Saffron Gym" },
    { 180, 48, 3, 217, "Saffron Gym" },
    { 228, 48, 3, 217, "Saffron Gym" },
    { 20, 90, 3, 217, "Saffron Gym" },
    { 68, 90, 3, 217, "Saffron Gym" },
    { 180, 90, 3, 217, "Saffron Gym" },
    { 228, 90, 3, 217, "Saffron Gym" },
    { 20, 111, 3, 217, "Saffron Gym" },
    { 68, 111, 3, 217, "Saffron Gym" },
    { 180, 111, 3, 217, "Saffron Gym" },
    { 228, 111, 3, 217, "Saffron Gym" },
    { 148, 118, 3, 217, "Saffron Gym" },
    { 20, 152, 3, 217, "Saffron Gym" },
    { 68, 152, 3, 217, "Saffron Gym" },
    { 148, 152, 3, 217, "Saffron Gym" },
    { 180, 152, 3, 217, "Saffron Gym" },
    { 228, 152, 3, 217, "Saffron Gym" },
    { 20, 173, 3, 217, "Saffron Gym" },
    { 68, 173, 3, 217, "Saffron Gym" },
    { 180, 173, 3, 217, "Saffron Gym" },
    { 228, 173, 3, 217, "Saffron Gym" },
    { 124, 175, 3, 215, "Saffron" },
    { 124, 90, 4, 62, "Leader Sabrina" },
    { 124, 90, 7, 715, "NPC: Gsleader10" },
    { 132, 159, 7, 714, "NPC: Sunglasses" },
    { 108, 159, 8, 716, "Sign" },
    { 140, 159, 8, 716, "Sign" },
    { 60, 144, 3, 215, "Saffron" },
    { 28, 75, 4, 78, "Leader Pryce" },
    { 100, 75, 4, 69, "Leader Blue" },
    { 44, 82, 4, 76, "Leader Morty" },
    { 84, 82, 4, 73, "Leader Sabrina" },
    { 92, 89, 4, 64, "Leader Janine" },
    { 28, 95, 4, 63, "Leader Whitney" },
    { 20, 102, 4, 77, "Leader Jasmine" },
    { 52, 102, 4, 70, "Leader Chuck" },
    { 68, 102, 4, 67, "Leader Misty" },
    { 76, 102, 4, 71, "Leader Brock" },
    { 36, 109, 4, 72, "Leader Bugsy" },
    { 92, 109, 4, 66, "Leader Erika" },
    { 100, 116, 4, 68, "Leader Blaine" },
    { 44, 123, 4, 65, "Leader Clair" },
    { 84, 123, 4, 75, "Leader Lt Surge Lt. Surge" },
    { 20, 130, 4, 74, "Leader Falkner" },
    { 28, 75, 7, 732, "NPC: Gsleader7" },
    { 60, 75, 7, 717, "NPC: Gsfighter" },
    { 100, 75, 7, 723, "NPC: Gsleader16" },
    { 44, 82, 7, 730, "NPC: Gsleader4" },
    { 84, 82, 7, 727, "NPC: Gsleader10" },
    { 92, 89, 7, 719, "NPC: Gsleader13" },
    { 28, 95, 7, 718, "NPC: Gsleader3" },
    { 20, 102, 7, 731, "NPC: Gsleader6" },
    { 52, 102, 7, 724, "NPC: Gsleader5" },
    { 68, 102, 7, 722, "NPC: Gsleader11" },
    { 76, 102, 7, 725, "NPC: Gsleader14" },
    { 36, 109, 7, 726, "NPC: Gsleader2" },
    { 92, 109, 7, 721, "NPC: Gsleader12" },
    { 100, 116, 7, 733, "NPC: Gsleader15" },
    { 44, 123, 7, 720, "NPC: Gsleader8" },
    { 84, 123, 7, 729, "NPC: Gsleader9" },
    { 20, 130, 7, 728, "NPC: Gsleader1" },
    { 52, 49, 8, 734, "Sign" },
    { 68, 49, 8, 735, "Sign" },
    { 44, 19, 3, 0, "Saffron Copycat House" },
    { 44, 46, 5, 0, "Gift: Pass" },
    { 76, 39, 7, 737, "NPC: Jupetta" },
    { 44, 46, 7, 736, "NPC: Gsgirl1" },
    { 44, 46, 7, 736, "NPC: Var 1" },
    { 76, 24, 8, 738, "Sign" },
    { 84, 24, 8, 739, "Sign" },
    { 36, 46, 8, 740, "Sign" },
    { 92, 133, 0, 599, "Camper Virgil" },
    { 188, 147, 0, 598, "Twins Day & Dani" },
    { 124, 224, 0, 600, "Picnicker Selina" },
    { 92, 203, 1, 0, "TM62" },
    { 164, 58, 3, 0, "Route 6 Saffron Gatehouse" },
    { 172, 58, 3, 0, "Route 6 Saffron Gatehouse" },
    { 236, 85, 3, 0, "Route 6 Underground Path Gate" },
    { 236, 92, 7, 696, "NPC: Gsmiddleman1" },
    { 252, 92, 8, 741, "Sign" },
    { 452, 289, 1, 0, "Sticky Barb" },
    { 332, 296, 1, 0, "Luck Incense" },
    { 356, 139, 2, 0, "Full Heal" },
    { 308, 263, 2, 0, "Heart Scale" },
    { 284, 344, 2, 0, "Big Pearl" },
    { 260, 351, 2, 0, "Pearl" },
    { 100, 61, 3, 0, "Vermilion Fishing Dude House" },
    { 140, 61, 3, 0, "Vermilion Pokemon Center" },
    { 108, 165, 3, 224, "Vermilion Pokemon Fan Club" },
    { 172, 165, 3, 0, "Vermilion Central House" },
    { 244, 165, 3, 222, "Vermilion Poke Mart" },
    { 244, 227, 3, 0, "Vermilion South House" },
    { 124, 234, 3, 223, "Vermilion Gym" },
    { 236, 375, 3, 0, "Ss Aqua Vermilion Port Interior" },
    { 292, 70, 7, 742, "NPC: Gsoldman1" },
    { 308, 84, 7, 746, "NPC: Follower Mon Stati" },
    { 348, 133, 7, 5, "NPC: Gsmiddleman1" },
    { 220, 143, 7, 744, "NPC: Gswoman1" },
    { 372, 165, 7, 743, "NPC: Gsmiddleman1" },
    { 172, 206, 7, 745, "NPC: Gsman1" },
    { 196, 95, 8, 750, "Sign" },
    { 132, 165, 8, 748, "Sign" },
    { 356, 171, 8, 749, "Sign" },
    { 148, 240, 8, 747, "Sign" },
    { 36, 82, 3, 221, "Vermilion" },
    { 20, 34, 6, 13, "Shop: Special shop" },
    { 20, 48, 6, 0, "Shop: Poke Mart" },
    { 20, 34, 7, 22, "NPC: Shopm1 2" },
    { 76, 34, 7, 752, "NPC: Gsman1" },
    { 20, 48, 7, 22, "NPC: Shopm1 2" },
    { 52, 68, 7, 751, "NPC: Gswoman1" },
    { 44, 91, 0, 232, "Guitarist Vincent" },
    { 84, 98, 0, 337, "Gentleman Gregory" },
    { 28, 112, 0, 396, "Juggler Horton" },
    { 52, 153, 3, 221, "Vermilion" },
    { 52, 28, 4, 79, "Leader Lt Surge Lt. Surge" },
    { 52, 28, 7, 753, "NPC: Gsleader9" },
    { 76, 140, 7, 754, "NPC: Sunglasses" },
    { 20, 90, 8, 755, "Sign" },
    { 36, 90, 8, 755, "Sign" },
    { 52, 90, 8, 755, "Sign" },
    { 68, 90, 8, 755, "Sign" },
    { 84, 90, 8, 755, "Sign" },
    { 20, 104, 8, 755, "Sign" },
    { 36, 104, 8, 755, "Sign" },
    { 52, 104, 8, 755, "Sign" },
    { 68, 104, 8, 755, "Sign" },
    { 84, 104, 8, 755, "Sign" },
    { 20, 118, 8, 755, "Sign" },
    { 36, 118, 8, 755, "Sign" },
    { 52, 118, 8, 755, "Sign" },
    { 68, 118, 8, 755, "Sign" },
    { 84, 118, 8, 755, "Sign" },
    { 36, 140, 8, 756, "Sign" },
    { 68, 140, 8, 756, "Sign" },
    { 60, 130, 3, 221, "Vermilion" },
    { 44, 103, 5, 0, "Gift: Lost Item" },
    { 36, 75, 7, 761, "NPC: Follower Mon Stati" },
    { 100, 75, 7, 758, "NPC: Gswoman2" },
    { 28, 82, 7, 759, "NPC: Gswoman1" },
    { 116, 82, 7, 757, "NPC: Gsgentleman" },
    { 44, 103, 7, 760, "NPC: Gsbigman" },
    { 36, 51, 8, 762, "Sign" },
    { 84, 51, 8, 763, "Sign" },
    { 52, 92, 8, 764, "Sign" },
    { 228, 67, 0, 381, "Youngster Jason" },
    { 156, 101, 0, 317, "Psychic M Fidel" },
    { 292, 108, 0, 316, "Psychic M Herman" },
    { 228, 115, 0, 380, "Youngster Owen" },
    { 396, 41, 1, 0, "TM86" },
    { 220, 46, 2, 0, "Revive" },
    { 84, 115, 3, 0, "Diglett Cave" },
    { 460, 137, 3, 0, "Route 19 Route 12 Gatehouse" },
    { 460, 143, 3, 0, "Route 19 Route 12 Gatehouse" },
    { 84, 123, 7, 765, "NPC: Gsbabyboy1" },
    { 92, 123, 7, 765, "NPC: Gsbabyboy1" },
    { 84, 130, 7, 765, "NPC: Kabigon" },
    { 92, 130, 7, 765, "NPC: Gsbabyboy1" },
    { 68, 123, 8, 766, "Sign" },
    { 428, 129, 8, 767, "Sign" },
    { 84, 420, 1, 0, "PP Max" },
    { 188, 534, 1, 0, "Rock Incense" },
    { 28, 319, 2, 0, "Calcium" },
    { 228, 439, 2, 0, "Max Revive" },
    { 36, 53, 3, 0, "Route 11" },
    { 36, 54, 3, 226, "Diglett Cave" },
    { 348, 76, 3, 226, "Diglett Cave" },
    { 300, 81, 3, 0, "Route 2 East" },
    { 84, 283, 3, 226, "Diglett Cave" },
    { 84, 290, 3, 226, "Diglett Cave" },
    { 276, 615, 3, 226, "Diglett Cave" },
    { 276, 622, 3, 226, "Diglett Cave" },
    { 28, 32, 7, 768, "NPC: Gsmiddleman1" },
    { 292, 46, 7, 769, "NPC: Gsleader14" },
    { 468, 93, 0, 234, "Hiker Eoin" },
    { 92, 117, 0, 150, "Camper Sid" },
    { 548, 141, 0, 332, "Picnicker Heidi" },
    { 348, 187, 0, 149, "Camper Dean" },
    { 532, 207, 0, 357, "Hiker Clarke" },
    { 140, 221, 0, 333, "Picnicker Edna" },
    { 572, 86, 1, 0, "TM91" },
    { 260, 138, 1, 0, "Light Clay" },
    { 100, 214, 1, 0, "Max Potion" },
    { 556, 214, 1, 0, "Full Restore" },
    { 628, 113, 2, 0, "Ether" },
    { 188, 138, 8, 770, "Sign" },
    { 84, 180, 2, 0, "Carbos" },
    { 92, 37, 3, 0, "Rock Tunnel" },
    { 148, 38, 3, 0, "Route 10 Pokemon Center" },
    { 124, 187, 3, 0, "Route 10 Power Plant Repaired" },
    { 180, 180, 7, 771, "NPC: Gsleader9" },
    { 92, 187, 7, 772, "NPC: Follower Mon Stati" },
    { 116, 45, 8, 774, "Sign" },
    { 108, 194, 8, 773, "Sign" },
    { 196, 150, 1, 0, "TM56" },
    { 60, 202, 1, 0, "Elixir" },
    { 132, 64, 2, 0, "X Accuracy" },
    { 308, 227, 2, 0, "X Defense" },
    { 68, 71, 3, 230, "Rock Tunnel B1f" },
    { 372, 78, 3, 0, "Route 10" },
    { 300, 141, 3, 230, "Rock Tunnel B1f" },
    { 84, 148, 3, 230, "Rock Tunnel B1f" },
    { 188, 258, 3, 0, "Route 10 South" },
    { 68, 259, 3, 230, "Rock Tunnel B1f" },
    { 196, 46, 1, 0, "Revive" },
    { 252, 169, 1, 0, "PP Up" },
    { 124, 238, 1, 0, "Oval Stone" },
    { 268, 252, 1, 0, "Iron" },
    { 204, 256, 2, 0, "HP Up" },
    { 308, 258, 2, 0, "Max Potion" },
    { 68, 53, 3, 229, "Rock Tunnel" },
    { 68, 60, 3, 229, "Rock Tunnel" },
    { 300, 129, 3, 229, "Rock Tunnel" },
    { 84, 136, 3, 229, "Rock Tunnel" },
    { 300, 136, 3, 229, "Rock Tunnel" },
    { 84, 143, 3, 229, "Rock Tunnel" },
    { 68, 240, 3, 229, "Rock Tunnel" },
    { 68, 247, 3, 229, "Rock Tunnel" },
    { 60, 182, 3, 0, "Route 10" },
    { 124, 56, 7, 778, "NPC: Policeman" },
    { 52, 63, 7, 779, "NPC: Gsassistantm" },
    { 108, 90, 7, 781, "NPC: Gsbigman" },
    { 156, 90, 7, 780, "NPC: Gsassistantm" },
    { 20, 97, 7, 777, "NPC: Gsassistantm" },
    { 156, 125, 7, 776, "NPC: Gsassistantm" },
    { 100, 168, 7, 775, "NPC: Policeman" },
    { 140, 37, 8, 783, "Sign" },
    { 92, 152, 8, 782, "Sign" },
    { 60, 182, 3, 0, "Route 10" },
    { 108, 90, 5, 0, "Gift: TM57" },
    { 124, 56, 7, 787, "NPC: Policeman" },
    { 52, 63, 7, 779, "NPC: Gsassistantm" },
    { 108, 90, 7, 789, "NPC: Gsbigman" },
    { 156, 90, 7, 788, "NPC: Gsassistantm" },
    { 20, 97, 7, 786, "NPC: Gsassistantm" },
    { 156, 125, 7, 785, "NPC: Gsassistantm" },
    { 100, 168, 7, 784, "NPC: Policeman" },
    { 140, 37, 8, 783, "Sign" },
    { 92, 152, 8, 782, "Sign" },
    { 284, 82, 0, 553, "Young Couple Moe & Lulu" },
    { 228, 130, 0, 364, "Super Nerd Sam" },
    { 356, 137, 0, 365, "Super Nerd Tyrone" },
    { 132, 151, 0, 309, "Biker Dwayne" },
    { 132, 158, 0, 310, "Biker Harris" },
    { 132, 165, 0, 311, "Biker Zeke" },
    { 412, 193, 0, 554, "Gentleman Milton" },
    { 116, 186, 1, 0, "TM41" },
    { 4, 130, 3, 0, "Route 8 Saffron Gatehouse" },
    { 4, 137, 3, 0, "Route 8 Saffron Gatehouse" },
    { 84, 109, 8, 791, "Sign" },
    { 100, 116, 8, 790, "Sign" },
    { 124, 27, 1, 0, "Mental Herb" },
    { 204, 129, 3, 0, "Route 7 Saffron Gatehouse" },
    { 204, 136, 3, 0, "Route 7 Saffron Gatehouse" },
    { 108, 178, 8, 791, "Sign" },
    { 100, 179, 8, 792, "Sign" },
    { 92, 28, 1, 0, "TM67" },
    { 372, 342, 2, 0, "PP Up" },
    { 140, 104, 3, 0, "Celadon Department Store" },
    { 276, 104, 3, 0, "Celadon Condominiums" },
    { 380, 104, 3, 0, "Celadon Pokemon Center" },
    { 276, 188, 3, 242, "Celadon Game Corner" },
    { 316, 188, 3, 0, "Celadon Prize Corner" },
    { 332, 271, 3, 0, "Celadon Restaurant" },
    { 140, 305, 3, 236, "Celadon Gym" },
    { 356, 118, 7, 793, "NPC: Gsbigman" },
    { 364, 118, 7, 794, "NPC: Follower Mon Stati" },
    { 284, 132, 7, 795, "NPC: Gsboy1" },
    { 116, 139, 7, 796, "NPC: Gswoman2" },
    { 220, 195, 7, 801, "NPC: Gsoldman1" },
    { 132, 201, 7, 802, "NPC: Gsleader12" },
    { 140, 201, 7, 803, "NPC: Gsleader6" },
    { 188, 222, 7, 797, "NPC: Gsgirl1" },
    { 276, 222, 7, 798, "NPC: Gswoman1" },
    { 132, 236, 7, 5, "NPC: Gsmiddleman1" },
    { 316, 305, 7, 799, "NPC: Gsboy2" },
    { 124, 319, 7, 800, "NPC: Gsoldman1" },
    { 292, 104, 8, 807, "Sign" },
    { 156, 111, 8, 809, "Sign" },
    { 164, 160, 8, 804, "Sign" },
    { 284, 208, 8, 805, "Sign" },
    { 364, 208, 8, 806, "Sign" },
    { 164, 319, 8, 808, "Sign" },
    { 84, 127, 0, 336, "Picnicker Tanya" },
    { 60, 128, 0, 346, "Beauty Julia" },
    { 20, 218, 0, 326, "Twins Jo & Zoe" },
    { 108, 245, 0, 356, "Lass Michelle" },
    { 60, 329, 3, 235, "Celadon" },
    { 60, 4, 4, 80, "Leader Erika" },
    { 60, 4, 7, 810, "NPC: Gsleader12" },
    { 44, 315, 8, 811, "Sign" },
    { 76, 315, 8, 811, "Sign" },
    { 44, 17, 3, 0, "Celadon Department Store Elevator" },
    { 52, 70, 3, 238, "Celadon Department Store 3f" },
    { 92, 70, 3, 0, "Celadon Department Store" },
    { 132, 70, 6, 21, "Shop: Special shop" },
    { 148, 70, 6, 22, "Shop: Special shop" },
    { 140, 42, 7, 814, "NPC: Leader3" },
    { 108, 43, 7, 812, "NPC: Gsmiddleman1" },
    { 116, 43, 7, 813, "NPC: Gsboy1" },
    { 132, 70, 7, 22, "NPC: Shopm1 2" },
    { 148, 70, 7, 22, "NPC: Shopm1 2" },
    { 28, 84, 7, 5, "NPC: Gsmiddleman1" },
    { 60, 17, 8, 815, "Sign" },
    { 44, 17, 3, 0, "Celadon Department Store Elevator" },
    { 52, 70, 3, 239, "Celadon Department Store 4f" },
    { 92, 70, 3, 237, "Celadon Department Store 2f" },
    { 140, 43, 6, 23, "Shop: Special shop" },
    { 100, 36, 7, 817, "NPC: Gsdsboy" },
    { 108, 36, 7, 816, "NPC: Gsdsboy" },
    { 140, 43, 7, 22, "NPC: Shopm1 2" },
    { 60, 49, 7, 819, "NPC: Gsman1" },
    { 140, 70, 7, 818, "NPC: Gsboy1" },
    { 60, 17, 8, 820, "Sign" },
    { 44, 17, 3, 0, "Celadon Department Store Elevator" },
    { 52, 70, 3, 240, "Celadon Department Store 5f" },
    { 92, 70, 3, 238, "Celadon Department Store 3f" },
    { 172, 91, 6, 24, "Shop: Special shop" },
    { 124, 36, 7, 824, "NPC: Gsleader13" },
    { 132, 36, 7, 823, "NPC: Gsleader1" },
    { 172, 57, 7, 822, "NPC: Gsman1" },
    { 116, 84, 7, 821, "NPC: Gsboy1" },
    { 172, 91, 7, 22, "NPC: Shopm1 2" },
    { 60, 17, 8, 825, "Sign" },
    { 44, 17, 3, 0, "Celadon Department Store Elevator" },
    { 52, 70, 3, 0, "Celadon Department Store Roof" },
    { 92, 70, 3, 239, "Celadon Department Store 4f" },
    { 140, 84, 6, 25, "Shop: Special shop" },
    { 156, 84, 6, 26, "Shop: Special shop" },
    { 116, 49, 7, 826, "NPC: Gsgentleman" },
    { 12, 63, 7, 828, "NPC: Gswoman1" },
    { 140, 84, 7, 22, "NPC: Shopm1 2" },
    { 156, 84, 7, 22, "NPC: Shopm1 2" },
    { 76, 91, 7, 827, "NPC: Seaman 2" },
    { 60, 17, 8, 829, "Sign" },
    { 28, 49, 3, 0, "Celadon Condominiums Left Elevator" },
    { 116, 89, 5, 0, "Gift: GB Sounds" },
    { 68, 82, 7, 833, "NPC: Gsman3" },
    { 116, 89, 7, 834, "NPC: Gsboy1" },
    { 12, 94, 7, 830, "NPC: Gsman1" },
    { 52, 109, 7, 832, "NPC: Gsbigman" },
    { 116, 115, 7, 831, "NPC: Sunglasses" },
    { 68, 130, 7, 835, "NPC: Suit" },
    { 44, 49, 8, 836, "Sign" },
    { 60, 49, 8, 840, "Sign" },
    { 44, 95, 8, 837, "Sign" },
    { 84, 95, 8, 837, "Sign" },
    { 92, 95, 8, 837, "Sign" },
    { 12, 105, 8, 838, "Sign" },
    { 116, 105, 8, 839, "Sign" },
    { 124, 106, 8, 839, "Sign" },
    { 44, 122, 8, 837, "Sign" },
    { 52, 122, 8, 837, "Sign" },
    { 84, 122, 8, 837, "Sign" },
    { 92, 122, 8, 837, "Sign" },
    { 12, 126, 8, 838, "Sign" },
    { 116, 126, 8, 839, "Sign" },
    { 124, 126, 8, 839, "Sign" },
    { 60, 130, 3, 235, "Celadon" },
    { 60, 79, 5, 0, "Gift: Coin Case" },
    { 60, 79, 7, 841, "NPC: Suit" },
    { 36, 109, 7, 842, "NPC: Sunglasses" },
    { 52, 88, 8, 206, "Sign" },
    { 68, 88, 8, 206, "Sign" },
    { 52, 95, 8, 206, "Sign" },
    { 60, 95, 8, 205, "Sign" },
    { 68, 95, 8, 206, "Sign" },
    { 252, 135, 3, 0, "Route 16 Gatehouse" },
    { 252, 142, 3, 0, "Route 16 Gatehouse" },
    { 100, 183, 8, 843, "Sign" },
    { 148, 170, 0, 572, "Biker Dale" },
    { 132, 233, 0, 313, "Biker Reese" },
    { 204, 290, 0, 314, "Biker Joel" },
    { 172, 325, 0, 573, "Biker Jacob" },
    { 68, 353, 0, 574, "Biker Aiden" },
    { 68, 438, 0, 575, "Biker Dan" },
    { 124, 438, 0, 576, "Biker Theron" },
    { 84, 664, 0, 315, "Biker Glenn" },
    { 108, 827, 0, 578, "Biker Teddy" },
    { 60, 848, 0, 577, "Biker Markey" },
    { 164, 848, 0, 579, "Biker Ernest" },
    { 108, 495, 2, 0, "Max Ether" },
    { 76, 742, 2, 0, "Max Elixir" },
    { 124, 70, 0, 312, "Biker Charles" },
    { 380, 139, 0, 302, "Bird Keeper Gs Bob" },
    { 340, 146, 0, 301, "Bird Keeper Gs Boris" },
    { 284, 84, 3, 0, "Route 18 Gatehouse" },
    { 340, 84, 3, 0, "Route 18 Gatehouse" },
    { 284, 91, 3, 0, "Route 18 Gatehouse" },
    { 340, 91, 3, 0, "Route 18 Gatehouse" },
    { 436, 70, 8, 844, "Sign" },
    { 388, 216, 2, 0, "Nugget" },
    { 244, 147, 3, 0, "Fuchsia Pal Park Entrance" },
    { 252, 147, 3, 0, "Fuchsia Pal Park Entrance" },
    { 108, 237, 3, 247, "Fuchsia Poke Mart" },
    { 460, 278, 3, 0, "Route 15 Fuchsia Gatehouse" },
    { 460, 285, 3, 0, "Route 15 Fuchsia Gatehouse" },
    { 308, 368, 3, 0, "Fuchsia Safari Zone Warden House" },
    { 92, 396, 3, 248, "Fuchsia Gym" },
    { 132, 396, 3, 0, "Fuchsia Southwest House" },
    { 204, 396, 3, 0, "Fuchsia Pokemon Center" },
    { 156, 438, 3, 0, "Route 19 Fuchsia Gatehouse" },
    { 164, 438, 3, 0, "Route 19 Fuchsia Gatehouse" },
    { 292, 202, 7, 848, "NPC: Juggrer" },
    { 228, 216, 7, 847, "NPC: Gsboy2" },
    { 236, 306, 7, 846, "NPC: Gswoman1" },
    { 116, 410, 7, 845, "NPC: Gsmiddleman1" },
    { 140, 437, 7, 5, "NPC: Gsmiddleman1" },
    { 236, 160, 8, 849, "Sign" },
    { 196, 292, 8, 852, "Sign" },
    { 292, 368, 8, 850, "Sign" },
    { 76, 410, 8, 851, "Sign" },
    { 36, 82, 3, 246, "Fuchsia" },
    { 20, 34, 6, 27, "Shop: Special shop" },
    { 20, 48, 6, 0, "Shop: Poke Mart" },
    { 20, 34, 7, 22, "NPC: Shopm1 2" },
    { 20, 48, 7, 22, "NPC: Shopm1 2" },
    { 68, 48, 7, 853, "NPC: Gsbigman" },
    { 60, 68, 7, 854, "NPC: Gswoman3" },
    { 60, 216, 3, 246, "Fuchsia" },
    { 100, 78, 4, 84, "Picnicker Cindy" },
    { 28, 112, 4, 82, "Camper Barry" },
    { 76, 119, 4, 83, "Lass Alice" },
    { 60, 154, 4, 85, "Leader Janine" },
    { 28, 168, 4, 81, "Lass Linda" },
    { 100, 78, 7, 855, "NPC: Picnicgirl 2" },
    { 100, 78, 7, 855, "NPC: Gsleader13" },
    { 28, 112, 7, 860, "NPC: Campboy 2" },
    { 28, 112, 7, 860, "NPC: Gsleader13" },
    { 76, 119, 7, 859, "NPC: Gsgirl1" },
    { 76, 119, 7, 859, "NPC: Gsleader13" },
    { 60, 154, 7, 857, "NPC: Gsleader13" },
    { 28, 168, 7, 856, "NPC: Gsgirl1" },
    { 28, 168, 7, 856, "NPC: Gsleader13" },
    { 84, 202, 7, 858, "NPC: Sunglasses" },
    { 44, 202, 8, 861, "Sign" },
    { 76, 202, 8, 861, "Sign" },
    { 100, 140, 0, 59, "Fisherman Kyle" },
    { 124, 217, 0, 555, "Bird Keeper Gs Justin" },
    { 164, 230, 0, 320, "Fisherman Martin" },
    { 148, 320, 0, 557, "Young Couple Vic & Tara" },
    { 204, 320, 0, 321, "Fisherman Stephen" },
    { 132, 446, 0, 556, "Bird Keeper Gs Gail" },
    { 212, 507, 0, 322, "Fisherman Barney" },
    { 156, 598, 0, 558, "Fisherman Kyler" },
    { 20, 537, 1, 0, "Calcium" },
    { 28, 647, 1, 0, "Yellow Flute" },
    { 60, 335, 2, 0, "Elixir" },
    { 4, 356, 3, 0, "Route 19 Route 12 Gatehouse" },
    { 4, 362, 3, 0, "Route 19 Route 12 Gatehouse" },
    { 172, 446, 3, 0, "Route 12 Fishing Brother House" },
    { 156, 175, 7, 5, "NPC: Gsmiddleman1" },
    { 28, 356, 7, 765, "NPC: Gsbabyboy1" },
    { 36, 356, 7, 765, "NPC: Gsbabyboy1" },
    { 28, 362, 7, 765, "NPC: Kabigon" },
    { 36, 362, 7, 765, "NPC: Gsbabyboy1" },
    { 196, 133, 8, 862, "Sign" },
    { 212, 611, 8, 863, "Sign" },
    { 708, 98, 0, 421, "Bird Keeper Gs Bret" },
    { 28, 133, 0, 560, "Camper Clark" },
    { 692, 134, 0, 562, "Picnicker Piper" },
    { 124, 140, 0, 563, "Picnicker Ginger" },
    { 348, 140, 0, 492, "Pokefan M Alex" },
    { 548, 140, 0, 559, "Young Couple Tim & Sue" },
    { 468, 154, 0, 349, "Pokefan M Joshua" },
    { 228, 167, 0, 561, "Camper Tanner" },
    { 644, 167, 0, 420, "Bird Keeper Gs Perry" },
    { 52, 168, 0, 358, "Hiker Kenny" },
    { 340, 186, 2, 0, "Calcium" },
    { 116, 175, 8, 864, "Sign" },
    { 532, 175, 8, 865, "Sign" },
    { 332, 188, 8, 866, "Sign" },
    { 84, 81, 0, 565, "Bird Keeper Gs Josh" },
    { 140, 119, 0, 351, "Pokefan M Trevor" },
    { 12, 144, 0, 568, "School Kid M Travis" },
    { 12, 164, 0, 567, "School Kid M Torin" },
    { 52, 164, 0, 564, "Teacher Clarice" },
    { 12, 185, 0, 566, "School Kid M Connor" },
    { 124, 271, 0, 350, "Pokefan M Carter" },
    { 76, 344, 0, 300, "Bird Keeper Gs Roy" },
    { 36, 32, 7, 868, "NPC: Gswoman1" },
    { 108, 70, 7, 5, "NPC: Gsmiddleman1" },
    { 116, 195, 7, 867, "NPC: Minaki" },
    { 116, 285, 7, 867, "NPC: Minaki" },
    { 180, 42, 0, 571, "Pokefan Eleanor" },
    { 236, 49, 0, 569, "Twins Kay & Tia" },
    { 532, 56, 0, 331, "School Kid M Billy" },
    { 332, 63, 0, 38, "Teacher Colette" },
    { 148, 125, 0, 179, "School Kid M Kipp" },
    { 260, 125, 0, 382, "Teacher Hillary" },
    { 564, 132, 0, 135, "School Kid M Johnny" },
    { 156, 160, 0, 328, "School Kid M Tommy" },
    { 444, 160, 0, 570, "Pokefan M Boone" },
    { 124, 63, 1, 0, "PP Up" },
    { 340, 139, 1, 0, "Rose Incense" },
    { 4, 56, 3, 0, "Route 15 Fuchsia Gatehouse" },
    { 4, 63, 3, 0, "Route 15 Fuchsia Gatehouse" },
    { 196, 119, 8, 869, "Sign" },
    { 116, 204, 0, 370, "Swimmer M Jerome" },
    { 84, 281, 0, 252, "Swimmer M Harold" },
    { 132, 364, 0, 371, "Swimmer M Tucker" },
    { 140, 364, 0, 291, "Swimmer F Debbie" },
    { 212, 417, 1, 0, "TM55" },
    { 212, 78, 2, 0, "Revive" },
    { 204, 103, 2, 0, "Max Elixir" },
    { 188, 151, 2, 0, "Pearl" },
    { 212, 417, 2, 0, "Big Pearl" },
    { 156, 57, 3, 0, "Route 19 Fuchsia Gatehouse" },
    { 164, 57, 3, 0, "Route 19 Fuchsia Gatehouse" },
    { 156, 85, 7, 870, "NPC: Workman" },
    { 180, 85, 7, 871, "NPC: Workman" },
    { 140, 161, 7, 872, "NPC: Workman" },
    { 164, 161, 7, 873, "NPC: Workman" },
    { 196, 57, 8, 874, "Sign" },
    { 132, 161, 8, 875, "Sign" },
    { 396, 66, 0, 586, "Swimmer M Luis" },
    { 692, 121, 0, 585, "Swimmer M Elmo" },
    { 92, 135, 0, 373, "Swimmer M Frankie" },
    { 948, 135, 0, 293, "Swimmer F Nicole" },
    { 204, 142, 0, 588, "Swimmer F Mina" },
    { 508, 162, 0, 580, "Camper Pedro" },
    { 764, 184, 0, 294, "Swimmer F Lori" },
    { 172, 195, 0, 583, "Bird Keeper Gs Bert" },
    { 236, 195, 0, 582, "Picnicker Cheyenne" },
    { 588, 203, 0, 581, "Picnicker Adrian" },
    { 308, 209, 0, 584, "Bird Keeper Gs Ernie" },
    { 444, 211, 0, 587, "Swimmer F Leona" },
    { 412, 80, 2, 0, "Deep Sea Scale" },
    { 308, 168, 2, 0, "Stardust" },
    { 644, 204, 2, 0, "Deep Sea Tooth" },
    { 460, 146, 3, 0, "Seafoam Islands" },
    { 572, 188, 3, 0, "Seafoam Islands" },
    { 476, 154, 8, 877, "Sign" },
    { 556, 195, 8, 876, "Sign" },
    { 452, 140, 2, 0, "Escape Rope" },
    { 92, 39, 3, 256, "Seafoam Islands B1f" },
    { 68, 87, 3, 0, "Route 20" },
    { 420, 150, 3, 256, "Seafoam Islands B1f" },
    { 444, 171, 3, 260, "Seafoam Islands Cinnabar Gym" },
    { 444, 178, 3, 260, "Seafoam Islands Cinnabar Gym" },
    { 444, 198, 3, 0, "Route 20" },
    { 180, 46, 1, 0, "Grip Claw" },
    { 236, 77, 1, 0, "Ice Heal" },
    { 156, 136, 2, 0, "Ice Heal" },
    { 20, 74, 3, 255, "Seafoam Islands" },
    { 140, 84, 3, 257, "Seafoam Islands B2f" },
    { 108, 151, 3, 257, "Seafoam Islands B2f" },
    { 364, 164, 3, 255, "Seafoam Islands" },
    { 60, 165, 3, 257, "Seafoam Islands B2f" },
    { 260, 178, 3, 257, "Seafoam Islands B2f" },
    { 268, 105, 7, 5, "NPC: Gsmiddleman1" },
    { 140, 71, 0, 688, "Skier Cady" },
    { 204, 78, 0, 687, "Boarder Shaun" },
    { 268, 119, 0, 686, "Boarder Bryce" },
    { 156, 196, 1, 0, "Water Stone" },
    { 44, 68, 2, 0, "Pearl" },
    { 148, 95, 3, 256, "Seafoam Islands B1f" },
    { 148, 102, 3, 256, "Seafoam Islands B1f" },
    { 348, 113, 3, 258, "Seafoam Islands B3f" },
    { 188, 115, 3, 258, "Seafoam Islands B3f" },
    { 124, 161, 3, 256, "Seafoam Islands B1f" },
    { 124, 168, 3, 256, "Seafoam Islands B1f" },
    { 76, 171, 3, 256, "Seafoam Islands B1f" },
    { 340, 177, 3, 258, "Seafoam Islands B3f" },
    { 76, 178, 3, 256, "Seafoam Islands B1f" },
    { 276, 189, 3, 256, "Seafoam Islands B1f" },
    { 44, 192, 3, 258, "Seafoam Islands B3f" },
    { 276, 196, 3, 256, "Seafoam Islands B1f" },
    { 172, 99, 1, 0, "Big Pearl" },
    { 172, 171, 1, 0, "Revive" },
    { 84, 78, 2, 0, "Rare Candy" },
    { 308, 207, 2, 0, "Max Revive" },
    { 260, 58, 3, 259, "Seafoam Islands B4f" },
    { 44, 61, 3, 259, "Seafoam Islands B4f" },
    { 348, 106, 3, 257, "Seafoam Islands B2f" },
    { 348, 113, 3, 257, "Seafoam Islands B2f" },
    { 188, 115, 3, 257, "Seafoam Islands B2f" },
    { 220, 116, 3, 259, "Seafoam Islands B4f" },
    { 188, 122, 3, 257, "Seafoam Islands B2f" },
    { 92, 169, 3, 259, "Seafoam Islands B4f" },
    { 356, 178, 3, 259, "Seafoam Islands B4f" },
    { 36, 185, 3, 257, "Seafoam Islands B2f" },
    { 340, 185, 3, 257, "Seafoam Islands B2f" },
    { 300, 189, 3, 259, "Seafoam Islands B4f" },
    { 36, 192, 3, 257, "Seafoam Islands B2f" },
    { 340, 192, 3, 257, "Seafoam Islands B2f" },
    { 236, 46, 1, 0, "Ultra Ball" },
    { 340, 74, 1, 0, "TM13" },
    { 220, 171, 2, 0, "Zinc" },
    { 268, 39, 3, 258, "Seafoam Islands B3f" },
    { 52, 46, 3, 258, "Seafoam Islands B3f" },
    { 268, 46, 3, 258, "Seafoam Islands B3f" },
    { 52, 53, 3, 258, "Seafoam Islands B3f" },
    { 228, 102, 3, 258, "Seafoam Islands B3f" },
    { 228, 109, 3, 258, "Seafoam Islands B3f" },
    { 100, 143, 3, 258, "Seafoam Islands B3f" },
    { 100, 150, 3, 258, "Seafoam Islands B3f" },
    { 364, 164, 3, 258, "Seafoam Islands B3f" },
    { 308, 171, 3, 258, "Seafoam Islands B3f" },
    { 364, 171, 3, 258, "Seafoam Islands B3f" },
    { 308, 178, 3, 258, "Seafoam Islands B3f" },
    { 220, 171, 7, 878, "NPC: Follower Mon Stati" },
    { 116, 192, 3, 255, "Seafoam Islands" },
    { 108, 67, 4, 88, "Super Nerd Waldo" },
    { 140, 88, 4, 91, "Scientist Gs Linden" },
    { 76, 95, 4, 89, "Super Nerd Merle" },
    { 108, 95, 4, 86, "Leader Blaine" },
    { 164, 108, 4, 87, "Super Nerd Cary" },
    { 68, 129, 4, 92, "Scientist Gs Daniel" },
    { 124, 129, 4, 90, "Scientist Gs Lowell" },
    { 108, 67, 7, 885, "NPC: Gsassistantm" },
    { 140, 88, 7, 882, "NPC: Assistantm" },
    { 76, 95, 7, 886, "NPC: Gsassistantm" },
    { 108, 95, 7, 879, "NPC: Gsleader15" },
    { 164, 108, 7, 884, "NPC: Gsassistantm" },
    { 68, 129, 7, 883, "NPC: Assistantm" },
    { 124, 129, 7, 881, "NPC: Assistantm" },
    { 132, 171, 7, 880, "NPC: Sunglasses" },
    { 116, 169, 0, 296, "Swimmer F Nikki" },
    { 196, 210, 0, 58, "Fisherman Arnold" },
    { 76, 250, 0, 596, "Bird Keeper Gs Kinsley" },
    { 60, 286, 0, 589, "Fisherman Murphy" },
    { 108, 329, 0, 592, "Swimmer F Chelan" },
    { 76, 431, 0, 590, "Fisherman Liam" },
    { 188, 433, 0, 374, "Swimmer M Tyson" },
    { 84, 528, 0, 591, "Fisherman Gideon" },
    { 124, 578, 0, 594, "Swimmer M Esteban" },
    { 212, 578, 0, 595, "Swimmer M Duane" },
    { 44, 618, 0, 597, "Bird Keeper Gs Easton" },
    { 188, 661, 0, 593, "Swimmer F Kendra" },
    { 164, 209, 2, 0, "Stardust" },
    { 76, 691, 2, 0, "Rare Candy" },
    { 156, 231, 7, 5, "NPC: Gsmiddleman1" },
    { 172, 111, 1, 0, "Magmarizer" },
    { 52, 5, 2, 0, "Rare Candy" },
    { 140, 76, 2, 0, "Star Piece" },
    { 164, 178, 2, 0, "Iron" },
    { 124, 157, 3, 0, "Cinnabar Island Pokemon Center" },
    { 100, 98, 7, 887, "NPC: Gsleader16" },
    { 92, 178, 7, 888, "NPC: Gsleader15" },
    { 76, 112, 8, 890, "Sign" },
    { 100, 157, 8, 889, "Sign" },
};
static const WorldEnt worldEnt[] = {
    { 0, 256, 234, 5376, 2644, "New Bark", 0, 18 },
    { 1, 768, 241, 4608, 2637, "Route 29", 18, 12 },
    { 2, 512, 266, 4096, 2617, "Cherrygrove", 30, 17 },
    { 219, 120, 87, 0, -2, "Cherrygrove Pokemart", 47, 7 },
    { 3, 256, 691, 4352, 1975, "Route 30", 54, 17 },
    { 187, 104, 88, 0, -11, "Route 30 Apricorn House", 71, 3 },
    { 4, 512, 246, 4096, 1737, "Route 31", 74, 11 },
    { 188, 100, 89, 0, -8, "Route 31 Violet Gatehou", 85, 4 },
    { 5, 512, 475, 3584, 1509, "Violet", 89, 27 },
    { 220, 120, 87, 0, -2, "Violet Pokemart", 116, 8 },
    { 221, 256, 311, 0, -43, "Violet Gym", 124, 7 },
    { 6, 176, 171, 36, 29, "Sprout Tower 1F", 131, 12 },
    { 7, 176, 170, 36, 30, "Sprout Tower 2F", 143, 7 },
    { 8, 176, 176, 36, 30, "Sprout Tower 3F", 150, 9 },
    { 10, 84, 121, 10, 4, "Ruins Of Alph Northeast", 159, 4 },
    { 11, 168, 98, 12, 6, "Ruins Of Alph Northeast", 163, 0 },
    { 12, 256, 313, 0, 6, "Ruins Of Alph Undergrou", 163, 35 },
    { 13, 168, 112, 12, 6, "Ruins Of Alph Southwest", 198, 0 },
    { 14, 168, 168, 12, 6, "Ruins Of Alph Northwest", 198, 0 },
    { 15, 160, 98, 12, 6, "Ruins Of Alph Southeast", 198, 0 },
    { 16, 252, 212, 2, 3, "Ruins Of Alph Hall Entr", 198, 23 },
    { 17, 80, 117, 12, 6, "Ruins Of Alph Northeast", 221, 9 },
    { 18, 256, 1131, 3584, 1971, "Route 32", 230, 27 },
    { 19, 256, 700, 0, -15, "Union Cave 1F", 257, 19 },
    { 20, 256, 513, 0, -15, "Union Cave B1F", 276, 13 },
    { 21, 256, 707, 0, -15, "Union Cave B2F", 289, 13 },
    { 22, 256, 289, 3584, 3088, "Route 33", 302, 4 },
    { 23, 512, 234, 3072, 3088, "Azalea", 306, 29 },
    { 222, 120, 87, 0, -2, "Azalea Pokemart", 335, 7 },
    { 223, 172, 410, 0, -26, "Azalea Gym", 342, 7 },
    { 24, 132, 140, 56, -32, "Slowpoke Well Entrance", 349, 5 },
    { 25, 276, 264, 116, -27, "Slowpoke Well B1F", 354, 12 },
    { 26, 256, 236, 0, -19, "Slowpoke Well B2F", 366, 4 },
    { 27, 512, 680, 0, -11, "Ilex Forest", 370, 27 },
    { 28, 256, 676, 2816, 2645, "Route 34", 397, 25 },
    { 29, 768, 499, 2304, 2190, "Goldenrod", 422, 49 },
    { 179, 248, 137, 0, -18, "Goldenrod Radio Tower 1", 471, 12 },
    { 180, 256, 130, 0, -25, "Goldenrod Radio Tower 4", 483, 16 },
    { 181, 220, 120, 0, -15, "Goldenrod Radio Tower 5", 499, 9 },
    { 182, 231, 229, 0, -43, "Goldenrod Radio Tower O", 508, 5 },
    { 183, 256, 446, 0, -42, "Goldenrod Tunnel B1F", 513, 33 },
    { 184, 256, 186, 0, -15, "Goldenrod Tunnel B2F", 546, 13 },
    { 185, 256, 192, 0, -25, "Goldenrod Tunnel Wareho", 559, 12 },
    { 227, 245, 191, 0, -9, "Goldenrod Gym", 571, 10 },
    { 228, 128, 115, 0, -17, "Goldenrod Bike Shop", 581, 19 },
    { 229, 104, 88, 0, -11, "Goldenrod Bills House", 600, 5 },
    { 230, 208, 95, 0, -11, "Goldenrod Department St", 605, 11 },
    { 231, 208, 95, 0, -11, "Goldenrod Department St", 616, 8 },
    { 232, 208, 95, 0, -11, "Goldenrod Department St", 624, 9 },
    { 233, 208, 95, 0, -11, "Goldenrod Department St", 633, 10 },
    { 234, 176, 177, 0, -43, "Goldenrod Game Corner", 643, 10 },
    { 30, 256, 462, 2816, 1754, "Route 35", 653, 19 },
    { 31, 768, 685, 0, -24, "National Park", 672, 26 },
    { 32, 768, 242, 2816, 1528, "Route 36", 698, 23 },
    { 33, 256, 235, 3072, 1306, "Route 37", 721, 7 },
    { 34, 512, 462, 2816, 863, "Ecruteak", 728, 29 },
    { 238, 120, 87, 0, -2, "Ecruteak Pokemart", 757, 7 },
    { 239, 122, 358, 48, 25, "Ecruteak Gym", 764, 10 },
    { 240, 136, 165, 0, -31, "Ecruteak Dance Theater", 774, 22 },
    { 35, 232, 221, 8, -10, "Burned Tower 1F", 796, 13 },
    { 36, 168, 163, 40, 16, "Burned Tower B1F", 809, 6 },
    { 37, 216, 199, 16, -12, "Bell Tower 1F", 815, 4 },
    { 38, 216, 216, 16, -26, "Bell Tower 2F", 819, 3 },
    { 39, 216, 202, 16, -12, "Bell Tower 3F", 822, 5 },
    { 40, 216, 202, 16, -12, "Bell Tower 4F", 827, 10 },
    { 41, 216, 206, 16, -12, "Bell Tower 5F", 837, 7 },
    { 42, 216, 206, 16, -12, "Bell Tower 6F", 844, 5 },
    { 43, 216, 206, 16, -12, "Bell Tower 7F", 849, 6 },
    { 44, 216, 210, 16, -12, "Bell Tower 8F", 855, 10 },
    { 45, 216, 210, 16, -12, "Bell Tower 9F", 865, 9 },
    { 46, 214, 242, 17, 4, "Bell Tower Roof", 874, 7 },
    { 47, 216, 210, 16, -12, "Bell Tower 10F", 881, 3 },
    { 48, 512, 234, 2304, 1084, "Route 38", 884, 12 },
    { 49, 256, 468, 2048, 1080, "Route 39", 896, 19 },
    { 189, 154, 65, 8, 6, "Route 39 Moomoo Farm St", 915, 10 },
    { 50, 512, 571, 2048, 1520, "Olivine", 925, 21 },
    { 51, 144, 142, 0, -11, "Olivine Lighthouse 1F", 946, 5 },
    { 52, 144, 137, 0, -11, "Olivine Lighthouse 2F", 951, 5 },
    { 53, 146, 156, 0, -15, "Olivine Lighthouse Exte", 956, 2 },
    { 54, 159, 170, 0, -18, "Olivine Lighthouse 3F", 958, 11 },
    { 55, 159, 170, 0, -18, "Olivine Lighthouse 4F", 969, 7 },
    { 56, 159, 170, 0, -18, "Olivine Lighthouse 5F", 976, 7 },
    { 57, 222, 262, 0, -43, "Olivine Lighthouse Ligh", 983, 6 },
    { 235, 120, 87, 0, -2, "Olivine Pokemart", 989, 7 },
    { 236, 88, 183, 8, 13, "Olivine Gym", 996, 8 },
    { 237, 144, 171, 0, -24, "Olivine Pokecenter 1F", 1004, 8 },
    { 58, 256, 460, 1792, 1755, "Route 40", 1012, 12 },
    { 59, 512, 447, 1536, 2212, "Route 41", 1024, 16 },
    { 60, 512, 458, 0, -1, "Whirl Islands 1F", 1040, 12 },
    { 61, 600, 465, 72, -19, "Whirl Islands B1F", 1052, 23 },
    { 62, 512, 621, 0, -43, "Whirl Islands B2F", 1075, 11 },
    { 63, 256, 471, 0, -43, "Whirl Islands B3F Lugia", 1086, 7 },
    { 64, 256, 299, 0, -43, "Whirl Islands B3F", 1093, 2 },
    { 65, 256, 462, 1280, 2197, "Cianwood", 1095, 23 },
    { 224, 256, 203, 0, -43, "Cianwood Gym", 1118, 10 },
    { 225, 144, 171, 0, -24, "Cianwood Pokecenter 1F", 1128, 7 },
    { 226, 113, 78, 0, 2, "Cianwood Pharmacy", 1135, 3 },
    { 66, 768, 485, 512, 2395, "Route 47", 1138, 20 },
    { 67, 512, 223, 512, 2174, "Route 48", 1158, 3 },
    { 68, 512, 441, 512, 1730, "Safari Zone Gate", 1161, 22 },
    { 69, 256, 223, 0, -4, "Safari Zone 01", 1183, 0 },
    { 70, 256, 223, 0, -4, "Safari Zone 02", 1183, 0 },
    { 71, 256, 223, 0, -4, "Safari Zone 03", 1183, 0 },
    { 72, 256, 223, 0, -4, "Safari Zone 04", 1183, 0 },
    { 73, 256, 223, 0, -4, "Safari Zone 05", 1183, 0 },
    { 74, 256, 234, 0, -4, "Safari Zone 06", 1183, 0 },
    { 75, 256, 234, 0, -16, "Safari Zone 07", 1183, 0 },
    { 76, 256, 234, 0, -16, "Safari Zone 08", 1183, 0 },
    { 77, 256, 239, 0, -9, "Safari Zone 09", 1183, 0 },
    { 78, 256, 223, 0, -4, "Safari Zone 10", 1183, 0 },
    { 79, 256, 232, 0, -13, "Safari Zone 11", 1183, 0 },
    { 80, 256, 223, 0, -4, "Safari Zone 12", 1183, 0 },
    { 81, 256, 222, 0, 0, "Safari Zone 13", 1183, 0 },
    { 82, 256, 222, 0, 0, "Safari Zone 14", 1183, 0 },
    { 83, 768, 242, 3328, 1076, "Route 42", 1183, 18 },
    { 84, 712, 445, 32, -43, "Mount Mortar 1F Entranc", 1201, 15 },
    { 85, 640, 630, 128, -9, "Mount Mortar 1F Back", 1216, 26 },
    { 86, 496, 395, 0, 30, "Mount Mortar 2F", 1242, 13 },
    { 87, 512, 589, 0, 3, "Mount Mortar B1F", 1255, 14 },
    { 88, 256, 460, 4096, 637, "Route 43", 1269, 16 },
    { 89, 768, 460, 3840, 193, "Lake Of Rage", 1285, 25 },
    { 90, 512, 310, 0, -43, "Team Rocket Headquarter", 1310, 25 },
    { 91, 512, 284, 0, -17, "Team Rocket Headquarter", 1335, 25 },
    { 92, 512, 251, 0, -23, "Team Rocket Headquarter", 1360, 17 },
    { 93, 768, 296, 4352, 1065, "Route 44", 1377, 14 },
    { 94, 512, 472, 0, -22, "Ice Path 1F", 1391, 11 },
    { 95, 256, 423, 0, -15, "Ice Path B1F", 1402, 8 },
    { 96, 512, 229, 0, -15, "Ice Path B2F", 1410, 14 },
    { 97, 256, 153, 0, -8, "Ice Path B3F", 1424, 5 },
    { 98, 512, 466, 5120, 847, "Blackthorn", 1429, 23 },
    { 241, 120, 87, 0, -2, "Blackthorn Pokemart", 1452, 7 },
    { 242, 216, 639, 8, -27, "Blackthorn Gym", 1459, 11 },
    { 99, 104, 104, 0, -12, "Dragons Den Entrance", 1470, 2 },
    { 100, 457, 424, 0, -24, "Dragons Den", 1472, 15 },
    { 186, 88, 136, 8, 6, "Dragons Den Shrine", 1487, 6 },
    { 101, 256, 1156, 5120, 1290, "Route 45", 1493, 19 },
    { 102, 256, 472, 4864, 2185, "Route 46", 1512, 11 },
    { 103, 512, 509, 0, -30, "Dark Cave Route 45 Side", 1523, 8 },
    { 104, 512, 492, 0, -39, "Dark Cave Route 31 Side", 1531, 10 },
    { 105, 256, 928, 7168, 1952, "Route 26", 1541, 15 },
    { 106, 1536, 304, 5632, 2617, "Route 27", 1556, 18 },
    { 107, 512, 243, 0, -43, "Tohjo Falls", 1574, 4 },
    { 108, 104, 111, 0, -12, "Tohjo Falls Hidden Room", 1578, 2 },
    { 109, 512, 324, 6656, 1730, "Route 28", 1580, 6 },
    { 110, 256, 239, 6400, 1730, "Mount Silver", 1586, 6 },
    { 111, 512, 550, 0, -15, "Mount Silver Cave 1F", 1592, 12 },
    { 112, 448, 511, 0, -43, "Mount Silver Cave Upper", 1604, 12 },
    { 113, 344, 528, 0, -43, "Mount Silver Cave Lower", 1616, 5 },
    { 114, 160, 146, 0, -19, "Mount Silver Cave Exper", 1621, 2 },
    { 115, 240, 243, 0, -43, "Mount Silver Cave Moltr", 1623, 4 },
    { 116, 402, 348, 0, -43, "Mount Silver Cave 2F", 1627, 13 },
    { 117, 464, 268, 0, -43, "Mount Silver Cave 3F", 1640, 3 },
    { 118, 368, 418, 56, -43, "Mount Silver Cave Summi", 1643, 3 },
    { 119, 256, 193, 7168, 1287, "Indigo Plateau", 1646, 4 },
    { 120, 512, 444, 0, -24, "Victory Road 1F", 1650, 8 },
    { 121, 512, 444, 0, -24, "Victory Road 2F", 1658, 15 },
    { 122, 512, 444, 0, -16, "Victory Road 3F", 1673, 15 },
    { 209, 216, 245, 0, -43, "Pokemon League Entrance", 1688, 14 },
    { 210, 96, 180, 0, -20, "Pokemon League Will Roo", 1702, 7 },
    { 211, 102, 220, 0, -43, "Pokemon League Koga Roo", 1709, 7 },
    { 212, 96, 183, 0, -20, "Pokemon League Bruno Ro", 1716, 7 },
    { 213, 96, 180, 0, -20, "Pokemon League Karen Ro", 1723, 7 },
    { 214, 118, 235, 0, -34, "Pokemon League Lance Ro", 1730, 4 },
    { 123, 256, 307, 0, -43, "Sinjoh Ruins Exterior", 1734, 4 },
    { 124, 193, 251, 41, -35, "Sinjoh Ruins Mystri Sta", 1738, 8 },
    { 125, 160, 247, 52, -43, "Embedded Tower Groudon ", 1746, 2 },
    { 126, 160, 247, 52, -43, "Embedded Tower Kyogre R", 1748, 2 },
    { 127, 160, 247, 52, -43, "Embedded Tower Rayquaza", 1750, 2 },
    { 256, 512, 458, 0, -16, "Pokeathlon Dome", 1752, 28 },
    { 257, 380, 166, 0, 3, "Pokeathlon Dome Interio", 1780, 24 },
    { 258, 366, 146, 0, -43, "Pokeathlon Dome Interio", 1804, 18 },
    { 259, 41, 143, 8, 5, "Pokeathlon Dome Interio", 1822, 2 },
    { 260, 144, 109, 0, -4, "Pokeathlon Dome Interio", 1824, 20 },
    { 261, 144, 115, 0, -10, "Pokeathlon Dome Interio", 1844, 22 },
    { 262, 128, 117, 0, 1, "Pokeathlon Dome Interio", 1866, 12 },
    { 263, 128, 111, 0, -4, "Pokeathlon Dome Interio", 1878, 6 },
    { 245, 768, 554, 0, -43, "Battle Frontier", 1884, 65 },
    { 246, 144, 161, 0, -12, "Battle Frontier Frontie", 1949, 16 },
    { 247, 202, 102, 7, -11, "Battle Frontier Battle ", 1965, 12 },
    { 248, 201, 109, 8, -15, "Battle Frontier Battle ", 1977, 17 },
    { 249, 178, 127, 0, -15, "Battle Frontier Battle ", 1994, 12 },
    { 250, 172, 146, 4, -31, "Battle Frontier Battle ", 2006, 15 },
    { 251, 256, 466, 0, -24, "Battle Frontier Frontie", 2021, 14 },
    { 252, 144, 171, 0, -24, "Frontier Access Pokecen", 2035, 6 },
    { 253, 144, 103, 0, -12, "Frontier Access Pokecen", 2041, 1 },
    { 254, 120, 87, 0, -2, "Frontier Access Pokemar", 2042, 7 },
    { 255, 104, 88, 0, -11, "Frontier Access Move Tu", 2049, 4 },
    { 128, 256, 235, 8192, 2423, "Pallet", 2053, 10 },
    { 190, 144, 108, 0, 3, "Pallet Town Oaks Lab", 2063, 23 },
    { 129, 256, 465, 8192, 1972, "Route 1", 2086, 8 },
    { 130, 512, 465, 7936, 1529, "Viridian", 2094, 18 },
    { 191, 120, 87, 0, -2, "Viridian Pokemart", 2112, 7 },
    { 192, 96, 342, 0, -11, "Viridian Gym", 2119, 10 },
    { 131, 512, 348, 7424, 1730, "Route 22", 2129, 4 },
    { 132, 256, 253, 8192, 1287, "Route 2", 2133, 8 },
    { 133, 512, 676, 0, -19, "Viridian Forest", 2141, 20 },
    { 134, 512, 458, 8192, 421, "Pewter", 2161, 21 },
    { 193, 120, 87, 0, -2, "Pewter Pokemart", 2182, 7 },
    { 194, 170, 202, 0, -7, "Pewter Gym", 2189, 8 },
    { 135, 768, 234, 8704, 629, "Route 3", 2197, 20 },
    { 136, 256, 229, 0, -19, "Mount Moon", 2217, 7 },
    { 137, 256, 229, 0, -19, "Mount Moon Square Entra", 2224, 6 },
    { 138, 512, 261, 0, -43, "Mount Moon Square", 2230, 6 },
    { 178, 113, 78, 0, 2, "Mount Moon Square Shop", 2236, 4 },
    { 139, 768, 252, 9472, 633, "Route 4", 2240, 8 },
    { 140, 512, 465, 10240, 636, "Cerulean", 2248, 22 },
    { 195, 120, 87, 0, -2, "Cerulean Pokemart", 2270, 7 },
    { 196, 169, 217, 0, -33, "Cerulean Gym", 2277, 13 },
    { 141, 256, 236, 10496, 427, "Route 24", 2290, 4 },
    { 142, 1024, 253, 10496, 196, "Route 25", 2294, 17 },
    { 143, 512, 376, 0, -3, "Cerulean Cave 1F", 2311, 22 },
    { 144, 505, 307, 7, 21, "Cerulean Cave 2F", 2333, 16 },
    { 145, 512, 362, 0, -6, "Cerulean Cave B1F", 2349, 13 },
    { 146, 256, 248, 10240, 1078, "Route 5", 2362, 6 },
    { 147, 512, 463, 10240, 1303, "Saffron", 2368, 33 },
    { 215, 120, 87, 0, -2, "Saffron Pokemart", 2401, 7 },
    { 216, 250, 199, 0, 0, "Saffron Gym", 2408, 40 },
    { 217, 180, 162, 0, -43, "Saffron Fighting Dojo", 2448, 36 },
    { 218, 136, 91, 0, 6, "Saffron Copycat House 2", 2484, 8 },
    { 148, 256, 242, 10240, 1746, "Route 6", 2492, 9 },
    { 149, 512, 461, 10240, 1976, "Vermilion", 2501, 24 },
    { 197, 120, 87, 0, -2, "Vermilion Pokemart", 2525, 7 },
    { 198, 160, 158, 0, 3, "Vermilion Gym", 2532, 24 },
    { 199, 196, 202, 0, -43, "Vermilion Pokemon Fan C", 2556, 10 },
    { 150, 512, 241, 10752, 1976, "Route 11", 2566, 15 },
    { 151, 512, 672, 0, -27, "Diglett Cave", 2581, 14 },
    { 152, 768, 255, 10752, 844, "Route 9", 2595, 12 },
    { 153, 256, 237, 11264, 1079, "Route 10", 2607, 8 },
    { 154, 512, 444, 0, -16, "Rock Tunnel 1F", 2615, 10 },
    { 155, 512, 444, 0, -24, "Rock Tunnel B1F", 2625, 14 },
    { 243, 236, 199, 0, -43, "Route 10 Power Plant Re", 2639, 10 },
    { 244, 236, 199, 0, -43, "Route 10 Power Plant Br", 2649, 11 },
    { 156, 512, 396, 10752, 1528, "Route 8", 2660, 12 },
    { 157, 256, 237, 9984, 1529, "Route 7", 2672, 5 },
    { 158, 512, 459, 9472, 1529, "Celadon", 2677, 27 },
    { 200, 140, 336, 0, -10, "Celadon Gym", 2704, 9 },
    { 201, 232, 116, 0, -11, "Celadon Department Stor", 2713, 12 },
    { 202, 232, 116, 0, -11, "Celadon Department Stor", 2725, 10 },
    { 203, 232, 116, 0, -11, "Celadon Department Stor", 2735, 10 },
    { 204, 232, 116, 0, -11, "Celadon Department Stor", 2745, 11 },
    { 205, 192, 157, 0, -43, "Celadon Condominiums 3F", 2756, 23 },
    { 206, 176, 177, 0, -43, "Celadon Game Corner", 2779, 9 },
    { 159, 256, 232, 8960, 1761, "Route 16", 2788, 3 },
    { 160, 256, 930, 8960, 1956, "Route 17", 2791, 13 },
    { 161, 512, 235, 8960, 2867, "Route 18", 2804, 8 },
    { 162, 512, 462, 9472, 2645, "Fuchsia", 2812, 21 },
    { 207, 120, 87, 0, -2, "Fuchsia Pokemart", 2833, 7 },
    { 208, 180, 221, 0, -43, "Fuchsia Gym", 2840, 18 },
    { 163, 256, 680, 11264, 1757, "Route 12", 2858, 21 },
    { 164, 768, 242, 10752, 2423, "Route 13", 2879, 14 },
    { 165, 256, 454, 10752, 2648, "Route 14", 2893, 12 },
    { 166, 768, 233, 9984, 2867, "Route 15", 2905, 14 },
    { 167, 256, 476, 9472, 3081, "Route 19", 2919, 17 },
    { 168, 1024, 275, 8448, 3282, "Route 20", 2936, 19 },
    { 169, 512, 264, 0, -12, "Seafoam Islands 1F", 2955, 7 },
    { 170, 512, 233, 0, -19, "Seafoam Islands B1F", 2962, 10 },
    { 171, 448, 288, 0, -23, "Seafoam Islands B2F", 2972, 17 },
    { 172, 512, 284, 0, -23, "Seafoam Islands B3F", 2989, 18 },
    { 173, 512, 236, 0, -19, "Seafoam Islands B4F", 3007, 16 },
    { 174, 256, 222, 0, -12, "Seafoam Islands Cinnaba", 3023, 16 },
    { 175, 256, 222, 0, -12, "Seafoam Islands Unused", 3039, 0 },
    { 176, 256, 685, 8192, 2645, "Route 21", 3039, 15 },
    { 177, 256, 225, 8192, 3320, "Cinnabar Island", 3054, 9 },
};
static const unsigned short worldFirst[NUM_MAPLOC] = {0,1,2,4,6,8,11,14,22,23,26,27,30,33,34,35,51,52,53,54,55,59,61,72,73,75,86,87,88,93,97,98,99,100,114,115,119,120,121,124,125,129,132,135,136,137,139,140,141,143,144,153,0,163,165,168,176,187,189,190,193,194,195,196,199,200,204,205,208,209,210,213,214,219,220,224,225,226,227,228,230,232,233,234,242,243,244,245,248,249,250,251,252,253,254,261,262};
static const unsigned char worldN[NUM_MAPLOC] = {1,1,2,2,2,3,3,8,1,3,1,3,3,1,1,16,1,1,1,1,4,2,11,1,2,11,1,1,5,4,1,1,1,14,1,4,1,1,3,1,4,3,3,1,1,2,1,1,2,1,9,10,0,2,3,8,11,2,1,3,1,1,1,3,1,4,1,3,1,1,3,1,5,1,4,1,1,1,1,2,2,1,1,8,1,1,1,3,1,1,1,1,1,1,7,1,1};
static const MapEnc mapEnc[NUM_MAPENC] = {
  {72,15,25,60,1,31,0,0},
  {72,10,20,30,1,31,0,0},
  {73,15,25,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {72,10,10,15,2,31,0,0},
  {129,20,20,40,3,31,0,0},
  {72,20,20,30,3,31,0,0},
  {170,20,20,20,3,31,0,0},
  {90,20,20,10,3,31,0,0},
  {170,40,40,40,4,31,0,0},
  {90,40,40,30,4,31,0,0},
  {73,40,40,20,4,31,0,0},
  {171,40,40,10,4,31,0,0},
  {163,2,3,50,6,31,0,0},
  {204,2,3,30,6,31,0,0},
  {102,2,3,20,6,31,0,0},
  {163,4,5,50,7,31,0,0},
  {165,4,5,30,7,30,0,0},
  {167,4,5,30,7,29,0,0},
  {102,4,5,20,7,31,0,0},
  {152,5,5,100,13,31,0,0},
  {155,5,5,100,13,31,0,0},
  {158,5,5,100,13,31,0,0},
  {163,3,3,50,0,19,0,0},
  {16,2,2,30,0,15,0,0},
  {161,3,3,30,0,15,0,0},
  {163,2,2,30,0,19,0,0},
  {403,3,3,30,0,31,1,0},
  {16,3,3,20,0,15,0,0},
  {312,3,3,20,0,31,2,0},
  {19,2,2,10,0,19,0,0},
  {161,2,2,10,0,7,0,0},
  {161,2,2,10,0,9,0,0},
  {311,2,2,10,0,31,2,0},
  {311,3,3,10,0,31,2,0},
  {403,2,2,10,0,31,1,0},
  {16,4,4,5,0,15,0,0},
  {19,2,2,5,0,10,0,0},
  {19,4,4,5,0,29,0,0},
  {19,4,4,5,0,22,0,0},
  {161,2,2,5,0,10,0,0},
  {161,4,4,5,0,10,0,0},
  {163,4,4,5,0,19,0,0},
  {163,2,3,50,6,31,0,0},
  {204,2,3,30,6,31,0,0},
  {102,2,3,20,6,31,0,0},
  {163,4,5,50,7,31,0,0},
  {165,4,5,30,7,30,0,0},
  {167,4,5,30,7,29,0,0},
  {102,4,5,20,7,31,0,0},
  {72,15,25,60,1,31,0,0},
  {72,10,20,30,1,31,0,0},
  {73,15,25,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {98,10,10,15,2,31,0,0},
  {98,20,20,50,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {120,20,20,10,3,19,0,0},
  {222,20,20,10,3,15,0,0},
  {98,40,40,60,4,31,0,0},
  {120,40,40,30,4,19,0,0},
  {222,40,40,30,4,15,0,0},
  {99,40,40,10,4,31,0,0},
  {163,2,3,50,6,31,0,0},
  {204,2,3,30,6,31,0,0},
  {102,2,3,20,6,31,0,0},
  {163,4,5,50,7,31,0,0},
  {165,4,5,30,7,30,0,0},
  {167,4,5,30,7,29,0,0},
  {102,4,5,20,7,31,0,0},
  {102,18,20,65,8,31,0,0},
  {276,18,20,30,8,31,0,0},
  {276,21,25,5,8,31,0,0},
  {10,3,3,30,0,13,0,0},
  {13,3,3,30,0,14,0,0},
  {16,2,2,30,0,13,0,0},
  {16,3,3,30,0,10,0,0},
  {19,3,3,30,0,19,0,0},
  {163,3,3,30,0,18,0,0},
  {163,4,4,30,0,19,0,0},
  {165,3,3,30,0,6,0,0},
  {167,2,2,30,0,17,0,0},
  {10,4,4,20,0,5,0,0},
  {13,4,4,20,0,6,0,0},
  {16,4,4,20,0,11,0,0},
  {264,4,4,20,0,31,2,0},
  {293,3,3,20,0,30,2,0},
  {399,4,4,20,0,31,1,0},
  {418,3,3,20,0,30,1,0},
  {11,4,4,15,0,9,0,0},
  {14,4,4,15,0,10,0,0},
  {11,4,4,10,0,5,0,0},
  {14,4,4,10,0,6,0,0},
  {16,4,4,10,0,7,0,0},
  {19,4,4,10,0,19,0,0},
  {293,2,2,10,0,29,2,0},
  {293,3,3,10,0,29,2,0},
  {418,2,2,10,0,29,1,0},
  {418,3,3,10,0,29,1,0},
  {10,4,4,5,0,9,0,0},
  {13,4,4,5,0,10,0,0},
  {60,15,25,60,1,31,0,0},
  {60,10,20,30,1,31,0,0},
  {61,15,25,9,1,31,0,0},
  {61,32,32,1,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {60,10,10,15,2,31,0,0},
  {60,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {60,40,40,80,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {163,2,3,50,6,31,0,0},
  {204,2,3,30,6,31,0,0},
  {102,2,3,20,6,31,0,0},
  {163,4,5,50,7,31,0,0},
  {165,4,5,30,7,30,0,0},
  {167,4,5,30,7,29,0,0},
  {102,4,5,20,7,31,0,0},
  {10,4,4,30,0,13,0,0},
  {13,4,4,30,0,14,0,0},
  {16,3,3,30,0,13,0,0},
  {16,4,4,30,0,10,0,0},
  {19,4,4,30,0,19,0,0},
  {163,4,4,30,0,18,0,0},
  {165,4,4,30,0,6,0,0},
  {167,3,3,30,0,17,0,0},
  {69,3,3,20,0,31,0,0},
  {264,3,3,20,0,31,2,0},
  {293,4,4,20,0,30,2,0},
  {399,3,3,20,0,31,1,0},
  {418,4,4,20,0,30,1,0},
  {11,5,5,15,0,13,0,0},
  {14,5,5,15,0,10,0,0},
  {14,5,5,10,0,6,0,0},
  {16,5,5,10,0,6,0,0},
  {19,5,5,10,0,19,0,0},
  {163,5,5,10,0,19,0,0},
  {293,3,3,10,0,29,2,0},
  {293,4,4,10,0,29,2,0},
  {418,3,3,10,0,29,1,0},
  {418,4,4,10,0,29,1,0},
  {10,5,5,5,0,13,0,0},
  {13,5,5,5,0,10,0,0},
  {60,15,25,60,1,31,0,0},
  {60,10,20,30,1,31,0,0},
  {61,15,25,9,1,31,0,0},
  {61,32,32,1,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {60,10,10,15,2,31,0,0},
  {60,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {60,40,40,80,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {163,3,4,50,6,31,0,0},
  {204,3,4,30,6,31,0,0},
  {102,3,4,20,6,31,0,0},
  {163,5,6,50,7,31,0,0},
  {165,5,6,30,7,30,0,0},
  {167,5,6,30,7,29,0,0},
  {102,5,6,20,7,31,0,0},
  {60,15,25,60,1,31,0,0},
  {60,10,20,30,1,31,0,0},
  {61,15,25,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {60,10,10,15,2,31,0,0},
  {340,10,10,15,2,31,3,0},
  {340,20,20,65,3,31,3,0},
  {60,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {340,40,40,100,4,31,3,0},
  {60,40,40,80,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {163,2,3,50,6,31,0,0},
  {204,10,10,30,6,31,0,0},
  {102,10,10,20,6,31,0,0},
  {163,4,5,50,7,31,0,0},
  {163,10,10,30,7,31,0,0},
  {102,10,10,20,7,31,0,0},
  {95,1,100,100,15,31,4,0},
  {175,1,1,100,14,31,5,1},
  {179,1,1,100,14,31,6,2},
  {194,1,1,100,14,31,6,2},
  {218,1,1,100,14,31,6,2},
  {19,3,3,30,0,15,0,3},
  {19,4,4,30,0,15,0,3},
  {92,3,3,30,0,19,0,3},
  {92,4,4,30,0,19,0,3},
  {19,5,5,20,0,15,0,3},
  {92,5,5,20,0,19,0,3},
  {307,5,5,20,0,31,1,3},
  {327,5,5,20,0,31,2,3},
  {19,3,3,10,0,31,0,3},
  {263,3,3,10,0,31,2,3},
  {263,4,4,10,0,31,2,3},
  {441,3,3,10,0,31,1,3},
  {441,4,4,10,0,31,1,3},
  {19,5,5,5,0,31,0,3},
  {19,6,6,5,0,15,0,3},
  {92,6,6,5,0,19,0,3},
  {19,3,3,30,0,15,0,4},
  {19,4,4,30,0,15,0,4},
  {92,3,3,30,0,19,0,4},
  {92,4,4,30,0,19,0,4},
  {19,5,5,20,0,15,0,4},
  {92,5,5,20,0,19,0,4},
  {307,5,5,20,0,31,1,4},
  {327,5,5,20,0,31,2,4},
  {19,3,3,10,0,31,0,4},
  {263,3,3,10,0,31,2,4},
  {263,4,4,10,0,31,2,4},
  {441,3,3,10,0,31,1,4},
  {441,4,4,10,0,31,1,4},
  {19,5,5,5,0,31,0,4},
  {19,6,6,5,0,15,0,4},
  {92,6,6,5,0,19,0,4},
  {201,5,5,100,0,31,0,5},
  {201,5,5,100,0,31,0,6},
  {201,5,5,100,0,31,0,7},
  {201,5,5,100,0,31,0,8},
  {177,20,20,30,0,31,0,9},
  {177,22,22,30,0,31,0,9},
  {177,18,18,20,0,31,0,9},
  {264,18,18,20,0,31,2,9},
  {399,18,18,20,0,31,1,9},
  {177,24,24,10,0,31,0,9},
  {293,20,20,10,0,31,2,9},
  {293,22,22,10,0,31,2,9},
  {418,20,20,10,0,31,1,9},
  {418,22,22,10,0,31,1,9},
  {235,20,20,5,0,31,0,9},
  {235,22,22,5,0,31,0,9},
  {194,10,20,60,1,31,0,9},
  {195,15,25,30,1,31,0,9},
  {195,10,20,10,1,31,0,9},
  {129,10,10,85,2,31,0,9},
  {60,10,10,15,2,31,0,9},
  {60,20,20,60,3,31,0,9},
  {129,20,20,40,3,31,0,9},
  {60,40,40,80,4,31,0,9},
  {129,40,40,20,4,31,0,9},
  {74,8,14,90,5,31,0,9},
  {74,3,6,10,5,31,0,9},
  {194,6,6,35,0,19,0,0},
  {19,4,4,30,0,29,0,0},
  {23,4,4,30,0,30,0,0},
  {69,6,6,30,0,15,0,0},
  {69,6,6,20,0,19,0,0},
  {179,6,6,20,0,15,0,0},
  {264,6,6,20,0,31,2,0},
  {399,6,6,20,0,31,1,0},
  {179,6,6,10,0,19,0,0},
  {187,6,6,10,0,15,0,0},
  {293,4,4,10,0,31,2,0},
  {293,6,6,10,0,31,2,0},
  {418,4,4,10,0,31,1,0},
  {418,6,6,10,0,31,1,0},
  {19,4,4,5,0,11,0,0},
  {19,6,6,5,0,15,0,0},
  {41,4,4,5,0,23,0,0},
  {72,10,20,60,1,31,0,0},
  {195,15,25,30,1,31,0,0},
  {73,15,25,9,1,31,0,0},
  {73,36,36,1,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {72,10,10,15,2,31,0,0},
  {211,10,10,15,2,31,3,0},
  {211,20,20,65,3,31,3,0},
  {72,20,20,55,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {211,20,20,5,3,31,0,0},
  {211,40,40,90,4,31,3,0},
  {72,40,40,70,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {211,40,40,10,4,31,0,0},
  {163,4,5,50,6,31,0,0},
  {204,4,5,30,6,31,0,0},
  {102,4,5,20,6,31,0,0},
  {163,6,7,80,7,31,0,0},
  {102,6,7,20,7,31,0,0},
  {19,6,6,30,0,30,0,10},
  {27,6,6,30,0,29,0,10},
  {74,6,6,30,0,31,0,10},
  {41,5,5,20,0,31,0,10},
  {296,5,5,20,0,31,2,10},
  {359,6,6,20,0,31,2,10},
  {433,5,5,20,0,31,1,10},
  {436,6,6,20,0,31,1,10},
  {19,4,4,10,0,31,0,10},
  {41,7,7,5,0,31,0,10},
  {95,6,6,5,0,31,0,10},
  {194,10,20,60,1,31,0,10},
  {195,15,25,30,1,31,0,10},
  {195,10,20,10,1,31,0,10},
  {129,10,10,85,2,31,0,10},
  {118,10,10,15,2,31,0,10},
  {118,20,20,60,3,31,0,10},
  {129,20,20,40,3,31,0,10},
  {118,40,40,70,4,31,0,10},
  {129,40,40,20,4,31,0,10},
  {119,40,40,10,4,31,0,10},
  {19,8,8,30,0,30,0,11},
  {27,8,8,30,0,29,0,11},
  {74,8,8,30,0,31,0,11},
  {41,7,7,20,0,31,0,11},
  {296,7,7,20,0,31,2,11},
  {359,8,8,20,0,31,2,11},
  {433,7,7,20,0,31,1,11},
  {436,8,8,20,0,31,1,11},
  {95,8,8,10,0,31,0,11},
  {19,6,6,5,0,31,0,11},
  {41,9,9,5,0,31,0,11},
  {194,10,20,60,1,31,0,11},
  {195,15,25,30,1,31,0,11},
  {195,10,20,10,1,31,0,11},
  {129,10,10,85,2,31,0,11},
  {118,10,10,15,2,31,0,11},
  {118,20,20,60,3,31,0,11},
  {129,20,20,40,3,31,0,11},
  {118,40,40,70,4,31,0,11},
  {129,40,40,20,4,31,0,11},
  {119,40,40,10,4,31,0,11},
  {20,22,22,30,0,31,0,12},
  {41,22,22,30,0,31,0,12},
  {42,22,22,20,0,31,0,12},
  {296,22,22,20,0,31,2,12},
  {359,22,22,20,0,31,2,12},
  {433,22,22,20,0,31,1,12},
  {436,22,22,20,0,31,1,12},
  {74,21,21,10,0,31,0,12},
  {19,20,20,5,0,31,0,12},
  {95,23,23,5,0,31,0,12},
  {72,10,20,60,1,31,0,12},
  {195,15,25,30,1,31,0,12},
  {73,15,25,10,1,31,0,12},
  {129,10,10,85,2,31,0,12},
  {98,10,10,15,2,31,0,12},
  {98,20,20,50,3,31,0,12},
  {129,20,20,40,3,31,0,12},
  {120,20,20,10,3,19,0,12},
  {222,20,20,10,3,15,0,12},
  {98,40,40,60,4,31,0,12},
  {120,40,40,30,4,19,0,12},
  {222,40,40,30,4,15,0,12},
  {99,40,40,10,4,31,0,12},
  {131,20,20,100,12,31,7,12},
  {19,7,7,30,0,29,0,0},
  {23,7,7,30,0,30,0,0},
  {41,6,6,30,0,19,0,0},
  {187,6,6,30,0,15,0,0},
  {403,6,6,30,0,31,1,0},
  {19,6,6,20,0,19,0,0},
  {21,6,6,20,0,15,0,0},
  {312,6,6,20,0,31,2,0},
  {19,6,6,10,0,31,0,0},
  {311,6,6,10,0,31,2,0},
  {311,7,7,10,0,31,2,0},
  {403,7,7,10,0,31,1,0},
  {19,4,4,5,0,11,0,0},
  {41,4,4,5,0,23,0,0},
  {41,8,8,5,0,19,0,0},
  {187,8,8,5,0,15,0,0},
  {21,3,5,50,6,31,0,0},
  {214,3,5,30,6,31,0,0},
  {190,3,5,20,6,31,0,0},
  {21,6,8,80,7,31,0,0},
  {190,6,8,20,7,31,0,0},
  {21,3,5,50,6,31,0,13},
  {214,3,5,30,6,31,0,13},
  {190,3,5,20,6,31,0,13},
  {21,6,8,80,7,31,0,13},
  {190,6,8,20,7,31,0,13},
  {41,5,5,30,0,31,0,10},
  {41,6,6,30,0,31,0,10},
  {41,7,7,20,0,31,0,10},
  {296,7,7,20,0,31,2,10},
  {433,7,7,20,0,31,1,10},
  {79,6,6,10,0,31,0,10},
  {359,5,5,10,0,31,2,10},
  {359,6,6,10,0,31,2,10},
  {436,5,5,10,0,31,1,10},
  {436,6,6,10,0,31,1,10},
  {41,8,8,5,0,31,0,10},
  {79,8,8,5,0,31,0,10},
  {79,10,20,60,1,31,0,10},
  {79,15,25,30,1,31,0,10},
  {79,5,15,10,1,31,0,10},
  {129,10,10,85,2,31,0,10},
  {118,10,10,15,2,31,0,10},
  {118,20,20,60,3,31,0,10},
  {129,20,20,40,3,31,0,10},
  {118,40,40,70,4,31,0,10},
  {129,40,40,20,4,31,0,10},
  {119,40,40,10,4,31,0,10},
  {41,21,21,30,0,31,0,11},
  {41,23,23,30,0,31,0,11},
  {41,19,19,20,0,31,0,11},
  {296,19,19,20,0,31,2,11},
  {433,19,19,20,0,31,1,11},
  {79,21,21,10,0,31,0,11},
  {359,21,21,10,0,31,2,11},
  {359,23,23,10,0,31,2,11},
  {436,21,21,10,0,31,1,11},
  {436,23,23,10,0,31,1,11},
  {42,23,23,5,0,31,0,11},
  {79,23,23,5,0,31,0,11},
  {79,10,20,60,1,31,0,11},
  {79,15,25,30,1,31,0,11},
  {80,15,25,9,1,31,0,11},
  {80,30,30,1,1,31,0,11},
  {129,10,10,85,2,31,0,11},
  {118,10,10,15,2,31,0,11},
  {118,20,20,60,3,31,0,11},
  {129,20,20,40,3,31,0,11},
  {118,40,40,70,4,31,0,11},
  {129,40,40,20,4,31,0,11},
  {119,40,40,10,4,31,0,11},
  {10,5,5,30,0,13,0,0},
  {10,6,6,30,0,9,0,0},
  {11,6,6,30,0,5,0,0},
  {13,5,5,30,0,14,0,0},
  {13,6,6,30,0,10,0,0},
  {14,6,6,30,0,6,0,0},
  {43,5,5,30,0,19,0,0},
  {43,6,6,30,0,19,0,0},
  {10,6,6,20,0,5,0,0},
  {11,6,6,20,0,9,0,0},
  {13,6,6,20,0,6,0,0},
  {14,6,6,20,0,10,0,0},
  {41,6,6,20,0,19,0,0},
  {322,6,6,20,0,31,2,0},
  {455,6,6,20,0,31,1,0},
  {11,5,5,10,0,9,0,0},
  {14,5,5,10,0,10,0,0},
  {46,5,5,10,0,23,0,0},
  {325,5,5,10,0,31,2,0},
  {325,6,6,10,0,31,2,0},
  {406,5,5,10,0,31,1,0},
  {406,6,6,10,0,31,1,0},
  {41,5,5,5,0,31,0,0},
  {46,6,6,5,0,31,0,0},
  {54,10,20,60,1,31,0,0},
  {54,5,15,30,1,31,0,0},
  {55,10,20,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {60,10,10,15,2,31,0,0},
  {60,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {60,40,40,80,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {163,3,5,60,6,31,0,0},
  {10,3,5,30,6,29,0,0},
  {13,3,5,30,6,30,0,0},
  {11,3,5,10,6,29,0,0},
  {14,3,5,10,6,30,0,0},
  {163,6,8,50,7,31,0,0},
  {204,6,8,30,7,31,0,0},
  {12,6,8,10,7,29,0,0},
  {15,6,8,10,7,30,0,0},
  {164,6,8,10,7,31,0,0},
  {19,11,11,30,0,31,0,0},
  {96,10,10,30,0,31,0,0},
  {96,12,12,20,0,31,0,0},
  {264,12,12,20,0,31,2,0},
  {280,10,10,20,0,31,3,0},
  {280,11,11,20,0,31,3,0},
  {399,12,12,20,0,31,1,0},
  {63,10,10,10,0,31,0,0},
  {293,10,10,10,0,31,2,0},
  {293,11,11,10,0,31,2,0},
  {418,10,10,10,0,31,1,0},
  {418,11,11,10,0,31,1,0},
  {19,13,13,5,0,31,0,0},
  {132,10,10,5,0,31,0,0},
  {72,15,25,60,1,31,0,0},
  {72,10,20,30,1,31,0,0},
  {73,15,25,9,1,31,0,0},
  {73,29,29,1,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {98,10,10,15,2,31,0,0},
  {98,20,20,50,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {120,20,20,10,3,19,0,0},
  {222,20,20,10,3,15,0,0},
  {98,40,40,60,4,31,0,0},
  {120,40,40,30,4,19,0,0},
  {222,40,40,30,4,15,0,0},
  {99,40,40,10,4,31,0,0},
  {163,9,10,50,6,31,0,0},
  {204,9,10,30,6,31,0,0},
  {102,9,10,20,6,31,0,0},
  {163,11,12,50,7,31,0,0},
  {165,11,12,30,7,30,0,0},
  {167,11,12,30,7,29,0,0},
  {102,11,12,20,7,31,0,0},
  {133,5,5,100,13,31,0,14},
  {66,1,100,100,15,31,8,15},
  {23,15,15,100,13,29,9,16},
  {27,15,15,100,13,30,9,16},
  {63,15,15,100,13,31,10,16},
  {147,15,15,100,13,31,11,16},
  {21,20,20,100,13,31,0,17},
  {193,12,12,40,0,31,3,0},
  {29,12,12,30,0,31,0,0},
  {32,12,12,30,0,31,0,0},
  {96,14,14,20,0,31,0,0},
  {264,14,14,20,0,31,2,0},
  {293,12,12,20,0,31,2,0},
  {399,14,14,20,0,31,1,0},
  {418,12,12,20,0,31,1,0},
  {63,10,10,10,0,31,0,0},
  {16,14,14,5,0,15,0,0},
  {163,14,14,5,0,19,0,0},
  {132,10,10,4,0,31,0,0},
  {193,12,12,1,0,31,0,0},
  {54,15,25,60,1,31,0,0},
  {54,10,20,30,1,31,0,0},
  {55,15,25,9,1,31,0,0},
  {55,31,31,1,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {60,10,10,15,2,31,0,0},
  {60,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {60,40,40,80,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {163,10,11,50,6,31,0,0},
  {204,10,11,30,6,31,0,0},
  {102,10,11,20,6,31,0,0},
  {163,13,14,50,7,31,0,0},
  {165,13,14,30,7,30,0,0},
  {167,13,14,30,7,29,0,0},
  {102,13,14,20,7,31,0,0},
  {163,10,10,65,0,19,0,0},
  {10,10,10,30,0,13,0,0},
  {11,10,10,30,0,13,0,0},
  {13,10,10,30,0,14,0,0},
  {14,10,10,30,0,14,0,0},
  {163,12,12,30,0,19,0,0},
  {10,7,18,20,0,31,12,0},
  {10,12,12,20,0,5,0,0},
  {10,24,36,20,0,31,13,0},
  {13,7,18,20,0,31,12,0},
  {13,12,12,20,0,6,0,0},
  {13,24,36,20,0,31,13,0},
  {191,12,12,20,0,11,0,0},
  {265,24,36,20,0,31,14,0},
  {265,24,36,20,0,31,15,0},
  {290,26,36,20,0,31,14,0},
  {290,26,36,20,0,31,15,0},
  {311,10,10,20,0,31,2,0},
  {312,12,12,20,0,31,2,0},
  {403,10,10,20,0,31,1,0},
  {403,12,12,20,0,31,1,0},
  {11,9,18,10,0,31,12,0},
  {11,26,36,10,0,31,13,0},
  {14,9,18,10,0,31,12,0},
  {14,26,36,10,0,31,13,0},
  {16,12,12,10,0,15,0,0},
  {46,10,17,10,0,31,12,0},
  {46,27,34,10,0,31,13,0},
  {48,10,16,10,0,31,12,0},
  {48,25,32,10,0,31,13,0},
  {266,24,36,10,0,31,14,0},
  {268,24,36,10,0,31,15,0},
  {313,26,36,10,0,31,14,0},
  {314,26,36,10,0,31,15,0},
  {401,27,30,10,0,31,14,0},
  {401,27,30,10,0,31,15,0},
  {402,27,30,10,0,31,14,0},
  {402,27,30,10,0,31,15,0},
  {12,12,15,5,0,31,12,0},
  {12,27,30,5,0,31,13,0},
  {15,12,15,5,0,31,12,0},
  {15,27,30,5,0,31,13,0},
  {16,10,10,5,0,7,0,0},
  {16,14,14,5,0,15,0,0},
  {123,13,14,5,0,31,12,0},
  {123,27,28,5,0,31,13,0},
  {123,27,28,5,0,31,14,0},
  {123,27,28,5,0,31,15,0},
  {127,13,14,5,0,31,12,0},
  {127,27,28,5,0,31,13,0},
  {127,27,28,5,0,31,14,0},
  {127,27,28,5,0,31,15,0},
  {163,14,14,5,0,19,0,0},
  {191,10,10,5,0,11,0,0},
  {267,25,32,5,0,31,15,0},
  {269,25,32,5,0,31,14,0},
  {415,27,34,5,0,31,14,0},
  {415,27,34,5,0,31,15,0},
  {163,10,12,50,6,31,0,0},
  {204,10,12,30,6,31,0,0},
  {102,10,12,20,6,31,0,0},
  {163,13,15,50,7,31,0,0},
  {165,13,15,30,7,30,0,0},
  {167,13,15,30,7,29,0,0},
  {102,13,15,20,7,31,0,0},
  {102,18,20,65,8,31,0,0},
  {420,18,20,30,8,31,0,0},
  {420,21,25,5,8,31,0,0},
  {29,12,12,30,0,29,0,0},
  {32,12,12,30,0,29,0,0},
  {16,12,12,20,0,6,0,0},
  {16,13,13,20,0,5,0,0},
  {16,13,13,20,0,11,0,0},
  {29,12,12,20,0,30,0,0},
  {32,12,12,20,0,30,0,0},
  {163,13,13,20,0,19,0,0},
  {311,12,12,20,0,31,2,0},
  {312,13,13,20,0,31,2,0},
  {403,12,12,20,0,31,1,0},
  {403,13,13,20,0,31,1,0},
  {29,12,12,10,0,26,0,0},
  {29,13,13,10,0,6,0,0},
  {32,12,12,10,0,26,0,0},
  {32,13,13,10,0,6,0,0},
  {37,13,13,10,0,30,0,0},
  {58,13,13,10,0,29,0,0},
  {16,15,15,5,0,7,0,0},
  {37,15,15,5,0,10,0,0},
  {58,15,15,5,0,9,0,0},
  {163,15,15,5,0,19,0,0},
  {234,13,13,5,0,31,0,0},
  {163,4,5,50,6,31,0,0},
  {204,4,5,30,6,31,0,0},
  {102,4,5,20,6,31,0,0},
  {163,6,7,50,7,31,0,0},
  {165,6,7,30,7,30,0,0},
  {167,6,7,30,7,29,0,0},
  {102,6,7,20,7,31,0,0},
  {185,20,20,100,11,31,0,0},
  {16,13,13,30,0,5,0,0},
  {16,13,13,30,0,11,0,0},
  {16,15,15,30,0,5,0,0},
  {163,13,13,30,0,18,0,0},
  {163,15,15,30,0,18,0,0},
  {165,13,13,30,0,6,0,0},
  {167,13,13,30,0,17,0,0},
  {234,15,15,30,0,31,0,0},
  {403,15,15,30,0,31,1,0},
  {16,15,15,20,0,11,0,0},
  {16,15,15,20,0,6,0,0},
  {163,15,15,20,0,17,0,0},
  {312,15,15,20,0,31,2,0},
  {37,14,14,10,0,30,0,0},
  {58,14,14,10,0,29,0,0},
  {165,15,15,10,0,6,0,0},
  {167,15,15,10,0,17,0,0},
  {311,13,13,10,0,31,2,0},
  {311,15,15,10,0,31,2,0},
  {403,13,13,10,0,31,1,0},
  {17,15,15,5,0,11,0,0},
  {37,15,15,5,0,10,0,0},
  {58,15,15,5,0,9,0,0},
  {163,12,14,50,6,31,0,0},
  {204,12,14,30,6,31,0,0},
  {102,12,14,20,6,31,0,0},
  {163,15,17,50,7,31,0,0},
  {165,15,17,30,7,30,0,0},
  {167,15,17,30,7,29,0,0},
  {102,15,17,20,7,31,0,0},
  {60,15,25,60,1,31,0,0},
  {60,10,20,30,1,31,0,0},
  {61,15,25,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {60,10,10,15,2,31,0,0},
  {60,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {60,40,40,80,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {163,12,14,50,6,31,0,0},
  {204,12,14,30,6,31,0,0},
  {102,12,14,20,6,31,0,0},
  {163,15,17,50,7,31,0,0},
  {165,15,17,30,7,30,0,0},
  {167,15,17,30,7,29,0,0},
  {102,15,17,20,7,31,0,0},
  {19,13,13,30,0,31,0,10},
  {109,14,14,30,0,31,0,10},
  {19,15,15,20,0,31,0,10},
  {307,15,15,20,0,31,1,10},
  {327,15,15,20,0,31,2,10},
  {41,14,14,10,0,31,0,10},
  {263,13,13,10,0,31,2,10},
  {263,14,14,10,0,31,2,10},
  {441,13,13,10,0,31,1,10},
  {441,14,14,10,0,31,1,10},
  {20,15,15,5,0,31,0,10},
  {109,16,16,5,0,31,0,10},
  {19,14,14,30,0,31,0,11},
  {109,14,14,30,0,31,0,11},
  {109,16,16,20,0,31,0,11},
  {263,14,14,20,0,31,2,11},
  {307,16,16,20,0,31,1,11},
  {327,16,16,20,0,31,2,11},
  {441,14,14,20,0,31,1,11},
  {19,16,16,10,0,23,0,11},
  {126,16,16,10,0,11,0,11},
  {19,14,14,5,0,11,0,11},
  {41,15,15,5,0,31,0,11},
  {126,14,14,5,0,23,0,11},
  {19,20,20,30,0,15,0,18},
  {19,21,21,30,0,15,0,18},
  {92,20,20,30,0,19,0,18},
  {92,21,21,30,0,19,0,18},
  {19,22,22,20,0,15,0,18},
  {92,22,22,20,0,19,0,18},
  {307,22,22,20,0,31,1,18},
  {327,22,22,20,0,31,2,18},
  {19,22,22,10,0,31,0,18},
  {263,20,20,10,0,31,2,18},
  {263,21,21,10,0,31,2,18},
  {441,20,20,10,0,31,1,18},
  {441,21,21,10,0,31,1,18},
  {19,23,23,5,0,31,0,18},
  {19,24,24,5,0,31,0,18},
  {19,20,20,30,0,15,0,3},
  {19,21,21,30,0,15,0,3},
  {92,20,20,30,0,19,0,3},
  {92,21,21,30,0,19,0,3},
  {19,22,22,20,0,15,0,3},
  {92,22,22,20,0,19,0,3},
  {307,22,22,20,0,31,1,3},
  {327,22,22,20,0,31,2,3},
  {19,22,22,10,0,31,0,3},
  {263,20,20,10,0,31,2,3},
  {263,21,21,10,0,31,2,3},
  {441,20,20,10,0,31,1,3},
  {441,21,21,10,0,31,1,3},
  {19,23,23,5,0,31,0,3},
  {19,24,24,5,0,31,0,3},
  {19,20,20,30,0,15,0,4},
  {19,21,21,30,0,15,0,4},
  {92,20,20,30,0,19,0,4},
  {92,21,21,30,0,19,0,4},
  {19,22,22,20,0,15,0,4},
  {92,22,22,20,0,19,0,4},
  {307,22,22,20,0,31,1,4},
  {327,22,22,20,0,31,2,4},
  {19,22,22,10,0,31,0,4},
  {263,20,20,10,0,31,2,4},
  {263,21,21,10,0,31,2,4},
  {441,20,20,10,0,31,1,4},
  {441,21,21,10,0,31,1,4},
  {19,23,23,5,0,31,0,4},
  {19,24,24,5,0,31,0,4},
  {19,20,20,30,0,15,0,19},
  {19,21,21,30,0,15,0,19},
  {92,20,20,30,0,19,0,19},
  {92,21,21,30,0,19,0,19},
  {19,22,22,20,0,15,0,19},
  {92,22,22,20,0,19,0,19},
  {307,22,22,20,0,31,1,19},
  {327,22,22,20,0,31,2,19},
  {19,22,22,10,0,31,0,19},
  {263,20,20,10,0,31,2,19},
  {263,21,21,10,0,31,2,19},
  {441,20,20,10,0,31,1,19},
  {441,21,21,10,0,31,1,19},
  {19,23,23,5,0,31,0,19},
  {19,24,24,5,0,31,0,19},
  {19,20,20,30,0,15,0,20},
  {19,21,21,30,0,15,0,20},
  {92,20,20,30,0,19,0,20},
  {92,21,21,30,0,19,0,20},
  {19,22,22,20,0,15,0,20},
  {92,22,22,20,0,19,0,20},
  {307,22,22,20,0,31,1,20},
  {327,22,22,20,0,31,2,20},
  {19,22,22,10,0,31,0,20},
  {263,20,20,10,0,31,2,20},
  {263,21,21,10,0,31,2,20},
  {441,20,20,10,0,31,1,20},
  {441,21,21,10,0,31,1,20},
  {19,23,23,5,0,31,0,20},
  {19,24,24,5,0,31,0,20},
  {19,20,20,30,0,15,0,21},
  {19,21,21,30,0,15,0,21},
  {92,20,20,30,0,19,0,21},
  {92,21,21,30,0,19,0,21},
  {19,22,22,20,0,15,0,21},
  {92,22,22,20,0,19,0,21},
  {307,22,22,20,0,31,1,21},
  {327,22,22,20,0,31,2,21},
  {19,22,22,10,0,31,0,21},
  {263,20,20,10,0,31,2,21},
  {263,21,21,10,0,31,2,21},
  {441,20,20,10,0,31,1,21},
  {441,21,21,10,0,31,1,21},
  {19,23,23,5,0,31,0,21},
  {19,24,24,5,0,31,0,21},
  {19,20,20,30,0,15,0,22},
  {19,21,21,30,0,15,0,22},
  {92,20,20,30,0,19,0,22},
  {92,21,21,30,0,19,0,22},
  {19,22,22,20,0,15,0,22},
  {92,22,22,20,0,19,0,22},
  {307,22,22,20,0,31,1,22},
  {327,22,22,20,0,31,2,22},
  {19,22,22,10,0,31,0,22},
  {263,20,20,10,0,31,2,22},
  {263,21,21,10,0,31,2,22},
  {441,20,20,10,0,31,1,22},
  {441,21,21,10,0,31,1,22},
  {19,23,23,5,0,31,0,22},
  {19,24,24,5,0,31,0,22},
  {19,20,20,30,0,15,0,23},
  {19,21,21,30,0,15,0,23},
  {92,20,20,30,0,19,0,23},
  {92,21,21,30,0,19,0,23},
  {19,22,22,20,0,15,0,23},
  {92,22,22,20,0,19,0,23},
  {307,22,22,20,0,31,1,23},
  {327,22,22,20,0,31,2,23},
  {19,22,22,10,0,31,0,23},
  {263,20,20,10,0,31,2,23},
  {263,21,21,10,0,31,2,23},
  {441,20,20,10,0,31,1,23},
  {441,21,21,10,0,31,1,23},
  {19,23,23,5,0,31,0,23},
  {19,24,24,5,0,31,0,23},
  {19,20,20,30,0,15,0,24},
  {19,21,21,30,0,15,0,24},
  {92,20,20,30,0,19,0,24},
  {92,21,21,30,0,19,0,24},
  {19,22,22,20,0,15,0,24},
  {92,22,22,20,0,19,0,24},
  {307,22,22,20,0,31,1,24},
  {327,22,22,20,0,31,2,24},
  {19,22,22,10,0,31,0,24},
  {263,20,20,10,0,31,2,24},
  {263,21,21,10,0,31,2,24},
  {441,20,20,10,0,31,1,24},
  {441,21,21,10,0,31,1,24},
  {19,23,23,5,0,31,0,24},
  {19,24,24,5,0,31,0,24},
  {250,45,45,100,12,29,0,25},
  {250,70,70,100,12,30,0,25},
  {209,16,16,40,0,31,3,0},
  {403,16,16,40,0,31,1,0},
  {19,16,16,30,0,29,0,0},
  {20,16,16,30,0,31,0,0},
  {52,16,16,20,0,30,0,0},
  {81,16,16,20,0,31,0,0},
  {311,16,16,20,0,31,2,0},
  {312,16,16,20,0,31,2,0},
  {19,16,16,10,0,17,0,0},
  {52,16,16,10,0,14,0,0},
  {83,16,16,10,0,15,0,0},
  {241,13,13,5,0,31,0,0},
  {128,13,13,4,0,31,0,0},
  {209,13,13,1,0,31,0,0},
  {163,13,14,50,6,31,0,0},
  {204,13,14,30,6,31,0,0},
  {102,13,14,20,6,31,0,0},
  {163,15,16,50,7,31,0,0},
  {165,15,16,30,7,30,0,0},
  {167,15,16,30,7,29,0,0},
  {102,15,16,20,7,31,0,0},
  {102,18,25,65,8,31,0,0},
  {412,18,20,30,8,31,0,0},
  {412,21,25,5,8,31,0,0},
  {19,16,16,30,0,29,0,0},
  {20,17,17,30,0,31,0,0},
  {403,16,16,30,0,31,1,0},
  {52,16,16,20,0,30,0,0},
  {81,16,16,20,0,31,0,0},
  {312,16,16,20,0,31,2,0},
  {19,16,16,10,0,17,0,0},
  {52,16,16,10,0,14,0,0},
  {83,16,16,10,0,15,0,0},
  {311,16,16,10,0,31,2,0},
  {311,17,17,10,0,31,2,0},
  {403,17,17,10,0,31,1,0},
  {128,15,15,5,0,31,0,0},
  {241,15,15,5,0,31,0,0},
  {163,14,15,50,6,31,0,0},
  {204,14,15,30,6,31,0,0},
  {102,14,15,20,6,31,0,0},
  {163,16,17,50,7,31,0,0},
  {165,16,17,30,7,30,0,0},
  {167,16,17,30,7,29,0,0},
  {102,16,17,20,7,31,0,0},
  {72,15,25,60,1,31,0,0},
  {72,10,20,30,1,31,0,0},
  {73,15,25,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {98,10,10,15,2,31,0,0},
  {98,20,20,50,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {120,20,20,10,3,19,0,0},
  {222,20,20,10,3,15,0,0},
  {98,40,40,60,4,31,0,0},
  {120,40,40,30,4,19,0,0},
  {222,40,40,30,4,15,0,0},
  {99,40,40,10,4,31,0,0},
  {100,1,100,100,15,31,16,0},
  {208,1,100,100,15,31,17,26},
  {72,15,25,60,1,31,0,0},
  {72,10,20,30,1,31,0,0},
  {73,15,25,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {98,10,10,15,2,31,0,0},
  {98,20,20,50,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {120,20,20,10,3,19,0,0},
  {222,20,20,10,3,15,0,0},
  {98,40,40,60,4,31,0,0},
  {120,40,40,30,4,19,0,0},
  {222,40,40,30,4,15,0,0},
  {99,40,40,10,4,31,0,0},
  {72,15,25,60,1,31,0,0},
  {72,10,20,30,1,30,0,0},
  {73,15,25,30,1,29,0,0},
  {73,15,25,10,1,30,0,0},
  {226,15,25,10,1,29,0,0},
  {129,10,10,85,2,31,0,0},
  {72,10,10,15,2,31,0,0},
  {129,20,20,40,3,31,0,0},
  {72,20,20,30,3,31,0,0},
  {170,20,20,20,3,31,0,0},
  {90,20,20,10,3,31,0,0},
  {170,40,40,40,4,31,0,0},
  {90,40,40,30,4,31,0,0},
  {73,40,40,20,4,31,0,0},
  {171,40,40,10,4,31,0,0},
  {41,23,23,30,0,31,0,10},
  {98,22,22,30,0,31,0,10},
  {98,24,24,20,0,31,0,10},
  {296,24,24,20,0,31,2,10},
  {433,24,24,20,0,31,1,10},
  {86,22,22,10,0,31,0,10},
  {359,22,22,10,0,31,2,10},
  {359,23,23,10,0,31,2,10},
  {436,22,22,10,0,31,1,10},
  {436,23,23,10,0,31,1,10},
  {42,23,23,5,0,31,0,10},
  {86,24,24,5,0,31,0,10},
  {72,15,25,60,1,31,0,10},
  {116,10,20,30,1,31,0,10},
  {73,15,25,10,1,31,0,10},
  {129,10,10,85,2,31,0,10},
  {98,10,10,15,2,31,0,10},
  {98,20,20,50,3,31,0,10},
  {129,20,20,40,3,31,0,10},
  {116,20,20,10,3,31,0,10},
  {98,40,40,40,4,31,0,10},
  {116,40,40,30,4,31,0,10},
  {99,40,40,20,4,31,0,10},
  {117,40,40,10,4,31,0,10},
  {41,23,23,30,0,31,0,11},
  {98,22,22,30,0,31,0,11},
  {98,24,24,20,0,31,0,11},
  {296,24,24,20,0,31,2,11},
  {433,24,24,20,0,31,1,11},
  {86,22,22,10,0,31,0,11},
  {359,22,22,10,0,31,2,11},
  {359,23,23,10,0,31,2,11},
  {436,22,22,10,0,31,1,11},
  {436,23,23,10,0,31,1,11},
  {42,23,23,5,0,31,0,11},
  {86,24,24,5,0,31,0,11},
  {41,23,23,30,0,31,0,12},
  {98,22,22,30,0,31,0,12},
  {98,24,24,20,0,31,0,12},
  {296,24,24,20,0,31,2,12},
  {433,24,24,20,0,31,1,12},
  {86,22,22,10,0,31,0,12},
  {359,22,22,10,0,31,2,12},
  {359,23,23,10,0,31,2,12},
  {436,22,22,10,0,31,1,12},
  {436,23,23,10,0,31,1,12},
  {42,23,23,5,0,31,0,12},
  {86,24,24,5,0,31,0,12},
  {116,15,25,60,1,31,0,12},
  {73,15,25,30,1,31,0,12},
  {117,15,25,9,1,31,0,12},
  {117,30,30,1,1,31,0,12},
  {129,10,10,85,2,31,0,12},
  {98,10,10,15,2,31,0,12},
  {98,20,20,50,3,31,0,12},
  {129,20,20,40,3,31,0,12},
  {116,20,20,10,3,31,0,12},
  {98,40,40,40,4,31,0,12},
  {116,40,40,30,4,31,0,12},
  {99,40,40,20,4,31,0,12},
  {117,40,40,10,4,31,0,12},
  {41,24,24,30,0,31,0,27},
  {98,23,23,30,0,31,0,27},
  {98,25,25,20,0,31,0,27},
  {296,25,25,20,0,31,2,27},
  {433,25,25,20,0,31,1,27},
  {86,23,23,10,0,31,0,27},
  {359,23,23,10,0,31,2,27},
  {359,24,24,10,0,31,2,27},
  {436,23,23,10,0,31,1,27},
  {436,24,24,10,0,31,1,27},
  {42,24,24,5,0,31,0,27},
  {86,25,25,5,0,31,0,27},
  {249,45,45,100,12,30,0,27},
  {249,70,70,100,12,29,0,27},
  {72,15,25,60,1,31,0,0},
  {72,10,20,30,1,31,0,0},
  {73,15,25,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {98,10,10,15,2,31,0,0},
  {98,20,20,50,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {120,20,20,10,3,19,0,0},
  {222,20,20,10,3,15,0,0},
  {98,40,40,60,4,31,0,0},
  {120,40,40,30,4,19,0,0},
  {222,40,40,30,4,15,0,0},
  {99,40,40,10,4,31,0,0},
  {98,15,24,90,5,31,0,0},
  {213,23,28,10,5,31,0,0},
  {213,15,15,100,13,31,0,28},
  {72,15,15,100,13,31,0,2},
  {132,35,35,40,0,31,3,0},
  {83,35,35,20,0,15,0,0},
  {164,35,35,20,0,19,0,0},
  {241,35,35,20,0,31,0,0},
  {132,31,31,10,0,31,0,0},
  {132,32,32,10,0,31,0,0},
  {132,33,33,10,0,31,0,0},
  {132,34,34,10,0,31,0,0},
  {264,31,31,10,0,31,2,0},
  {264,32,32,10,0,31,2,0},
  {293,33,33,10,0,31,2,0},
  {293,34,34,10,0,31,2,0},
  {399,31,31,10,0,31,1,0},
  {399,32,32,10,0,31,1,0},
  {418,33,33,10,0,31,1,0},
  {418,34,34,10,0,31,1,0},
  {21,31,31,5,0,31,0,0},
  {44,32,32,5,0,31,0,0},
  {20,31,31,4,0,31,0,0},
  {22,34,34,4,0,31,0,0},
  {20,33,33,1,0,31,0,0},
  {132,40,40,1,0,31,0,0},
  {72,15,25,60,1,31,0,0},
  {86,10,20,30,1,31,0,0},
  {120,15,25,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {72,10,10,15,2,31,0,0},
  {129,20,20,40,3,31,0,0},
  {72,20,20,30,3,31,0,0},
  {170,20,20,20,3,31,0,0},
  {90,20,20,10,3,31,0,0},
  {170,40,40,40,4,31,0,0},
  {90,40,40,30,4,31,0,0},
  {73,40,40,20,4,31,0,0},
  {171,40,40,10,4,31,0,0},
  {163,15,16,50,6,31,0,0},
  {204,15,16,30,6,31,0,0},
  {102,15,16,20,6,31,0,0},
  {163,17,18,50,7,31,0,0},
  {165,17,18,30,7,30,0,0},
  {167,17,18,30,7,29,0,0},
  {102,17,18,20,7,31,0,0},
  {11,25,28,50,8,29,0,0},
  {14,25,28,50,8,30,0,0},
  {12,25,28,30,8,29,0,0},
  {15,25,28,30,8,30,0,0},
  {214,25,28,15,8,31,0,0},
  {214,27,30,5,8,31,0,0},
  {194,20,30,90,1,31,0,29},
  {195,30,40,10,1,31,0,29},
  {129,10,10,100,2,31,0,29},
  {129,20,20,85,3,31,0,29},
  {60,20,20,10,3,15,0,29},
  {129,20,20,10,3,19,0,29},
  {60,20,20,5,3,31,0,29},
  {129,40,40,70,4,31,0,29},
  {60,40,40,30,4,31,0,29},
  {42,22,22,20,0,31,0,30},
  {74,19,19,20,0,31,0,30},
  {66,19,19,10,0,31,0,30},
  {95,20,20,10,0,31,0,30},
  {98,20,20,10,0,31,0,30},
  {99,22,22,10,0,31,0,30},
  {296,19,19,10,0,31,2,30},
  {296,20,20,10,0,31,2,30},
  {359,20,20,10,0,31,2,30},
  {359,22,22,10,0,31,2,30},
  {433,19,19,10,0,31,1,30},
  {433,20,20,10,0,31,1,30},
  {436,20,20,10,0,31,1,30},
  {436,22,22,10,0,31,1,30},
  {41,18,18,5,0,19,0,30},
  {194,18,18,5,0,15,0,30},
  {195,20,20,5,0,15,0,30},
  {200,20,20,5,0,19,0,30},
  {42,20,20,4,0,19,0,30},
  {67,22,22,4,0,31,0,30},
  {75,20,20,4,0,15,0,30},
  {208,23,23,2,0,31,0,30},
  {98,20,26,90,5,31,0,30},
  {99,28,31,10,5,31,0,30},
  {37,24,24,20,0,18,0,0},
  {58,25,25,20,0,17,0,0},
  {83,24,24,20,0,14,0,0},
  {83,25,25,20,0,13,0,0},
  {128,20,20,20,0,31,0,0},
  {22,21,21,10,0,31,0,0},
  {44,22,22,10,0,31,0,0},
  {44,24,24,10,0,31,0,0},
  {187,20,20,10,0,31,0,0},
  {311,20,20,10,0,31,2,0},
  {311,21,21,10,0,31,2,0},
  {312,22,22,10,0,31,2,0},
  {312,24,24,10,0,31,2,0},
  {403,20,20,10,0,31,1,0},
  {403,21,21,10,0,31,1,0},
  {403,22,22,10,0,31,1,0},
  {403,24,24,10,0,31,1,0},
  {37,21,21,5,0,30,0,0},
  {58,21,21,5,0,29,0,0},
  {203,20,20,5,0,31,0,0},
  {37,22,22,4,0,30,0,0},
  {50,20,20,4,0,31,0,0},
  {58,22,22,4,0,29,0,0},
  {128,24,24,1,0,31,0,0},
  {187,22,22,1,0,31,0,0},
  {163,15,16,50,6,31,0,0},
  {204,15,16,30,6,31,0,0},
  {102,15,16,20,6,31,0,0},
  {163,17,18,50,7,31,0,0},
  {165,17,18,30,7,30,0,0},
  {167,17,18,30,7,29,0,0},
  {102,17,18,20,7,31,0,0},
  {163,14,16,50,6,31,0,0},
  {204,14,16,30,6,31,0,0},
  {102,14,16,20,6,31,0,0},
  {163,17,19,50,7,31,0,0},
  {165,17,19,30,7,30,0,0},
  {167,17,19,30,7,29,0,0},
  {102,17,19,20,7,31,0,0},
  {27,15,15,20,0,15,0,31},
  {27,17,17,20,0,19,0,31},
  {22,15,15,10,0,19,0,31},
  {22,16,16,10,0,19,0,31},
  {22,17,17,10,0,19,0,31},
  {22,38,38,10,0,31,18,31},
  {22,41,41,10,0,19,19,31},
  {27,15,15,10,0,19,0,31},
  {27,16,16,10,0,31,0,31},
  {27,17,17,10,0,15,0,31},
  {28,15,15,10,0,31,0,31},
  {28,16,16,10,0,31,0,31},
  {28,17,17,10,0,31,0,31},
  {104,16,16,10,0,15,0,31},
  {104,17,17,10,0,15,0,31},
  {105,17,17,10,0,15,0,31},
  {105,41,41,10,0,15,19,31},
  {270,38,38,10,0,31,20,31},
  {327,45,45,10,0,31,21,31},
  {328,46,46,10,0,23,22,31},
  {328,47,47,10,0,11,22,31},
  {329,44,44,10,0,23,23,31},
  {329,45,45,10,0,11,23,31},
  {331,35,35,10,0,31,24,31},
  {332,48,48,10,0,31,25,31},
  {449,43,43,10,0,31,26,31},
  {455,48,48,10,0,31,27,31},
  {69,15,15,20,0,15,0,32},
  {16,15,15,10,0,15,0,32},
  {16,16,16,10,0,15,0,32},
  {16,17,17,10,0,15,0,32},
  {69,15,15,10,0,19,0,32},
  {69,16,16,10,0,31,0,32},
  {69,17,17,10,0,31,0,32},
  {92,15,15,10,0,19,0,32},
  {92,17,17,10,0,19,0,32},
  {93,16,16,10,0,19,0,32},
  {93,17,17,10,0,19,0,32},
  {108,40,40,10,0,31,28,32},
  {122,16,16,10,0,15,0,32},
  {122,17,17,10,0,15,0,32},
  {122,45,45,10,0,31,18,32},
  {125,41,41,10,0,31,29,32},
  {200,15,15,10,0,19,0,32},
  {200,16,16,10,0,19,0,32},
  {200,17,17,10,0,31,0,32},
  {200,42,42,10,0,31,30,32},
  {283,42,42,10,0,31,31,32},
  {353,46,46,10,0,15,24,32},
  {353,47,47,10,0,19,24,32},
  {374,44,44,10,0,31,32,32},
  {399,40,40,10,0,31,33,32},
  {406,47,47,10,0,31,34,32},
  {437,44,44,10,0,27,35,32},
  {437,45,45,10,0,7,35,32},
  {23,15,15,10,0,15,0,33},
  {23,16,16,10,0,15,0,33},
  {24,17,17,10,0,15,0,33},
  {43,15,15,10,0,19,0,33},
  {43,17,17,10,0,19,0,33},
  {44,16,16,10,0,19,0,33},
  {44,17,17,10,0,19,0,33},
  {44,42,42,10,0,31,36,33},
  {50,43,43,10,0,31,37,33},
  {88,17,17,10,0,15,0,33},
  {89,38,38,10,0,31,20,33},
  {109,15,15,10,0,31,0,33},
  {109,16,16,10,0,31,0,33},
  {109,17,17,10,0,31,0,33},
  {110,15,15,10,0,15,0,33},
  {110,16,16,10,0,15,0,33},
  {110,17,17,10,0,15,0,33},
  {189,38,38,10,0,31,38,33},
  {194,15,15,10,0,19,0,33},
  {194,16,16,10,0,19,0,33},
  {194,17,17,10,0,19,0,33},
  {213,44,44,10,0,31,39,33},
  {315,46,46,10,0,31,23,33},
  {336,47,47,10,0,27,40,33},
  {336,48,48,10,0,7,40,33},
  {354,44,44,10,0,15,22,33},
  {354,45,45,10,0,19,22,33},
  {453,44,44,10,0,31,41,33},
  {455,41,41,10,0,31,24,33},
  {60,15,15,20,1,31,0,33},
  {60,16,16,10,1,31,0,33},
  {60,17,17,10,1,31,0,33},
  {88,15,15,10,1,31,0,33},
  {88,16,16,10,1,31,0,33},
  {88,17,17,10,1,31,0,33},
  {89,48,48,10,1,31,42,33},
  {189,47,47,10,1,31,33,33},
  {194,15,15,10,1,31,0,33},
  {194,16,16,10,1,31,0,33},
  {194,17,17,10,1,31,0,33},
  {195,43,43,10,1,31,43,33},
  {129,12,12,20,2,31,0,33},
  {129,13,13,20,2,31,0,33},
  {60,12,12,10,2,31,0,33},
  {60,13,13,10,2,31,0,33},
  {60,14,14,10,2,31,0,33},
  {60,15,15,10,2,31,0,33},
  {60,16,16,10,2,31,44,33},
  {60,18,18,10,2,31,28,33},
  {129,5,5,10,2,31,0,33},
  {129,14,14,10,2,31,0,33},
  {61,24,24,30,3,31,0,33},
  {61,25,25,30,3,31,0,33},
  {129,22,22,20,3,31,0,33},
  {129,23,23,10,3,31,0,33},
  {129,24,24,10,3,31,0,33},
  {130,26,26,10,3,31,28,33},
  {130,29,29,10,3,31,45,33},
  {61,36,36,30,4,31,0,33},
  {61,35,35,20,4,31,0,33},
  {61,7,7,10,4,31,0,33},
  {61,8,8,10,4,31,0,33},
  {61,37,37,10,4,31,0,33},
  {130,36,36,10,4,31,0,33},
  {130,37,37,10,4,31,0,33},
  {339,42,42,10,4,31,45,33},
  {339,45,45,10,4,31,46,33},
  {39,16,16,20,0,7,0,34},
  {39,17,17,20,0,7,0,34},
  {187,15,15,20,0,7,0,34},
  {20,40,40,10,0,31,38,34},
  {35,17,17,10,0,19,0,34},
  {35,42,42,10,0,19,47,34},
  {39,15,15,10,0,31,0,34},
  {39,16,16,10,0,27,0,34},
  {39,17,17,10,0,27,0,34},
  {74,45,45,10,0,15,47,34},
  {113,42,42,10,0,31,48,34},
  {183,15,15,10,0,19,0,34},
  {183,16,16,10,0,19,0,34},
  {183,17,17,10,0,19,0,34},
  {187,15,15,10,0,11,0,34},
  {187,16,16,10,0,15,0,34},
  {187,17,17,10,0,15,0,34},
  {188,17,17,10,0,15,0,34},
  {188,40,40,10,0,31,49,34},
  {191,15,15,10,0,11,0,34},
  {191,16,16,10,0,11,0,34},
  {191,17,17,10,0,11,0,34},
  {194,15,15,10,0,19,0,34},
  {194,16,16,10,0,19,0,34},
  {194,17,17,10,0,19,0,34},
  {194,40,40,10,0,31,28,34},
  {273,45,45,10,0,31,40,34},
  {274,38,38,10,0,31,50,34},
  {274,47,47,10,0,27,24,34},
  {274,48,48,10,0,7,24,34},
  {299,45,45,10,0,31,51,34},
  {447,45,45,10,0,23,52,34},
  {447,46,46,10,0,11,52,34},
  {129,15,15,20,1,31,0,34},
  {129,16,16,20,1,31,0,34},
  {129,17,17,10,1,31,0,34},
  {183,16,16,10,1,31,0,34},
  {183,17,17,10,1,31,0,34},
  {188,47,47,10,1,31,28,34},
  {194,15,15,10,1,31,0,34},
  {194,16,16,10,1,31,0,34},
  {194,17,17,10,1,31,0,34},
  {284,42,42,10,1,31,33,34},
  {284,46,46,10,1,31,53,34},
  {129,12,12,20,2,31,0,34},
  {129,13,13,20,2,31,0,34},
  {60,12,12,10,2,31,0,34},
  {60,13,13,10,2,31,0,34},
  {60,14,14,10,2,31,0,34},
  {60,15,15,10,2,31,0,34},
  {61,15,15,10,2,31,44,34},
  {61,16,16,10,2,31,28,34},
  {129,14,14,10,2,31,0,34},
  {129,15,15,10,2,31,0,34},
  {60,22,22,20,3,31,0,34},
  {129,22,22,20,3,31,0,34},
  {60,23,23,10,3,31,0,34},
  {60,24,24,10,3,31,0,34},
  {61,24,24,10,3,31,0,34},
  {61,25,25,10,3,31,0,34},
  {61,27,27,10,3,31,46,34},
  {129,23,23,10,3,31,0,34},
  {129,24,24,10,3,31,0,34},
  {130,28,28,10,3,31,54,34},
  {60,35,35,20,4,31,0,34},
  {60,36,36,20,4,31,0,34},
  {61,35,35,20,4,31,0,34},
  {61,36,36,20,4,31,0,34},
  {61,37,37,10,4,31,0,34},
  {61,38,38,10,4,31,0,34},
  {130,42,42,10,4,31,33,34},
  {130,45,45,10,4,31,53,34},
  {17,15,15,10,0,31,0,35},
  {17,16,16,10,0,31,0,35},
  {20,15,15,10,0,15,0,35},
  {20,16,16,10,0,15,0,35},
  {20,17,17,10,0,15,0,35},
  {41,15,15,10,0,19,0,35},
  {41,16,16,10,0,19,0,35},
  {41,17,17,10,0,19,0,35},
  {42,15,15,10,0,19,0,35},
  {42,16,16,10,0,19,0,35},
  {42,17,17,10,0,19,0,35},
  {82,17,17,10,0,15,0,35},
  {82,42,42,10,0,31,18,35},
  {98,17,17,10,0,19,0,35},
  {98,43,43,10,0,31,28,35},
  {108,15,15,10,0,15,0,35},
  {108,16,16,10,0,15,0,35},
  {108,17,17,10,0,15,0,35},
  {246,17,17,10,0,15,0,35},
  {246,42,42,10,0,31,37,35},
  {307,43,43,10,0,27,55,35},
  {307,44,44,10,0,7,55,35},
  {313,46,46,10,0,31,56,35},
  {337,46,46,10,0,31,57,35},
  {356,45,45,10,0,15,24,35},
  {356,46,46,10,0,19,24,35},
  {364,17,17,10,0,19,0,35},
  {364,45,45,10,0,31,58,35},
  {375,44,44,10,0,31,59,35},
  {433,38,38,10,0,31,60,35},
  {74,15,15,20,0,31,0,36},
  {82,17,17,20,0,19,0,36},
  {22,44,44,10,0,31,61,36},
  {46,42,42,10,0,31,62,36},
  {74,16,16,10,0,31,0,36},
  {74,17,17,10,0,31,0,36},
  {76,16,16,10,0,15,0,36},
  {76,17,17,10,0,15,0,36},
  {80,45,45,10,0,31,46,36},
  {81,15,15,10,0,31,0,36},
  {81,16,16,10,0,31,0,36},
  {82,17,17,10,0,15,0,36},
  {126,17,17,10,0,15,0,36},
  {126,41,41,10,0,15,63,36},
  {202,16,16,10,0,19,0,36},
  {202,17,17,10,0,19,0,36},
  {202,41,41,10,0,19,63,36},
  {264,46,46,10,0,31,38,36},
  {288,47,47,10,0,31,64,36},
  {305,45,45,10,0,31,65,36},
  {335,43,43,10,0,19,48,36},
  {335,45,45,10,0,15,48,36},
  {363,44,44,10,0,19,66,36},
  {363,45,45,10,0,15,66,36},
  {436,45,45,10,0,15,67,36},
  {436,46,46,10,0,19,67,36},
  {234,17,17,20,0,19,0,37},
  {17,15,15,10,0,15,0,37},
  {17,16,16,10,0,15,0,37},
  {17,17,17,10,0,15,0,37},
  {20,15,15,10,0,19,0,37},
  {20,16,16,10,0,19,0,37},
  {20,17,17,10,0,19,0,37},
  {63,15,15,10,0,31,0,37},
  {63,16,16,10,0,31,0,37},
  {63,17,17,10,0,31,0,37},
  {77,42,42,10,0,31,37,37},
  {203,15,15,10,0,31,0,37},
  {203,16,16,10,0,31,0,37},
  {203,17,17,10,0,15,0,37},
  {203,40,40,10,0,15,18,37},
  {229,43,43,10,0,15,63,37},
  {229,44,44,10,0,19,63,37},
  {234,40,40,10,0,19,18,37},
  {234,41,41,10,0,19,62,37},
  {235,17,17,10,0,15,0,37},
  {235,41,41,10,0,15,62,37},
  {263,44,44,10,0,31,68,37},
  {270,42,42,10,0,31,69,37},
  {283,46,46,10,0,31,70,37},
  {310,45,45,10,0,31,71,37},
  {335,43,43,10,0,15,57,37},
  {335,45,45,10,0,19,57,37},
  {403,43,43,10,0,15,56,37},
  {403,44,44,10,0,19,56,37},
  {41,15,15,10,0,19,0,38},
  {41,16,16,10,0,19,0,38},
  {41,17,17,10,0,19,0,38},
  {79,15,15,10,0,31,0,38},
  {79,16,16,10,0,31,0,38},
  {79,17,17,10,0,31,0,38},
  {80,17,17,10,0,31,0,38},
  {80,37,37,10,0,31,46,38},
  {80,42,42,10,0,31,47,38},
  {84,15,15,10,0,15,0,38},
  {84,16,16,10,0,15,0,38},
  {84,17,17,10,0,15,0,38},
  {85,42,42,10,0,31,72,38},
  {98,15,15,10,0,31,0,38},
  {98,16,16,10,0,31,0,38},
  {98,17,17,10,0,31,0,38},
  {99,40,40,10,0,31,39,38},
  {179,43,43,10,0,31,61,38},
  {304,44,44,10,0,19,65,38},
  {304,45,45,10,0,15,65,38},
  {309,42,42,10,0,31,56,38},
  {310,37,37,10,0,31,60,38},
  {406,40,40,10,0,31,73,38},
  {443,44,44,10,0,31,74,38},
  {60,16,16,20,1,31,0,38},
  {129,16,16,20,1,31,0,38},
  {60,15,15,10,1,31,0,38},
  {61,16,16,10,1,31,0,38},
  {61,17,17,10,1,31,0,38},
  {129,15,15,10,1,31,0,38},
  {131,15,15,10,1,31,0,38},
  {131,16,16,10,1,31,0,38},
  {131,36,36,10,1,19,33,38},
  {131,37,37,10,1,15,33,38},
  {131,41,41,10,1,19,53,38},
  {131,42,42,10,1,15,53,38},
  {131,46,46,10,1,19,75,38},
  {131,47,47,10,1,15,75,38},
  {129,12,12,20,2,31,0,38},
  {98,13,13,10,2,31,0,38},
  {98,14,14,10,2,31,0,38},
  {98,15,15,10,2,31,0,38},
  {98,17,17,10,2,31,44,38},
  {98,18,18,10,2,31,28,38},
  {118,13,13,10,2,31,0,38},
  {118,14,14,10,2,31,0,38},
  {118,15,15,10,2,31,0,38},
  {129,13,13,10,2,31,0,38},
  {129,14,14,10,2,31,0,38},
  {118,22,22,20,3,31,0,38},
  {129,22,22,20,3,31,0,38},
  {98,22,22,10,3,31,0,38},
  {98,23,23,10,3,31,0,38},
  {98,24,24,10,3,31,0,38},
  {98,25,25,10,3,31,0,38},
  {99,26,26,10,3,31,46,38},
  {99,27,27,10,3,31,20,38},
  {118,23,23,10,3,31,0,38},
  {129,23,23,10,3,31,0,38},
  {99,38,38,10,4,31,0,38},
  {99,39,39,10,4,31,0,38},
  {118,35,35,10,4,31,0,38},
  {118,36,36,10,4,31,0,38},
  {118,37,37,10,4,31,0,38},
  {118,38,38,10,4,31,0,38},
  {119,35,35,10,4,31,0,38},
  {119,36,36,10,4,31,0,38},
  {119,37,37,10,4,31,0,38},
  {119,38,38,10,4,31,0,38},
  {341,46,46,10,4,31,76,38},
  {341,48,48,10,4,31,77,38},
  {29,15,15,20,0,15,0,39},
  {29,16,16,20,0,15,0,39},
  {29,17,17,20,0,15,0,39},
  {30,15,15,10,0,19,0,39},
  {30,16,16,10,0,19,0,39},
  {30,17,17,10,0,19,0,39},
  {33,15,15,10,0,19,0,39},
  {33,16,16,10,0,19,0,39},
  {33,17,17,10,0,19,0,39},
  {41,15,15,10,0,19,0,39},
  {41,16,16,10,0,19,0,39},
  {41,17,17,10,0,19,0,39},
  {42,17,17,10,0,19,0,39},
  {111,17,17,10,0,15,0,39},
  {111,41,41,10,0,31,37,39},
  {112,44,44,10,0,31,63,39},
  {128,15,15,10,0,15,0,39},
  {128,16,16,10,0,15,0,39},
  {128,17,17,10,0,15,0,39},
  {128,41,41,10,0,31,38,39},
  {228,42,42,10,0,31,30,39},
  {263,38,38,10,0,31,56,39},
  {285,45,45,10,0,31,78,39},
  {298,42,42,10,0,31,46,39},
  {324,46,46,10,0,7,51,39},
  {324,47,47,10,0,27,51,39},
  {332,42,42,10,0,31,24,39},
  {404,45,45,10,0,19,34,39},
  {404,46,46,10,0,15,34,39},
  {39,15,15,10,0,15,0,40},
  {39,16,16,10,0,15,0,40},
  {39,17,17,10,0,15,0,40},
  {46,15,15,10,0,15,0,40},
  {46,16,16,10,0,15,0,40},
  {46,17,17,10,0,15,0,40},
  {47,41,41,10,0,31,18,40},
  {70,46,46,10,0,31,49,40},
  {96,15,15,10,0,19,0,40},
  {96,17,17,10,0,19,0,40},
  {97,16,16,10,0,19,0,40},
  {97,17,17,10,0,19,0,40},
  {97,37,37,10,0,19,61,40},
  {100,42,42,10,0,31,63,40},
  {161,15,15,10,0,31,0,40},
  {161,16,16,10,0,31,0,40},
  {161,17,17,10,0,31,0,40},
  {162,42,42,10,0,31,38,40},
  {198,15,15,10,0,19,0,40},
  {198,16,16,10,0,19,0,40},
  {198,17,17,10,0,31,0,40},
  {198,37,37,10,0,15,61,40},
  {355,38,38,10,0,31,26,40},
  {358,46,46,10,0,15,68,40},
  {358,47,47,10,0,19,68,40},
  {371,44,44,10,0,19,35,40},
  {371,45,45,10,0,15,35,40},
  {417,47,47,10,0,31,56,40},
  {419,44,44,10,0,31,33,40},
  {118,15,15,20,1,31,0,40},
  {129,15,15,20,1,31,0,40},
  {129,16,16,20,1,31,0,40},
  {118,16,16,10,1,31,0,40},
  {118,17,17,10,1,31,0,40},
  {119,42,42,10,1,31,45,40},
  {129,7,7,10,1,31,0,40},
  {129,17,17,10,1,31,0,40},
  {198,47,47,10,1,31,33,40},
  {355,48,48,10,1,31,66,40},
  {129,14,14,30,2,31,0,40},
  {129,15,15,30,2,31,0,40},
  {129,12,12,20,2,31,0,40},
  {129,13,13,20,2,31,0,40},
  {118,17,17,10,2,31,44,40},
  {119,17,17,10,2,31,28,40},
  {118,22,22,20,3,31,0,40},
  {129,22,22,20,3,31,0,40},
  {118,23,23,10,3,31,0,40},
  {118,24,24,10,3,31,0,40},
  {119,24,24,10,3,31,0,40},
  {119,25,25,10,3,31,0,40},
  {119,27,27,10,3,31,79,40},
  {129,23,23,10,3,31,0,40},
  {129,24,24,10,3,31,0,40},
  {147,29,29,10,3,31,33,40},
  {118,35,35,20,4,31,0,40},
  {119,35,35,20,4,31,0,40},
  {118,36,36,10,4,31,0,40},
  {118,37,37,10,4,31,0,40},
  {119,36,36,10,4,31,0,40},
  {119,37,37,10,4,31,0,40},
  {147,36,36,10,4,31,0,40},
  {147,37,37,10,4,31,0,40},
  {148,42,42,10,4,31,76,40},
  {148,45,45,10,4,31,77,40},
  {22,15,15,10,0,19,0,41},
  {22,16,16,10,0,19,0,41},
  {22,17,17,10,0,19,0,41},
  {55,45,45,10,0,31,28,41},
  {66,16,16,10,0,15,0,41},
  {66,17,17,10,0,15,0,41},
  {67,17,17,10,0,31,0,41},
  {67,40,40,10,0,31,37,41},
  {69,41,41,10,0,31,62,41},
  {81,15,15,10,0,31,0,41},
  {81,16,16,10,0,31,0,41},
  {81,17,17,10,0,31,0,41},
  {95,15,15,10,0,31,0,41},
  {95,16,16,10,0,31,0,41},
  {95,17,17,10,0,19,0,41},
  {99,48,48,10,0,31,33,41},
  {115,15,15,10,0,15,0,41},
  {115,17,17,10,0,15,0,41},
  {286,46,46,10,0,31,41,41},
  {308,44,44,10,0,31,24,41},
  {310,41,41,10,0,31,18,41},
  {314,46,46,10,0,31,56,41},
  {338,45,45,10,0,23,80,41},
  {338,46,46,10,0,11,80,41},
  {451,44,44,10,0,15,26,41},
  {451,45,45,10,0,19,26,41},
  {55,17,17,20,0,19,0,42},
  {194,15,15,20,0,19,0,42},
  {21,15,15,10,0,15,0,42},
  {21,16,16,10,0,15,0,42},
  {21,17,17,10,0,15,0,42},
  {54,15,15,10,0,19,0,42},
  {54,16,16,10,0,19,0,42},
  {55,40,40,10,0,31,37,42},
  {83,15,15,10,0,15,0,42},
  {83,16,16,10,0,15,0,42},
  {83,17,17,10,0,15,0,42},
  {83,41,41,10,0,31,62,42},
  {84,45,45,10,0,31,29,42},
  {132,17,17,10,0,15,0,42},
  {132,41,41,10,0,31,76,42},
  {161,15,15,10,0,15,0,42},
  {161,16,16,10,0,15,0,42},
  {161,17,17,10,0,15,0,42},
  {162,37,37,10,0,31,36,42},
  {194,16,16,10,0,19,0,42},
  {194,17,17,10,0,19,0,42},
  {195,16,16,10,0,19,0,42},
  {195,17,17,10,0,19,0,42},
  {271,47,47,10,0,31,21,42},
  {283,40,40,10,0,31,81,42},
  {372,46,46,10,0,31,32,42},
  {417,43,43,10,0,31,49,42},
  {418,44,44,10,0,19,66,42},
  {418,45,45,10,0,15,66,42},
  {60,16,16,20,1,31,0,42},
  {194,16,16,20,1,31,0,42},
  {54,16,16,10,1,31,0,42},
  {54,17,17,10,1,31,0,42},
  {55,37,37,10,1,31,45,42},
  {55,45,45,10,1,31,79,42},
  {60,15,15,10,1,31,0,42},
  {194,15,15,10,1,31,0,42},
  {195,16,16,10,1,31,0,42},
  {195,17,17,10,1,31,0,42},
  {195,37,37,10,1,31,28,42},
  {129,12,12,20,2,31,0,42},
  {129,13,13,20,2,31,0,42},
  {60,12,12,10,2,31,0,42},
  {60,13,13,10,2,31,0,42},
  {60,14,14,10,2,31,0,42},
  {60,15,15,10,2,31,0,42},
  {61,17,17,10,2,31,44,42},
  {61,18,18,10,2,31,28,42},
  {129,14,14,10,2,31,0,42},
  {129,15,15,10,2,31,0,42},
  {60,22,22,30,3,31,0,42},
  {60,23,23,20,3,31,0,42},
  {60,24,24,20,3,31,0,42},
  {61,23,23,10,3,31,0,42},
  {61,24,24,10,3,31,0,42},
  {61,25,25,10,3,31,0,42},
  {341,26,26,10,3,31,33,42},
  {341,28,28,10,3,31,53,42},
  {60,35,35,20,4,31,0,42},
  {60,36,36,20,4,31,0,42},
  {61,35,35,20,4,31,0,42},
  {61,36,36,20,4,31,0,42},
  {60,37,37,10,4,31,0,42},
  {61,37,37,10,4,31,0,42},
  {130,44,44,10,4,11,79,42},
  {130,45,45,10,4,23,79,42},
  {130,47,47,10,4,11,82,42},
  {130,48,48,10,4,23,82,42},
  {21,14,14,30,0,14,0,0},
  {41,14,14,30,0,18,0,0},
  {56,15,15,30,0,29,0,0},
  {179,13,13,30,0,31,0,0},
  {21,14,14,20,0,13,0,0},
  {41,14,14,20,0,17,0,0},
  {179,15,15,20,0,30,0,0},
  {264,14,14,20,0,29,2,0},
  {264,15,15,20,0,30,2,0},
  {399,14,14,20,0,29,1,0},
  {399,15,15,20,0,30,1,0},
  {21,16,16,10,0,15,0,0},
  {41,16,16,10,0,19,0,0},
  {293,13,13,10,0,31,2,0},
  {293,14,14,10,0,30,2,0},
  {293,15,15,10,0,29,2,0},
  {418,13,13,10,0,31,1,0},
  {418,14,14,10,0,30,1,0},
  {418,15,15,10,0,29,1,0},
  {180,15,15,5,0,31,0,0},
  {180,17,17,5,0,31,0,0},
  {118,15,25,60,1,31,0,0},
  {118,10,20,30,1,31,0,0},
  {119,15,25,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {118,10,10,15,2,31,0,0},
  {118,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {118,40,40,70,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {119,40,40,10,4,31,0,0},
  {21,13,14,50,6,31,0,0},
  {214,13,14,30,6,31,0,0},
  {190,13,14,20,6,31,0,0},
  {21,15,16,80,7,31,0,0},
  {190,15,16,20,7,31,0,0},
  {41,13,13,30,0,31,0,10},
  {41,15,15,30,0,31,0,10},
  {66,14,14,20,0,31,0,10},
  {183,13,13,20,0,31,3,10},
  {183,15,15,20,0,31,3,10},
  {296,14,14,20,0,31,2,10},
  {433,14,14,20,0,31,1,10},
  {19,14,14,10,0,31,0,10},
  {359,13,13,10,0,31,2,10},
  {359,15,15,10,0,31,2,10},
  {436,13,13,10,0,31,1,10},
  {436,15,15,10,0,31,1,10},
  {74,14,14,5,0,31,0,10},
  {19,16,16,4,0,31,0,10},
  {183,15,15,1,0,31,0,10},
  {118,15,25,60,1,31,0,10},
  {118,10,20,30,1,31,0,10},
  {119,15,25,10,1,31,0,10},
  {129,10,10,85,2,31,0,10},
  {118,10,10,15,2,31,0,10},
  {118,20,20,60,3,31,0,10},
  {129,20,20,40,3,31,0,10},
  {118,40,40,70,4,31,0,10},
  {129,40,40,20,4,31,0,10},
  {119,40,40,10,4,31,0,10},
  {41,15,15,30,0,31,0,11},
  {41,17,17,30,0,31,0,11},
  {19,16,16,20,0,31,0,11},
  {296,16,16,20,0,31,2,11},
  {433,16,16,20,0,31,1,11},
  {66,16,16,10,0,31,0,11},
  {359,15,15,10,0,31,2,11},
  {359,17,17,10,0,31,2,11},
  {436,15,15,10,0,31,1,11},
  {436,17,17,10,0,31,1,11},
  {20,16,16,5,0,31,0,11},
  {74,16,16,5,0,31,0,11},
  {118,15,25,60,1,31,0,11},
  {118,10,20,30,1,31,0,11},
  {119,15,25,10,1,31,0,11},
  {129,10,10,85,2,31,0,11},
  {118,10,10,15,2,31,0,11},
  {118,20,20,60,3,31,0,11},
  {129,20,20,40,3,31,0,11},
  {118,40,40,70,4,31,0,11},
  {129,40,40,20,4,31,0,11},
  {119,40,40,10,4,31,0,11},
  {236,10,10,100,13,31,0,11},
  {66,13,13,30,0,31,0,43},
  {74,13,13,30,0,31,0,43},
  {74,15,15,20,0,31,0,43},
  {296,15,15,20,0,31,2,43},
  {359,13,13,20,0,31,2,43},
  {433,15,15,20,0,31,1,43},
  {436,13,13,20,0,31,1,43},
  {19,14,14,10,0,31,0,43},
  {41,14,14,5,0,31,0,43},
  {66,15,15,5,0,31,0,43},
  {67,32,32,30,0,31,0,44},
  {75,31,31,30,0,31,0,44},
  {74,31,31,20,0,31,0,44},
  {296,31,31,20,0,31,2,44},
  {433,31,31,20,0,31,1,44},
  {20,30,30,10,0,31,0,44},
  {359,31,31,10,0,31,2,44},
  {359,32,32,10,0,31,2,44},
  {436,31,31,10,0,31,1,44},
  {436,32,32,10,0,31,1,44},
  {42,30,30,5,0,31,0,44},
  {66,28,28,5,0,31,0,44},
  {118,15,25,60,1,31,0,44},
  {118,20,30,30,1,31,0,44},
  {119,20,30,10,1,31,0,44},
  {129,10,10,85,2,31,0,44},
  {118,10,10,15,2,31,0,44},
  {118,20,20,60,3,31,0,44},
  {129,20,20,40,3,31,0,44},
  {118,40,40,70,4,31,0,44},
  {129,40,40,20,4,31,0,44},
  {119,40,40,10,4,31,0,44},
  {180,15,15,30,0,31,0,0},
  {203,15,15,30,0,31,0,0},
  {17,17,17,25,0,7,0,0},
  {17,17,17,20,0,11,0,0},
  {164,17,17,20,0,19,0,0},
  {264,17,17,20,0,31,2,0},
  {293,15,15,20,0,31,2,0},
  {399,17,17,20,0,31,1,0},
  {418,15,15,20,0,31,1,0},
  {48,15,15,10,0,19,0,0},
  {179,15,15,10,0,15,0,0},
  {48,16,16,5,0,7,0,0},
  {48,17,17,5,0,19,0,0},
  {179,16,16,5,0,19,0,0},
  {180,16,16,5,0,11,0,0},
  {180,17,17,5,0,11,0,0},
  {129,15,25,60,1,31,0,0},
  {129,10,20,30,1,31,0,0},
  {129,5,15,9,1,31,0,0},
  {129,50,50,1,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {60,10,10,15,2,31,0,0},
  {60,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {60,40,40,80,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {163,15,16,50,6,31,0,0},
  {204,15,16,30,6,31,0,0},
  {102,15,16,20,6,31,0,0},
  {163,17,18,65,7,31,0,0},
  {102,17,18,20,7,31,0,0},
  {48,17,18,15,7,31,0,0},
  {129,10,20,60,1,31,0,0},
  {129,5,15,30,1,31,0,0},
  {130,10,20,10,1,31,0,0},
  {129,10,10,100,2,31,0,0},
  {129,20,20,90,3,31,0,0},
  {130,20,20,10,3,31,0,0},
  {129,40,40,70,4,31,0,0},
  {130,40,40,30,4,31,0,0},
  {163,14,16,50,6,31,0,0},
  {204,14,16,30,6,31,0,0},
  {102,14,16,20,6,31,0,0},
  {163,17,19,65,7,31,0,0},
  {102,17,19,20,7,31,0,0},
  {48,17,19,15,7,31,0,0},
  {130,30,30,100,12,31,0,0},
  {100,23,23,255,12,31,0,0},
  {101,23,23,255,12,31,0,0},
  {74,21,21,255,12,31,0,0},
  {109,21,21,255,12,31,0,0},
  {70,22,22,30,0,31,0,0},
  {114,23,23,30,0,31,0,0},
  {69,22,22,20,0,31,0,0},
  {264,22,22,20,0,31,2,0},
  {399,22,22,20,0,31,1,0},
  {108,24,24,10,0,31,0,0},
  {293,22,22,10,0,31,2,0},
  {293,23,23,10,0,31,2,0},
  {418,22,22,10,0,31,1,0},
  {418,23,23,10,0,31,1,0},
  {70,24,24,5,0,31,0,0},
  {108,26,26,5,0,31,0,0},
  {60,20,30,60,1,31,0,0},
  {60,15,25,30,1,31,0,0},
  {61,20,30,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {60,10,10,15,2,31,0,0},
  {223,10,10,15,2,31,3,0},
  {223,20,20,65,3,31,3,0},
  {60,20,20,55,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {223,20,20,5,3,31,0,0},
  {223,40,40,90,4,31,3,0},
  {60,40,40,70,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {223,40,40,10,4,31,0,0},
  {21,21,22,50,6,31,0,0},
  {214,21,22,30,6,31,0,0},
  {190,21,22,20,6,31,0,0},
  {21,23,24,80,7,31,0,0},
  {190,23,24,20,7,31,0,0},
  {42,22,22,30,0,31,0,10},
  {220,21,21,30,0,31,0,10},
  {41,22,22,20,0,29,0,10},
  {225,22,22,20,0,30,0,10},
  {296,22,22,20,0,31,2,10},
  {433,22,22,20,0,31,1,10},
  {220,23,23,10,0,31,0,10},
  {359,21,21,10,0,31,2,10},
  {359,22,22,10,0,31,2,10},
  {436,21,21,10,0,31,1,10},
  {436,22,22,10,0,31,1,10},
  {41,22,22,5,0,23,0,10},
  {124,22,22,5,0,31,0,10},
  {42,22,22,30,0,31,0,11},
  {220,21,21,30,0,31,0,11},
  {41,22,22,20,0,29,0,11},
  {225,22,22,20,0,30,0,11},
  {296,22,22,20,0,31,2,11},
  {433,22,22,20,0,31,1,11},
  {220,23,23,10,0,31,0,11},
  {359,21,21,10,0,31,2,11},
  {359,22,22,10,0,31,2,11},
  {436,21,21,10,0,31,1,11},
  {436,22,22,10,0,31,1,11},
  {41,22,22,5,0,23,0,11},
  {124,22,22,5,0,31,0,11},
  {42,23,23,30,0,31,0,12},
  {220,22,22,30,0,31,0,12},
  {41,23,23,20,0,29,0,12},
  {225,23,23,20,0,30,0,12},
  {296,23,23,20,0,31,2,12},
  {433,23,23,20,0,31,1,12},
  {220,24,24,10,0,31,0,12},
  {359,22,22,10,0,31,2,12},
  {359,23,23,10,0,31,2,12},
  {436,22,22,10,0,31,1,12},
  {436,23,23,10,0,31,1,12},
  {41,23,23,5,0,23,0,12},
  {124,23,23,5,0,31,0,12},
  {42,23,23,30,0,31,0,27},
  {220,22,22,30,0,31,0,27},
  {41,23,23,20,0,29,0,27},
  {225,23,23,20,0,30,0,27},
  {296,23,23,20,0,31,2,27},
  {433,23,23,20,0,31,1,27},
  {220,24,24,10,0,31,0,27},
  {359,22,22,10,0,31,2,27},
  {359,23,23,10,0,31,2,27},
  {436,22,22,10,0,31,1,27},
  {436,23,23,10,0,31,1,27},
  {41,23,23,5,0,23,0,27},
  {124,23,23,5,0,31,0,27},
  {129,10,20,60,1,31,0,0},
  {129,5,15,30,1,31,0,0},
  {129,2,10,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {60,10,10,15,2,31,0,0},
  {60,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {60,40,40,80,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {85,30,100,100,15,31,83,0},
  {129,10,20,60,1,31,0,0},
  {129,5,15,30,1,31,0,0},
  {147,5,15,10,1,31,0,0},
  {129,10,10,100,2,31,0,0},
  {129,20,20,90,3,31,0,0},
  {147,20,20,10,3,31,0,0},
  {129,40,40,60,4,31,0,0},
  {147,40,40,30,4,31,0,0},
  {148,40,40,10,4,31,0,0},
  {147,15,15,100,13,31,0,0},
  {147,15,15,100,13,31,84,0},
  {333,23,23,40,0,31,3,0},
  {74,23,23,30,0,31,0,0},
  {75,23,23,30,0,31,0,0},
  {75,24,24,20,0,30,0,0},
  {207,24,24,20,0,29,0,0},
  {264,24,24,20,0,31,2,0},
  {293,23,23,20,0,31,2,0},
  {399,24,24,20,0,31,1,0},
  {418,23,23,20,0,31,1,0},
  {216,20,20,10,0,30,0,0},
  {231,20,20,10,0,29,0,0},
  {75,25,25,5,0,31,0,0},
  {75,27,27,5,0,29,0,0},
  {227,27,27,5,0,30,0,0},
  {129,15,25,60,1,31,0,0},
  {129,10,20,30,1,31,0,0},
  {129,2,10,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {60,10,10,15,2,31,0,0},
  {60,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {60,40,40,80,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {21,23,24,50,6,31,0,0},
  {190,23,24,20,6,31,0,0},
  {214,23,24,15,6,31,0,0},
  {214,23,25,15,6,31,0,0},
  {21,26,27,80,7,31,0,0},
  {190,26,27,20,7,31,0,0},
  {19,2,2,30,0,19,0,0},
  {21,2,2,30,0,15,0,0},
  {74,3,3,30,0,31,0,0},
  {403,2,2,30,0,31,1,0},
  {19,2,2,20,0,31,0,0},
  {312,2,2,20,0,31,2,0},
  {74,2,2,10,0,31,0,0},
  {311,2,2,10,0,31,2,0},
  {311,3,3,10,0,31,2,0},
  {403,3,3,10,0,31,1,0},
  {19,4,4,5,0,31,0,0},
  {21,3,3,5,0,15,0,0},
  {74,3,3,5,0,19,0,0},
  {21,2,3,50,6,31,0,0},
  {214,2,3,30,6,31,0,0},
  {190,2,3,20,6,31,0,0},
  {21,4,5,80,7,31,0,0},
  {190,4,5,20,7,31,0,0},
  {41,23,23,30,0,31,0,45},
  {74,23,23,30,0,31,0,45},
  {75,25,25,20,0,31,0,45},
  {296,25,25,20,0,31,2,45},
  {359,23,23,20,0,31,2,45},
  {433,25,25,20,0,31,1,45},
  {436,23,23,20,0,31,1,45},
  {202,20,20,10,0,31,0,45},
  {42,23,23,5,0,31,0,45},
  {202,25,25,5,0,31,0,45},
  {129,10,20,60,1,31,0,45},
  {129,5,15,30,1,31,0,45},
  {129,2,10,10,1,31,0,45},
  {129,10,10,85,2,31,0,45},
  {118,10,10,15,2,31,0,45},
  {118,20,20,60,3,31,0,45},
  {129,20,20,40,3,31,0,45},
  {118,40,40,70,4,31,0,45},
  {129,40,40,20,4,31,0,45},
  {119,40,40,10,4,31,0,45},
  {41,2,2,30,0,31,0,46},
  {74,3,3,30,0,31,0,46},
  {74,2,2,20,0,31,0,46},
  {206,2,2,20,0,31,3,46},
  {206,3,3,20,0,31,3,46},
  {296,2,2,20,0,31,2,46},
  {433,2,2,20,0,31,1,46},
  {74,4,4,10,0,31,0,46},
  {359,2,2,10,0,31,2,46},
  {359,3,3,10,0,31,2,46},
  {436,2,2,10,0,31,1,46},
  {436,3,3,10,0,31,1,46},
  {41,3,3,5,0,31,0,46},
  {41,4,4,4,0,31,0,46},
  {206,4,4,1,0,31,0,46},
  {129,10,20,60,1,31,0,46},
  {129,5,15,30,1,31,0,46},
  {129,2,10,10,1,31,0,46},
  {129,10,10,85,2,31,0,46},
  {118,10,10,15,2,31,0,46},
  {118,20,20,60,3,31,0,46},
  {129,20,20,40,3,31,0,46},
  {118,40,40,70,4,31,0,46},
  {129,40,40,20,4,31,0,46},
  {119,40,40,10,4,31,0,46},
  {206,4,8,90,5,31,0,46},
  {74,8,14,10,5,31,0,46},
  {20,28,28,30,0,19,0,0},
  {20,28,28,30,0,30,0,0},
  {28,28,28,30,0,29,0,0},
  {84,28,28,30,0,15,0,0},
  {77,32,32,20,0,31,0,0},
  {264,32,32,20,0,31,2,0},
  {293,28,28,20,0,31,2,0},
  {399,32,32,20,0,31,1,0},
  {418,28,28,20,0,31,1,0},
  {20,30,30,10,0,17,0,0},
  {84,30,30,10,0,13,0,0},
  {84,30,30,10,0,30,0,0},
  {195,30,30,10,0,17,0,0},
  {20,30,30,5,0,15,0,0},
  {24,30,30,5,0,30,0,0},
  {85,30,30,5,0,13,0,0},
  {195,30,30,5,0,18,0,0},
  {72,30,30,60,1,31,0,0},
  {72,25,25,30,1,31,0,0},
  {73,30,30,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {72,10,10,15,2,31,0,0},
  {129,20,20,40,3,31,0,0},
  {72,20,20,30,3,31,0,0},
  {170,20,20,20,3,31,0,0},
  {90,20,20,10,3,31,0,0},
  {170,40,40,40,4,31,0,0},
  {90,40,40,30,4,31,0,0},
  {73,40,40,20,4,31,0,0},
  {171,40,40,10,4,31,0,0},
  {163,28,29,50,6,31,0,0},
  {204,28,29,30,6,31,0,0},
  {102,28,29,20,6,31,0,0},
  {163,31,32,50,7,31,0,0},
  {165,31,32,30,7,30,0,0},
  {167,31,32,30,7,29,0,0},
  {102,31,32,20,7,31,0,0},
  {20,28,28,30,0,29,0,0},
  {24,28,28,30,0,30,0,0},
  {84,28,28,30,0,15,0,0},
  {195,28,28,30,0,19,0,0},
  {195,30,30,25,0,18,0,0},
  {20,30,30,20,0,14,0,0},
  {84,30,30,20,0,13,0,0},
  {195,30,30,20,0,17,0,0},
  {264,30,30,20,0,31,2,0},
  {293,28,28,20,0,31,2,0},
  {399,30,30,20,0,31,1,0},
  {418,28,28,20,0,31,1,0},
  {20,30,30,10,0,29,0,0},
  {20,30,30,10,0,18,0,0},
  {84,30,30,10,0,14,0,0},
  {28,30,30,5,0,29,0,0},
  {77,32,32,5,0,31,0,0},
  {85,30,30,5,0,14,0,0},
  {72,20,20,60,1,31,0,0},
  {370,20,20,60,1,31,3,0},
  {72,15,15,30,1,31,0,0},
  {73,20,20,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {72,10,10,15,2,31,0,0},
  {129,20,20,40,3,31,0,0},
  {72,20,20,30,3,31,0,0},
  {170,20,20,20,3,31,0,0},
  {90,20,20,10,3,31,0,0},
  {170,40,40,40,4,31,0,0},
  {90,40,40,30,4,31,0,0},
  {73,40,40,20,4,31,0,0},
  {171,40,40,10,4,31,0,0},
  {163,28,29,50,6,31,0,0},
  {204,28,29,30,6,31,0,0},
  {102,28,29,20,6,31,0,0},
  {163,31,32,50,7,31,0,0},
  {165,31,32,30,7,30,0,0},
  {167,31,32,30,7,29,0,0},
  {102,31,32,20,7,31,0,0},
  {20,22,22,30,0,31,0,0},
  {41,22,22,30,0,31,0,0},
  {42,22,22,20,0,31,0,0},
  {296,22,22,20,0,31,2,0},
  {359,22,22,20,0,31,2,0},
  {433,22,22,20,0,31,1,0},
  {436,22,22,20,0,31,1,0},
  {79,21,21,10,0,31,0,0},
  {19,20,20,5,0,31,0,0},
  {79,23,23,5,0,31,0,0},
  {118,20,20,60,1,31,0,0},
  {79,20,20,30,1,31,0,0},
  {119,20,20,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {118,10,10,15,2,31,0,0},
  {118,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {118,40,40,70,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {119,40,40,10,4,31,0,0},
  {77,40,40,30,0,31,0,0},
  {114,39,39,30,0,31,0,0},
  {217,40,40,20,0,30,0,0},
  {232,40,40,20,0,29,0,0},
  {264,40,40,20,0,31,2,0},
  {399,40,40,20,0,31,1,0},
  {78,42,42,10,0,15,0,0},
  {215,42,42,10,0,19,0,0},
  {293,39,39,10,0,31,2,0},
  {293,40,40,10,0,31,2,0},
  {418,39,39,10,0,31,1,0},
  {418,40,40,10,0,31,1,0},
  {78,41,41,5,0,19,0,0},
  {78,43,43,5,0,19,0,0},
  {84,41,41,5,0,15,0,0},
  {85,43,43,5,0,15,0,0},
  {60,40,40,60,1,31,0,0},
  {60,35,35,30,1,31,0,0},
  {61,40,40,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {60,10,10,15,2,31,0,0},
  {60,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {60,40,40,80,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {214,39,40,50,6,31,0,0},
  {190,39,40,30,6,31,0,0},
  {177,39,40,20,6,31,0,0},
  {214,41,43,50,7,31,0,0},
  {190,41,43,30,7,31,0,0},
  {177,41,43,20,7,31,0,0},
  {95,42,42,30,0,31,0,10},
  {217,44,44,30,0,30,0,10},
  {232,44,44,30,0,29,0,10},
  {296,43,43,20,0,31,2,10},
  {433,43,43,20,0,31,1,10},
  {75,43,43,10,0,31,0,10},
  {216,43,43,10,0,30,0,10},
  {231,43,43,10,0,29,0,10},
  {359,42,42,10,0,31,2,10},
  {359,44,44,10,0,31,2,10},
  {436,42,42,10,0,31,1,10},
  {436,44,44,10,0,31,1,10},
  {42,45,45,5,0,31,0,10},
  {75,41,41,5,0,31,0,10},
  {75,42,42,5,0,31,0,10},
  {246,20,20,4,0,31,0,10},
  {246,15,15,1,0,31,0,10},
  {119,30,40,60,1,31,0,10},
  {119,35,45,30,1,31,0,10},
  {118,30,40,9,1,31,0,10},
  {119,50,50,1,1,31,0,10},
  {129,10,10,85,2,31,0,10},
  {118,10,10,15,2,31,0,10},
  {129,20,20,40,3,31,0,10},
  {118,20,20,30,3,31,0,10},
  {119,20,20,20,3,31,0,10},
  {129,20,20,10,3,15,0,10},
  {130,20,20,10,3,19,0,10},
  {130,40,40,50,4,31,0,10},
  {119,40,40,30,4,15,0,10},
  {130,40,40,30,4,19,0,10},
  {119,40,40,20,4,31,0,10},
  {195,45,45,20,0,31,0,47},
  {215,48,48,20,0,31,0,47},
  {55,48,48,10,0,31,0,47},
  {195,45,45,10,0,15,0,47},
  {200,45,45,10,0,19,0,47},
  {216,46,46,10,0,30,0,47},
  {217,48,48,10,0,30,0,47},
  {217,50,50,10,0,30,0,47},
  {231,46,46,10,0,29,0,47},
  {232,48,48,10,0,29,0,47},
  {232,50,50,10,0,29,0,47},
  {296,48,48,10,0,31,2,47},
  {296,50,50,10,0,31,2,47},
  {359,46,46,10,0,31,2,47},
  {359,48,48,10,0,31,2,47},
  {433,48,48,10,0,31,1,47},
  {433,50,50,10,0,31,1,47},
  {436,46,46,10,0,31,1,47},
  {436,48,48,10,0,31,1,47},
  {42,48,48,5,0,31,0,47},
  {246,20,20,4,0,31,0,47},
  {246,15,15,1,0,31,0,47},
  {119,30,40,60,1,31,0,47},
  {119,35,45,30,1,31,0,47},
  {118,30,40,10,1,31,0,47},
  {129,10,10,85,2,31,0,47},
  {118,10,10,15,2,31,0,47},
  {118,20,20,60,3,31,0,47},
  {129,20,20,40,3,31,0,47},
  {118,40,40,70,4,31,0,47},
  {129,40,40,20,4,31,0,47},
  {119,40,40,10,4,31,0,47},
  {195,45,45,30,0,31,0,3},
  {208,48,48,20,0,31,0,3},
  {55,48,48,10,0,31,0,3},
  {195,45,45,10,0,15,0,3},
  {200,45,45,10,0,19,0,3},
  {217,47,47,10,0,30,0,3},
  {217,48,48,10,0,30,0,3},
  {232,47,47,10,0,29,0,3},
  {232,48,48,10,0,29,0,3},
  {296,47,47,10,0,31,2,3},
  {296,48,48,10,0,31,2,3},
  {359,45,45,10,0,31,2,3},
  {359,48,48,10,0,31,2,3},
  {433,47,47,10,0,31,1,3},
  {433,48,48,10,0,31,1,3},
  {436,45,45,10,0,31,1,3},
  {436,48,48,10,0,31,1,3},
  {42,48,48,5,0,31,0,3},
  {246,20,20,4,0,31,0,3},
  {246,15,15,1,0,31,0,3},
  {119,30,40,60,1,31,0,3},
  {119,35,45,30,1,31,0,3},
  {118,30,40,10,1,31,0,3},
  {129,10,10,85,2,31,0,3},
  {118,10,10,15,2,31,0,3},
  {118,20,20,60,3,31,0,3},
  {129,20,20,40,3,31,0,3},
  {118,40,40,70,4,31,0,3},
  {129,40,40,20,4,31,0,3},
  {119,40,40,10,4,31,0,3},
  {195,45,45,30,0,15,0,4},
  {200,45,45,30,0,19,0,4},
  {55,48,48,20,0,31,0,4},
  {216,46,46,10,0,30,0,4},
  {217,47,47,10,0,30,0,4},
  {217,48,48,10,0,30,0,4},
  {231,46,46,10,0,29,0,4},
  {232,47,47,10,0,29,0,4},
  {232,48,48,10,0,29,0,4},
  {296,47,47,10,0,31,2,4},
  {296,48,48,10,0,31,2,4},
  {359,45,45,10,0,31,2,4},
  {359,46,46,10,0,31,2,4},
  {433,47,47,10,0,31,1,4},
  {433,48,48,10,0,31,1,4},
  {436,45,45,10,0,31,1,4},
  {436,46,46,10,0,31,1,4},
  {42,48,48,5,0,31,0,4},
  {195,45,45,5,0,31,0,4},
  {247,30,30,5,0,30,0,4},
  {247,45,45,5,0,29,0,4},
  {246,20,20,4,0,31,0,4},
  {246,15,15,1,0,31,0,4},
  {55,48,48,30,0,31,0,19},
  {215,50,50,20,0,31,0,19},
  {217,47,47,20,0,30,0,19},
  {232,47,47,20,0,29,0,19},
  {296,47,47,20,0,31,2,19},
  {433,47,47,20,0,31,1,19},
  {195,45,45,10,0,31,0,19},
  {200,45,45,10,0,19,0,19},
  {359,45,45,10,0,31,2,19},
  {359,48,48,10,0,31,2,19},
  {436,45,45,10,0,31,1,19},
  {436,48,48,10,0,31,1,19},
  {42,48,48,5,0,31,0,19},
  {246,20,20,4,0,31,0,19},
  {246,15,15,1,0,31,0,19},
  {119,30,40,60,1,31,0,19},
  {119,35,45,30,1,31,0,19},
  {118,30,40,10,1,31,0,19},
  {129,10,10,85,2,31,0,19},
  {118,10,10,15,2,31,0,19},
  {118,20,20,60,3,31,0,19},
  {129,20,20,40,3,31,0,19},
  {118,40,40,70,4,31,0,19},
  {129,40,40,20,4,31,0,19},
  {119,40,40,10,4,31,0,19},
  {42,51,51,30,0,31,0,48},
  {95,48,48,30,0,31,0,48},
  {296,48,48,20,0,31,2,48},
  {433,48,48,20,0,31,1,48},
  {42,48,48,10,0,31,0,48},
  {216,48,48,10,0,30,0,48},
  {217,50,50,10,0,30,0,48},
  {231,48,48,10,0,29,0,48},
  {232,50,50,10,0,29,0,48},
  {359,48,48,10,0,31,2,48},
  {359,51,51,10,0,31,2,48},
  {436,48,48,10,0,31,1,48},
  {436,51,51,10,0,31,1,48},
  {55,51,51,5,0,31,0,48},
  {246,20,20,4,0,31,0,48},
  {246,15,15,1,0,31,0,48},
  {214,42,44,50,6,31,0,48},
  {190,42,44,30,6,31,0,48},
  {177,42,44,20,6,31,0,48},
  {214,45,48,50,7,31,0,48},
  {190,45,48,30,7,31,0,48},
  {177,45,48,20,7,31,0,48},
  {77,42,42,30,0,31,0,9},
  {114,41,41,30,0,31,0,9},
  {217,42,42,20,0,30,0,9},
  {232,42,42,20,0,29,0,9},
  {264,42,42,20,0,31,2,9},
  {399,42,42,20,0,31,1,9},
  {78,44,44,10,0,31,0,9},
  {293,41,41,10,0,31,2,9},
  {293,42,42,10,0,31,2,9},
  {418,41,41,10,0,31,1,9},
  {418,42,42,10,0,31,1,9},
  {84,41,41,5,0,15,0,9},
  {85,43,43,5,0,15,0,9},
  {215,41,41,5,0,19,0,9},
  {215,43,43,5,0,19,0,9},
  {61,30,40,60,1,31,0,9},
  {61,35,45,30,1,31,0,9},
  {60,30,40,9,1,31,0,9},
  {61,48,48,1,1,31,0,9},
  {129,10,10,85,2,31,0,9},
  {60,10,10,15,2,31,0,9},
  {60,20,20,60,3,31,0,9},
  {129,20,20,40,3,31,0,9},
  {60,40,40,80,4,31,0,9},
  {129,40,40,20,4,31,0,9},
  {214,39,40,50,6,31,0,9},
  {190,39,40,30,6,31,0,9},
  {177,39,40,20,6,31,0,9},
  {214,41,43,50,7,31,0,9},
  {190,41,43,30,7,31,0,9},
  {177,41,43,20,7,31,0,9},
  {55,48,48,20,0,31,0,49},
  {215,45,45,20,0,31,0,49},
  {217,47,47,20,0,30,0,49},
  {232,47,47,20,0,29,0,49},
  {296,47,47,20,0,31,2,49},
  {433,47,47,20,0,31,1,49},
  {55,48,48,10,0,15,0,49},
  {195,45,45,10,0,31,0,49},
  {200,48,48,10,0,19,0,49},
  {359,45,45,10,0,31,2,49},
  {359,48,48,10,0,31,2,49},
  {436,45,45,10,0,31,1,49},
  {436,48,48,10,0,31,1,49},
  {42,48,48,5,0,31,0,49},
  {195,45,45,5,0,15,0,49},
  {200,45,45,5,0,19,0,49},
  {246,30,30,5,0,31,0,49},
  {246,20,20,4,0,31,0,49},
  {246,15,15,1,0,31,0,49},
  {119,30,40,60,1,31,0,49},
  {119,35,45,30,1,31,0,49},
  {118,30,40,10,1,31,0,49},
  {129,10,10,85,2,31,0,49},
  {118,10,10,15,2,31,0,49},
  {118,20,20,60,3,31,0,49},
  {129,20,20,40,3,31,0,49},
  {118,40,40,70,4,31,0,49},
  {129,40,40,20,4,31,0,49},
  {119,40,40,10,4,31,0,49},
  {146,50,50,100,12,31,0,49},
  {42,32,32,30,0,31,0,10},
  {75,32,32,30,0,31,0,10},
  {217,33,33,20,0,30,0,10},
  {232,33,33,20,0,29,0,10},
  {296,33,33,20,0,31,2,10},
  {359,32,32,20,0,31,2,10},
  {433,33,33,20,0,31,1,10},
  {436,32,32,20,0,31,1,10},
  {95,34,34,10,0,31,0,10},
  {95,36,36,5,0,31,0,10},
  {111,35,35,5,0,31,0,10},
  {42,32,32,30,0,31,0,3},
  {75,32,32,30,0,31,0,3},
  {217,33,33,20,0,30,0,3},
  {232,33,33,20,0,29,0,3},
  {296,33,33,20,0,31,2,3},
  {359,32,32,20,0,31,2,3},
  {433,33,33,20,0,31,1,3},
  {436,32,32,20,0,31,1,3},
  {95,34,34,10,0,31,0,3},
  {95,36,36,5,0,31,0,3},
  {111,35,35,5,0,31,0,3},
  {42,32,32,30,0,31,0,4},
  {75,32,32,30,0,31,0,4},
  {217,33,33,20,0,30,0,4},
  {232,33,33,20,0,29,0,4},
  {296,33,33,20,0,31,2,4},
  {359,32,32,20,0,31,2,4},
  {433,33,33,20,0,31,1,4},
  {436,32,32,20,0,31,1,4},
  {95,34,34,10,0,31,0,4},
  {95,36,36,5,0,31,0,4},
  {111,35,35,5,0,31,0,4},
  {74,24,32,90,5,31,0,4},
  {75,30,33,10,5,31,0,4},
  {243,40,40,25,9,31,85,13},
  {244,40,40,25,9,31,85,13},
  {380,35,35,25,9,29,86,13},
  {381,35,35,25,9,30,86,13},
  {483,1,1,100,12,31,87,0},
  {484,1,1,100,12,31,87,0},
  {487,1,1,100,12,31,87,0},
  {383,50,50,100,12,30,0,50},
  {382,50,50,100,12,29,0,51},
  {384,50,50,100,12,31,0,52},
  {72,35,35,60,1,31,0,0},
  {72,30,30,30,1,31,0,0},
  {73,35,35,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {72,10,10,15,2,31,0,0},
  {129,20,20,40,3,31,0,0},
  {72,20,20,30,3,31,0,0},
  {170,20,20,20,3,31,0,0},
  {90,20,20,10,3,31,0,0},
  {170,40,40,40,4,31,0,0},
  {90,40,40,30,4,31,0,0},
  {73,40,40,20,4,31,0,0},
  {171,40,40,10,4,31,0,0},
  {163,2,3,50,6,31,0,0},
  {204,2,3,30,6,31,0,0},
  {265,2,3,20,6,31,0,0},
  {163,5,6,50,7,31,0,0},
  {165,5,6,30,7,30,0,0},
  {167,5,6,30,7,29,0,0},
  {265,5,6,20,7,31,0,0},
  {1,5,5,100,13,31,88,0},
  {4,5,5,100,13,31,88,0},
  {7,5,5,100,13,31,88,0},
  {261,2,2,40,0,31,3,0},
  {16,2,2,30,0,15,0,0},
  {19,2,2,30,0,31,0,0},
  {163,2,2,30,0,19,0,0},
  {19,3,3,20,0,19,0,0},
  {161,3,3,20,0,15,0,0},
  {311,2,2,20,0,31,2,0},
  {312,3,3,20,0,31,2,0},
  {403,2,2,20,0,31,1,0},
  {403,3,3,20,0,31,1,0},
  {16,3,3,10,0,15,0,0},
  {163,3,3,10,0,19,0,0},
  {16,4,4,5,0,15,0,0},
  {19,6,6,5,0,19,0,0},
  {162,6,6,5,0,15,0,0},
  {163,4,4,5,0,19,0,0},
  {163,2,3,50,6,31,0,0},
  {204,2,3,30,6,31,0,0},
  {265,2,3,20,6,31,0,0},
  {163,5,6,50,7,31,0,0},
  {165,5,6,30,7,30,0,0},
  {167,5,6,30,7,29,0,0},
  {265,5,6,20,7,31,0,0},
  {60,10,10,60,1,31,0,0},
  {60,5,5,30,1,31,0,0},
  {61,10,10,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {60,10,10,15,2,31,0,0},
  {60,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {60,40,40,80,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {163,3,4,50,6,31,0,0},
  {204,3,4,30,6,31,0,0},
  {265,3,4,20,6,31,0,0},
  {163,5,7,50,7,31,0,0},
  {165,5,7,30,7,30,0,0},
  {167,5,7,30,7,29,0,0},
  {265,5,7,20,7,31,0,0},
  {19,3,3,30,0,31,0,0},
  {21,3,3,30,0,15,0,0},
  {19,5,5,20,0,19,0,0},
  {21,5,5,20,0,15,0,0},
  {264,5,5,20,0,31,2,0},
  {293,3,3,20,0,31,2,0},
  {399,5,5,20,0,31,1,0},
  {418,3,3,20,0,31,1,0},
  {19,4,4,10,0,19,0,0},
  {84,4,4,10,0,15,0,0},
  {19,7,7,5,0,19,0,0},
  {22,7,7,5,0,15,0,0},
  {77,6,6,5,0,31,0,0},
  {60,10,10,60,1,31,0,0},
  {60,5,5,30,1,31,0,0},
  {61,10,10,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {60,10,10,15,2,31,0,0},
  {60,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {60,40,40,80,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {163,3,4,50,6,31,0,0},
  {204,3,4,30,6,31,0,0},
  {265,3,4,20,6,31,0,0},
  {163,5,7,50,7,31,0,0},
  {165,5,7,30,7,30,0,0},
  {167,5,7,30,7,29,0,0},
  {265,5,7,20,7,31,0,0},
  {163,3,3,50,0,18,0,53},
  {10,3,3,30,0,13,0,53},
  {13,3,3,30,0,10,0,53},
  {16,3,3,30,0,5,0,53},
  {16,3,3,30,0,11,0,53},
  {163,3,3,30,0,17,0,53},
  {165,3,3,30,0,6,0,53},
  {167,3,3,30,0,17,0,53},
  {11,5,5,20,0,5,0,53},
  {14,5,5,20,0,14,0,53},
  {16,3,3,20,0,6,0,53},
  {16,5,5,20,0,9,0,53},
  {163,5,5,20,0,17,0,53},
  {311,3,3,20,0,31,2,53},
  {312,5,5,20,0,31,2,53},
  {403,3,3,20,0,31,1,53},
  {403,5,5,20,0,31,1,53},
  {164,7,7,14,0,18,0,53},
  {13,3,3,10,0,6,0,53},
  {13,5,5,10,0,18,0,53},
  {14,3,3,10,0,18,0,53},
  {15,7,7,10,0,6,0,53},
  {16,7,7,10,0,10,0,53},
  {163,5,5,10,0,18,0,53},
  {12,7,7,5,0,13,0,53},
  {12,8,8,5,0,13,0,53},
  {17,7,7,5,0,5,0,53},
  {17,7,7,5,0,11,0,53},
  {164,7,7,5,0,17,0,53},
  {164,8,8,5,0,17,0,53},
  {166,7,7,5,0,6,0,53},
  {168,7,7,5,0,17,0,53},
  {15,10,10,4,0,18,0,53},
  {17,10,10,4,0,9,0,53},
  {164,10,10,4,0,17,0,53},
  {165,10,10,4,0,10,0,53},
  {166,10,10,4,0,6,0,53},
  {167,10,10,4,0,5,0,53},
  {10,4,4,1,0,13,0,53},
  {13,4,4,1,0,30,0,53},
  {14,7,7,1,0,18,0,53},
  {167,4,4,1,0,17,0,53},
  {163,3,4,50,6,31,0,53},
  {204,3,4,30,6,31,0,53},
  {265,3,4,20,6,31,0,53},
  {163,5,7,50,7,31,0,53},
  {165,5,7,30,7,30,0,53},
  {167,5,7,30,7,29,0,53},
  {265,5,7,20,7,31,0,53},
  {163,3,3,50,0,18,0,54},
  {10,3,3,30,0,13,0,54},
  {13,3,3,30,0,10,0,54},
  {16,3,3,30,0,5,0,54},
  {16,3,3,30,0,11,0,54},
  {163,3,3,30,0,17,0,54},
  {165,3,3,30,0,6,0,54},
  {167,3,3,30,0,17,0,54},
  {11,5,5,20,0,13,0,54},
  {14,5,5,20,0,14,0,54},
  {16,3,3,20,0,6,0,54},
  {163,5,5,20,0,17,0,54},
  {311,3,3,20,0,31,2,54},
  {312,5,5,20,0,31,2,54},
  {403,3,3,20,0,31,1,54},
  {403,5,5,20,0,31,1,54},
  {164,7,7,14,0,18,0,54},
  {13,3,3,10,0,6,0,54},
  {13,5,5,10,0,18,0,54},
  {14,3,3,10,0,18,0,54},
  {15,7,7,10,0,6,0,54},
  {16,7,7,10,0,10,0,54},
  {163,5,5,10,0,18,0,54},
  {12,7,7,5,0,5,0,54},
  {12,8,8,5,0,5,0,54},
  {16,7,7,5,0,9,0,54},
  {16,8,8,5,0,9,0,54},
  {17,7,7,5,0,5,0,54},
  {17,7,7,5,0,11,0,54},
  {164,7,7,5,0,17,0,54},
  {164,8,8,5,0,17,0,54},
  {166,7,7,5,0,6,0,54},
  {168,7,7,5,0,17,0,54},
  {15,10,10,4,0,18,0,54},
  {17,10,10,4,0,9,0,54},
  {164,10,10,4,0,17,0,54},
  {165,10,10,4,0,10,0,54},
  {166,10,10,4,0,6,0,54},
  {167,10,10,4,0,5,0,54},
  {10,4,4,1,0,13,0,54},
  {13,4,4,1,0,30,0,54},
  {14,7,7,1,0,18,0,54},
  {167,4,4,1,0,17,0,54},
  {163,3,4,50,6,31,0,54},
  {204,3,4,30,6,31,0,54},
  {265,3,4,20,6,31,0,54},
  {163,5,7,50,7,31,0,54},
  {165,5,7,30,7,30,0,54},
  {167,5,7,30,7,29,0,54},
  {265,5,7,20,7,31,0,54},
  {163,3,3,60,0,19,0,0},
  {10,3,3,40,0,13,0,0},
  {13,3,3,40,0,14,0,0},
  {401,3,3,40,0,31,3,0},
  {11,5,5,20,0,13,0,0},
  {14,5,5,20,0,14,0,0},
  {163,5,5,20,0,19,0,0},
  {322,5,5,20,0,31,2,0},
  {325,3,3,20,0,31,2,0},
  {406,3,3,20,0,31,1,0},
  {455,5,5,20,0,31,1,0},
  {164,7,7,15,0,19,0,0},
  {11,3,3,10,0,13,0,0},
  {12,7,7,10,0,5,0,0},
  {14,3,3,10,0,14,0,0},
  {15,7,7,10,0,6,0,0},
  {16,3,3,10,0,15,0,0},
  {17,7,7,9,0,11,0,0},
  {16,7,7,5,0,11,0,0},
  {25,4,4,5,0,31,0,0},
  {17,7,7,4,0,7,0,0},
  {25,7,7,1,0,15,0,0},
  {163,3,4,55,6,31,0,0},
  {273,3,4,30,6,29,0,0},
  {285,3,4,30,6,30,0,0},
  {165,3,4,10,6,30,0,0},
  {167,3,4,10,6,29,0,0},
  {273,3,4,5,6,30,0,0},
  {285,3,4,5,6,29,0,0},
  {163,5,7,50,7,31,0,0},
  {273,5,7,30,7,29,0,0},
  {285,5,7,30,7,30,0,0},
  {166,5,7,10,7,30,0,0},
  {168,5,7,10,7,29,0,0},
  {164,5,7,5,7,31,0,0},
  {273,5,7,5,7,30,0,0},
  {285,5,7,5,7,29,0,0},
  {163,3,5,50,6,31,0,0},
  {204,3,5,30,6,31,0,0},
  {265,3,5,20,6,31,0,0},
  {163,7,9,80,7,31,0,0},
  {265,7,9,20,7,31,0,0},
  {265,5,9,65,8,31,0,0},
  {396,5,9,30,8,31,0,0},
  {396,8,12,5,8,31,0,0},
  {178,16,100,100,15,31,89,0},
  {138,20,20,100,13,31,90,55},
  {140,20,20,100,13,31,91,55},
  {142,20,20,100,13,31,92,55},
  {345,20,20,100,13,31,93,55},
  {347,20,20,100,13,31,94,55},
  {408,20,20,100,13,31,95,55},
  {410,20,20,100,13,31,96,55},
  {316,5,5,40,0,30,3,0},
  {343,5,5,40,0,29,3,0},
  {19,5,5,30,0,31,0,0},
  {21,5,5,30,0,15,0,0},
  {41,5,5,30,0,19,0,0},
  {19,8,8,25,0,17,0,0},
  {21,8,8,25,0,13,0,0},
  {23,8,8,20,0,30,0,0},
  {311,5,5,20,0,31,2,0},
  {312,8,8,20,0,31,2,0},
  {403,5,5,20,0,31,1,0},
  {403,8,8,20,0,31,1,0},
  {39,6,6,10,0,31,0,0},
  {19,8,8,5,0,18,0,0},
  {19,10,10,5,0,29,0,0},
  {21,8,8,5,0,14,0,0},
  {24,10,10,5,0,30,0,0},
  {163,6,7,50,6,31,0,0},
  {204,6,7,30,6,31,0,0},
  {265,6,7,20,6,31,0,0},
  {163,9,10,80,7,31,0,0},
  {265,9,10,20,7,31,0,0},
  {41,6,6,30,0,31,0,10},
  {74,8,8,30,0,31,0,10},
  {27,8,8,20,0,29,0,10},
  {41,8,8,20,0,30,0,10},
  {296,8,8,20,0,31,2,10},
  {433,8,8,20,0,31,1,10},
  {46,12,12,10,0,31,0,10},
  {359,6,6,10,0,31,2,10},
  {359,8,8,10,0,31,2,10},
  {436,6,6,10,0,31,1,10},
  {436,8,8,10,0,31,1,10},
  {28,10,10,5,0,29,0,10},
  {35,8,8,5,0,31,0,10},
  {74,10,10,5,0,30,0,10},
  {41,6,6,30,0,31,0,3},
  {74,8,8,30,0,31,0,3},
  {27,8,8,20,0,29,0,3},
  {41,8,8,20,0,30,0,3},
  {296,8,8,20,0,31,2,3},
  {433,8,8,20,0,31,1,3},
  {46,12,12,10,0,31,0,3},
  {359,6,6,10,0,31,2,3},
  {359,8,8,10,0,31,2,3},
  {436,6,6,10,0,31,1,3},
  {436,8,8,10,0,31,1,3},
  {28,10,10,5,0,29,0,3},
  {35,8,8,5,0,31,0,3},
  {74,10,10,5,0,30,0,3},
  {60,35,35,60,1,31,0,56},
  {129,30,30,30,1,31,0,56},
  {129,35,35,10,1,31,0,56},
  {129,10,10,100,2,31,0,56},
  {129,20,20,70,3,31,0,56},
  {60,20,20,30,3,31,0,56},
  {60,40,40,100,4,31,0,56},
  {19,5,5,30,0,15,0,0},
  {19,5,5,30,0,18,0,0},
  {21,5,5,30,0,29,0,0},
  {21,5,5,30,0,14,0,0},
  {41,5,5,30,0,19,0,0},
  {19,8,8,25,0,17,0,0},
  {21,8,8,25,0,13,0,0},
  {23,8,8,20,0,30,0,0},
  {264,8,8,20,0,31,2,0},
  {293,5,5,20,0,31,2,0},
  {399,8,8,20,0,31,1,0},
  {418,5,5,20,0,31,1,0},
  {39,6,6,10,0,31,0,0},
  {19,8,8,5,0,18,0,0},
  {19,10,10,5,0,29,0,0},
  {21,8,8,5,0,14,0,0},
  {24,10,10,5,0,30,0,0},
  {118,10,10,60,1,31,0,0},
  {118,5,5,30,1,31,0,0},
  {119,10,10,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {118,10,10,15,2,31,0,0},
  {118,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {118,40,40,70,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {119,40,40,10,4,31,0,0},
  {163,6,7,50,6,31,0,0},
  {204,6,7,30,6,31,0,0},
  {265,6,7,20,6,31,0,0},
  {163,9,10,80,7,31,0,0},
  {265,9,10,20,7,31,0,0},
  {118,10,10,60,1,31,0,0},
  {118,5,5,30,1,31,0,0},
  {119,10,10,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {118,10,10,15,2,31,0,0},
  {118,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {118,40,40,70,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {119,40,40,10,4,31,0,0},
  {163,11,13,50,6,31,0,0},
  {204,11,13,30,6,31,0,0},
  {415,11,13,20,6,31,0,0},
  {163,14,16,80,7,31,0,0},
  {415,14,16,20,7,31,0,0},
  {69,8,8,35,0,11,0,0},
  {43,10,10,30,0,19,0,0},
  {48,8,8,30,0,19,0,0},
  {69,8,8,30,0,7,0,0},
  {69,10,10,30,0,7,0,0},
  {191,10,10,30,0,11,0,0},
  {63,9,9,20,0,31,0,0},
  {264,9,9,20,0,31,2,0},
  {399,9,9,20,0,31,1,0},
  {70,12,12,10,0,31,0,0},
  {293,8,8,10,0,31,2,0},
  {293,10,10,10,0,31,2,0},
  {418,8,8,10,0,31,1,0},
  {418,10,10,10,0,31,1,0},
  {48,8,8,5,0,7,0,0},
  {49,14,14,5,0,19,0,0},
  {69,8,8,5,0,19,0,0},
  {70,14,14,5,0,15,0,0},
  {118,10,10,60,1,31,0,0},
  {118,5,5,30,1,31,0,0},
  {119,10,10,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {118,10,10,15,2,31,0,0},
  {118,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {118,40,40,70,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {119,40,40,10,4,31,0,0},
  {16,8,8,50,0,11,0,0},
  {16,8,8,30,0,7,0,0},
  {43,10,10,30,0,19,0,0},
  {48,8,8,30,0,19,0,0},
  {69,10,10,30,0,15,0,0},
  {48,8,8,20,0,7,0,0},
  {49,8,8,20,0,19,0,0},
  {264,8,8,20,0,31,2,0},
  {399,8,8,20,0,31,1,0},
  {427,8,8,20,0,31,3,0},
  {427,10,10,20,0,31,3,0},
  {63,9,9,10,0,31,0,0},
  {293,8,8,10,0,31,2,0},
  {293,10,10,10,0,31,2,0},
  {418,8,8,10,0,31,1,0},
  {418,10,10,10,0,31,1,0},
  {17,10,10,5,0,15,0,0},
  {69,14,14,5,0,19,0,0},
  {70,10,10,5,0,19,0,0},
  {70,14,14,5,0,15,0,0},
  {118,10,10,60,1,31,0,0},
  {118,5,5,30,1,31,0,0},
  {119,10,10,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {118,10,10,15,2,31,0,0},
  {118,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {118,40,40,70,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {119,40,40,10,4,31,0,0},
  {163,10,11,50,6,31,0,0},
  {204,10,11,30,6,31,0,0},
  {415,10,11,20,6,31,0,0},
  {163,13,14,80,7,31,0,0},
  {415,13,14,20,7,31,0,0},
  {415,10,14,65,8,31,0,0},
  {287,10,14,30,8,31,0,0},
  {287,15,18,5,8,31,0,0},
  {245,40,40,100,12,31,0,0},
  {42,38,38,20,0,19,0,10},
  {42,39,39,20,0,19,0,10},
  {47,38,38,20,0,15,0,10},
  {67,39,39,20,0,15,0,10},
  {359,38,38,20,0,31,2,10},
  {436,38,38,20,0,31,1,10},
  {42,38,38,10,0,31,0,10},
  {47,38,38,10,0,19,0,10},
  {53,38,38,10,0,14,0,10},
  {57,38,38,10,0,13,0,10},
  {82,40,40,10,0,31,0,10},
  {132,39,39,10,0,31,0,10},
  {296,39,39,10,0,31,2,10},
  {296,40,40,10,0,31,2,10},
  {433,39,39,10,0,31,1,10},
  {433,40,40,10,0,31,1,10},
  {101,40,40,5,0,31,0,10},
  {202,37,37,5,0,31,0,10},
  {53,39,39,4,0,30,0,10},
  {57,39,39,4,0,29,0,10},
  {67,40,40,4,0,31,0,10},
  {67,39,39,1,0,19,0,10},
  {67,40,40,1,0,19,0,10},
  {82,39,39,1,0,15,0,10},
  {132,40,40,1,0,15,0,10},
  {54,40,40,60,1,31,0,10},
  {54,35,35,30,1,31,0,10},
  {55,40,40,10,1,31,0,10},
  {129,10,10,100,2,31,0,10},
  {60,20,20,45,3,31,0,10},
  {118,20,20,30,3,31,0,10},
  {129,20,20,15,3,31,0,10},
  {60,20,20,10,3,19,0,10},
  {118,20,20,10,3,15,0,10},
  {60,40,40,40,4,31,0,10},
  {60,40,40,30,4,19,0,10},
  {61,40,40,30,4,15,0,10},
  {130,40,40,30,4,31,0,10},
  {74,22,24,90,5,31,0,10},
  {75,26,30,10,5,31,0,10},
  {47,40,40,20,0,31,0,3},
  {64,42,42,20,0,31,0,3},
  {42,41,41,10,0,31,0,3},
  {67,39,39,10,0,31,0,3},
  {82,41,41,10,0,31,0,3},
  {132,42,42,10,0,31,0,3},
  {296,41,41,10,0,31,2,3},
  {296,42,42,10,0,31,2,3},
  {359,39,39,10,0,31,2,3},
  {359,41,41,10,0,31,2,3},
  {433,41,41,10,0,31,1,3},
  {433,42,42,10,0,31,1,3},
  {436,39,39,10,0,31,1,3},
  {436,41,41,10,0,31,1,3},
  {42,41,41,5,0,19,0,3},
  {42,42,42,5,0,19,0,3},
  {67,41,41,5,0,15,0,3},
  {67,42,42,5,0,15,0,3},
  {101,41,41,5,0,31,0,3},
  {202,42,42,5,0,31,0,3},
  {54,40,40,60,1,31,0,3},
  {54,35,35,30,1,31,0,3},
  {55,40,40,10,1,31,0,3},
  {129,10,10,100,2,31,0,3},
  {60,20,20,45,3,31,0,3},
  {118,20,20,30,3,31,0,3},
  {129,20,20,15,3,31,0,3},
  {60,20,20,10,3,19,0,3},
  {118,20,20,10,3,15,0,3},
  {60,40,40,40,4,31,0,3},
  {60,40,40,30,4,19,0,3},
  {61,40,40,30,4,15,0,3},
  {130,40,40,30,4,31,0,3},
  {47,45,45,20,0,31,0,11},
  {64,46,46,20,0,31,0,11},
  {296,45,45,20,0,31,2,11},
  {433,45,45,20,0,31,1,11},
  {42,47,47,10,0,31,0,11},
  {67,45,45,10,0,31,0,11},
  {82,45,45,10,0,31,0,11},
  {132,45,45,10,0,31,0,11},
  {359,45,45,10,0,31,2,11},
  {359,47,47,10,0,31,2,11},
  {436,45,45,10,0,31,1,11},
  {436,47,47,10,0,31,1,11},
  {47,47,47,5,0,31,0,11},
  {82,47,47,5,0,31,0,11},
  {101,46,46,5,0,31,0,11},
  {202,49,49,5,0,31,0,11},
  {54,40,40,60,1,31,0,11},
  {54,35,35,30,1,31,0,11},
  {55,40,40,10,1,31,0,11},
  {129,10,10,100,2,31,0,11},
  {60,20,20,45,3,31,0,11},
  {118,20,20,30,3,31,0,11},
  {129,20,20,15,3,31,0,11},
  {60,20,20,10,3,19,0,11},
  {118,20,20,10,3,15,0,11},
  {60,40,40,40,4,31,0,11},
  {60,40,40,30,4,19,0,11},
  {61,40,40,30,4,15,0,11},
  {130,40,40,30,4,31,0,11},
  {74,22,24,90,5,31,0,11},
  {75,26,30,10,5,31,0,11},
  {150,70,70,100,12,31,0,11},
  {43,13,13,60,0,17,0,0},
  {16,13,13,30,0,15,0,0},
  {43,13,13,30,0,18,0,0},
  {52,13,13,30,0,18,0,0},
  {69,13,13,30,0,15,0,0},
  {16,14,14,20,0,13,0,0},
  {52,14,14,20,0,14,0,0},
  {69,14,14,20,0,19,0,0},
  {311,13,13,20,0,31,2,0},
  {312,14,14,20,0,31,2,0},
  {403,13,13,20,0,31,1,0},
  {403,14,14,20,0,31,1,0},
  {16,15,15,10,0,15,0,0},
  {44,15,15,10,0,19,0,0},
  {63,12,12,5,0,31,0,0},
  {63,14,14,5,0,31,0,0},
  {163,11,13,50,6,31,0,0},
  {204,11,13,30,6,31,0,0},
  {415,11,13,20,6,31,0,0},
  {163,14,16,80,7,31,0,0},
  {415,14,16,20,7,31,0,0},
  {25,2,100,100,15,31,97,57},
  {252,5,5,100,13,31,98,58},
  {255,5,5,100,13,31,98,58},
  {258,5,5,100,13,31,98,58},
  {374,31,100,100,15,31,99,58},
  {43,13,13,60,0,17,0,0},
  {16,13,13,30,0,15,0,0},
  {43,13,13,30,0,18,0,0},
  {52,13,13,30,0,18,0,0},
  {69,13,13,30,0,15,0,0},
  {16,14,14,20,0,13,0,0},
  {52,14,14,20,0,14,0,0},
  {69,14,14,20,0,19,0,0},
  {264,14,14,20,0,31,2,0},
  {293,13,13,20,0,31,2,0},
  {399,14,14,20,0,31,1,0},
  {418,13,13,20,0,31,1,0},
  {81,15,15,10,0,31,0,0},
  {63,12,12,5,0,31,0,0},
  {63,14,14,5,0,31,0,0},
  {54,10,10,60,1,31,0,0},
  {54,5,5,30,1,31,0,0},
  {55,10,10,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {60,10,10,15,2,31,0,0},
  {60,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {60,40,40,80,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {163,11,13,50,6,31,0,0},
  {204,11,13,30,6,31,0,0},
  {415,11,13,20,6,31,0,0},
  {163,14,16,80,7,31,0,0},
  {415,14,16,20,7,31,0,0},
  {72,35,35,60,1,31,0,0},
  {278,35,35,60,1,31,3,0},
  {72,30,30,30,1,31,0,0},
  {73,35,35,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {72,10,10,15,2,31,0,0},
  {129,20,20,40,3,31,0,0},
  {72,20,20,30,3,31,0,0},
  {170,20,20,20,3,31,0,0},
  {90,20,20,10,3,31,0,0},
  {170,40,40,40,4,31,0,0},
  {90,40,40,30,4,31,0,0},
  {73,40,40,20,4,31,0,0},
  {171,40,40,10,4,31,0,0},
  {50,24,37,90,5,31,0,0},
  {213,32,35,10,5,31,0,0},
  {21,11,13,50,6,31,0,0},
  {214,11,13,30,6,31,0,0},
  {415,11,13,20,6,31,0,0},
  {21,14,16,80,7,31,0,0},
  {415,14,16,20,7,31,0,0},
  {72,35,35,60,1,31,0,59},
  {278,35,35,60,1,31,3,59},
  {72,30,30,30,1,31,0,59},
  {73,35,35,10,1,31,0,59},
  {129,10,10,85,2,31,0,59},
  {72,10,10,15,2,31,0,59},
  {129,20,20,40,3,31,0,59},
  {72,20,20,30,3,31,0,59},
  {129,20,20,25,3,31,3,59},
  {170,20,20,20,3,31,0,59},
  {90,20,20,10,3,31,0,59},
  {129,40,40,100,4,31,3,59},
  {170,40,40,40,4,31,0,59},
  {90,40,40,30,4,31,0,59},
  {73,40,40,20,4,31,0,59},
  {171,40,40,10,4,31,0,59},
  {19,15,15,30,0,31,0,0},
  {96,14,14,30,0,31,0,0},
  {403,15,15,30,0,31,1,0},
  {81,15,15,20,0,31,0,0},
  {312,15,15,20,0,31,2,0},
  {96,16,16,10,0,31,0,0},
  {97,16,16,10,0,31,0,0},
  {311,14,14,10,0,31,2,0},
  {311,15,15,10,0,31,2,0},
  {403,14,14,10,0,31,1,0},
  {21,13,14,50,6,31,0,0},
  {214,13,14,30,6,31,0,0},
  {415,13,14,20,6,31,0,0},
  {21,15,16,80,7,31,0,0},
  {415,15,16,20,7,31,0,0},
  {143,50,50,100,10,31,0,0},
  {50,15,15,30,0,31,0,0},
  {50,17,17,30,0,31,0,0},
  {50,19,19,20,0,31,0,0},
  {296,19,19,20,0,31,2,0},
  {433,19,19,20,0,31,1,0},
  {50,13,13,10,0,31,0,0},
  {359,15,15,10,0,31,2,0},
  {359,17,17,10,0,31,2,0},
  {436,15,15,10,0,31,1,0},
  {436,17,17,10,0,31,1,0},
  {51,19,19,5,0,31,0,0},
  {51,24,24,4,0,31,0,0},
  {51,29,29,1,0,31,0,0},
  {111,1,100,100,15,31,100,0},
  {19,15,15,40,0,18,0,0},
  {19,13,13,30,0,30,0,0},
  {19,15,15,30,0,29,0,0},
  {21,15,15,30,0,14,0,0},
  {56,13,13,30,0,29,0,0},
  {20,13,13,20,0,19,0,0},
  {21,13,13,20,0,15,0,0},
  {264,13,13,20,0,31,2,0},
  {302,13,13,20,0,29,3,0},
  {302,15,15,20,0,29,3,0},
  {303,13,13,20,0,30,3,0},
  {303,15,15,20,0,30,3,0},
  {399,13,13,20,0,31,1,0},
  {19,15,15,10,0,17,0,0},
  {20,15,15,10,0,15,0,0},
  {293,13,13,10,0,31,2,0},
  {293,15,15,10,0,31,2,0},
  {418,13,13,10,0,31,1,0},
  {418,15,15,10,0,31,1,0},
  {20,15,15,5,0,19,0,0},
  {20,15,15,5,0,30,0,0},
  {22,15,15,5,0,15,0,0},
  {57,15,15,5,0,29,0,0},
  {118,15,15,60,1,31,0,0},
  {118,10,10,30,1,31,0,0},
  {119,15,15,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {118,10,10,15,2,31,0,0},
  {118,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {118,40,40,70,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {119,40,40,10,4,31,0,0},
  {21,16,16,30,0,15,0,0},
  {100,17,17,30,0,31,0,0},
  {195,16,16,30,0,19,0,0},
  {20,16,16,20,0,31,0,0},
  {264,16,16,20,0,31,2,0},
  {399,16,16,20,0,31,1,0},
  {22,18,18,10,0,15,0,0},
  {195,18,18,10,0,19,0,0},
  {293,16,16,10,0,31,2,0},
  {293,17,17,10,0,31,2,0},
  {418,16,16,10,0,31,1,0},
  {418,17,17,10,0,31,1,0},
  {20,18,18,5,0,23,0,0},
  {125,15,15,5,0,31,0,0},
  {125,18,18,5,0,11,0,0},
  {118,15,15,60,1,31,0,0},
  {118,10,10,30,1,31,0,0},
  {119,15,15,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {118,10,10,15,2,31,0,0},
  {118,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {118,40,40,70,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {119,40,40,10,4,31,0,0},
  {145,50,50,100,12,31,101,0},
  {74,10,10,30,0,31,0,10},
  {104,10,10,30,0,31,0,10},
  {66,12,12,20,0,31,0,10},
  {296,12,12,20,0,31,2,10},
  {359,10,10,20,0,31,2,10},
  {433,12,12,20,0,31,1,10},
  {436,10,10,20,0,31,1,10},
  {41,8,8,10,0,31,0,10},
  {67,14,14,5,0,31,0,10},
  {104,13,13,5,0,31,0,10},
  {74,12,12,30,0,31,0,11},
  {104,12,12,30,0,31,0,11},
  {95,16,16,20,0,31,0,11},
  {296,16,16,20,0,31,2,11},
  {359,12,12,20,0,31,2,11},
  {433,16,16,20,0,31,1,11},
  {436,12,12,20,0,31,1,11},
  {41,10,10,10,0,31,0,11},
  {105,14,14,5,0,31,0,11},
  {115,14,14,5,0,31,0,11},
  {74,12,16,90,5,31,0,11},
  {74,17,21,10,5,31,0,11},
  {82,19,100,100,15,31,102,0},
  {17,17,17,35,0,13,0,0},
  {17,19,19,30,0,15,0,0},
  {52,17,17,30,0,30,0,0},
  {93,19,19,30,0,19,0,0},
  {164,17,17,30,0,17,0,0},
  {63,15,15,20,0,31,0,0},
  {312,15,15,20,0,31,2,0},
  {403,15,15,20,0,31,1,0},
  {37,18,18,10,0,14,0,0},
  {58,18,18,10,0,13,0,0},
  {164,18,18,10,0,19,0,0},
  {311,17,17,10,0,31,2,0},
  {311,19,19,10,0,31,2,0},
  {403,17,17,10,0,31,1,0},
  {403,19,19,10,0,31,1,0},
  {17,17,17,5,0,14,0,0},
  {37,17,17,5,0,18,0,0},
  {58,17,17,5,0,17,0,0},
  {64,15,15,5,0,31,0,0},
  {163,16,17,50,6,31,0,0},
  {204,16,17,30,6,31,0,0},
  {415,16,17,20,6,31,0,0},
  {163,18,19,80,7,31,0,0},
  {415,18,19,20,7,31,0,0},
  {19,17,17,30,0,29,0,0},
  {21,17,17,30,0,15,0,0},
  {52,17,17,30,0,30,0,0},
  {198,17,17,30,0,19,0,0},
  {37,18,18,20,0,30,0,0},
  {58,18,18,20,0,29,0,0},
  {311,17,17,20,0,31,2,0},
  {312,18,18,20,0,31,2,0},
  {403,17,17,20,0,31,1,0},
  {403,18,18,20,0,31,1,0},
  {20,19,19,10,0,31,0,0},
  {19,15,15,5,0,7,0,0},
  {19,19,19,5,0,13,0,0},
  {37,15,15,5,0,10,0,0},
  {53,19,19,5,0,30,0,0},
  {58,15,15,5,0,9,0,0},
  {198,19,19,5,0,17,0,0},
  {228,15,15,5,0,19,0,0},
  {21,15,17,50,6,31,0,0},
  {214,15,17,30,6,31,0,0},
  {415,15,17,20,6,31,0,0},
  {21,18,20,80,7,31,0,0},
  {415,18,20,20,7,31,0,0},
  {88,20,20,60,1,31,0,0},
  {88,15,15,30,1,31,0,0},
  {89,15,15,10,1,31,0,0},
  {21,15,17,50,6,31,0,0},
  {214,15,17,30,6,31,0,0},
  {415,15,17,20,6,31,0,0},
  {21,18,20,80,7,31,0,0},
  {415,18,20,20,7,31,0,0},
  {122,15,15,100,13,31,103,60},
  {133,15,15,100,13,31,104,60},
  {137,15,15,100,13,31,105,60},
  {22,27,27,30,0,15,0,0},
  {88,26,26,30,0,31,0,0},
  {88,27,27,30,0,19,0,0},
  {88,28,28,20,0,31,0,0},
  {312,28,28,20,0,31,2,0},
  {403,28,28,20,0,31,1,0},
  {22,29,29,10,0,15,0,0},
  {198,29,29,10,0,19,0,0},
  {311,26,26,10,0,31,2,0},
  {311,27,27,10,0,31,2,0},
  {403,26,26,10,0,31,1,0},
  {403,27,27,10,0,31,1,0},
  {89,30,30,5,0,31,0,0},
  {218,27,27,5,0,31,0,0},
  {21,26,27,50,6,31,0,0},
  {214,26,27,30,6,31,0,0},
  {415,26,27,20,6,31,0,0},
  {21,29,30,80,7,31,0,0},
  {415,29,30,20,7,31,0,0},
  {22,28,28,30,0,15,0,0},
  {88,27,27,30,0,23,0,0},
  {88,28,28,30,0,19,0,0},
  {218,27,27,30,0,11,0,0},
  {88,29,29,20,0,31,0,0},
  {312,29,29,20,0,31,2,0},
  {403,29,29,20,0,31,1,0},
  {22,30,30,10,0,15,0,0},
  {89,30,30,10,0,19,0,0},
  {311,27,27,10,0,31,2,0},
  {311,28,28,10,0,31,2,0},
  {403,27,27,10,0,31,1,0},
  {403,28,28,10,0,31,1,0},
  {89,32,32,5,0,31,0,0},
  {218,29,29,5,0,31,0,0},
  {22,27,27,30,0,15,0,0},
  {88,26,26,30,0,31,0,0},
  {88,27,27,30,0,19,0,0},
  {88,28,28,20,0,31,0,0},
  {312,28,28,20,0,31,2,0},
  {403,28,28,20,0,31,1,0},
  {22,29,29,10,0,15,0,0},
  {89,29,29,10,0,19,0,0},
  {311,26,26,10,0,31,2,0},
  {311,27,27,10,0,31,2,0},
  {403,26,26,10,0,31,1,0},
  {403,27,27,10,0,31,1,0},
  {89,30,30,5,0,31,0,0},
  {218,27,27,5,0,31,0,0},
  {163,26,27,50,6,31,0,0},
  {165,26,27,30,6,30,0,0},
  {167,26,27,30,6,29,0,0},
  {265,26,27,20,6,31,0,0},
  {163,29,30,65,7,31,0,0},
  {265,29,30,20,7,31,0,0},
  {114,29,30,15,7,31,0,0},
  {129,20,20,60,1,31,0,0},
  {129,15,15,30,1,31,0,0},
  {129,10,10,10,1,31,0,0},
  {129,10,10,100,2,31,0,0},
  {129,20,20,90,3,31,0,0},
  {130,20,20,10,3,31,0,0},
  {129,40,40,70,4,31,0,0},
  {130,40,40,30,4,31,0,0},
  {163,21,23,50,6,31,0,0},
  {165,21,23,30,6,30,0,0},
  {167,21,23,30,6,29,0,0},
  {265,21,23,20,6,31,0,0},
  {163,26,34,65,7,31,0,0},
  {265,26,34,20,7,31,0,0},
  {114,26,34,15,7,31,0,0},
  {72,25,25,60,1,31,0,0},
  {195,25,25,30,1,31,0,0},
  {73,25,25,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {72,10,10,15,2,31,0,0},
  {369,10,10,15,2,31,3,0},
  {369,20,20,65,3,31,3,0},
  {72,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {369,40,40,100,4,31,3,0},
  {72,40,40,70,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {211,40,40,10,4,31,0,0},
  {163,22,23,50,6,31,0,0},
  {165,22,23,30,6,30,0,0},
  {167,22,23,30,6,29,0,0},
  {265,22,23,20,6,31,0,0},
  {163,24,25,65,7,31,0,0},
  {265,24,25,20,7,31,0,0},
  {114,24,25,15,7,31,0,0},
  {143,50,50,100,10,31,106,0},
  {113,23,23,40,0,31,3,0},
  {30,23,23,30,0,31,0,0},
  {33,23,23,30,0,31,0,0},
  {17,25,25,20,0,15,0,0},
  {164,25,25,20,0,19,0,0},
  {264,25,25,20,0,31,2,0},
  {293,23,23,20,0,31,2,0},
  {399,25,25,20,0,31,1,0},
  {418,23,23,20,0,31,1,0},
  {187,22,22,10,0,15,0,0},
  {195,22,22,10,0,19,0,0},
  {187,24,24,9,0,15,0,0},
  {195,24,24,9,0,19,0,0},
  {113,25,25,1,0,31,0,0},
  {72,25,25,60,1,31,0,0},
  {195,25,25,30,1,31,0,0},
  {73,25,25,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {72,10,10,15,2,31,0,0},
  {72,20,20,60,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {72,40,40,70,4,31,0,0},
  {129,40,40,20,4,31,0,0},
  {211,40,40,10,4,31,0,0},
  {163,22,23,50,6,31,0,0},
  {165,22,23,30,6,30,0,0},
  {167,22,23,30,6,29,0,0},
  {265,22,23,20,6,31,0,0},
  {163,24,25,65,7,31,0,0},
  {265,24,25,20,7,31,0,0},
  {114,24,25,15,7,31,0,0},
  {30,23,23,30,0,31,0,0},
  {33,23,23,30,0,31,0,0},
  {17,25,25,20,0,15,0,0},
  {164,25,25,20,0,19,0,0},
  {311,23,23,20,0,31,2,0},
  {312,25,25,20,0,31,2,0},
  {403,23,23,20,0,31,1,0},
  {403,25,25,20,0,31,1,0},
  {187,24,24,10,0,15,0,0},
  {195,24,24,10,0,19,0,0},
  {188,26,26,9,0,15,0,0},
  {195,26,26,9,0,19,0,0},
  {113,25,25,1,0,31,0,0},
  {163,26,27,50,6,31,0,0},
  {165,26,27,30,6,30,0,0},
  {167,26,27,30,6,29,0,0},
  {265,26,27,20,6,31,0,0},
  {163,29,30,65,7,31,0,0},
  {265,29,30,20,7,31,0,0},
  {114,29,30,15,7,31,0,0},
  {30,23,23,30,0,31,0,0},
  {33,23,23,30,0,31,0,0},
  {17,25,25,20,0,15,0,0},
  {164,25,25,20,0,19,0,0},
  {311,23,23,20,0,31,2,0},
  {312,25,25,20,0,31,2,0},
  {403,23,23,20,0,31,1,0},
  {403,25,25,20,0,31,1,0},
  {187,22,22,10,0,15,0,0},
  {195,22,22,10,0,19,0,0},
  {187,24,24,9,0,15,0,0},
  {195,24,24,9,0,19,0,0},
  {113,25,25,1,0,31,0,0},
  {163,21,23,50,6,31,0,0},
  {165,21,23,30,6,30,0,0},
  {167,21,23,30,6,29,0,0},
  {265,21,23,20,6,31,0,0},
  {163,24,26,65,7,31,0,0},
  {265,24,26,20,7,31,0,0},
  {114,24,26,15,7,31,0,0},
  {72,35,35,60,1,31,0,0},
  {366,35,35,60,1,31,3,0},
  {72,30,30,30,1,31,0,0},
  {73,35,35,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {98,10,10,15,2,31,0,0},
  {98,20,20,50,3,31,0,0},
  {129,20,20,40,3,31,0,0},
  {120,20,20,10,3,19,0,0},
  {222,20,20,10,3,15,0,0},
  {98,40,40,60,4,31,0,0},
  {120,40,40,30,4,19,0,0},
  {222,40,40,30,4,15,0,0},
  {99,40,40,10,4,31,0,0},
  {99,28,31,90,5,31,0,0},
  {98,24,27,10,5,31,0,0},
  {72,35,35,60,1,31,0,0},
  {72,30,30,30,1,31,0,0},
  {73,35,35,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {72,10,10,15,2,31,0,0},
  {129,20,20,40,3,31,0,0},
  {72,20,20,30,3,31,0,0},
  {170,20,20,20,3,31,0,0},
  {90,20,20,10,3,31,0,0},
  {170,40,40,40,4,31,0,0},
  {90,40,40,30,4,31,0,0},
  {73,40,40,20,4,31,0,0},
  {171,40,40,10,4,31,0,0},
  {41,28,28,20,0,31,0,10},
  {42,32,32,20,0,31,0,10},
  {42,30,30,10,0,31,0,10},
  {54,28,28,10,0,31,0,10},
  {54,29,29,10,0,31,0,10},
  {55,32,32,10,0,31,0,10},
  {296,30,30,10,0,31,2,10},
  {296,32,32,10,0,31,2,10},
  {359,28,28,10,0,31,2,10},
  {359,29,29,10,0,31,2,10},
  {433,30,30,10,0,31,1,10},
  {433,32,32,10,0,31,1,10},
  {436,28,28,10,0,31,1,10},
  {436,29,29,10,0,31,1,10},
  {41,26,26,5,0,31,0,10},
  {41,27,27,5,0,31,0,10},
  {54,26,26,5,0,31,0,10},
  {54,27,27,5,0,31,0,10},
  {42,34,34,20,0,31,0,11},
  {86,32,32,20,0,31,0,11},
  {54,28,28,14,0,31,0,11},
  {42,32,32,10,0,31,0,11},
  {55,34,34,10,0,31,0,11},
  {86,34,34,10,0,31,0,11},
  {296,32,32,10,0,31,2,11},
  {296,34,34,10,0,31,2,11},
  {359,28,28,10,0,31,2,11},
  {359,34,34,10,0,31,2,11},
  {433,32,32,10,0,31,1,11},
  {433,34,34,10,0,31,1,11},
  {436,28,28,10,0,31,1,11},
  {436,34,34,10,0,31,1,11},
  {41,28,28,5,0,31,0,11},
  {41,29,29,5,0,31,0,11},
  {55,32,32,4,0,31,0,11},
  {54,26,26,1,0,31,0,11},
  {54,27,27,1,0,31,0,11},
  {42,35,35,20,0,31,0,12},
  {86,33,33,20,0,31,0,12},
  {42,33,33,10,0,31,0,12},
  {54,30,30,10,0,31,0,12},
  {55,35,35,10,0,31,0,12},
  {86,35,35,10,0,31,0,12},
  {296,33,33,10,0,31,2,12},
  {296,35,35,10,0,31,2,12},
  {359,30,30,10,0,31,2,12},
  {359,35,35,10,0,31,2,12},
  {433,33,33,10,0,31,1,12},
  {433,35,35,10,0,31,1,12},
  {436,30,30,10,0,31,1,12},
  {436,35,35,10,0,31,1,12},
  {41,29,29,5,0,31,0,12},
  {41,30,30,5,0,31,0,12},
  {54,29,29,4,0,31,0,12},
  {55,33,33,4,0,31,0,12},
  {54,27,27,1,0,31,0,12},
  {54,28,28,1,0,31,0,12},
  {42,36,36,20,0,31,0,27},
  {87,35,35,20,0,31,0,27},
  {54,32,32,11,0,31,0,27},
  {42,34,34,10,0,31,0,27},
  {55,36,36,10,0,31,0,27},
  {86,34,34,10,0,31,0,27},
  {296,34,34,10,0,31,2,27},
  {296,36,36,10,0,31,2,27},
  {359,32,32,10,0,31,2,27},
  {359,34,34,10,0,31,2,27},
  {433,34,34,10,0,31,1,27},
  {433,36,36,10,0,31,1,27},
  {436,32,32,10,0,31,1,27},
  {436,34,34,10,0,31,1,27},
  {41,31,31,5,0,31,0,27},
  {41,32,32,5,0,31,0,27},
  {55,34,34,4,0,31,0,27},
  {87,36,36,4,0,31,0,27},
  {54,31,31,1,0,31,0,27},
  {42,40,40,20,0,31,0,61},
  {87,37,37,20,0,31,0,61},
  {296,38,38,20,0,31,2,61},
  {359,34,34,20,0,31,2,61},
  {433,38,38,20,0,31,1,61},
  {436,34,34,20,0,31,1,61},
  {54,34,34,10,0,31,0,61},
  {55,38,38,10,0,31,0,61},
  {86,34,34,10,0,31,0,61},
  {124,38,38,10,0,31,0,61},
  {42,38,38,5,0,31,0,61},
  {42,39,39,5,0,31,0,61},
  {55,37,37,4,0,31,0,61},
  {87,38,38,4,0,31,0,61},
  {124,40,40,2,0,31,0,61},
  {86,30,40,60,1,31,0,61},
  {116,30,40,30,1,31,0,61},
  {80,35,45,6,1,31,0,61},
  {80,50,50,4,1,31,0,61},
  {129,10,10,85,2,31,0,61},
  {98,10,10,15,2,31,0,61},
  {129,20,20,40,3,31,0,61},
  {54,20,20,30,3,31,0,61},
  {98,20,20,20,3,31,0,61},
  {116,20,20,10,3,31,0,61},
  {130,40,40,40,4,31,0,61},
  {116,40,40,30,4,31,0,61},
  {99,40,40,15,4,31,0,61},
  {117,40,40,15,4,31,0,61},
  {144,50,50,100,12,31,0,61},
  {114,25,25,30,0,31,0,0},
  {114,30,30,30,0,31,0,0},
  {114,35,35,20,0,31,0,0},
  {264,35,35,20,0,31,2,0},
  {399,35,35,20,0,31,1,0},
  {114,20,20,10,0,31,0,0},
  {293,25,25,10,0,31,2,0},
  {293,30,30,10,0,31,2,0},
  {418,25,25,10,0,31,1,0},
  {418,30,30,10,0,31,1,0},
  {114,30,30,5,0,23,0,0},
  {122,28,28,5,0,31,0,0},
  {122,30,30,5,0,11,0,0},
  {72,35,35,60,1,31,0,0},
  {72,30,30,30,1,31,0,0},
  {73,35,35,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {72,10,10,15,2,31,0,0},
  {129,20,20,40,3,31,0,0},
  {72,20,20,30,3,31,0,0},
  {170,20,20,20,3,31,0,0},
  {90,20,20,10,3,31,0,0},
  {170,40,40,40,4,31,0,0},
  {90,40,40,30,4,31,0,0},
  {73,40,40,20,4,31,0,0},
  {171,40,40,10,4,31,0,0},
  {163,24,26,50,6,31,0,0},
  {165,24,26,30,6,30,0,0},
  {167,24,26,30,6,29,0,0},
  {265,24,26,20,6,31,0,0},
  {163,27,30,65,7,31,0,0},
  {265,27,30,20,7,31,0,0},
  {114,27,30,15,7,31,0,0},
  {72,35,35,60,1,31,0,0},
  {72,30,30,30,1,31,0,0},
  {73,35,35,10,1,31,0,0},
  {129,10,10,85,2,31,0,0},
  {72,10,10,15,2,31,0,0},
  {129,20,20,40,3,31,0,0},
  {72,20,20,30,3,31,0,0},
  {170,20,20,20,3,31,0,0},
  {90,20,20,10,3,31,0,0},
  {170,40,40,40,4,31,0,0},
  {90,40,40,30,4,31,0,0},
  {73,40,40,20,4,31,0,0},
  {171,40,40,10,4,31,0,0}
};

/* ---------- Encounter map ---------- */
static int dexOwnSp(int sp) {
    if (!dexHave || sp < 1 || sp > 0x40 * 8) return 0;
    return (dexOwned[(sp - 1) >> 3] >> ((sp - 1) & 7)) & 1;
}
/* generated from pret/pokeheartgold event data: trainers, item balls, hidden items, buildings */
typedef struct { const char *cls, *name, *fl; unsigned short id; unsigned char n, lv[6]; unsigned short sp[6]; } MapTr;
typedef struct { const char *name, *fl; } MapIt;
typedef struct { unsigned short t0, tn, i0, in, h0, hn, b0, bn; } MapInfo;
#define NUM_MAPTR 418
static const MapTr mapTr[NUM_MAPTR] = {
  {"Bug Catcher","Don","",249,2,{3,3},{10,10}},
  {"Youngster","Joey","",8,1,{4},{19}},
  {"Youngster","Mikey","",47,2,{2,4},{16,19}},
  {"Bug Catcher","Wade","",4,4,{2,2,3,2},{10,10,13,10}},
  {"Bird Keeper Gs","Abe","",50,1,{9},{21}},
  {"Bird Keeper Gs","Rod","",29,2,{7,7},{16,16}},
  {"Sage","Chow","1F",43,3,{3,3,3},{69,69,69}},
  {"Sage","Nico","2F",51,3,{3,3,3},{69,69,69}},
  {"Sage","Edmond","2F",52,3,{3,3,3},{69,69,69}},
  {"Sage","Jin","3F",53,1,{6},{69}},
  {"Sage","Neal","3F",55,1,{6},{69}},
  {"Sage","Troy","3F",54,2,{7,7},{69,163}},
  {"Psychic M","Nathan","",42,1,{26},{203}},
  {"Youngster","Albert","",49,2,{6,8},{19,41}},
  {"Picnicker","Liz","",27,1,{8},{29}},
  {"Fisherman","Henry","",60,2,{8,8},{60,60}},
  {"Fisherman","Justin","",18,4,{5,5,15,5},{129,129,129,129}},
  {"Fisherman","Ralph","",57,1,{10},{118}},
  {"Camper","Roland","",26,1,{9},{32}},
  {"Youngster","Gordon","",56,1,{10},{194}},
  {"Bird Keeper Gs","Peter","",383,3,{6,6,8},{16,16,21}},
  {"Hiker","Daniel","1F",384,1,{11},{95}},
  {"Hiker","Russel","1F",25,3,{4,6,8},{74,74,74}},
  {"Firebreather","Bill","1F",319,2,{6,6},{109,109}},
  {"Firebreather","Ray","1F",390,1,{9},{37}},
  {"Poke Maniac","Larry","1F",23,1,{11},{79}},
  {"Hiker","Phillip","B1F",203,2,{23,25},{74,75}},
  {"Hiker","Leonard","B1F",204,2,{23,25},{74,66}},
  {"Poke Maniac","Andrew","B1F",201,2,{24,24},{105,105}},
  {"Poke Maniac","Calvin","B1F",202,1,{26},{115}},
  {"Ace Trainer M","Nick","B2F",205,3,{26,26,26},{4,7,1}},
  {"Ace Trainer F","Gwen","B2F",206,4,{26,22,22,22},{133,136,134,135}},
  {"Ace Trainer F","Emma","B2F",363,1,{28},{61}},
  {"Hiker","Anthony","",61,2,{11,11},{74,66}},
  {"Bug Catcher","Al","",68,2,{12,12},{10,13}},
  {"Bug Catcher","Benny","",67,3,{7,9,12},{13,14,15}},
  {"Twins","Amy & Mimi","",10,2,{10,10},{167,165}},
  {"Bug Catcher","Josh","",69,1,{13},{46}},
  {"Team Rocket","Grunt","B1F",101,2,{9,9},{19,19}},
  {"Team Rocket","Grunt","B1F",12,3,{7,9,9},{19,41,41}},
  {"Team Rocket F","Grunt","B1F",13,2,{9,11},{41,23}},
  {"Youngster","Samuel","",62,4,{7,10,8,8},{19,27,21,21}},
  {"Picnicker","Gina","",65,3,{9,9,12},{187,187,1}},
  {"Youngster","Ian","",64,2,{10,12},{56,50}},
  {"Policeman","Keith","",6,1,{17},{58}},
  {"Camper","Todd","",66,1,{14},{54}},
  {"Pokefan M","Brandon","",409,2,{13,13},{209,179}},
  {"Lass","Cathy","",71,3,{15,15,15},{39,39,39}},
  {"Lass","Carrie","",22,1,{17},{209}},
  {"Beauty","Victoria","",5,3,{9,13,16},{161,161,161}},
  {"Beauty","Samantha","",70,2,{16,16},{52,52}},
  {"Team Rocket","Grunt","2F",187,5,{21,21,23,23,23},{19,19,19,19,19}},
  {"Team Rocket F","Grunt","2F",198,1,{26},{24}},
  {"Team Rocket","Grunt","2F",188,2,{26,26},{41,41}},
  {"Team Rocket","Grunt","2F",186,3,{23,23,25},{88,88,89}},
  {"Team Rocket","Grunt","3F",189,4,{23,23,23,23},{109,88,41,19}},
  {"Team Rocket","Grunt","3F",190,1,{26},{110}},
  {"Scientist Gs","Garett","3F",471,3,{27,27,27},{81,81,81}},
  {"Team Rocket","Grunt","3F",191,2,{24,26},{20,109}},
  {"Scientist Gs","Trenton","4F",472,1,{30},{137}},
  {"Team Rocket","Grunt","4F",192,3,{22,24,22},{41,42,88}},
  {"Executive Proton","Proton","4F",706,2,{28,33},{42,110}},
  {"Executive Ariana","Ariana","5F",478,3,{32,32,32},{24,45,198}},
  {"Poke Maniac","Donald","B1F",392,2,{11,11},{79,79}},
  {"Super Nerd","Teru","B1F",393,4,{7,11,7,9},{81,100,81,81}},
  {"Poke Maniac","Issac","B1F",391,1,{12},{108}},
  {"Super Nerd","Eric","B1F",233,2,{11,11},{88,88}},
  {"Team Rocket","Grunt","B2F",193,3,{23,23,25},{89,109,19}},
  {"Team Rocket","Grunt","B2F",228,2,{24,24},{109,89}},
  {"Team Rocket","Grunt","B2F",195,1,{27},{19}},
  {"Team Rocket F","Grunt","B2F",199,2,{25,25},{44,44}},
  {"Burglar","Orson","B2F",283,2,{26,24},{58,109}},
  {"Burglar","Duncan","B2F",14,3,{23,25,23},{109,126,109}},
  {"Team Rocket","Grunt","",196,2,{24,24},{20,42}},
  {"Team Rocket","Grunt","",197,2,{26,23},{88,110}},
  {"Team Rocket","Grunt","",227,2,{25,25},{109,109}},
  {"Policeman","Dirk","",80,2,{14,14},{58,58}},
  {"Picnicker","Kim","",77,1,{15},{37}},
  {"Camper","Elliot","",75,2,{13,15},{27,183}},
  {"Picnicker","Brooke","",76,1,{16},{25}},
  {"Camper","Ivan","",74,3,{10,10,14},{50,41,50}},
  {"Juggler","Irwin","",7,4,{2,6,10,14},{100,100,100,100}},
  {"Bug Catcher","Arnie","",78,1,{15},{48}},
  {"Bird Keeper Gs","Bryan","",72,2,{12,14},{16,17}},
  {"Firebreather","Walt","",388,2,{11,16},{126,126}},
  {"Pokefan","Beverly","",182,1,{16},{209}},
  {"Lass","Krise","",184,2,{14,17},{43,104}},
  {"Pokefan M","William","",181,1,{16},{26}},
  {"School Kid M","Jack","",178,2,{12,15},{43,100}},
  {"Psychic M","Mark","",395,3,{14,14,16},{63,63,64}},
  {"School Kid M","Alan","",24,1,{17},{114}},
  {"Twins","Tori & Til","",81,2,{16,16},{183,179}},
  {"Psychic M","Greg","",386,1,{17},{96}},
  {"Beauty","Callie","",679,2,{16,16},{36,40}},
  {"Beauty","Kassandra","",680,2,{16,16},{40,36}},
  {"Medium","Georgina","",494,5,{16,16,16,16,16},{92,92,92,92,92}},
  {"Medium","Grace","",89,2,{20,20},{93,93}},
  {"Medium","Edith","",493,1,{22},{93}},
  {"Medium","Martha","",46,3,{18,20,20},{92,93,92}},
  {"Firebreather","Richard","1F",281,1,{18},{5}},
  {"Firebreather","Ned","1F",282,3,{16,17,16},{109,58,109}},
  {"School Kid M","Chad","",397,1,{20},{122}},
  {"Bird Keeper Gs","Toby","",82,3,{16,17,18},{84,84,84}},
  {"Lass","Dana","",400,2,{19,19},{180,54}},
  {"Beauty","Valerie","",398,2,{18,18},{187,188}},
  {"Sailor","Harry","",410,1,{20},{194}},
  {"Sailor","Eugene","",39,3,{17,17,19},{61,20,98}},
  {"Pokefan M","Derek","",44,1,{18},{25}},
  {"Pokefan","Ruth","",45,1,{17},{25}},
  {"Psychic M","Nelson","",389,2,{17,20},{79,79}},
  {"Gentleman","Alfred","2F",401,1,{22},{164}},
  {"Sailor","Huey","2F",211,2,{18,20},{60,61}},
  {"Sailor","Kent","3F",213,2,{18,20},{98,98}},
  {"Bird Keeper Gs","Denis","3F",217,3,{18,20,18},{21,22,21}},
  {"Bird Keeper Gs","Theo","3F",73,5,{17,15,19,15,15},{16,16,16,16,16}},
  {"Lass","Connie","4F",215,1,{21},{183}},
  {"Gentleman","Preston","4F",37,2,{18,18},{58,58}},
  {"Sailor","Terrell","5F",212,1,{20},{61}},
  {"Sailor","Roberto","5F",214,3,{18,18,18},{66,66,61}},
  {"Swimmer M","Simon","",16,2,{20,20},{72,72}},
  {"Swimmer F","Elaine","",9,1,{21},{120}},
  {"Swimmer M","Randall","",86,3,{18,20,18},{90,8,90}},
  {"Swimmer F","Paula","",85,2,{19,19},{120,90}},
  {"Swimmer M","Charlie","",95,3,{21,19,19},{90,72,73}},
  {"Swimmer M","George","",96,6,{16,17,16,19,17,19},{72,72,72,120,72,223}},
  {"Swimmer M","Berke","",97,1,{23},{211}},
  {"Swimmer M","Matthew","",99,1,{23},{98}},
  {"Swimmer M","Ronald","",98,2,{20,20},{130,130}},
  {"Swimmer F","Kaylee","",90,3,{18,20,20},{118,118,119}},
  {"Swimmer F","Susie","",91,2,{20,22},{54,118}},
  {"Swimmer F","Denise","",92,1,{22},{86}},
  {"Swimmer F","Kara","",93,2,{20,20},{120,121}},
  {"Swimmer F","Wendy","",94,2,{21,21},{116,116}},
  {"Black Belt","Yoshi","",156,1,{27},{106}},
  {"Black Belt","Lao","",157,1,{27},{107}},
  {"Black Belt","Nob","",251,2,{25,25},{66,67}},
  {"Black Belt","Lung","",159,3,{23,23,25},{56,56,57}},
  {"Double Team","Thom & Kae","",730,2,{25,25},{125,126}},
  {"Camper","Grant","",732,2,{21,21},{188,183}},
  {"Young Couple","Duff & Eda","",729,2,{22,22},{95,91}},
  {"Hiker","Devin","",731,3,{19,19,19},{206,206,206}},
  {"Fisherman","Tully","",123,1,{19},{211}},
  {"Poke Maniac","Shane","",129,2,{17,17},{30,33}},
  {"Hiker","Benjamin","",134,3,{15,15,17},{50,74,51}},
  {"Poke Maniac","Harrison","",537,2,{17,17},{34,31}},
  {"Super Nerd","Markus","",539,1,{19},{79}},
  {"Super Nerd","Hugh","2F",538,1,{39},{117}},
  {"Camper","Spencer","",403,3,{18,18,20},{27,28,41}},
  {"Picnicker","Tiffany","",402,1,{21},{35}},
  {"Poke Maniac","Brent","",131,2,{20,24},{30,33}},
  {"Poke Maniac","Beckett","",130,1,{20},{80}},
  {"Poke Maniac","Ron","",132,1,{20},{34}},
  {"Fisherman","Marvin","",122,3,{10,20,15},{129,130,129}},
  {"Fisherman","Andre","",126,1,{27},{130}},
  {"Fisherman","Raymond","",127,4,{22,22,22,22},{129,129,129,129}},
  {"Ace Trainer M","Alton","",109,3,{24,24,24},{2,5,8}},
  {"Ace Trainer F","Lois","",116,2,{25,25},{179,38}},
  {"Team Rocket","Grunt","B1F",216,4,{16,16,16,16},{19,19,19,19}},
  {"Scientist Gs","Gregg","B1F",470,3,{20,20,20},{81,81,81}},
  {"Team Rocket","Grunt","B2F",220,2,{18,18},{48,48}},
  {"Team Rocket","Grunt","B2F",218,1,{18},{42}},
  {"Team Rocket","Grunt","B2F",219,3,{17,17,17},{19,41,19}},
  {"Scientist Gs","Ross","B3F",468,2,{22,22},{109,109}},
  {"Scientist Gs","Mitch","B3F",469,1,{24},{132}},
  {"Team Rocket","Grunt","B3F",222,1,{19},{20}},
  {"Team Rocket F","Grunt","B3F",404,2,{18,18},{23,44}},
  {"Psychic M","Phil","",405,2,{27,29},{177,64}},
  {"Fisherman","Edgar","",125,2,{28,28},{223,223}},
  {"Fisherman","Wilton","",124,3,{26,26,28},{118,118,119}},
  {"Ace Trainer F","Cybil","",408,2,{29,29},{179,182}},
  {"Ace Trainer M","Allen","",407,2,{29,29},{5,81}},
  {"Poke Maniac","Zach","",406,1,{30},{111}},
  {"Bird Keeper Gs","Vance","",137,2,{28,28},{163,17}},
  {"Ace Trainer M","Paulo","",110,3,{35,35,35},{147,117,147}},
  {"Ace Trainer F","Lola","",117,2,{35,37},{147,148}},
  {"Ace Trainer M","Cody","",112,2,{35,37},{116,117}},
  {"Ace Trainer F","Fran","",119,1,{38},{117}},
  {"Ace Trainer M","Mike","",111,1,{38},{148}},
  {"Ace Trainer M","Kobe","",500,1,{37},{148}},
  {"Ace Trainer F","Piper","",501,3,{33,33,35},{116,116,117}},
  {"Twins","Clea & Gil","",502,2,{35,35},{147,147}},
  {"Hiker","Erik","",143,3,{24,27,27},{66,75,66}},
  {"Ace Trainer M","Ryan","",108,2,{25,27},{18,125}},
  {"Hiker","Parry","",145,1,{30},{95}},
  {"Ace Trainer F","Kelly","",121,3,{27,24,24},{183,8,8}},
  {"Black Belt","Kenji","",17,1,{28},{67}},
  {"Hiker","Timothy","",146,2,{27,27},{50,51}},
  {"Hiker","Michael","",144,3,{25,25,25},{74,75,76}},
  {"Hiker","Bailey","",154,5,{13,13,13,13,13},{74,74,74,74,74}},
  {"Camper","Ted","",147,1,{17},{56}},
  {"Picnicker","Erin","",151,2,{17,14},{77,43}},
  {"Fisherman","Scott","",413,3,{30,30,34},{211,211,119}},
  {"Psychic M","Vernon","",411,1,{36},{196}},
  {"Ace Trainer F","Joyce","",36,2,{36,36},{25,9}},
  {"Ace Trainer M","Gaven","",102,3,{32,32,32},{71,99,136}},
  {"Ace Trainer M","Jake","",28,3,{33,35,33},{47,55,134}},
  {"Ace Trainer F","Jamie","",113,2,{36,31},{78,180}},
  {"Ace Trainer F","Megan","",115,3,{32,32,32},{1,2,3}},
  {"Ace Trainer M","Blake","",103,3,{33,31,31},{82,195,102}},
  {"Bird Keeper Gs","Jose","",414,1,{40},{83}},
  {"Ace Trainer M","Brian","",104,1,{35},{179}},
  {"Psychic M","Eli","",412,3,{30,30,34},{121,102,203}},
  {"Ace Trainer F","Reena","",114,3,{36,33,36},{58,30,120}},
  {"Ace Trainer F","Quinn","",362,2,{47,47},{2,121}},
  {"Ace Trainer M","French","",545,2,{47,47},{359,65}},
  {"School Kid M","Danny","",327,3,{43,43,43},{124,125,126}},
  {"School Kid M","Sherman","",546,2,{43,43},{162,18}},
  {"Psychic M","Fidel","",317,1,{43},{178}},
  {"Psychic M","Herman","",316,3,{39,39,39},{102,102,103}},
  {"Youngster","Owen","",380,1,{44},{58}},
  {"Youngster","Jason","",381,2,{42,42},{28,169}},
  {"Fisherman","Kyle","",59,3,{39,35,39},{118,211,118}},
  {"Fisherman","Martin","",320,2,{36,42},{223,224}},
  {"Bird Keeper Gs","Justin","",555,2,{44,39},{178,164}},
  {"Young Couple","Vic & Tara","",557,2,{44,43},{126,192}},
  {"Fisherman","Stephen","",321,3,{43,38,38},{195,211,73}},
  {"Fisherman","Barney","",322,3,{40,37,37},{130,130,130}},
  {"Bird Keeper Gs","Gail","",556,2,{42,39},{22,21}},
  {"Fisherman","Kyler","",558,3,{18,18,18},{129,129,129}},
  {"Hiker","Kenny","",358,3,{27,29,33},{28,75,76}},
  {"Young Couple","Tim & Sue","",559,2,{41,46},{64,54}},
  {"Pokefan M","Joshua","",349,6,{32,32,32,32,32,32},{25,25,25,25,25,25}},
  {"Pokefan M","Alex","",492,3,{29,29,65},{34,199,129}},
  {"Camper","Clark","",560,1,{40},{418}},
  {"Camper","Tanner","",561,1,{38},{185}},
  {"Picnicker","Piper","",562,1,{40},{325}},
  {"Picnicker","Ginger","",563,1,{41},{293}},
  {"Bird Keeper Gs","Bret","",421,2,{41,41},{276,22}},
  {"Bird Keeper Gs","Perry","",420,1,{42},{83}},
  {"Pokefan M","Trevor","",351,1,{42},{54}},
  {"Teacher","Clarice","",564,2,{41,43},{263,315}},
  {"Bird Keeper Gs","Roy","",300,2,{38,44},{22,22}},
  {"Pokefan M","Carter","",350,3,{38,38,38},{1,4,7}},
  {"Bird Keeper Gs","Josh","",565,1,{37},{22}},
  {"School Kid M","Torin","",567,2,{41,39},{28,42}},
  {"School Kid M","Connor","",566,1,{42},{263}},
  {"School Kid M","Travis","",568,1,{42},{406}},
  {"School Kid M","Kipp","",179,4,{36,36,40,40},{100,81,100,82}},
  {"School Kid M","Tommy","",328,2,{41,43},{178,65}},
  {"Teacher","Hillary","",382,2,{41,31},{191,190}},
  {"Twins","Kay & Tia","",569,2,{41,41},{195,195}},
  {"Pokefan","Eleanor","",571,2,{43,41},{327,314}},
  {"Pokefan M","Boone","",570,2,{43,41},{327,313}},
  {"Teacher","Colette","",38,1,{45},{35}},
  {"School Kid M","Johnny","",135,3,{39,40,42},{69,70,71}},
  {"School Kid M","Billy","",331,3,{39,37,35},{47,61,132}},
  {"Biker","Reese","",313,1,{45},{110}},
  {"Biker","Joel","",314,2,{43,43},{126,126}},
  {"Biker","Markey","",577,1,{47},{451}},
  {"Biker","Dale","",572,1,{47},{316}},
  {"Biker","Jacob","",573,2,{43,43},{126,73}},
  {"Biker","Aiden","",574,1,{45},{73}},
  {"Biker","Dan","",575,3,{39,37,37},{316,110,110}},
  {"Biker","Theron","",576,1,{45},{453}},
  {"Biker","Glenn","",315,3,{39,41,43},{109,126,110}},
  {"Biker","Teddy","",578,1,{46},{336}},
  {"Biker","Ernest","",579,2,{45,44},{216,183}},
  {"Bird Keeper Gs","Bob","",302,1,{48},{164}},
  {"Bird Keeper Gs","Boris","",301,3,{39,37,41},{84,84,85}},
  {"Biker","Charles","",312,3,{41,41,42},{109,5,110}},
  {"Swimmer M","Jerome","",370,4,{36,38,40,38},{117,72,73,118}},
  {"Swimmer M","Harold","",252,2,{42,40},{223,117}},
  {"Swimmer M","Tucker","",371,2,{40,44},{90,91}},
  {"Swimmer F","Debbie","",291,1,{46},{366}},
  {"Hiker","Jim","",359,1,{45},{68}},
  {"Pokefan M","Robert","",348,1,{43},{195}},
  {"Ace Trainer M","Arabella","",681,2,{53,52},{234,128}},
  {"Ace Trainer M","Bonita","",682,2,{50,52},{327,185}},
  {"Ace Trainer F","Salma","",683,2,{50,53},{199,463}},
  {"Double Team","Elan & Ida","",684,2,{52,50},{233,184}},
  {"Bug Catcher","Rob","",48,2,{40,39},{15,12}},
  {"Bug Catcher","Doug","",140,2,{39,37},{12,168}},
  {"Bug Catcher","Ed","",248,3,{43,43,43},{412,12,15}},
  {"Bug Catcher","Dane","",695,2,{44,48},{15,12}},
  {"Bug Catcher","Dion","",696,1,{50},{168}},
  {"Bug Catcher","Stacey","",697,3,{52,56,60},{11,11,11}},
  {"Bug Catcher","Ellis","",698,3,{28,38,46},{13,14,15}},
  {"Bug Catcher","Abner","",699,3,{44,44,44},{12,15,25}},
  {"Camper","Jerry","",308,1,{50},{112}},
  {"Hiker","Edwin","",685,1,{50},{76}},
  {"Youngster","Warren","",378,2,{38,42},{22,20}},
  {"Firebreather","Otis","",15,3,{43,40,47},{126,110,323}},
  {"Youngster","Jimmy","",379,3,{42,42,42},{20,24,47}},
  {"Double Team","Zac & Jen","",549,2,{47,47},{125,51}},
  {"Firebreather","Burt","",318,2,{42,45},{110,219}},
  {"Hiker","Bruce","",547,3,{39,44,45},{75,112,35}},
  {"Black Belt","Manford","",548,1,{47},{62}},
  {"Black Belt","Ander","",550,3,{43,39,44},{57,75,67}},
  {"Hiker","Dwight","",551,2,{44,44},{82,208}},
  {"Youngster","Regis","",552,2,{40,40},{42,101}},
  {"Picnicker","Hope","",152,1,{44},{180}},
  {"Picnicker","Sharon","",153,2,{41,43},{162,78}},
  {"Bird Keeper Gs","Hank","",299,2,{13,44},{16,18}},
  {"Swimmer F","Diana","",297,1,{48},{55}},
  {"Swimmer F","Joy","",678,1,{48},{91}},
  {"Swimmer F","Briana","",298,2,{46,46},{119,119}},
  {"Sailor","Eddie","",677,1,{48},{184}},
  {"Sailor","Parker","",676,2,{43,43},{116,117}},
  {"School Kid M","Dudley","",329,1,{45},{43}},
  {"Lass","Ellen","",419,2,{40,44},{40,210}},
  {"School Kid M","Joe","",330,2,{44,42},{114,134}},
  {"Lass","Laura","",354,3,{38,41,41},{44,17,182}},
  {"Lass","Shannon","",355,3,{38,38,42},{46,46,47}},
  {"Camper","Lloyd","",148,1,{46},{34}},
  {"Super Nerd","Pat","",366,1,{47},{137}},
  {"Medium","Darcy","",369,2,{44,46},{79,80}},
  {"Psychic M","Jared","",415,3,{42,42,45},{122,102,102}},
  {"Medium","Rebecca","",368,2,{45,45},{436,97}},
  {"Psychic M","Franklin","",230,2,{44,47},{64,203}},
  {"Camper","Virgil","",599,1,{43},{287}},
  {"Picnicker","Selina","",600,1,{42},{420}},
  {"Twins","Day & Dani","",598,2,{41,41},{311,312}},
  {"Guitarist","Vincent","",232,3,{45,43,42},{135,100,81}},
  {"Juggler","Horton","",396,3,{43,43,43},{101,101,101}},
  {"Gentleman","Gregory","",337,3,{46,43,42},{25,180,309}},
  {"Psychic M","Fidel","",317,1,{43},{178}},
  {"Psychic M","Herman","",316,3,{39,39,39},{102,102,103}},
  {"Youngster","Owen","",380,1,{44},{58}},
  {"Youngster","Jason","",381,2,{42,42},{28,169}},
  {"Camper","Sid","",150,3,{43,40,40},{51,57,62}},
  {"Picnicker","Edna","",333,2,{41,45},{30,26}},
  {"Camper","Dean","",149,2,{44,42},{55,28}},
  {"Hiker","Clarke","",357,2,{43,45},{95,51}},
  {"Hiker","Eoin","",234,3,{42,42,42},{75,75,75}},
  {"Picnicker","Heidi","",332,2,{43,43},{188,188}},
  {"Hiker","Jim","",359,1,{45},{68}},
  {"Pokefan M","Robert","",348,1,{43},{195}},
  {"Biker","Dwayne","",309,4,{38,39,40,41},{109,109,109,109}},
  {"Biker","Harris","",310,1,{45},{136}},
  {"Biker","Zeke","",311,2,{43,43},{109,109}},
  {"Super Nerd","Sam","",364,2,{44,44},{88,89}},
  {"Super Nerd","Tyrone","",365,3,{40,40,40},{81,81,81}},
  {"Young Couple","Moe & Lulu","",553,2,{43,43},{270,273}},
  {"Gentleman","Milton","",554,1,{45},{58}},
  {"Twins","Jo & Zoe","",326,2,{47,47},{71,45}},
  {"Lass","Michelle","",356,3,{44,45,46},{188,187,189}},
  {"Picnicker","Tanya","",336,1,{49},{103}},
  {"Beauty","Julia","",346,3,{44,44,47},{46,455,47}},
  {"Biker","Reese","",313,1,{45},{110}},
  {"Biker","Joel","",314,2,{43,43},{126,126}},
  {"Biker","Markey","",577,1,{47},{451}},
  {"Biker","Dale","",572,1,{47},{316}},
  {"Biker","Jacob","",573,2,{43,43},{126,73}},
  {"Biker","Aiden","",574,1,{45},{73}},
  {"Biker","Dan","",575,3,{39,37,37},{316,110,110}},
  {"Biker","Theron","",576,1,{45},{453}},
  {"Biker","Glenn","",315,3,{39,41,43},{109,126,110}},
  {"Biker","Teddy","",578,1,{46},{336}},
  {"Biker","Ernest","",579,2,{45,44},{216,183}},
  {"Bird Keeper Gs","Bob","",302,1,{48},{164}},
  {"Bird Keeper Gs","Boris","",301,3,{39,37,41},{84,84,85}},
  {"Biker","Charles","",312,3,{41,41,42},{109,5,110}},
  {"Fisherman","Kyle","",59,3,{39,35,39},{118,211,118}},
  {"Fisherman","Martin","",320,2,{36,42},{223,224}},
  {"Bird Keeper Gs","Justin","",555,2,{44,39},{178,164}},
  {"Young Couple","Vic & Tara","",557,2,{44,43},{126,192}},
  {"Fisherman","Stephen","",321,3,{43,38,38},{195,211,73}},
  {"Fisherman","Barney","",322,3,{40,37,37},{130,130,130}},
  {"Bird Keeper Gs","Gail","",556,2,{42,39},{22,21}},
  {"Fisherman","Kyler","",558,3,{18,18,18},{129,129,129}},
  {"Hiker","Kenny","",358,3,{27,29,33},{28,75,76}},
  {"Young Couple","Tim & Sue","",559,2,{41,46},{64,54}},
  {"Pokefan M","Joshua","",349,6,{32,32,32,32,32,32},{25,25,25,25,25,25}},
  {"Pokefan M","Alex","",492,3,{29,29,65},{34,199,129}},
  {"Camper","Clark","",560,1,{40},{418}},
  {"Camper","Tanner","",561,1,{38},{185}},
  {"Picnicker","Piper","",562,1,{40},{325}},
  {"Picnicker","Ginger","",563,1,{41},{293}},
  {"Bird Keeper Gs","Bret","",421,2,{41,41},{276,22}},
  {"Bird Keeper Gs","Perry","",420,1,{42},{83}},
  {"Pokefan M","Trevor","",351,1,{42},{54}},
  {"Teacher","Clarice","",564,2,{41,43},{263,315}},
  {"Bird Keeper Gs","Roy","",300,2,{38,44},{22,22}},
  {"Pokefan M","Carter","",350,3,{38,38,38},{1,4,7}},
  {"Bird Keeper Gs","Josh","",565,1,{37},{22}},
  {"School Kid M","Torin","",567,2,{41,39},{28,42}},
  {"School Kid M","Connor","",566,1,{42},{263}},
  {"School Kid M","Travis","",568,1,{42},{406}},
  {"School Kid M","Kipp","",179,4,{36,36,40,40},{100,81,100,82}},
  {"School Kid M","Tommy","",328,2,{41,43},{178,65}},
  {"Teacher","Hillary","",382,2,{41,31},{191,190}},
  {"Twins","Kay & Tia","",569,2,{41,41},{195,195}},
  {"Pokefan","Eleanor","",571,2,{43,41},{327,314}},
  {"Pokefan M","Boone","",570,2,{43,41},{327,313}},
  {"Teacher","Colette","",38,1,{45},{35}},
  {"School Kid M","Johnny","",135,3,{39,40,42},{69,70,71}},
  {"School Kid M","Billy","",331,3,{39,37,35},{47,61,132}},
  {"Swimmer M","Jerome","",370,4,{36,38,40,38},{117,72,73,118}},
  {"Swimmer M","Harold","",252,2,{42,40},{223,117}},
  {"Swimmer M","Tucker","",371,2,{40,44},{90,91}},
  {"Swimmer F","Debbie","",291,1,{46},{366}},
  {"Swimmer M","Frankie","",373,1,{44},{184}},
  {"Camper","Pedro","",580,1,{45},{264}},
  {"Picnicker","Adrian","",581,1,{45},{285}},
  {"Picnicker","Cheyenne","",582,1,{45},{403}},
  {"Bird Keeper Gs","Bert","",583,2,{46,43},{278,22}},
  {"Bird Keeper Gs","Ernie","",584,1,{48},{396}},
  {"Swimmer F","Nicole","",293,3,{39,39,42},{183,183,131}},
  {"Swimmer F","Lori","",294,3,{42,42,42},{121,121,121}},
  {"Swimmer M","Elmo","",585,2,{46,42},{61,73}},
  {"Swimmer M","Luis","",586,2,{46,42},{117,195}},
  {"Swimmer F","Leona","",587,1,{44},{399}},
  {"Swimmer F","Mina","",588,3,{38,39,41},{370,370,370}},
  {"Boarder","Bryce","B2F",686,2,{55,50},{87,131}},
  {"Boarder","Shaun","B2F",687,2,{55,50},{91,87}},
  {"Skier","Cady","B2F",688,1,{53},{225}},
  {"Fisherman","Arnold","",58,1,{44},{90}},
  {"Fisherman","Murphy","",589,4,{32,34,36,38},{222,222,222,222}},
  {"Fisherman","Liam","",590,1,{42},{117}},
  {"Fisherman","Gideon","",591,2,{44,40},{171,226}},
  {"Swimmer F","Nikki","",296,2,{37,42},{86,87}},
  {"Swimmer F","Chelan","",592,1,{40},{184}},
  {"Swimmer F","Kendra","",593,1,{43},{199}},
  {"Swimmer M","Tyson","",374,2,{42,42},{195,224}},
  {"Swimmer M","Esteban","",594,2,{38,38},{55,61}},
  {"Swimmer M","Duane","",595,2,{40,40},{119,141}},
  {"Bird Keeper Gs","Easton","",597,4,{35,35,35,36},{84,84,85,85}},
  {"Bird Keeper Gs","Kinsley","",596,3,{36,36,37},{83,22,17}}
};
static const MapIt mapBall[259] = {
  {"Potion",""},
  {"Antidote",""},
  {"Potion",""},
  {"Potion",""},
  {"Poke Ball",""},
  {"Rare Candy",""},
  {"PP Up",""},
  {"X Accuracy","2F"},
  {"Potion","3F"},
  {"Escape Rope","3F"},
  {"Potion",""},
  {"Hyper Potion",""},
  {"Heal Powder",""},
  {"Energy Powder",""},
  {"Oran Berry",""},
  {"Pecha Berry",""},
  {"Heal Powder",""},
  {"Energy Root",""},
  {"Sitrus Berry",""},
  {"Moon Stone",""},
  {"Revival Herb",""},
  {"Charcoal",""},
  {"Life Orb",""},
  {"Leppa Berry",""},
  {"Stardust",""},
  {"Star Piece",""},
  {"Leppa Berry",""},
  {"Mystic Water",""},
  {"Repel",""},
  {"Great Ball",""},
  {"TM09",""},
  {"Shell Bell",""},
  {"X Attack","1F"},
  {"Great Ball","1F"},
  {"Potion","1F"},
  {"Awakening","1F"},
  {"TM39","B1F"},
  {"X Defense","B1F"},
  {"Elixir","B2F"},
  {"Hyper Potion","B2F"},
  {"Super Potion","B1F"},
  {"TM18","B2F"},
  {"Revive",""},
  {"X Attack",""},
  {"Antidote",""},
  {"Ether",""},
  {"Nugget",""},
  {"TM63",""},
  {"TM78",""},
  {"Ultra Ball","4F"},
  {"Amulet Coin",""},
  {"Burn Heal",""},
  {"Ether",""},
  {"Ultra Ball",""},
  {"Full Heal","B2F"},
  {"Smoke Ball","B2F"},
  {"TM82",""},
  {"Max Ether",""},
  {"Ultra Ball",""},
  {"TM66",""},
  {"TM28",""},
  {"Soothe Bell",""},
  {"Shiny Stone",""},
  {"TM28",""},
  {"Soothe Bell",""},
  {"Shiny Stone",""},
  {"Hyper Potion",""},
  {"HP Up","1F"},
  {"Antidote","1F"},
  {"TM12","B1F"},
  {"Full Heal","3F"},
  {"Escape Rope","4F"},
  {"Ultra Ball","4F"},
  {"PP Up","4F"},
  {"Rare Candy","5F"},
  {"Max Potion","6F"},
  {"Full Heal","6F"},
  {"Max Revive","7F"},
  {"Full Restore","8F"},
  {"Max Elixir","8F"},
  {"Nugget","8F"},
  {"HP Up","9F"},
  {"Max Potion",""},
  {"Lax Incense",""},
  {"TM60",""},
  {"TM57",""},
  {"Rare Candy",""},
  {"Ether","3F"},
  {"TM87","4F"},
  {"Super Repel","5F"},
  {"Super Potion",""},
  {"TM88",""},
  {"Ultra Ball","1F"},
  {"Escape Rope","B1F"},
  {"Carbos","B1F"},
  {"Full Restore","B1F"},
  {"Nugget","B1F"},
  {"Calcium","B1F"},
  {"Max Revive","B2F"},
  {"Full Restore","B2F"},
  {"Max Elixir","B2F"},
  {"Rare Candy","B3F"},
  {"Revive",""},
  {"Lagging Tail",""},
  {"Wave Incense",""},
  {"White Flute",""},
  {"Nugget",""},
  {"Super Potion",""},
  {"Dubious Disc",""},
  {"TM65",""},
  {"Ether",""},
  {"Revive",""},
  {"Escape Rope",""},
  {"Nugget",""},
  {"Iron Ball",""},
  {"Max Potion",""},
  {"Iron",""},
  {"Max Revive",""},
  {"Ultra Ball",""},
  {"Full Incense",""},
  {"Protector",""},
  {"Rare Candy","2F"},
  {"Max Potion","2F"},
  {"TM40","2F"},
  {"Elixir","2F"},
  {"Dragon Scale","2F"},
  {"Escape Rope","2F"},
  {"Carbos","B1F"},
  {"PP Up","B1F"},
  {"Full Restore","B1F"},
  {"Max Ether","B1F"},
  {"Hyper Potion","B1F"},
  {"Max Ether",""},
  {"TM43",""},
  {"Red Flute",""},
  {"Choice Specs",""},
  {"Hyper Potion","B1F"},
  {"Guard Spec.","B1F"},
  {"Nugget","B1F"},
  {"TM46","B2F"},
  {"Protein","B3F"},
  {"TM49","B3F"},
  {"Full Heal","B3F"},
  {"Ultra Ball","B3F"},
  {"Max Repel",""},
  {"Max Revive",""},
  {"Ultra Ball",""},
  {"Protein","1F"},
  {"PP Up","1F"},
  {"Iron","B1F"},
  {"TM72","B2F"},
  {"Full Heal","B2F"},
  {"Max Potion","B2F"},
  {"Never-Melt Ice","B3F"},
  {"Dragon Fang",""},
  {"Calcium",""},
  {"Max Elixir",""},
  {"Elixir",""},
  {"Max Potion",""},
  {"Full Heal",""},
  {"Nugget",""},
  {"Revive",""},
  {"X Speed",""},
  {"TM54",""},
  {"Revive",""},
  {"Potion",""},
  {"Hyper Potion",""},
  {"Full Heal",""},
  {"Dire Hit",""},
  {"Black Flute",""},
  {"Max Elixir",""},
  {"Rare Candy",""},
  {"TM02",""},
  {"Destiny Knot",""},
  {"Moon Stone",""},
  {"TM35",""},
  {"Reaper Cloth",""},
  {"Full Restore","1F"},
  {"Pure Incense",""},
  {"Dawn Stone",""},
  {"Escape Rope",""},
  {"TM76",""},
  {"Expert Belt",""},
  {"Max Elixir","2F"},
  {"Calcium","2F"},
  {"Protein","2F"},
  {"Max Revive","2F"},
  {"Max Revive","1F"},
  {"Full Heal","1F"},
  {"Potion","1F"},
  {"TM26","2F"},
  {"HP Up","2F"},
  {"Full Restore","2F"},
  {"Ultra Ball","3F"},
  {"TM79","3F"},
  {"Rare Candy","3F"},
  {"TM86",""},
  {"Calcium",""},
  {"Yellow Flute",""},
  {"PP Up",""},
  {"Rose Incense",""},
  {"TM55",""},
  {"TM69",""},
  {"Elixir",""},
  {"Carbos",""},
  {"Dire Hit",""},
  {"Blue Flute",""},
  {"Leaf Stone",""},
  {"TM77",""},
  {"Wise Glasses",""},
  {"Big Root",""},
  {"HP Up",""},
  {"Protein",""},
  {"Max Elixir","1F"},
  {"Nugget","1F"},
  {"Full Restore","1F"},
  {"Sea Incense","1F"},
  {"PP Up","2F"},
  {"TM24","2F"},
  {"Ultra Ball","2F"},
  {"Odd Incense","2F"},
  {"Max Revive","B1F"},
  {"Ultra Ball","B1F"},
  {"Dusk Stone","B1F"},
  {"Electirizer","B1F"},
  {"Black Sludge","B1F"},
  {"TM62",""},
  {"Luck Incense",""},
  {"Sticky Barb",""},
  {"TM86",""},
  {"PP Max",""},
  {"Rock Incense",""},
  {"TM91",""},
  {"Full Restore",""},
  {"Light Clay",""},
  {"Max Potion",""},
  {"TM69",""},
  {"Elixir","1F"},
  {"TM56","1F"},
  {"Iron","B1F"},
  {"PP Up","B1F"},
  {"Revive","B1F"},
  {"Oval Stone","B1F"},
  {"TM41",""},
  {"Mental Herb",""},
  {"TM67",""},
  {"Calcium",""},
  {"Yellow Flute",""},
  {"PP Up",""},
  {"Rose Incense",""},
  {"TM55",""},
  {"Grip Claw","B1F"},
  {"Ice Heal","B1F"},
  {"Water Stone","B2F"},
  {"Revive","B3F"},
  {"Big Pearl","B3F"},
  {"Ultra Ball","B4F"},
  {"TM13","B4F"},
  {"Magmarizer",""}
};
static const MapIt mapHid[222] = {
  {"Potion",""},
  {"Nugget",""},
  {"Nugget",""},
  {"Nugget",""},
  {"Potion",""},
  {"Nugget",""},
  {"Hyper Potion",""},
  {"Poke Ball",""},
  {"Great Ball",""},
  {"Rare Candy",""},
  {"Tiny Mushroom",""},
  {"Big Mushroom",""},
  {"Nugget",""},
  {"Heart Scale",""},
  {"Great Ball",""},
  {"Super Potion",""},
  {"Big Pearl","1F"},
  {"Great Ball","1F"},
  {"X Speed","B1F"},
  {"Revive","B1F"},
  {"Ultra Ball","B2F"},
  {"Calcium","B2F"},
  {"Full Heal",""},
  {"Great Ball",""},
  {"Super Potion","B1F"},
  {"Full Heal","B1F"},
  {"Antidote",""},
  {"Super Potion",""},
  {"Full Heal",""},
  {"Ether",""},
  {"Tiny Mushroom",""},
  {"Repel",""},
  {"Big Mushroom",""},
  {"Rare Candy",""},
  {"Super Potion",""},
  {"Super Potion",""},
  {"Super Potion",""},
  {"Super Potion",""},
  {"Antidote",""},
  {"Max Potion",""},
  {"Revive",""},
  {"Nugget",""},
  {"Full Heal",""},
  {"Full Heal",""},
  {"Awakening",""},
  {"Hyper Potion",""},
  {"Ether",""},
  {"Rare Candy",""},
  {"Ultra Ball",""},
  {"Ultra Ball","1F"},
  {"Ether","1F"},
  {"Revive","B1F"},
  {"Antidote","B1F"},
  {"Max Potion","3F"},
  {"Full Restore","5F"},
  {"Carbos","8F"},
  {"HP Up",""},
  {"Nugget",""},
  {"PP Up",""},
  {"X Attack",""},
  {"Full Heal",""},
  {"Rare Candy",""},
  {"Full Heal",""},
  {"Hyper Potion","3F"},
  {"Protein",""},
  {"Pearl",""},
  {"Hyper Potion",""},
  {"Max Ether",""},
  {"Stardust",""},
  {"Rare Candy","1F"},
  {"Ultra Ball","B1F"},
  {"Super Repel","B1F"},
  {"Pearl","B1F"},
  {"Revive","B1F"},
  {"Full Restore","B2F"},
  {"Revive",""},
  {"Stardust",""},
  {"Stardust",""},
  {"Pearl",""},
  {"Tiny Mushroom",""},
  {"Max Potion",""},
  {"Hyper Potion",""},
  {"Revive",""},
  {"Max Repel",""},
  {"Ether",""},
  {"Rare Candy",""},
  {"Ultra Ball",""},
  {"Nugget",""},
  {"Full Restore","2F"},
  {"HP Up","2F"},
  {"Hyper Potion","2F"},
  {"Full Heal","2F"},
  {"Max Revive","B1F"},
  {"Ultra Ball","B1F"},
  {"Full Restore",""},
  {"Rare Candy",""},
  {"Max Potion",""},
  {"Revive","B1F"},
  {"Full Heal","B2F"},
  {"X Sp. Def","B2F"},
  {"Elixir",""},
  {"Max Potion","1F"},
  {"Ice Heal","1F"},
  {"Revive","B1F"},
  {"Carbos","B2F"},
  {"Revive",""},
  {"Max Elixir",""},
  {"Max Potion",""},
  {"PP Up",""},
  {"PP Max",""},
  {"PP Max",""},
  {"Max Revive",""},
  {"Hyper Potion",""},
  {"Elixir",""},
  {"Poke Ball",""},
  {"Max Ether",""},
  {"Nugget",""},
  {"Tiny Mushroom",""},
  {"Revive",""},
  {"Big Mushroom",""},
  {"Nugget",""},
  {"Rare Candy",""},
  {"Full Restore",""},
  {"Dire Hit","1F"},
  {"Ultra Ball","1F"},
  {"Revive","1F"},
  {"Rare Candy",""},
  {"Max Ether",""},
  {"Hyper Potion",""},
  {"Ultra Ball",""},
  {"Hyper Potion",""},
  {"Max Potion","2F"},
  {"Iron","2F"},
  {"Max Revive","3F"},
  {"Rare Candy",""},
  {"Full Heal","1F"},
  {"Max Potion","1F"},
  {"Max Revive","2F"},
  {"PP Up","2F"},
  {"Ultra Ball","2F"},
  {"Hyper Potion","3F"},
  {"Zinc","3F"},
  {"Carbos",""},
  {"Revive",""},
  {"Elixir",""},
  {"Calcium",""},
  {"Max Ether",""},
  {"Max Elixir",""},
  {"Big Pearl",""},
  {"Pearl",""},
  {"Revive",""},
  {"Max Elixir",""},
  {"Nugget",""},
  {"Max Ether",""},
  {"Full Restore",""},
  {"Big Mushroom",""},
  {"Tiny Mushroom",""},
  {"PP Up",""},
  {"Guard Spec.",""},
  {"Max Revive",""},
  {"Star Piece",""},
  {"Hyper Potion",""},
  {"Revive",""},
  {"Max Revive",""},
  {"Max Revive",""},
  {"Ultra Ball",""},
  {"Big Mushroom",""},
  {"Nugget",""},
  {"Revive",""},
  {"Hyper Potion","1F"},
  {"Rare Candy","1F"},
  {"Revive","1F"},
  {"Ultra Ball","2F"},
  {"PP Up","2F"},
  {"Big Pearl","2F"},
  {"Zinc","2F"},
  {"Full Heal","2F"},
  {"Protein","2F"},
  {"Max Revive","B1F"},
  {"Ultra Ball","B1F"},
  {"Nugget","B1F"},
  {"Full Restore",""},
  {"Full Heal",""},
  {"Heart Scale",""},
  {"Pearl",""},
  {"Big Pearl",""},
  {"Revive",""},
  {"Max Revive",""},
  {"Calcium",""},
  {"Ether",""},
  {"Carbos",""},
  {"X Defense","1F"},
  {"X Accuracy","1F"},
  {"Max Potion","B1F"},
  {"HP Up","B1F"},
  {"PP Up",""},
  {"Max Ether",""},
  {"Max Elixir",""},
  {"Nugget",""},
  {"Elixir",""},
  {"Calcium",""},
  {"Big Pearl",""},
  {"Pearl",""},
  {"Revive",""},
  {"Max Elixir",""},
  {"Stardust",""},
  {"Deep Sea Scale",""},
  {"Deep Sea Tooth",""},
  {"Escape Rope","1F"},
  {"Ice Heal","B1F"},
  {"Pearl","B2F"},
  {"Max Revive","B3F"},
  {"Rare Candy","B3F"},
  {"Zinc","B4F"},
  {"Stardust",""},
  {"Rare Candy",""},
  {"Rare Candy",""},
  {"Iron",""},
  {"Star Piece",""},
  {"PP Up",""},
  {"Protein",""},
  {"Rare Candy",""}
};
static const char *const mapBld[222] = {
  "Elms Lab",
  "Player House",
  "Southwest House",
  "Rival House",
  "Route 46 Gatehouse",
  "Poke Mart",
  "Pokemon Center",
  "Southwest House",
  "Guide Gent House",
  "Southeast House",
  "Apricorn House",
  "Mr Pokemon House",
  "Violet Gatehouse",
  "Gym",
  "Route 36 Gatehouse",
  "Poke Mart",
  "Pokemon Center",
  "Pokemon School",
  "Northwest House",
  "Bellsprout Onyx Trade House",
  "Ruins Of Alph Gatehouse",
  "Pokemon Center",
  "Ilex Forest Gatehouse",
  "Gym Entrance",
  "Charcoal Kiln",
  "Kurt House",
  "Poke Mart",
  "Pokemon Center",
  "Gym",
  "Ilex Forest Gatehouse",
  "Daycare",
  "Radio Tower",
  "Tunnel",
  "Gym",
  "Bike Shop",
  "Game Corner",
  "Flower Shop",
  "Pokemon Center",
  "Radio Tower Observation Deck",
  "Department Store",
  "Magnet Train Station",
  "Department Store Basement",
  "Tunnel Warehouse",
  "Bills House",
  "Friendship Checker House",
  "Northeast House",
  "Name Rater House",
  "Global Terminal",
  "Department Store Elevator",
  "Radio Tower Elevator",
  "Magnet Train Station 2f Empty",
  "Goldenrod Gatehouse",
  "National Park Pokeathalon Gatehouse",
  "Bug Catching Contest",
  "Ruins Of Alph Gatehouse",
  "National Park Gatehouse",
  "Poke Mart",
  "Gym",
  "Pokemon Center",
  "Bell Tower Barrier Station",
  "Dowsing Machine House",
  "Southwest House",
  "Dance Theater",
  "Bell Tower Barrier Station Corridor",
  "Ecruteak Gatehouse",
  "Moomoo Farm House",
  "Moomoo Farm Stable",
  "Lighthouse",
  "Gym",
  "Lighthouse Exterior",
  "Lighthouse Light Room",
  "Pokemon Center",
  "Poke Mart",
  "North House",
  "Northeast House",
  "Northwest House",
  "Cafe",
  "Port Interior",
  "Port Exterior",
  "Lighthouse Elevator",
  "Battle Frontier Gatehouse",
  "Gym",
  "Kirks House",
  "Pharmacy",
  "Camerons House",
  "Central House",
  "Pokemon Center",
  "North House",
  "Pokemon Center",
  "Ecruteak Gatehouse",
  "Mahogany Gatehouse",
  "Gatehouse",
  "Hidden Power House",
  "Fishing Guru House",
  "Gym",
  "West House",
  "East House",
  "Move Tutor House",
  "Poke Mart",
  "Pokemon Center",
  "North House",
  "Week Siblings House",
  "House",
  "House",
  "Pokemon Center",
  "Town Reds House",
  "Town Blues House",
  "Town Oaks Lab",
  "0",
  "1",
  "2",
  "3",
  "4",
  "5",
  "6",
  "7",
  "8",
  "9",
  "0 South",
  "5 Fuchsia Gatehouse",
  "6 House",
  "6 Gatehouse",
  "6 East",
  "8 Gatehouse",
  "9 Fuchsia Gatehouse",
  "9 Route 12 Gatehouse",
  "0 Pokemon Center",
  "Pokemon Center",
  "0 Power Plant Repaired",
  "0 Power Plant Broken",
  "2 Fishing Brother House",
  "Gym",
  "Northeast House",
  "Trainer House",
  "Poke Mart",
  "Pokemon Center",
  "Route 1 Gatehouse",
  "Pokemon League Reception Gate",
  "East",
  "House",
  "Southeast Gatehouse",
  "Viridian Forest South Gatehouse",
  "Viridian Forest North Gatehouse",
  "Museum Of Science",
  "Northeast House",
  "Gym",
  "Poke Mart",
  "Pokemon Center",
  "Southwest House",
  "Pokemon Center",
  "Poke Mart",
  "Gym",
  "Pokemon Center",
  "North House",
  "East House",
  "West House",
  "Bike Maniac House",
  "Sea Cottage",
  "Saffron Gatehouse",
  "Underground Path Gate",
  "House",
  "Underground Path",
  "Fighting Dojo",
  "Mr Psychic House",
  "Magnet Train Station",
  "Silph Co Hq",
  "Silph Co Rotom Room",
  "Copycat House",
  "Pokemon Center",
  "Poke Mart",
  "Gym",
  "Silph Co Elevator",
  "Magnet Train Station 2f Empty",
  "Saffron Gatehouse",
  "Underground Path Gate",
  "Pokemon Center",
  "Poke Mart",
  "Fishing Dude House",
  "Pokemon Fan Club",
  "Central House",
  "South House",
  "Gym",
  "South",
  "Pokemon Center",
  "Saffron Gatehouse",
  "Saffron Gatehouse",
  "Department Store",
  "Condominiums",
  "Condominiums Roof Room",
  "Game Corner",
  "Prize Corner",
  "Restaurant",
  "Pokemon Center",
  "Gym",
  "Department Store Elevator",
  "Condominiums Left Elevator",
  "Condominiums Right Elevator",
  "House",
  "Gatehouse",
  "East",
  "Gatehouse",
  "Poke Mart",
  "Pal Park Entrance",
  "Gym",
  "Southwest House",
  "Pokemon Center",
  "Safari Zone Warden House",
  "Fishing Brother House",
  "Fuchsia Gatehouse",
  "Fuchsia Gatehouse",
  "Route 12 Gatehouse",
  "1f",
  "Cinnabar Gym",
  "Pokemon Center",
  "Pokemon Center",
  "Poke Mart",
  "Move Tutor House",
  "Battle Factory",
  "Battle Hall",
  "Battle Castle",
  "Battle Arcade",
  "Frontier Gatehouse"
};
static const MapInfo mapInfo[NUM_MAPLOC] = {
  {0,0,0,0,0,1,0,4},
  {0,0,0,1,1,1,4,1},
  {0,0,1,0,2,2,5,5},
  {0,3,1,2,4,2,10,2},
  {3,1,3,2,6,0,12,1},
  {4,2,5,2,6,2,13,7},
  {6,6,7,3,8,0,20,0},
  {12,1,10,18,8,5,20,0},
  {13,8,28,4,13,3,20,2},
  {21,12,32,8,16,6,22,0},
  {33,1,40,0,22,0,22,0},
  {34,4,40,0,22,1,22,7},
  {38,3,40,2,23,3,29,0},
  {41,0,42,4,26,7,29,0},
  {41,6,46,2,33,3,29,2},
  {47,29,48,11,36,5,31,20},
  {76,9,59,1,41,1,51,2},
  {85,4,60,6,42,2,53,1},
  {89,2,66,1,44,1,54,2},
  {91,4,67,0,45,0,56,0},
  {95,4,67,0,45,4,56,8},
  {99,2,67,3,49,4,64,0},
  {101,0,70,12,53,3,64,0},
  {101,5,82,2,56,1,64,1},
  {106,4,84,1,57,4,65,2},
  {110,9,85,6,61,5,67,13},
  {119,4,91,1,66,1,80,1},
  {123,10,92,0,67,2,81,0},
  {133,0,92,10,69,6,81,0},
  {133,4,102,0,75,2,81,7},
  {137,4,102,4,77,2,88,0},
  {141,0,106,1,79,0,88,0},
  {141,0,107,0,79,1,88,1},
  {141,0,107,0,80,0,89,0},
  {141,3,107,3,80,1,89,1},
  {144,3,110,22,81,13,90,0},
  {147,6,132,1,94,0,90,2},
  {153,4,133,3,94,3,92,2},
  {157,9,136,8,97,3,94,0},
  {166,7,144,3,100,1,94,0},
  {173,0,147,7,101,4,94,0},
  {173,5,154,0,105,0,94,6},
  {178,3,154,3,105,3,100,0},
  {181,7,157,5,108,2,100,0},
  {188,3,162,1,110,1,100,0},
  {191,0,163,7,111,5,100,0},
  {191,6,170,1,116,2,100,2},
  {197,6,171,3,118,3,102,1},
  {203,0,174,1,121,0,103,0},
  {203,0,175,1,121,1,103,1},
  {203,0,176,11,122,12,104,1},
  {203,0,187,9,134,8,105,0},
  {203,0,196,0,142,0,105,0},
  {203,0,196,0,142,0,105,0},
  {203,0,196,0,142,0,105,0},
  {418,0,259,0,219,2,214,0},
  {418,0,259,0,221,1,214,8},
  {203,0,196,0,142,0,105,3},
  {203,63,196,7,142,10,108,23},
  {266,4,203,0,152,1,131,6},
  {270,0,203,0,153,0,137,1},
  {270,3,203,2,153,0,138,5},
  {273,5,205,4,153,4,143,0},
  {278,2,209,1,157,3,143,6},
  {280,10,210,1,160,2,149,1},
  {290,0,211,0,162,3,150,0},
  {290,3,211,1,165,2,150,0},
  {293,5,212,0,167,1,150,7},
  {298,0,212,0,168,0,157,0},
  {298,7,212,1,168,1,157,1},
  {305,0,213,13,169,12,158,0},
  {305,0,226,0,181,1,158,4},
  {305,4,226,0,182,0,162,11},
  {309,3,226,1,182,0,173,2},
  {312,3,227,2,182,4,175,7},
  {315,4,229,1,186,1,182,0},
  {319,0,230,2,187,2,182,0},
  {319,6,232,4,189,1,182,0},
  {325,2,236,1,190,1,182,2},
  {327,0,237,6,191,4,184,0},
  {327,0,243,0,195,0,184,0},
  {327,7,243,1,195,0,184,1},
  {334,0,244,1,195,0,185,1},
  {334,4,245,1,195,1,186,11},
  {338,0,246,0,196,0,197,3},
  {338,11,246,0,196,2,200,0},
  {349,3,246,0,198,0,200,1},
  {352,0,246,0,198,1,201,6},
  {352,8,246,2,199,1,207,1},
  {360,10,248,0,200,1,208,0},
  {370,8,248,0,201,0,208,0},
  {378,9,248,2,201,0,208,1},
  {387,4,250,1,201,4,209,2},
  {391,12,251,0,205,3,211,0},
  {403,3,251,7,208,6,211,2},
  {406,12,258,0,214,2,213,0},
  {418,0,258,1,216,3,213,1}
};

typedef struct { char l[48]; char r[80]; u32 col; int hdr, sp, pk, pr, po; } MRow;
#define MR_MAX 700
static MRow mr[MR_MAX];
static int mapCur = 0;
static int nMr = 0, mapSel = 0, mapScr = 0, mapMissing = 0, mapVer = 0;

static void mrKey(int pk, int pr, int po) { if (nMr) { mr[nMr - 1].pk = pk; mr[nMr - 1].pr = pr; mr[nMr - 1].po = po; } }
static void mrAdd(u32 col, int hdr, int sp, const char *l, const char *fmt, ...) {
    if (nMr >= MR_MAX) return;
    MRow *r = &mr[nMr++];
    snprintf(r->l, sizeof(r->l), "%s", l);
    r->r[0] = 0;
    if (fmt) {
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(r->r, sizeof(r->r), fmt, ap);
        va_end(ap);
    }
    r->col = col; r->hdr = hdr; r->sp = sp; r->pk = -1; r->pr = r->po = 0;
}

static int mapPage(void) { return 10; }
static void mapPick(int s);

static int mapView = 0, mapPicVar = 0;     /* top screen: 0 wild Pokemon, 1 trainers, 2 items, 3 places, 4 picture */
static int mapOv = 1;                      /* 1: the overview screen (name, buildings, wild Pokemon, counts) instead of one of the lists */
#define MAP_VIEWS 5
static const char *const mapViewName[MAP_VIEWS] = { "Wild Pokemon", "Trainers", "Items", "Places", "Picture" };
/* entrance pictures (cell in the dungeon sheet) by location name */
static const struct { const char *loc; unsigned char cell; } locPic[23] = {
    { "Dark Cave", 0 }, { "Dark Cave", 1 }, { "Sprout Tower", 2 }, { "Ruins of Alph", 3 }, { "Union Cave", 4 }, { "Slowpoke Well", 5 },
    { "Ilex Forest", 6 }, { "National Park", 7 }, { "Burned Tower", 8 }, { "Bell Tower", 9 }, { "Whirl Islands", 10 }, { "Mt. Mortar", 11 },
    { "Ice Path", 12 }, { "Dragon's Den", 13 }, { "Tohjo Falls", 14 }, { "Victory Road", 15 }, { "Viridian Forest", 16 }, { "Diglett's Cave", 17 },
    { "Rock Tunnel", 18 }, { "Mt. Moon", 19 }, { "Seafoam Islands", 20 }, { "Mt. Silver", 21 }, { "Cerulean Cave", 22 } };

/* cells of the entrance pictures for location i (0, 1 or 2 of them) */
static int locPics(int i, int *cells) {
    int n = 0;
    for (int k = 0; k != 23; k++) if (!strcmp(locPic[k].loc, mapLoc[i].name) && n < 4) cells[n++] = locPic[k].cell;
    return n;
}

static void mapBuildInfo(void) {
    const MapInfo *I = &mapInfo[mapSel];
    char x[80];
    if (mapView == 1) {
        if (!I->tn) mrAdd(cDim, 0, 0, "No trainers here.", NULL);
        else if (svGen) {
            int nb = 0;
            for (int i = I->t0; i != I->t0 + I->tn; i++) nb += evFlag(0x550 + mapTr[i].id);
            snprintf(x, sizeof(x), "%d / %d beaten", nb, I->tn);
            mrAdd(cGold, 1, 0, x, NULL);
        }
        for (int i = I->t0; i != I->t0 + I->tn; i++) {
            const MapTr *t = &mapTr[i];
            int beaten = svGen ? evFlag(0x550 + t->id) : 0;
            int ace = t->n ? t->n - 1 : 0;
            snprintf(x, sizeof(x), "%s  (%d)%s%s", t->cls, t->n, t->fl[0] ? "  " : "", t->fl);
            char rt[80];
            const char *sp = t->n ? dexNameOf(t->sp[ace]) : NULL;
            snprintf(rt, sizeof(rt), "Lv %d %s", t->lv[ace], sp ? sp : "?");
            char l[48];
            snprintf(l, sizeof(l), "%s", t->name);
            mrAdd(beaten ? cGC : cText, 0, t->n ? t->sp[ace] : 0, l, "%s|%s%s", rt, beaten ? "[beaten]  " : "", x);
            mrKey(0, t->id, 0);
        }
    } else if (mapView == 2) {
        if (!I->in && !I->hn) mrAdd(cDim, 0, 0, "No items found lying around here.", NULL);
        if (I->in) mrAdd(cGold, 1, 0, "ITEMS ON THE GROUND", NULL);
        for (int i = I->i0; i != I->i0 + I->in; i++) {
            int oc = 0;
            for (int j = I->i0; j != i; j++) oc += !strcmp(mapBall[j].name, mapBall[i].name);
            mrAdd(cText, 0, 0, mapBall[i].name, "%s|", mapBall[i].fl[0] ? mapBall[i].fl : "ball");
            mrKey(1, 0, oc);
        }
        if (I->hn) mrAdd(cGold, 1, 0, "HIDDEN ITEMS (Itemfinder)", NULL);
        for (int i = I->h0; i != I->h0 + I->hn; i++) {
            int oc = 0;
            for (int j = I->h0; j != i; j++) oc += !strcmp(mapHid[j].name, mapHid[i].name);
            mrAdd(cCyan, 0, 0, mapHid[i].name, "%s|", mapHid[i].fl[0] ? mapHid[i].fl : "hidden");
            mrKey(2, 0, oc);
        }
    } else {
        if (!I->bn) mrAdd(cDim, 0, 0, "No buildings listed.", NULL);
        for (int i = I->b0; i != I->b0 + I->bn; i++) { mrAdd(cText, 0, 0, mapBld[i], NULL); mrKey(3, 0, 0); }
    }
}

static void mapBuild(void) {
    nMr = 0;
    const MapLoc *L = &mapLoc[mapSel];
    if (mapView >= 4) { mapScr = 0; return; }
    if (mapView) {
        mapBuildInfo();
        int pg0 = mapPage(), max0 = nMr > pg0 ? nMr - pg0 : 0;
        if (mapScr > max0) mapScr = max0;
        if (mapScr < 0) mapScr = 0;
        if (mapCur >= nMr) mapCur = nMr ? nMr - 1 : 0;
        while (mapCur < nMr - 1 && mr[mapCur].hdr) mapCur++;
        return;
    }
    int lastArea = -1, lastMeth = -1;
    for (int i = L->first; i != L->first + L->n; i++) {
        const MapEnc *e = &mapEnc[i];
        int ver = e->vt & 3, tm = e->vt >> 2;
        if (mapVer && ver != 3 && ver != mapVer) continue;
        int owned = dexOwnSp(e->sp);
        if (mapMissing && dexHave && owned) continue;
        if (e->area != lastArea || e->method != lastMeth) {
            char h[48];
            if (e->area) snprintf(h, sizeof(h), "%s  -  %s", mapAreaName[e->area], mapMethodName[e->method]);
            else snprintf(h, sizeof(h), "%s", mapMethodName[e->method]);
            mrAdd(cGold, 1, 0, h, NULL);
            lastArea = e->area; lastMeth = e->method;
        }
        char x[64] = "";
        if (tm != 7) snprintf(x, sizeof(x), "%s%s%s", (tm & 1) ? "Morn " : "", (tm & 2) ? "Day " : "", (tm & 4) ? "Night " : "");
        if (e->cond) {
            size_t n = strlen(x);
            snprintf(x + n, sizeof(x) - n, "%s%s", n ? "" : "", mapCondName[e->cond]);
        }
        if (ver != 3) {
            size_t n = strlen(x);
            snprintf(x + n, sizeof(x) - n, "%s%s only", n ? "  " : "", ver == 1 ? "HG" : "SS");
        }
        char l[48];
        const char *nm = dexNameOf(e->sp);
        snprintf(l, sizeof(l), "%s", nm ? nm : "?");
        char rt[24], both[128];
        if (e->method >= 10) {
            if (e->lo == e->hi) snprintf(rt, sizeof(rt), "Lv %d", e->lo); else snprintf(rt, sizeof(rt), "Lv %d-%d", e->lo, e->hi);
        } else if (e->lo == e->hi) snprintf(rt, sizeof(rt), "Lv %d  %d%%", e->lo, e->rate);
        else snprintf(rt, sizeof(rt), "Lv %d-%d  %d%%", e->lo, e->hi, e->rate);
        snprintf(both, sizeof(both), "%s|%s", rt, x);
        mrAdd(owned ? cGC : cText, 0, e->sp, l, "%s", both);
    }
    if (nMr == 0) mrAdd(cDim, 0, 0, L->n ? "Nothing matches the filters." : "No wild Pokemon here.", NULL);
    int pg = mapPage(), maxScr = nMr > pg ? nMr - pg : 0;
    if (mapScr > maxScr) mapScr = maxScr;
    if (mapScr < 0) mapScr = 0;
}


/* ---- World view: the real in-game map models, pre-rendered on a PC from the ROM (see worldpack/) ---- */
#define WORLD_DIR SAVE_DIR "/world"
#define WORLD_MAXT 24
static C3D_Tex worldTex[WORLD_MAXT];
static int worldFile = -2, worldNt = 0, worldNtx = 0, worldNty = 0, worldW = 0, worldH = 0, worldErr = 0;
static int worldVar = 0, worldZoom = 1, worldSx = 0, worldSy = 0;
static void worldFree(void) {
    for (int i = 0; i != worldNt; i++) C3D_TexDelete(&worldTex[i]);
    worldNt = 0; worldFile = -2; worldErr = 0;
}
/* 0 ok, 1 file missing, 2 bad file / out of memory */
static int worldLoad(int file, int w, int h) {
    if (file == worldFile) return worldErr;
    worldFree();
    worldFile = file; worldErr = 1;
    char path[96];
    snprintf(path, sizeof(path), "romfs:/world/%03d.pww", file);      /* built into the app */
    FILE *f = fopen(path, "rb");
    if (!f) {                                                          /* or loose on the SD card */
        snprintf(path, sizeof(path), WORLD_DIR "/%03d.pww", file);
        f = fopen(path, "rb");
    }
    if (!f) return worldErr;
    worldErr = 2;
    u8 hd[20]; u16 pal[256];
    if (fread(hd, 1, 20, f) != 20 || memcmp(hd, "PWW1", 4) != 0) { fclose(f); return worldErr; }
    int fw = hd[4] | (hd[5] << 8), fh = hd[6] | (hd[7] << 8), ntx = hd[8] | (hd[9] << 8), nty = hd[10] | (hd[11] << 8);
    if (fw != w || fh != h || ntx * nty > WORLD_MAXT || ntx < 1 || nty < 1 || fread(pal, 2, 256, f) != 256) { fclose(f); return worldErr; }
    u8 *buf = (u8 *)malloc(65536);
    if (!buf) { fclose(f); return worldErr; }
    int ok = 1;
    for (int t = 0; t != ntx * nty && ok; t++) {
        if (fread(buf, 1, 65536, f) != 65536) { ok = 0; break; }
        if (!C3D_TexInit(&worldTex[t], 256, 256, GPU_RGB565)) { ok = 0; break; }
        worldNt = t + 1;
        u16 *dst = (u16 *)worldTex[t].data;
        for (int i = 0; i != 65536; i++) dst[i] = pal[buf[i]];
        GSPGPU_FlushDataCache(dst, 131072);
        C3D_TexSetFilter(&worldTex[t], GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetWrap(&worldTex[t], GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    }
    free(buf); fclose(f);
    if (!ok) { worldFree(); worldFile = file; worldErr = 2; return worldErr; }
    worldNtx = ntx; worldNty = nty; worldW = fw; worldH = fh; worldErr = 0;
    return 0;
}
static const WorldEnt *worldCur(int sel) {
    int n = worldN[sel];
    if (!n) return NULL;
    return &worldEnt[worldFirst[sel] + (worldVar % n + n) % n];
}
static void worldClamp(void) {
    int vw = 400 / worldZoom, vh = 214 / worldZoom;
    int mx = worldW - vw, my = worldH - vh;
    if (mx < 0) mx = 0;
    if (my < 0) my = 0;
    if (worldSx > mx) worldSx = mx;
    if (worldSy > my) worldSy = my;
    if (worldSx < 0) worldSx = 0;
    if (worldSy < 0) worldSy = 0;
}
/* ---- Detail screen: the world picture with the exact spot of every trainer, item and door ---- */
#define WMAXPT 200
static int mapDetail = 0, wFilter = 0, wSel = -1, wListScr = 0, wCenter = 0, wMarkers = 1;
static const char *const wFilterName[5] = { "All", "Battles", "Items", "Places", "People" };
#ifndef NPC_FILE
#define NPC_FILE "romfs:/npc.bin"
#endif
/* what an NPC or a sign says: one string of romfs/npc.bin, read when it is needed */
static int wTxt = 0, wTxtRef = -1;
static char wTxtBuf[460];
static const char *npcText(int ref) {
    if (ref == wTxtRef) return wTxtBuf;
    wTxtRef = -1; wTxtBuf[0] = 0;
    FILE *f = fopen(NPC_FILE, "rb");
    if (!f) { snprintf(wTxtBuf, sizeof wTxtBuf, "(npc.bin is missing from the app)"); return wTxtBuf; }
    unsigned char h[8];
    if (fread(h, 1, 8, f) == 8 && memcmp(h, "NPT1", 4) == 0) {
        unsigned n = h[4] | (h[5] << 8) | (h[6] << 16) | ((unsigned)h[7] << 24);
        unsigned o[2];
        if ((unsigned)ref < n && fseek(f, 8 + 4 * ref, SEEK_SET) == 0 && fread(o, 4, 2, f) == 2 && o[1] > o[0] && o[1] - o[0] < sizeof wTxtBuf + 1) {
            fseek(f, (long)o[0], SEEK_SET);
            size_t k = o[1] - o[0];
            if (k > sizeof wTxtBuf) k = sizeof wTxtBuf;
            size_t g = fread(wTxtBuf, 1, k, f);
            wTxtBuf[g < sizeof wTxtBuf ? g : sizeof wTxtBuf - 1] = 0;
            wTxtRef = ref;
        }
    }
    fclose(f);
    return wTxtBuf;
}
static int wBackVar = -1, wBackSel = -1;
static int wMatch(int k) {
    return wFilter == 0 || (wFilter == 1 && (k == 0 || k == 4)) || (wFilter == 2 && (k == 1 || k == 2 || k == 5)) || (wFilter == 3 && (k == 3 || k == 6)) || (wFilter == 4 && (k == 7 || k == 8));
}
static u32 wCol(const WorldPt *p, int beaten) {
    switch (p->kind) {
        case 0: return beaten ? cGC : cRed2;
        case 1: return cGold;
        case 2: return cCyan;
        case 4: return cRed;
        case 5: return cGreen;
        case 6: return cGA;
        case 7: return C2D_Color32(240, 150, 210, 255);
        case 8: return C2D_Color32(205, 165, 95, 255);
        default: return cOn;
    }
}
static int wBeaten(const WorldPt *p) { return p->kind == 0 && svGen && evFlag(0x550 + p->ref); }
static int wMatched(const WorldEnt *E, int *ix) {
    int n = 0;
    for (int i = 0; i != E->ptn && n < WMAXPT; i++) if (wMatch(worldPt[E->pt0 + i].kind)) ix[n++] = i;
    return n;
}
static void wFirstSel(void) {
    const WorldEnt *E = worldCur(mapSel);
    int ix[WMAXPT], n = E ? wMatched(E, ix) : 0;
    wSel = n ? ix[0] : -1; wListScr = 0; wCenter = 1; wTxt = 0;
}
static void wStep(int dir) {
    const WorldEnt *E = worldCur(mapSel);
    if (!E) return;
    int ix[WMAXPT], n = wMatched(E, ix);
    if (!n) { wSel = -1; return; }
    int cur = -1;
    for (int i = 0; i != n; i++) if (ix[i] == wSel) cur = i;
    cur = cur < 0 ? 0 : (cur + dir + n) % n;
    wSel = ix[cur]; wCenter = 1;
    if (cur < wListScr) wListScr = cur;
    if (cur >= wListScr + 8) wListScr = cur - 7;
}
/* time of day for the pictures: 0 Auto (3DS clock), 1 Morning, 2 Day, 3 Evening, 4 Night */
#define TOD_FILE SAVE_DIR "/tod.cfg"
static int todSet = -1;
static const char *const todName[5] = { "Auto", "Morning", "Day", "Evening", "Night" };
static void todLoad(void) {
    if (todSet >= 0) return;
    todSet = 0;
    FILE *f = fopen(TOD_FILE, "rb");
    if (f) { int c = fgetc(f); if (c >= 0 && c <= 4) todSet = c; fclose(f); }
}
static void todCycle(void) {
    todLoad();
    todSet = (todSet + 1) % 5;
    FILE *f = fopen(TOD_FILE, "wb");
    if (f) { fputc(todSet, f); fclose(f); }
}
/* the band in use now: 1 morning, 2 day, 3 evening, 4 night (game bands) */
static int todNow(void) {
    todLoad();
    if (todSet) return todSet;
    time_t t = time(NULL);
    struct tm *lt = localtime(&t);
    int h = lt ? lt->tm_hour : 12;
    return h >= 4 && h < 10 ? 1 : (h >= 10 && h < 18 ? 2 : (h >= 18 && h < 20 ? 3 : 4));
}
/* colour wash over a picture area */
static void todWash(float x, float y, float w, float h) {
    switch (todNow()) {
        case 1: C2D_DrawRectSolid(x, y, Z_ROW + 0.05f, w, h, C2D_Color32(255, 235, 170, 28)); break;
        case 3: C2D_DrawRectSolid(x, y, Z_ROW + 0.05f, w, h, C2D_Color32(255, 130, 40, 70)); break;
        case 4: C2D_DrawRectSolid(x, y, Z_ROW + 0.05f, w, h, C2D_Color32(10, 20, 80, 130)); break;
        default: break;
    }
}
static const char *todLabel(void) {
    todLoad();
    return todSet ? todName[todSet] : todName[todNow()];
}
/* floor (index within the place) a door leads to, or -1 */
static int wLink(const WorldEnt *E, const WorldPt *p) {
    (void)E;
    if (p->kind != 3 || p->ref == 0) return -1;
    int f = (int)p->ref - 1 - (int)worldFirst[mapSel];
    return f >= 0 && f < worldN[mapSel] ? f : -1;
}
/* text broken into at most 3 lines at spaces */
static void wWrap(float x, float y, u32 col, const char *t, int per, int maxl) {
    char buf[96];
    int len = (int)strlen(t), pos = 0;
    for (int l = 0; l != maxl && pos < len; l++) {
        int n = len - pos < per ? len - pos : per;
        if (pos + n < len) { int k = n; while (k > per / 2 && t[pos + k] != ' ') k--; if (t[pos + k] == ' ') n = k + 1; }
        if (n > 95) n = 95;
        memcpy(buf, t + pos, (size_t)n); buf[n] = 0;
        if (l == maxl - 1 && pos + n < len && n > 3) { buf[n - 3] = '.'; buf[n - 2] = '.'; buf[n - 1] = '.'; }
        TF(x, y + 10.0f * (float)l, 0.3f, 316, col, "%s", buf);
        pos += n;
    }
}
#ifndef TRT_FILE
#define TRT_FILE "romfs:/trteams.bin"
#endif
/* a trainer's full team (romfs/trteams.bin): level, ability, held item and the four moves of each Pokemon */
typedef struct { unsigned char lv, abil; unsigned short sp, item, mv[4]; unsigned char a1, a2; } TrMon;
static TrMon trM[6];
static int trN = 0, trKey = -1, trOk = 0, wTeamOn = 0, trDbl = 0;
static int trLoad(int kind, int ref) {
    int key = kind * 4096 + ref;
    if (key == trKey) return trOk;
    trKey = key; trOk = 0; trN = 0; trDbl = 0;
    FILE *f = fopen(TRT_FILE, "rb");
    if (!f) return 0;
    unsigned char h[8];
    if (fread(h, 1, 8, f) == 8 && memcmp(h, "TRT1", 4) == 0) {
        unsigned n = h[4] | (h[5] << 8), ns = h[6] | (h[7] << 8);
        long id = ref;
        if (kind == 4) {
            unsigned short v = 0xFFFF;
            id = -1;
            if ((unsigned)ref < ns && fseek(f, 8 + 2 * ref, SEEK_SET) == 0 && fread(&v, 2, 1, f) == 1 && v != 0xFFFF) id = v;
        }
        unsigned o[2];
        if (id >= 0 && (unsigned)id < n && fseek(f, (long)(8 + 2 * ns + 4 * id), SEEK_SET) == 0 && fread(o, 4, 2, f) == 2 && o[1] > o[0] + 2 && o[1] - o[0] <= 2 + 16 * 6) {
            unsigned char b[2 + 16 * 6];
            size_t k = o[1] - o[0];
            if (fseek(f, (long)o[0], SEEK_SET) == 0 && fread(b, 1, k, f) == k) {
                trN = b[0] > 6 ? 6 : b[0]; trDbl = b[1];
                for (int i = 0; i != trN && 2 + 16 * i + 16 <= (int)k; i++) {
                    const unsigned char *q = b + 2 + 16 * i;
                    TrMon *m = &trM[i];
                    m->lv = q[0]; m->abil = q[1]; m->sp = (unsigned short)(q[2] | (q[3] << 8)); m->item = (unsigned short)(q[4] | (q[5] << 8));
                    for (int j = 0; j != 4; j++) m->mv[j] = (unsigned short)(q[6 + 2 * j] | (q[7 + 2 * j] << 8));
                    m->a1 = q[14]; m->a2 = q[15];
                    trOk = i + 1;
                }
            }
        }
    }
    fclose(f);
    if (trOk) trN = trOk;
    return trOk;
}
static int trWanted(const WorldPt *p) { return p && (p->kind == 0 || p->kind == 4); }
static void drawTeamTop(const WorldPt *p) {
    const char *cls = "", *name = "";
    int beaten = 0;
    if (p->kind == 4) { cls = spTr[p->ref].cls; name = spTr[p->ref].name; }
    else {
        const MapInfo *I = &mapInfo[mapSel];
        for (int i = I->t0; i != I->t0 + I->tn; i++) if (mapTr[i].id == p->ref) { cls = mapTr[i].cls; name = mapTr[i].name; break; }
        beaten = wBeaten(p);
    }
    C2D_DrawRectSolid(0, 0, Z_BG, 400, 240, cBg);
    C2D_DrawRectSolid(0, 0, Z_PANEL, 400, 22, cRed);
    TF(6, 3, 0.45f, 300, cText, "%s %s%s", cls, name, beaten ? "  [beaten]" : "");
    int have = trLoad(p->kind, p->ref);
    TRF(394, 5, 0.34f, 90, cText, "%s", have && trDbl ? "double battle" : "");
    if (!have) {
        TC(200, 110, 0.4f, cDim, "Team data not found in the app.");
        return;
    }
    for (int i = 0; i != trN; i++) {
        const TrMon *m = &trM[i];
        float x = (float)(i & 1) * 200.0f, y = 25.0f + (float)(i >> 1) * 71.0f;
        C2D_DrawRectSolid(x + 2, y, Z_ROW, 196, 69, (i & 1) ? cRow : cPanel);
        drawSpriteCell(m->sp, 0, x + 4, y + 3, 40, 1.0f);
        const char *nm = dexNameOf(m->sp);
        TF(x + 46, y + 2, 0.4f, 148, cGold, "Lv%d %s", m->lv, nm ? nm : "?");
        char ab[64];
        const char *a1 = abilityNames[m->a1], *a2 = abilityNames[m->a2];
        if (m->abil == 1 || (m->abil == 0 && (m->a2 == 0 || m->a2 == m->a1))) snprintf(ab, sizeof ab, "%s", a1);
        else if (m->abil == 2) snprintf(ab, sizeof ab, "%s", a2);
        else snprintf(ab, sizeof ab, "%s / %s", a1, a2);
        TF(x + 46, y + 15, 0.3f, 148, cCyan, "%s", ab);
        TF(x + 46, y + 26, 0.3f, 148, cDim, "%s", m->item > 0 && m->item <= 536 ? itemNames[m->item] : "no item");
        for (int j = 0; j != 4; j++) {
            TF(x + 6 + (float)(j & 1) * 96.0f, y + 43 + (float)(j >> 1) * 11.0f, 0.3f, 92, cText, "%s", m->mv[j] >= 1 && m->mv[j] <= 467 ? moveNames[m->mv[j]] : "-");
        }
    }
}
static void wTeam(const char *cls, const char *name, int n, const unsigned char *lv, const unsigned short *sp, int beaten) {
    TF(4, 209, 0.34f, 312, cText, "%s %s%s", cls, name, beaten ? "  [beaten]" : "");
    char l1[96] = "", l2[96] = "";
    for (int m = 0; m != n; m++) {
        const char *nm = dexNameOf(sp[m]);
        char *l = m < 3 ? l1 : l2;
        size_t o = strlen(l);
        snprintf(l + o, sizeof(l1) - o, "%sLv%d %s", o ? ", " : "", lv[m], nm ? nm : "?");
    }
    TF(4, 220, 0.3f, 312, cDim, "%s", l1);
    if (l2[0]) TF(4, 230, 0.3f, 312, cDim, "%s", l2);
}
static void drawMapDetailTop(void) {
    const WorldEnt *E = worldCur(mapSel);
    if (wTeamOn && !(E && wSel >= 0 && trWanted(&worldPt[E->pt0 + wSel]))) wTeamOn = 0;
    if (wTeamOn) { drawTeamTop(&worldPt[E->pt0 + wSel]); return; }
    if (!E) { TC(200, 120, 0.42f, cDim, "No map view for this place."); return; }
    int err = worldLoad(E->file, E->w, E->h);
    if (err) {
        TC(200, 100, 0.42f, cDim, err == 1 ? "World pictures not found in the app." : "Could not load the world picture.");
        TC(200, 122, 0.34f, cDim, "Build with the romfs folder, or copy it to the SD card as");
        TC(200, 136, 0.34f, cDim, "3ds/pokewalker/world");
        return;
    }
    int n = worldN[mapSel], z = worldZoom;
    if (wCenter && wSel >= 0) {
        const WorldPt *p = &worldPt[E->pt0 + wSel];
        worldSx = p->px - 200 / z; worldSy = p->py - 107 / z;
    }
    wCenter = 0;
    worldClamp();
    float W = 256.0f;
    float offx = worldW * z < 400 ? (400 - worldW * z) / 2.0f : 0.0f;
    float offy = worldH * z < 214 ? (214 - worldH * z) / 2.0f : 0.0f;
    int vw = 400 / z + 1, vh = 214 / z + 1;
    for (int ty = 0; ty != worldNty; ty++) {
        for (int tx = 0; tx != worldNtx; tx++) {
            int ix0 = tx * 256, iy0 = ty * 256;
            int cx0 = worldSx > ix0 ? worldSx : ix0, cy0 = worldSy > iy0 ? worldSy : iy0;
            int ex = ix0 + 256 < worldW ? ix0 + 256 : worldW, ey = iy0 + 256 < worldH ? iy0 + 256 : worldH;
            int cx1 = worldSx + vw < ex ? worldSx + vw : ex, cy1 = worldSy + vh < ey ? worldSy + vh : ey;
            if (cx1 <= cx0 || cy1 <= cy0) continue;
            Tex3DS_SubTexture sub;
            sub.width = (u16)(cx1 - cx0); sub.height = (u16)(cy1 - cy0);
            sub.left = (float)(cx0 - ix0) / W; sub.right = (float)(cx1 - ix0) / W;
            sub.top = 1.0f - (float)(cy0 - iy0) / W; sub.bottom = 1.0f - (float)(cy1 - iy0) / W;   /* normal (not rotated) sub-texture */
            C2D_Image img = { &worldTex[ty * worldNtx + tx], &sub };
            C2D_DrawImageAt(img, offx + (float)((cx0 - worldSx) * z), 26.0f + offy + (float)((cy0 - worldSy) * z), Z_ROW, NULL, (float)z, (float)z);
        }
    }
    todWash(0, 26, 400, 188);
    if (wMarkers) {
        float r = 2.5f * (float)z + 1.0f;
        for (int pass = 0; pass != 2; pass++) {
            for (int i = 0; i != E->ptn; i++) {
                const WorldPt *p = &worldPt[E->pt0 + i];
                if (!wMatch(p->kind) || ((i == wSel) != (pass == 1))) continue;
                float sx = offx + (float)((p->px - worldSx) * z), sy = 26.0f + offy + (float)((p->py - worldSy) * z);
                if (sx < -8 || sx > 408 || sy < 24 || sy > 218) continue;
                if (i == wSel) {
                    C2D_DrawCircleSolid(sx, sy, Z_MARK, r + 4, cText);
                    C2D_DrawCircleSolid(sx, sy, Z_MARK + 0.01f, r + 2.5f, cDark);
                } else {
                    C2D_DrawCircleSolid(sx, sy, Z_MARK, r + 1.2f, cDark);
                }
                C2D_DrawCircleSolid(sx, sy, Z_FG, r, wCol(p, wBeaten(p)));
            }
        }
    }
    C2D_DrawRectSolid(0, 214, Z_TOP, 400, 26, cDark);
    txZ = Z_TOP + 0.05f;
    if (wSel >= 0) {
        const WorldPt *p = &worldPt[E->pt0 + wSel];
        static const char *const kns[9] = { "Trainer", "Item", "Hidden item", "Door", "Battle", "Gift", "Shop", "NPC", "Sign" };
        const char *kn = kns[p->kind % 9];
        int lnk = wLink(E, p) >= 0;
        TF(6, 216, 0.4f, 340, wCol(p, wBeaten(p)), "%s: %s%s%s", kn, p->lab, wBeaten(p) ? "  [beaten]" : "", lnk ? "   (A: go in)" : (p->kind >= 7 ? "   (A: read)" : (p->kind == 0 || p->kind == 4 ? "   (A: team)" : "")));
    } else {
        TF(6, 216, 0.4f, 340, cDim, "Nothing to show for this filter.");
    }
    TF(6, 229, 0.3f, 250, cDim, "%s%s  [SELECT: %s]", E->lab, n > 1 ? " (left/right: floor)" : "", todLabel());
    TRF(394, 229, 0.3f, 150, cDim, "L/R zoom x%d  Y filter  X markers  B %s", z == 1 ? 2 : 1, wTeamOn ? "map" : (wBackVar >= 0 ? "back out" : "close"));
    txZ = Z_FG;
}
static void drawMapDetailBottom(void) {
    const WorldEnt *E = worldCur(mapSel);
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "DETAIL  %s", mapLoc[mapSel].name);
    if (!E) { TC(160, 120, 0.42f, cDim, "No map picture for this place."); return; }
    if (wTxt && (wSel < 0 || worldPt[E->pt0 + wSel].kind < 7)) wTxt = 0;
    if (wTxt) {
        const WorldPt *p = &worldPt[E->pt0 + wSel];
        C2D_DrawRectSolid(0, 26, Z_ROW, 320, 16, cPanel);
        TF(6, 28, 0.4f, 308, wCol(p, 0), "%s", p->lab);
        const char *t = npcText(p->ref);
        char ln[96]; int len = (int)strlen(t), pos = 0, row = 0;
        while (pos < len && row < 17) {
            int n = len - pos < 58 ? len - pos : 58;
            if (pos + n < len) { int k = n; while (k > 30 && t[pos + k] != ' ') k--; if (t[pos + k] == ' ') n = k + 1; }
            memcpy(ln, t + pos, (size_t)n); ln[n] = 0;
            TF(8, 48.0f + 12.0f * (float)row, 0.36f, 306, cText, "%s", ln);
            pos += n; row++;
        }
        TF(6, 226, 0.3f, 308, cDim, "up/down: next   A or B: back to the list   ( / = next box,  | = other answer )");
        return;
    }
    int cnt[5] = { 0, 0, 0, 0, 0 };
    for (int i = 0; i != E->ptn; i++) {
        int k = worldPt[E->pt0 + i].kind;
        cnt[0]++;
        if (k == 0 || k == 4) cnt[1]++;
        else if (k == 1 || k == 2 || k == 5) cnt[2]++;
        else if (k == 3 || k == 6) cnt[3]++;
        else cnt[4]++;
    }
    for (int t = 0; t != 5; t++) {
        C2D_DrawRectSolid((float)(t * 64), 26, Z_ROW, 63, 18, t == wFilter ? cCursor : cPanel);
        TC((float)(t * 64 + 32), 29, 0.36f, t == wFilter ? cText : cDim, "%s %d", wFilterName[t], cnt[t]);
    }
    int ix[WMAXPT], n = wMatched(E, ix);
    int cur = -1;
    for (int i = 0; i != n; i++) if (ix[i] == wSel) cur = i;
    for (int r = 0; r != 8; r++) {
        int k = wListScr + r;
        if (k >= n) break;
        const WorldPt *p = &worldPt[E->pt0 + ix[k]];
        float y = 46.0f + (float)(r * 20);
        int beaten = wBeaten(p);
        C2D_DrawRectSolid(0, y, Z_ROW, 320, 19, k == cur ? cSel : ((k & 1) ? cRow : cPanel));
        C2D_DrawCircleSolid(9, y + 9.5f, Z_FG, 4, wCol(p, beaten));
        TF(18, y + 3, 0.38f, 226, beaten ? cGC : cText, "%s", p->lab);
        { static const char *const tg[9] = { "trainer", "item", "hidden", "door", "battle", "gift", "shop", "npc", "sign" };
          TRF(314, y + 5, 0.3f, 70, cDim, "%s", p->kind == 0 && beaten ? "beaten" : tg[p->kind % 9]); }
    }
    if (n == 0) TC(160, 110, 0.4f, cDim, "None here.");
    if (n > 8) {
        float h = 160.0f * 8.0f / (float)n, y0 = 46.0f + 160.0f * (float)wListScr / (float)n;
        C2D_DrawRectSolid(317, y0, Z_MARK, 3, h, cDim);
    }
    C2D_DrawRectSolid(0, 208, Z_PANEL, 320, 32, cDark);
    if (wSel >= 0) {
        const WorldPt *p = &worldPt[E->pt0 + wSel];
        if (p->kind == 0) {
            const MapInfo *I = &mapInfo[mapSel];
            const MapTr *t = NULL;
            for (int i = I->t0; i != I->t0 + I->tn; i++) if (mapTr[i].id == p->ref) { t = &mapTr[i]; break; }
            if (t) wTeam(t->cls, t->name, t->n, t->lv, t->sp, wBeaten(p));
            else TF(4, 209, 0.34f, 312, cText, "%s", p->lab);
        } else if (p->kind == 4) {
            const SpTr *t = &spTr[p->ref];
            wTeam(t->cls, t->name, t->n, t->lv, t->sp, 0);
        } else if (p->kind == 1) {
            TF(4, 209, 0.34f, 312, cGold, "Item on the ground: %s", p->lab);
            TF(4, 221, 0.3f, 312, cDim, "%s", E->lab);
        } else if (p->kind == 2) {
            TF(4, 209, 0.34f, 312, cCyan, "Hidden item: %s", p->lab);
            TF(4, 221, 0.3f, 312, cDim, "Needs the Itemfinder.  %s", E->lab);
        } else if (p->kind == 5) {
            TF(4, 209, 0.34f, 312, cGreen, "%s", p->lab);
            TF(4, 221, 0.3f, 312, cDim, "Given to you here.  %s", E->lab);
        } else if (p->kind == 6) {
            TF(4, 209, 0.34f, 312, cGA, "%s", p->lab);
            wWrap(4, 220, cDim, shopList[p->ref], 76, 2);
        } else if (p->kind >= 7) {
            TF(4, 209, 0.34f, 312, wCol(p, 0), "%s", p->lab);
            wWrap(4, 220, cDim, npcText(p->ref), 76, 2);
        } else {
            TF(4, 209, 0.34f, 312, cOn, "Door: %s", p->lab);
            TF(4, 221, 0.3f, 312, cDim, "%s%s", wLink(E, p) >= 0 ? "A: go inside.  " : "", E->lab);
        }
    }
}
static void detailEnter(void) {
    if (!worldN[mapSel]) { statusMsg = "No map picture for this place"; return; }
    mapDetail = 1; wTxt = 0; wTeamOn = 0; wFilter = 0; worldVar = 0; wBackVar = -1; worldSx = worldSy = 0; wFirstSel();
}
static int wLow(const char *a, const char *b) {
    /* loose name match: one contains the other, ignoring case */
    char x[64], y[64];
    int i = 0;
    for (; a[i] && i < 63; i++) x[i] = (char)tolower((unsigned char)a[i]);
    x[i] = 0;
    for (i = 0; b[i] && i < 63; i++) y[i] = (char)tolower((unsigned char)b[i]);
    y[i] = 0;
    return x[0] && y[0] && (strstr(x, y) || strstr(y, x));
}
/* open the Detail screen on the spot belonging to a list row */
static void detailEnterAt(const MRow *r) {
    detailEnter();
    if (!mapDetail || !r || r->pk < 0) return;
    int occ = 0;
    for (int f = 0; f != worldN[mapSel]; f++) {
        const WorldEnt *E = &worldEnt[worldFirst[mapSel] + f];
        for (int i = 0; i != E->ptn; i++) {
            const WorldPt *p = &worldPt[E->pt0 + i];
            int hit = 0;
            if (r->pk == 0) hit = p->kind == 0 && (int)p->ref == r->pr;
            else if (r->pk == 1 || r->pk == 2) {
                if (p->kind == r->pk && !strcmp(p->lab, r->l)) { hit = occ == r->po; occ++; }
            } else if (r->pk == 3) hit = (p->kind == 3 || p->kind == 6) && wLow(p->lab, r->l);
            if (hit) { worldVar = f; wFilter = 0; wSel = i; wCenter = 1; worldSx = worldSy = 0; wTeamOn = trWanted(p); return; }
        }
    }
    statusMsg = "That spot is not on the picture";
}
static void detailInput(u32 down, u32 rep) {
    const WorldEnt *E = worldCur(mapSel);
    if (down & KEY_B) {
        if (wTxt) { wTxt = 0; return; }
        if (wTeamOn) { wTeamOn = 0; return; }
        if (wBackVar >= 0) { worldVar = wBackVar; wSel = wBackSel; wBackVar = -1; wCenter = 1; worldSx = worldSy = 0; }
        else { mapDetail = 0; if (evRet) { mapOpen = 0; if (evRet == 2) infoOpen = 1; else toolOpen = 1; evRet = 0; } }
        return;
    }
    if (rep & KEY_DDOWN) wStep(1);
    if (rep & KEY_DUP) wStep(-1);
    if (down & KEY_R) { if (worldZoom != 2) { worldZoom = 2; wCenter = wSel >= 0; } }
    if (down & KEY_L) { if (worldZoom != 1) { worldZoom = 1; wCenter = wSel >= 0; } }
    if (worldN[mapSel] > 1) {
        if (down & KEY_DRIGHT) { worldVar++; wBackVar = -1; worldSx = worldSy = 0; wFirstSel(); }
        if (down & KEY_DLEFT) { worldVar--; wBackVar = -1; worldSx = worldSy = 0; wFirstSel(); }
    }
    if (down & KEY_A && E && wSel >= 0) {
        int f = wLink(E, &worldPt[E->pt0 + wSel]);
        if (worldPt[E->pt0 + wSel].kind >= 7) wTxt = !wTxt;
        if (trWanted(&worldPt[E->pt0 + wSel])) wTeamOn = !wTeamOn;
        if (f >= 0) { wBackVar = (worldVar % worldN[mapSel] + worldN[mapSel]) % worldN[mapSel]; wBackSel = wSel; worldVar = f; worldSx = worldSy = 0; wFirstSel(); }
    }
    if (down & KEY_Y) { wFilter = (wFilter + 1) % 5; wTxt = 0; wFirstSel(); }
    if (down & KEY_X) wMarkers = !wMarkers;
    if (down & KEY_SELECT) todCycle();
    circlePosition cp;
    hidCircleRead(&cp);
    int sp = 6 / worldZoom + 1;
    if (cp.dx > 20 || cp.dx < -20) { worldSx += cp.dx * sp / 40; wCenter = 0; }
    if (cp.dy > 20 || cp.dy < -20) { worldSy -= cp.dy * sp / 40; wCenter = 0; }
    if (down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        if (E && t.py >= 26 && t.py < 44) { wFilter = t.px / 64; if (wFilter > 4) wFilter = 4; wTxt = 0; wFirstSel(); }
        else if (E && t.py >= 46 && t.py < 206) {
            int ix[WMAXPT], n = wMatched(E, ix), k = wListScr + (t.py - 46) / 20;
            if (k < n) { wSel = ix[k]; wCenter = 1; }
        }
    }
}

/* load the entrance picture sheet for a time of day (only one is kept in memory) */
static void dgSelect(int band) {
    if (band == dgBand && dgSheet) return;
    if (dgSheet) { C2D_SpriteSheetFree(dgSheet); dgSheet = NULL; }
    dgOk = 0; dgBand = band;
    switch (band) {
        case 1: dgSheet = C2D_SpriteSheetLoadFromMem(dungeonm_t3x, dungeonm_t3x_size); break;
        case 3: dgSheet = C2D_SpriteSheetLoadFromMem(dungeone_t3x, dungeone_t3x_size); break;
        case 4: dgSheet = C2D_SpriteSheetLoadFromMem(dungeonn_t3x, dungeonn_t3x_size); break;
        default: dgSheet = C2D_SpriteSheetLoadFromMem(dungeon_t3x, dungeon_t3x_size); break;
    }
    if (dgSheet) { dgImg = C2D_SpriteSheetGetImage(dgSheet, 0); dgOk = dgImg.tex != NULL; }
}
/* ---- overview: the same kind of screen the Diamond/Pearl/Platinum and Black/White apps open on ---- */
static const char *mapKindName(int k) { return k == 0 ? "Town or city" : k == 1 ? "Route" : k == 2 ? "Cave, tower or landmark" : k == 3 ? "Sea route" : "Special area"; }
static int mapGymOf(const char *city, char *o, size_t n) {
    for (int g = 0; g != 16; g++) {
        const char *ld = g < 8 ? johtoGym[g].leader : kantoGym[g - 8].leader, *cy = g < 8 ? johtoGym[g].city : kantoGym[g - 8].city, *ty = g < 8 ? johtoGym[g].type : kantoGym[g - 8].type;
        if (!strcmp(cy, city)) { snprintf(o, n, "Gym: %s (%s)", ld, ty); return 1; }
    }
    return 0;
}
static void mapWrap(float x, float y, float sc, u32 col, const char *t, int per, int maxl) {
    char buf[128];
    int len = (int)strlen(t), pos = 0;
    for (int l = 0; l != maxl && pos < len; l++) {
        int n = len - pos < per ? len - pos : per;
        if (pos + n < len) { int k = n; while (k > per / 2 && t[pos + k] != ' ') k--; if (t[pos + k] == ' ') n = k + 1; }
        if (n > 127) n = 127;
        memcpy(buf, t + pos, (size_t)n); buf[n] = 0;
        if (l == maxl - 1 && pos + n < len && n > 3) { buf[n - 3] = '.'; buf[n - 2] = '.'; buf[n - 1] = '.'; }
        TF(x, y + 13.0f * (float)l, sc, 380, col, "%s", buf);
        pos += n;
    }
}
static void mapWildSummary(const MapLoc *L, char *o, size_t n) {
    static unsigned char seen[1024];
    memset(seen, 0, sizeof seen);
    int cnt = 0, shown = 0; size_t len = 0; o[0] = 0;
    for (int i = L->first; i != L->first + L->n; i++) {
        const MapEnc *e = &mapEnc[i]; int ver = e->vt & 3;
        if (e->sp < 1 || e->sp >= (int)sizeof seen || seen[e->sp]) continue;
        if (mapVer && ver != 3 && ver != mapVer) continue;
        seen[e->sp] = 1; cnt++;
        const char *nm = dexNameOf(e->sp);
        if (shown < 12 && nm && len + 20 < n) { len += (size_t)snprintf(o + len, n - len, "%s%s", shown ? ", " : "", nm); shown++; }
    }
    if (cnt > shown && len + 16 < n) snprintf(o + len, n - len, "%sand %d more", shown ? " " : "", cnt - shown);
}
static void drawMapOverview(void) {
    const MapLoc *L = &mapLoc[mapSel]; const MapInfo *I = &mapInfo[mapSel];
    T(8, 1, 0.6f, cText, "MAP DATA");
    TR(392, 6, 0.42f, cText, "%s  %s", L->region ? "Kanto" : "Johto", mapVer == 1 ? "HeartGold" : (mapVer == 2 ? "SoulSilver" : "HG + SS"));
    TF(10, 30, 0.7f, 380, cGold, "%s", L->name);
    char gym[64];
    if (mapGymOf(L->name, gym, sizeof gym)) TF(12, 62, 0.4f, 376, cText, "%s   %s", mapKindName(L->kind), gym);
    else TF(12, 62, 0.4f, 376, cDim, "%s", mapKindName(L->kind));
    char b[200]; b[0] = 0; size_t bl = 0;
    for (int i = I->b0; i != I->b0 + I->bn && bl + 30 < sizeof b; i++) bl += (size_t)snprintf(b + bl, sizeof b - bl, "%s%s", i != I->b0 ? ", " : "", mapBld[i]);
    T(12, 80, 0.4f, cGold, "Buildings");
    if (b[0]) mapWrap(12, 95, 0.38f, cText, b, 68, 2); else T(12, 95, 0.38f, cDim, "None listed");
    char w[300]; mapWildSummary(L, w, sizeof w);
    T(12, 126, 0.4f, cGold, "Wild Pokemon");
    if (w[0]) mapWrap(12, 141, 0.38f, cText, w, 68, 3); else T(12, 141, 0.38f, cDim, "No wild Pokemon recorded here");
    char tr[40];
    if (I->tn && svGen) { int nb = 0; for (int i = I->t0; i != I->t0 + I->tn; i++) nb += evFlag(0x550 + mapTr[i].id); snprintf(tr, sizeof tr, "Trainers %d (%d beaten)", I->tn, nb); }
    else snprintf(tr, sizeof tr, "Trainers %d", I->tn);
    TF(12, 186, 0.42f, 376, cDim, "%s   Items %d   Hidden items %d", tr, I->in, I->hn);
    if (worldN[mapSel]) TF(12, 204, 0.38f, 376, cGC, "A: the in-game map with every trainer, item and door");
    TF(6, 224, 0.34f, 388, cDim, "D-pad: place   L/R: next place   X: lists   Y: version   B: back");
}
/* D-pad on the overview: the nearest place on the Town Map in that direction */
static void mapMoveDir(int dx, int dy) {
    int best = -1, bs = 1 << 30;
    for (int k = 0; k != NUM_MAPLOC; k++) {
        if (k == mapSel) continue;
        int ax = mapLoc[k].x - mapLoc[mapSel].x, ay = mapLoc[k].y - mapLoc[mapSel].y;
        int along = dx ? ax * dx : ay * dy, perp = dx ? (ay < 0 ? -ay : ay) : (ax < 0 ? -ax : ax);
        if (along <= 0) continue;
        int sc = along + 2 * perp;
        if (sc < bs) { bs = sc; best = k; }
    }
    if (best >= 0) mapPick(best);
}
static void drawMapPicture(void) {
    const MapLoc *L = &mapLoc[mapSel];
    int cells[4], n = locPics(mapSel, cells);
    if (n) dgSelect(todNow());
    if (n && dgOk) {
        int c = cells[mapPicVar % n];
        Tex3DS_SubTexture sub;
        sub.width = 192; sub.height = 144;
        float W = (float)dgImg.tex->width, H = (float)dgImg.tex->height;
        int cx = (c % 5) * 192, cy = (c / 5) * 144;
        sub.left = cx / W; sub.right = (cx + 192) / W;
        sub.top = 1.0f - cy / H; sub.bottom = 1.0f - (cy + 144) / H;
        C2D_Image img = { dgImg.tex, &sub };
        C2D_DrawImageAt(img, 61, 28, Z_ROW, NULL, 1.45f, 1.45f);
        TR(392, 226, 0.4f, cDim, "SELECT: %s", todLabel());
        if (n > 1) TC(200, 6, 0.4f, cDim, "Y: other view (%d/%d)", mapPicVar % n + 1, n);
    } else if (tmOk) {
        /* no entrance picture: show the Town Map close up, centred on the spot */
        float px = (float)L->x / 0.85f, py = ((float)L->y - 14.0f) / 0.85f;
        float x0 = px - 66.0f, y0 = py - 35.0f;
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x0 > 376 - 133) x0 = 376 - 133;
        if (y0 > 160 - 70) y0 = 160 - 70;
        Tex3DS_SubTexture sub;
        float W = (float)tmImg.tex->width, H = (float)tmImg.tex->height;
        sub.width = 133; sub.height = 70;
        sub.left = x0 / W; sub.right = (x0 + 133) / W;
        sub.top = 1.0f - y0 / H; sub.bottom = 1.0f - (y0 + 70) / H;
        C2D_Image img = { tmImg.tex, &sub };
        C2D_DrawImageAt(img, 0, 28, Z_ROW, NULL, 3.0f, 3.0f);
        float mx = (px - x0) * 3.0f, my = 28.0f + (py - y0) * 3.0f;
        C2D_DrawCircleSolid(mx, my, Z_MARK, 9, cText);
        C2D_DrawCircleSolid(mx, my, Z_FG, 6, cRed);
        TRF(394, 220, 0.34f, 200, cText, "Town Map close-up");
    } else {
        TC(200, 120, 0.42f, cDim, "No picture available.");
    }
}

static void drawMapTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    const MapLoc *L = &mapLoc[mapSel];
    if (mapOv && !mapDetail) { drawMapOverview(); return; }
    TF(8, 1, 0.65f, 230, cText, "%s", L->name);
    if (mapDetail) { TC(250, 5, 0.42f, cGold, "Detail"); drawMapDetailTop(); return; }
    if (mapView) TC(250, 5, 0.42f, cGold, "%s", mapViewName[mapView]);
    TR(392, 6, 0.42f, cText, "%s%s%s", L->region ? "Kanto" : "Johto", mapView ? "" : "  ", mapView ? "" : (mapVer == 1 ? "HeartGold" : (mapVer == 2 ? "SoulSilver" : "HG + SS")));
    if (mapView == 4) { drawMapPicture(); return; }
    int pg = mapPage();
    for (int i = 0; i != pg; i++) {
        int k = mapScr + i;
        if (k >= nMr) break;
        float y = 28.0f + (float)(i * 21);
        const MRow *r = &mr[k];
        C2D_DrawRectSolid(0, y, Z_ROW, 396, 20, r->hdr ? cDark : ((k & 1) ? cRow : cPanel));
        if (r->hdr) { TF(8, y + 3, 0.42f, 380, r->col, "%s", r->l); continue; }
        if (mapView >= 1 && mapView <= 3 && k == mapCur) C2D_DrawRectSolid(0, y, Z_ROW + 0.01f, 396, 20, cSel);
        if (r->sp) drawSpriteCell(r->sp, 0, 4, y, 19, mapMissing || !dexHave ? 1.0f : 1.0f);
        if (r->sp && mapView >= 1 && mapView <= 3 && k == mapCur) cryHi(r->sp);
        char main[80], extra[80] = "";
        snprintf(main, sizeof(main), "%s", r->r);
        char *bar = strchr(main, '|');
        if (bar) { snprintf(extra, sizeof(extra), "%s", bar + 1); *bar = 0; }
        TF(28, y + 4, 0.42f, 110, r->col, "%s", r->l);
        if (extra[0]) TF(142, y + 6, 0.34f, 150, cDim, "%s", extra);
        TRF(390, y + 4, 0.4f, 100, r->col, "%s", main);
    }
    if (nMr > pg) {
        float h = 210.0f * (float)pg / (float)nMr, y0 = 28.0f + 210.0f * (float)mapScr / (float)nMr;
        C2D_DrawRectSolid(397, y0, Z_MARK, 3, h, cDim);
    }
}

static void drawMapBottom(void) {
    if (mapDetail) { drawMapDetailBottom(); return; }
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "ENCOUNTER MAP");
    if (tmOk) {
        Tex3DS_SubTexture sub;
        sub.width = 376; sub.height = 160;
        sub.left = 0.0f; sub.right = 376.0f / (float)tmImg.tex->width;
        sub.top = 1.0f; sub.bottom = 1.0f - 160.0f / (float)tmImg.tex->height;
        C2D_Image img = { tmImg.tex, &sub };
        C2D_DrawImageAt(img, 0, 40, Z_BG + 0.01f, NULL, 320.0f / 376.0f, 320.0f / 376.0f);
    } else {
        TF(6, 28, 0.34f, 60, cDim, "JOHTO");
        TRF(314, 28, 0.34f, 60, cDim, "KANTO");
    }
    for (int i = 0; i != NUM_MAPLOC; i++) {
        const MapLoc *L = &mapLoc[i];
        u32 col = L->kind == 0 ? cGold : (L->kind == 1 ? cDim : (L->kind == 2 ? cLock : (L->kind == 3 ? cCyan : cGC)));
        if (i != mapSel) C2D_DrawCircleSolid((float)L->x, (float)L->y + 26.0f, Z_ROW - 0.01f, L->kind == 0 ? 4.5f : 3.5f, cDark);
        C2D_DrawCircleSolid((float)L->x, (float)L->y + 26.0f, Z_ROW, i == mapSel ? 0 : (L->kind == 0 ? 3.5f : 2.5f), col);
    }
    const MapLoc *S = &mapLoc[mapSel];
    C2D_DrawCircleSolid((float)S->x, (float)S->y + 26.0f, Z_MARK, 6, cText);
    C2D_DrawCircleSolid((float)S->x, (float)S->y + 26.0f, Z_FG, 4, cRed);
    TF(6, 212, 0.4f, 308, cText, "%s   (%d/%d)", S->name, mapSel + 1, NUM_MAPLOC);
    if (mapOv) TF(6, 226, 0.3f, 308, cDim, "D-pad: place  L/R: next  X: %s  A: details  B: back", mapViewName[0]);
    else TF(6, 226, 0.3f, 308, cDim, "left/right: place  X: %s  A: details  SELECT: %s  B: back",
       mapView == MAP_VIEWS - 1 ? "overview" : mapViewName[mapView + 1], mapMissing ? "show all" : "only missing");
}

static void mapPick(int s) {
    mapSel = (s % NUM_MAPLOC + NUM_MAPLOC) % NUM_MAPLOC;
    mapScr = 0; mapCur = 0; worldVar = 0; worldSx = worldSy = 0; mapDetail = 0;
}

static void mapInput(u32 down, u32 rep) {
    if (mapDetail) { detailInput(down, rep); return; }
    int prev = mapSel;
    if (mapOv) {
        if (rep & KEY_RIGHT) mapMoveDir(1, 0);
        if (rep & KEY_LEFT)  mapMoveDir(-1, 0);
        if (rep & KEY_DOWN)  mapMoveDir(0, 1);
        if (rep & KEY_UP)    mapMoveDir(0, -1);
        if (down & KEY_R) mapPick(mapSel + 1);
        if (down & KEY_L) mapPick(mapSel - 1);
        if (down & KEY_X) { mapOv = 0; mapView = 0; mapScr = 0; mapCur = 0; }
        if (down & KEY_A) detailEnter();
        if (down & KEY_Y) mapVer = (mapVer + 1) % 3;
    } else {
    if (rep & KEY_RIGHT) mapPick(mapSel + 1);
    if (rep & KEY_LEFT)  mapPick(mapSel - 1);
    if (mapView >= 1 && mapView <= 3 && nMr) {
        int d = (rep & KEY_DOWN) ? 1 : ((rep & KEY_UP) ? -1 : 0);
        if (d) {
            int c = mapCur;
            do c += d; while (c >= 0 && c < nMr && mr[c].hdr);
            if (c < 0 || c >= nMr) { c = d > 0 ? 0 : nMr - 1; while (c >= 0 && c < nMr && mr[c].hdr) c += d; }     /* past either end: wrap around */
            if (c >= 0 && c < nMr) mapCur = c;
            int pgn = mapPage();
            if (mapCur < mapScr) mapScr = mapCur;
            if (mapCur >= mapScr + pgn) mapScr = mapCur - pgn + 1;
            if (mapCur == 0 || (mapCur == 1 && mr[0].hdr)) mapScr = 0;
        }
    } else {
        if (rep & KEY_DOWN)  mapScr++;
        if (rep & KEY_UP)    mapScr--;
    }
    if (down & KEY_X) { if (mapView == MAP_VIEWS - 1) { mapOv = 1; mapView = 0; } else mapView++; mapScr = 0; mapCur = 0; }
    if (down & KEY_A) {
        if (mapView >= 1 && mapView <= 3 && mapCur < nMr && mapCur >= 0 && mr[mapCur].pk >= 0) detailEnterAt(&mr[mapCur]);
        else detailEnter();
    }
    if (down & KEY_SELECT && dexHave && !mapView) { mapMissing = !mapMissing; mapScr = 0; }
    if (down & KEY_SELECT && !dexHave && !mapView) statusMsg = "Menu > Sync from game cart first";
    if ((down & KEY_Y) && mapView == 4) mapPicVar++;
    if ((down & KEY_SELECT) && mapView == 4) todCycle();
    if ((down & KEY_Y) && !mapView) { mapVer = (mapVer + 1) % 3; mapScr = 0; }
    }
    if (down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        int best = -1, bd = 15 * 15;
        for (int i = 0; i != NUM_MAPLOC; i++) {
            int dx = mapLoc[i].x - t.px, dy = mapLoc[i].y + 26 - t.py, d = dx * dx + dy * dy;
            if (d < bd) { bd = d; best = i; }
        }
        if (best >= 0 && best == mapSel) detailEnter();
        else if (best >= 0) mapPick(best);
    }
    if (down & KEY_B) { mapOpen = 0; if (evRet == 2) infoOpen = 1; else if (evRet) toolOpen = 1; else homeOpen = 1; evRet = 0; }
    (void)prev;
    mapBuild();
}

/* JEDEC id of a 512 KB / 1 MB flash save chip, or 0 if there isn't one */
static unsigned long spiProbe(int ir) {
    u8 cmd = 0x9F, id[3] = { 0, 0, 0 }, rs = 5, sr = 0xFF;
    if (!spiWaitIdle(ir)) return 0;
    if (R_FAILED(spiXfer(ir, &cmd, 1, id, 3))) return 0;
    if (R_FAILED(spiXfer(ir, &rs, 1, &sr, 1))) return 0;
    unsigned long j = ((unsigned long)id[0] << 16) | ((unsigned long)id[1] << 8) | id[2];
    if ((sr & 0xFD) != 0) return 0;
    return (j == 0x204013 || j == 0x621100 || j == 0x208013 || j == 0x204014) ? j : 0;
}

static Result spiReadSave(int ir, u32 off, u8 *buf, u32 size) {
    for (u32 pos = 0; pos < size; pos += 0x1000) {
        u32 n = size - pos < 0x1000 ? size - pos : 0x1000, a = off + pos;
        u8 cmd[4] = { 3, (u8)(a >> 16), (u8)(a >> 8), (u8)a };
        if (!spiWaitIdle(ir)) return -1;
        Result r = spiXfer(ir, cmd, 4, buf + pos, n);
        if (R_FAILED(r)) return r;
    }
    return 0;
}

/* flashes the notification LED through the rainbow three times (used when a save has been imported); silently does nothing when the LED can't be reached */
static int ledOk = -1, ledDefer = 0, ledWait = 0;   /* ledDefer: at launch the flash waits until the app has been running a moment */
static void ledFlash(void) {
    if (ledDefer) { ledWait = 75; return; }
    if (ledOk < 0) ledOk = R_SUCCEEDED(mcuHwcInit()) ? 1 : 0;
    if (ledOk != 1) return;
    /* the pattern is 100 bytes: delay, smoothing, loopDelay, blinkSpeed, then 32 red, 32 green and 32 blue values
       (built as plain bytes so it works with every libctru version, whatever the struct is called).
       Three colour cycles of 10 steps each at a calmer pace, then dark for the last 2 steps. */
    unsigned char p[100];
    memset(p, 0, sizeof p);
    p[0] = 24; p[1] = 0x10; p[2] = 0xFF; p[3] = 0;
    for (int i = 0; i != 30; i++) {
        float h = (float)(i % 10) / 10.0f * 6.0f;          /* hue 0..6 around the colour wheel */
        int k = (int)h;
        float f = h - (float)k;
        unsigned char up = (unsigned char)(f * 255.0f), dn = (unsigned char)((1.0f - f) * 255.0f), r, g, b;
        switch (k) {
        case 0: r = 255; g = up; b = 0; break;
        case 1: r = dn; g = 255; b = 0; break;
        case 2: r = 0; g = 255; b = up; break;
        case 3: r = 0; g = dn; b = 255; break;
        case 4: r = up; g = 0; b = 255; break;
        default: r = 255; g = 0; b = dn; break;
        }
        p[4 + i] = r; p[4 + 32 + i] = g; p[4 + 64 + i] = b;
    }
    MCUHWC_SetInfoLedPattern((const void *)p);
}
static void syncCart(void) {
    syncMsg2[0] = 0;
    bool in = false;
    if (R_FAILED(FSUSER_CardSlotIsInserted(&in)) || !in) { statusMsg = "No cartridge in the slot"; return; }
    FS_CardType ct;
    if (!R_FAILED(FSUSER_GetCardType(&ct)) && ct != CARD_TWL) { statusMsg = "That is a 3DS cartridge, not DS"; return; }
    if (R_FAILED(pxiDevInit())) { statusMsg = "Can't open card access"; return; }
    unsigned char *a = (unsigned char *)malloc(HG_GEN), *b = (unsigned char *)malloc(HG_GEN);
    HgSave sv;
    const char *err = "Read failed";
    int ok = 0;
    if (a && b) {
        int ir = 1;
        unsigned long j = spiProbe(1);
        if (!j) { ir = 0; j = spiProbe(0); }
        if (!j) err = "No flash save chip found";
        else if (R_FAILED(spiReadSave(ir, 0, a, HG_GEN)) || R_FAILED(spiReadSave(ir, HG_PART, b, HG_GEN))) err = "Read failed";
        else ok = hgParse(a, b, &sv, &err);
        if (ok) {                                   /* boxes: the Storage block (optional, never fails the sync) */
            unsigned char *sa = (unsigned char *)malloc(SV_STO_SIZE), *sb = (unsigned char *)malloc(SV_STO_SIZE), *st = NULL;
            if (sa && sb && !R_FAILED(spiReadSave(ir, SV_STO_OFF, sa, SV_STO_SIZE)) &&
                !R_FAILED(spiReadSave(ir, HG_PART + SV_STO_OFF, sb, SV_STO_SIZE))) {
                int f = cmpCounter(rd32(sa + SV_STO_SIZE - 0x14), rd32(sb + SV_STO_SIZE - 0x14));
                if (f == 0) f = cmpCounter(rd32(sa + SV_STO_SIZE - 0x10), rd32(sb + SV_STO_SIZE - 0x10));
                unsigned char *c[2] = { sa, sb };
                int pk = f < 0 ? 1 : 0;
                if (!stoBlockOk(c[pk])) pk ^= 1;
                if (stoBlockOk(c[pk])) st = c[pk];
            }
            unsigned char *ha = (unsigned char *)malloc(SV_HOF_SIZE), *hb = (unsigned char *)malloc(SV_HOF_SIZE), *hf = NULL;
            if (ha && hb && !R_FAILED(spiReadSave(ir, SV_HOF_OFF, ha, SV_HOF_SIZE)) &&
                !R_FAILED(spiReadSave(ir, HG_PART + SV_HOF_OFF, hb, SV_HOF_SIZE))) {
                int f = cmpCounter(rd32(ha + SV_HOF_SIZE - 0x14), rd32(hb + SV_HOF_SIZE - 0x14));
                if (f == 0) f = cmpCounter(rd32(ha + SV_HOF_SIZE - 0x10), rd32(hb + SV_HOF_SIZE - 0x10));
                unsigned char *c[2] = { ha, hb };
                int pk = f < 0 ? 1 : 0;
                if (!hofBlockOk(c[pk])) pk ^= 1;
                if (hofBlockOk(c[pk])) hf = c[pk];
            }
            svStore(sv.copy ? b : a, st, hf);
            free(ha); free(hb);
            free(sa); free(sb);
        }
    } else err = "Out of memory";
    pxiDevExit();
    if (ok) { hgApply(&sv); ledFlash(); } else { snprintf(syncMsg, sizeof(syncMsg), "%s", err); statusMsg = syncMsg; }
    free(a); free(b);
}

/* ---------- filter actions: shared by the touch buttons and the START filters page ---------- */
static void filtRefresh(void) {
    rebuildVis();
    buildRows();
    hitCur = 0; hitScroll = 0;
    saveGame();
}
static void actCaught(void) {
    if (tab == TAB_ITEMS || tab == TAB_PLAN || tab == TAB_NEXT) { statusMsg = "No caught filter on this tab"; return; }
    if (tab == TAB_POKEMON) hideCaught = (hideCaught == 0) ? 2 : (hideCaught == 2 ? 1 : 0);  /* off -> any -> all */
    else                    hideCaught = hideCaught ? 0 : 1;
    filtRefresh();
}
static void actLocked(void) {
    onlyUnlocked = !onlyUnlocked;
    rebuildVis();
    hitCur = 0; hitScroll = 0;
    inDetail = 0;
}
static void actDex(void) {
    if (!dexHave) { statusMsg = "Menu > Sync from game cart first"; return; }
    dexMode = (dexMode + 1) % 3;
    filtRefresh();
}
static void actMusic(void) {
    musicOn = !musicOn;
    musicApply();
    saveGame();
}

#define AUTO_FILE SAVE_DIR "/auto.cfg"
static void autoLoad(void) {
    FILE *f = fopen(AUTO_FILE, "rb");
    autoSync = 0;
    if (!f) {
#ifndef NO_FIRST_RUN
        firstOpen = 1;                        /* never asked before */
#endif
        return;
    }
    int c = fgetc(f);
    autoSync = (c == '1');
    fclose(f);
}
static void autoSave(void) {
    mkdir(SAVE_ROOT "/3ds", 0777);
    mkdir(SAVE_DIR, 0777);
    FILE *f = fopen(AUTO_FILE, "wb");
    if (!f) return;
    fputc(autoSync ? '1' : '0', f);
    fclose(f);
}

/* ----- Sync with phone (Settings): phonesend.h does the transfer, these are the app's parts ----- */
#define PH_CFG SAVE_DIR "/phone.cfg"
static PhSend phS = { .sock = -1 };
static PhBuf phSync;                     /* the ticks sent with the save */
static unsigned char *phImg = NULL;      /* save image being sent when it had to be rebuilt */
static char phMsg[96];
static int phoneBuildSync(PhBuf *b);
static int phoneApplySync(const unsigned char *p, unsigned long n);
static int phoneMore(void);              /* after a good sync: 1 when a second transfer started (data the phone asked for) */
static void phoneEnd(void) { phClose(&phS); phRelease(&phS); phBufFree(&phSync); phNetDown(); free(phImg); phImg = NULL; }
static void phoneShow(void) { snprintf(phMsg, sizeof phMsg, "%s", phS.msg); statusMsg = phMsg; }
static int phPrep = 0;                   /* > 0: frames until phoneStart, < 0: until phoneStart2 (a message is drawn first) */
static long phPrepC = 0;
static char phPrepIp[24];
static void phoneStart(void);
static void phoneSend(void) {
    if (!svGen) { statusMsg = "Read a save first: Sync from game cart"; return; }
    snprintf(phMsg, sizeof phMsg, "Getting ready ...");
    statusMsg = phMsg;
    phPrep = 2;                          /* Wi-Fi, the keyboard and building the sync take a moment: show it first */
}
static void phoneStart(void) {
    const char *e = phNetUp();
    if (e) { statusMsg = e; return; }
    if (!phOwnIp()) { phNetDown(); statusMsg = "Wi-Fi is off or not connected"; return; }
    char ip[24], code[16];
    phCfgLoad(PH_CFG, ip, sizeof ip, code, sizeof code);
    if (!phAsk(ip, sizeof ip, code, sizeof code)) { phNetDown(); statusMsg = "Not synced"; return; }
    long c = phParseCode(code);
    if (c < 0) { phNetDown(); statusMsg = "The pairing code is the 6 digits shown on the phone"; return; }
    mkdir(SAVE_ROOT "/3ds", 0777); mkdir(SAVE_DIR, 0777);
    phCfgSave(PH_CFG, ip, code);
    snprintf(phMsg, sizeof phMsg, "Getting the sync ready ...");
    statusMsg = phMsg;
    phPrep = -2;                         /* draw that, then build the sync (the first time reads the data files) */
    phPrepC = c;
    snprintf(phPrepIp, sizeof phPrepIp, "%s", ip);
}
static void phoneStart2(void) {
    long c = phPrepC;
    const char *ip = phPrepIp;
    phBufFree(&phSync);
    if (!phoneBuildSync(&phSync)) { phBufFree(&phSync); phNetDown(); statusMsg = "Out of memory"; return; }
    PhBlock b[3] = { { 0, svGen, HG_GEN }, { SV_STO_OFF, svSto, SV_STO_SIZE }, { SV_HOF_OFF, svHof, SV_HOF_SIZE } };
    phImg = phRebuild(b, 3, PH_SAVE_SIZE);          /* the blocks this app keeps, at their places in a 512 KB save */
    if (!phImg) { phBufFree(&phSync); phNetDown(); statusMsg = "Out of memory"; return; }
    phStartSync(&phS, ip, PH_PORT, (unsigned long)c, 1, 1, "HGSS Companion " APP_VERSION, phImg, PH_SAVE_SIZE, phSync.b, phSync.n);
    phoneShow();
    if (!phBusy(&phS)) phoneEnd();
}
/* every frame: 1 while syncing (the other input is ignored then; B cancels) */
static int phoneTick(u32 down) {
    if (phPrep > 0) { if (--phPrep == 0) phoneStart(); return 1; }
    if (phPrep < 0) { if (++phPrep == 0) phoneStart2(); return 1; }
    if (!phBusy(&phS)) return 0;
    if (down & KEY_B) { phoneEnd(); phS.state = PH_OFF; statusMsg = "Not synced (cancelled)"; return 1; }
    phStep(&phS);
    phoneShow();
    if (!phBusy(&phS)) {
        if (phS.state == PH_OK) {
            if (phS.reply && phoneApplySync(phS.reply, phS.replyLen) < 0) statusMsg = "The phone's ticks could not be read: nothing changed";
            else {
                ledFlash();
                if (phoneMore()) { phoneShow(); return 1; }
            }
        }
        phoneEnd();
    }
    return 1;
}
static void phoneBar(float y) {
    if (phPrep || phBusy(&phS)) {
        float z = txZ;
        C2D_DrawRectSolid(24, 64, 0.70f, 272, 74, cDark);
        C2D_DrawRectSolid(24, 64, 0.71f, 272, 2, cGold);
        txZ = 0.75f;
        TC(160, 72, 0.46f, cGold, "SYNC WITH PHONE");
        TF(36, 92, 0.38f, 248, cText, "%s", phMsg);
        if (phS.state == PH_DATA) {
            C2D_DrawRectSolid(36, 112, 0.72f, 248, 4, cPanel);
            C2D_DrawRectSolid(36, 112, 0.73f, 2.48f * (float)phPercent(&phS), 4, cGold);
        }
        TC(160, 121, 0.34f, cDim, "%s", phPrep ? "One moment" : "B: cancel");
        txZ = z;
    }
    if (phS.state != PH_DATA) return;
    C2D_DrawRectSolid(6, y, Z_ROW, 308, 4, cPanel);
    C2D_DrawRectSolid(6, y, Z_MARK, 3.08f * (float)phPercent(&phS), 4, cGold);
}
static void phoneHelpTop(void) {
    TC(200, 52, 0.42f, cGold, "SYNC WITH PHONE");
    TC(200, 70, 0.36f, cText, "Sends your save, Story, ticks and marks to the phone");
    TC(200, 84, 0.36f, cText, "and takes back the ticks changed there.");
    TC(200, 102, 0.34f, cDim, "Open the phone app and press A here (the first time: type its code).");
    TC(200, 116, 0.34f, cDim, "Same 2.4 GHz Wi-Fi (not a guest network), or the phone's hotspot.");
    TC(200, 130, 0.32f, cDim, "Hold R when pressing A to type a new code, L to type the phone's address too.");
}

static void menuAct(int r) {
    switch (r) {
    case 0: theme = (theme + 1) % 4; initColors(); saveGame(); break;
    case 1: bigText = bigText == 0 ? 2 : bigText == 2 ? 1 : 0; saveGame(); break;
    case 2: musicOn = !musicOn; musicApply(); saveGame(); break;
    case 3: logOpen = 1; logSel = 0; break;
    case 4: syncCart(); break;
    case 5: autoSync = !autoSync; autoSave(); statusMsg = autoSync ? "The cartridge is read when the app starts" : "Auto-import is off"; break;
    case 6: backupSave(); break;
    case 7: saveGame(); exportCsv(); break;
    case 9: cryOn = !cryOn; crySaveCfg(); statusMsg = cryOn ? "Cries on" : "Cries off"; break;
    default: importCsv(); break;
    }
}

/* handles all input while the menu or the watts log is open */
static void menuInput(u32 down, u32 rep) {
    if (logOpen) {
        if (nHist) {
            if (rep & KEY_DOWN) logSel = (logSel + 1) % nHist;
            if (rep & KEY_UP)   logSel = (logSel + nHist - 1) % nHist;
            if (down & KEY_Y) {
                int idx = nHist - 1 - logSel;
                memmove(histT + idx, histT + idx + 1, sizeof(long) * (size_t)(nHist - idx - 1));
                memmove(histW + idx, histW + idx + 1, sizeof(long) * (size_t)(nHist - idx - 1));
                nHist--;
                logSel = clampi(logSel, 0, nHist ? nHist - 1 : 0);
                saveGame();
                statusMsg = "Entry deleted";
            }
        }
        if (down & KEY_B) logOpen = 0;
        return;
    }
    if (rep & KEY_DOWN) menuRow = (menuRow + 1) % MENU_ROWS;
    if (rep & KEY_UP)   menuRow = (menuRow + MENU_ROWS - 1) % MENU_ROWS;
    int act = 0, vdir = 0;
    int mr = menuRow == MENU_PHONE ? -1 : menuRow > MENU_PHONE ? menuRow - 1 : menuRow;
    if (down & KEY_A) { act = 1; vdir = 2; }
    if (rep & KEY_RIGHT) { vdir = 1; if (mr < 3 || mr == 5 || mr == 9) act = 1; }
    if (rep & KEY_LEFT)  { vdir = -1; if (mr < 3 || mr == 5 || mr == 9) act = 1; }
    if (down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        if (t.py >= 27 && t.py < 27 + 8 * 17) { menuRow = menuScr + (t.py - 27) / 17; act = 1; vdir = t.px < 160 ? -1 : 1; }
    }
    if (menuRow < menuScr) menuScr = menuRow;
    if (menuRow >= menuScr + 8) menuScr = menuRow - 7;
    mr = menuRow == MENU_PHONE ? -1 : menuRow > MENU_PHONE ? menuRow - 1 : menuRow;
    if (mr < 0) { if (act) phoneSend(); }
    else if (mr >= 10) { if (vdir) menuVol(mr, vdir); }
    else if (act) menuAct(mr);
    if (down & KEY_B) {
        menuOpen = 0;
        if (extRet) { extRet = 0; menuHome = 0; infoOpen = 1; infoMenu = 1; }
        else if (menuHome) { menuHome = 0; homeOpen = 1; }
    }
}

/* handles all input while the filters page (START) is open */
static void filtAct(int r) {
    switch (r) {
    case 0: actCaught(); break;
    case 1: actLocked(); break;
    case 2: actDex(); break;
    case 3: actMusic(); break;
    case 4: filtOpen = 0; infoOpen = 1; infoSec = 6; infoMenu = 1; infoMenuRow = 0; storyDet = 0; infoDetail = 0; infoWp = 0; infoCur = infoScr = 0; infoBuild(); break;
    case 5: filtOpen = 0; mapOpen = 1; mapOv = 1; mapBuild(); break;
    case 6: filtOpen = 0; menuOpen = 1; menuRow = 0; break;
    default: quitReq = 1; break;
    }
}
static void filtInput(u32 down, u32 rep) {
    if (rep & KEY_DOWN) filtRow = (filtRow + 1) % FILT_ROWS;
    if (rep & KEY_UP)   filtRow = (filtRow + FILT_ROWS - 1) % FILT_ROWS;
    int act = 0;
    if (down & KEY_A) act = 1;
    if ((rep & (KEY_LEFT | KEY_RIGHT)) && filtRow < 4) act = 1;
    if (down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        if (t.py >= 28 && t.py < 28 + FILT_ROWS * 20) { filtRow = (t.py - 28) / 20; act = 1; }
    }
    if (act) filtAct(filtRow);
    if (down & KEY_B) { filtOpen = 0; if (extRet) { extRet = 0; infoOpen = 1; infoMenu = 1; } else homeOpen = 1; }
}

/* ===================================================================
   Pokemon cries: romfs:/cries.bin holds one 8 bit wave per species (the game's own cries).
   A cry plays when a Pokemon gets highlighted anywhere (cryHi is called while drawing the
   highlighted row; cryFrame runs after each frame and plays on a change). Menu > Pokemon cries.
   =================================================================== */
#ifndef CRY_FILE
#define CRY_FILE "romfs:/cries.bin"
#endif
#define CRY_CFG SAVE_DIR "/cry.cfg"
typedef struct { u16 sp, rate; u32 off, len; } CryEnt;
static CryEnt cryEnt[520];
static int cryN = 0, cryWant = 0, cryLast = 0, cryReady = 0, cryAlt = 0, cryPlays = 0;
static FILE *cryF = NULL;
static s16 *cryBuf[2] = { NULL, NULL };
static ndspWaveBuf cryWb[2];
static u32 cryMax = 0;

static void cryLoadCfg(void) {
    FILE *f = fopen(CRY_CFG, "rb");
    cryOn = 1;
    if (!f) return;
    int c = fgetc(f);
    if (c == '0') cryOn = 0;
    fclose(f);
}
static void crySaveCfg(void) {
    mkdir(SAVE_ROOT "/3ds", 0777); mkdir(SAVE_DIR, 0777);
    FILE *f = fopen(CRY_CFG, "wb");
    if (f) { fputc(cryOn ? '1' : '0', f); fclose(f); }
}
static int cryInit(void) {
    if (cryReady) return cryReady > 0;
    cryReady = -1;
    if (!sndOk) return 0;
    cryF = fopen(CRY_FILE, "rb");
    if (!cryF) return 0;
    unsigned char h[8];
    if (fread(h, 1, 8, cryF) != 8 || memcmp(h, "PWC1", 4)) { fclose(cryF); cryF = NULL; return 0; }
    int n = h[4] | (h[5] << 8);
    if (n < 1 || n > 520) { fclose(cryF); cryF = NULL; return 0; }
    for (int i = 0; i != n; i++) {
        unsigned char e[12];
        if (fread(e, 1, 12, cryF) != 12) { fclose(cryF); cryF = NULL; return 0; }
        cryEnt[i].sp = (u16)(e[0] | (e[1] << 8)); cryEnt[i].rate = (u16)(e[2] | (e[3] << 8));
        cryEnt[i].off = (u32)(e[4] | (e[5] << 8) | (e[6] << 16) | ((u32)e[7] << 24));
        cryEnt[i].len = (u32)(e[8] | (e[9] << 8) | (e[10] << 16) | ((u32)e[11] << 24));
        if (cryEnt[i].len > cryMax) cryMax = cryEnt[i].len;
    }
    cryN = n;
    if (cryMax == 0 || cryMax > 200000) { fclose(cryF); cryF = NULL; return 0; }
    for (int b = 0; b != 2; b++) {
        cryBuf[b] = (s16 *)linearAlloc((size_t)cryMax * 2);
        if (!cryBuf[b]) { fclose(cryF); cryF = NULL; return 0; }
    }
    ndspChnReset(3);
    ndspChnSetInterp(3, NDSP_INTERP_LINEAR);
    ndspChnSetFormat(3, NDSP_FORMAT_MONO_PCM16);
    float mix[12] = { 0 }; mix[0] = mix[1] = fminf(1.0f, volCry * 0.16f);
    ndspChnSetMix(3, mix);
    memset(cryWb, 0, sizeof(cryWb));
    cryReady = 1;
    return 1;
}
static void cryPlay(int sp) {
    if (!cryOn || musOpen || !sndOk || !cryInit()) return;
    int k = -1;
    for (int i = 0; i != cryN; i++) if (cryEnt[i].sp == sp) { k = i; break; }
    if (k < 0) return;
    int b = cryAlt; cryAlt ^= 1;
    u32 len = cryEnt[k].len;
    s16 *dst = cryBuf[b];
    unsigned char tmp[4096];
    if (fseek(cryF, (long)cryEnt[k].off, SEEK_SET) != 0) return;
    u32 done = 0;
    while (done < len) {
        u32 n = len - done < sizeof(tmp) ? len - done : (u32)sizeof(tmp);
        if (fread(tmp, 1, n, cryF) != n) return;
        for (u32 i = 0; i != n; i++) dst[done + i] = (s16)((signed char)tmp[i] * 256);
        done += n;
    }
    DSP_FlushDataCache(dst, len * 2);
    ndspChnWaveBufClear(3);
    ndspChnSetRate(3, (float)cryEnt[k].rate);
    memset(&cryWb[b], 0, sizeof(ndspWaveBuf));
    cryWb[b].data_vaddr = dst; cryWb[b].nsamples = len; cryWb[b].looping = false;
    ndspChnWaveBufAdd(3, &cryWb[b]);
    cryPlays++;
}
static void cryHi(int sp) { if (sp > 0) cryWant = sp; }
static void cryFrame(void) {
    if (cryWant != cryLast) { cryLast = cryWant; if (cryWant) cryPlay(cryWant); }
    cryWant = 0;
}
static void cryExit(void) {
    if (cryReady > 0) {
        ndspChnWaveBufClear(3);
        for (int b = 0; b != 2; b++) if (cryBuf[b]) { linearFree(cryBuf[b]); cryBuf[b] = NULL; }
    }
    if (cryF) { fclose(cryF); cryF = NULL; }
    cryReady = 0;
}

/* ===================================================================
   MUSIC EXPLORER: plays the game's own sequenced music (SDAT data converted by
   mkpack into romfs:/music.bin) through a small DS sound engine (sdseq.h).
   Mixing runs in its own thread and feeds ndsp channel 2.
   =================================================================== */
#ifndef MUS_FILE
#define MUS_FILE "romfs:/music.bin"
#endif
#define MUS_FR 1024
#define MUS_NB 4
#define MUS_MAXL 1400
#define MUS_NCAT 6
static sd_pack mPk;
static sd_player *mPl = NULL;
static u8 *mBin = NULL;
static s16 *mBuf = NULL;
static ndspWaveBuf mWb[MUS_NB];
static Thread mThr = NULL;
static LightLock musLock;
static volatile int musRun = 0, musReq = -2, musEnded = 0, musPaused = 0;
static int musOk = 0, musCat = 0, musSel = 0, musScr = 0, musCur = -1, musAuto = 0;
static int musList[MUS_MAXL], nMusList = 0;
static const char *const musCatName[MUS_NCAT] = { "All", "Songs", "Battle", "Jingles", "Alt", "Effects" };

static int musCatOf(int i) { return sd_songCat(&mPk, i); }
static void musBuildList(void) {
    nMusList = 0;
    for (int i = 0; i != mPk.nSong && nMusList < MUS_MAXL; i++) {
        int c = musCatOf(i);
        if (musCat == 0 ? c != 4 : c == musCat - 1) musList[nMusList++] = i;
    }
    if (musSel >= nMusList) musSel = nMusList ? nMusList - 1 : 0;
    if (musSel < 0) musSel = 0;
}

static void musService(void) {
    if (!musOk) return;
    LightLock_Lock(&musLock);
    if (musReq != -2) {
        int r = musReq; musReq = -2;
        ndspChnWaveBufClear(2);
        for (int i = 0; i != MUS_NB; i++) { memset(&mWb[i], 0, sizeof(ndspWaveBuf)); mWb[i].data_vaddr = mBuf + i * MUS_FR * 2; mWb[i].nsamples = MUS_FR; mWb[i].status = NDSP_WBUF_FREE; }
        if (r >= 0) { sd_start(mPl, &mPk, r); musEnded = 0; musPaused = 0; }
        else { sd_stop(mPl); musEnded = 0; }
    }
    if (mPl->playing || (mPl->cPos < mPl->cN)) {
        for (int i = 0; i != MUS_NB; i++) {
            if (mWb[i].status == NDSP_WBUF_QUEUED || mWb[i].status == NDSP_WBUF_PLAYING) continue;
            if (musPaused || musEnded) break;
            s16 *dst = mBuf + i * MUS_FR * 2;
            if (!sd_render(mPl, dst, MUS_FR)) musEnded = 1;
            DSP_FlushDataCache(dst, MUS_FR * 4);
            mWb[i].nsamples = MUS_FR; mWb[i].looping = false;
            ndspChnWaveBufAdd(2, &mWb[i]);
            break;                                    /* one buffer per call: the lock is never held for long */
        }
    }
    LightLock_Unlock(&musLock);
}

static void musThread(void *arg) {
    (void)arg;
    while (musRun) { musService(); svcSleepThread(3000000LL); }
}

static void musPlay(int song) { LightLock_Lock(&musLock); musReq = song; musCur = song; LightLock_Unlock(&musLock); if (!mThr) musService(); }
static void musStopSong(void) { LightLock_Lock(&musLock); musReq = -1; musCur = -1; LightLock_Unlock(&musLock); if (!mThr) musService(); }

static void musOpenScreen(void) {
    musOpen = 1;
    if (musOk) return;
    if (!sndOk) { statusMsg = "No sound: needs the DSP firmware dump (DSP1)"; return; }
    FILE *f = fopen(MUS_FILE, "rb");
    if (!f) { statusMsg = "music.bin missing from RomFS"; return; }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    mBin = (u8 *)malloc((size_t)sz);
    if (!mBin || fread(mBin, 1, (size_t)sz, f) != (size_t)sz) { fclose(f); free(mBin); mBin = NULL; statusMsg = "Could not read music.bin"; return; }
    fclose(f);
    if (!sd_open(&mPk, mBin, (size_t)sz)) { free(mBin); mBin = NULL; statusMsg = "music.bin is not valid"; return; }
    mPl = (sd_player *)calloc(1, sizeof(sd_player));
    mBuf = (s16 *)linearAlloc((size_t)MUS_NB * MUS_FR * 4);
    if (!mPl || !mBuf) { free(mPl); mPl = NULL; if (mBuf) linearFree(mBuf); mBuf = NULL; free(mBin); mBin = NULL; statusMsg = "Out of memory"; return; }
    LightLock_Init(&musLock);
    ndspChnReset(2);
    ndspChnSetInterp(2, NDSP_INTERP_LINEAR);
    ndspChnSetRate(2, (float)SD_RATE);
    ndspChnSetFormat(2, NDSP_FORMAT_STEREO_PCM16);
    float mix[12] = { 0 }; mix[0] = mix[1] = fminf(1.0f, volMus * 0.18f);
    ndspChnSetMix(2, mix);
    for (int i = 0; i != MUS_NB; i++) { memset(&mWb[i], 0, sizeof(ndspWaveBuf)); mWb[i].data_vaddr = mBuf + i * MUS_FR * 2; mWb[i].nsamples = MUS_FR; }
    musOk = 1; musReq = -2; musEnded = 0; musPaused = 0; musCur = -1;
    musBuildList();
    musRun = 1;
    APT_SetAppCpuTimeLimit(30);
    s32 prio = 0x30; svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    if (prio > 0x19) prio--;
    mThr = threadCreate(musThread, NULL, 32 * 1024, prio, 1, false);
    if (!mThr) mThr = threadCreate(musThread, NULL, 32 * 1024, prio, -1, false);
    ndspChnWaveBufClear(1);                       /* the background tune would play over the songs */
}

static void musCloseScreen(void) {
    musOpen = 0;
    if (!musOk) return;
    musRun = 0;
    if (mThr) { threadJoin(mThr, U64_MAX); threadFree(mThr); mThr = NULL; }
    ndspChnWaveBufClear(2);
    if (mPl) { sd_stop(mPl); free(mPl->bufL); free(mPl->bufR); free(mPl); mPl = NULL; }
    if (mBuf) { linearFree(mBuf); mBuf = NULL; }
    free(mBin); mBin = NULL;
    musOk = 0; musCur = -1; musReq = -2;
    musicApply();                                  /* bring the background tune back */
}

static void musAdvance(void) {
    if (!musOk || nMusList == 0) return;
    musSel = (musSel + 1) % nMusList;
    musPlay(musList[musSel]);
}

static void drawMusTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    T(8, 1, 0.7f, cText, "MUSIC");
    if (!musOk) { TC(200, 100, 0.5f, cDim, "%s", statusMsg[0] ? statusMsg : "Not available"); return; }
    if (musCur < 0) { TC(200, 100, 0.6f, cDim, "Pick a song and press A"); return; }
    TC(200, 90, 0.7f, cGold, "%s", sd_songName(&mPk, musCur));
    int sec = (int)(mPl->samples / SD_RATE);
    const char *st = musEnded && !mPl->playing && mPl->cPos >= mPl->cN ? "Finished" : musPaused ? "Paused" : "Playing";
    TC(200, 126, 0.5f, cText, "%s   %d:%02d", st, sec / 60, sec % 60);
}

static void musChipTouch(int x, int *res) { *res = (int)(x / 53.33f); }

static void drawMusBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "MUSIC");
    if (!musOk) { TF(8, 40, 0.42f, 304, cDim, "%s", statusMsg[0] ? statusMsg : "Not available"); TF(8, 220, 0.36f, 304, cDim, "B: back"); return; }
    for (int c = 0; c != MUS_NCAT; c++) {
        C2D_DrawRectSolid(c * 53.33f + 1, 26, Z_ROW, 51, 17, c == musCat ? cCursor : cPanel);
        TC(c * 53.33f + 26, 28, 0.38f, c == musCat ? cGold : cText, "%s", musCatName[c]);
    }
    for (int r = 0; r != 8; r++) {
        int k = musScr + r; if (k >= nMusList) break;
        float y = 46.0f + r * 19;
        int id = musList[k];
        C2D_DrawRectSolid(2, y, Z_ROW, 316, 18, k == musSel ? cCursor : cPanel);
        TF(8, y + 2, 0.4f, 280, id == musCur ? cGold : cText, "%s", sd_songName(&mPk, id));
        if (id == musCur) TR(312, y + 2, 0.4f, cGreen, musPaused ? "||" : ">");
    }
    if (nMusList > 8) {
        float h = 152.0f * 8 / nMusList, y = 46.0f + 152.0f * musScr / nMusList;
        C2D_DrawRectSolid(316, y, Z_FG, 3, h, cDim);
    }
    static const char *const bn[4] = { "Play/Pause", "Stop", "Next", "Auto" };
    for (int b = 0; b != 4; b++) {
        float x = 2.0f + b * 79.5f;
        C2D_DrawRectSolid(x, 202, Z_ROW, 77, 18, cPanel);
        TC(x + 38.5f, 204, 0.4f, b == 3 && musAuto ? cGold : cText, "%s", b == 3 ? (musAuto ? "Auto ON" : "Auto off") : bn[b]);
    }
    TF(4, 224, 0.33f, 312, cDim, "A play/pause  X stop  Y auto-next  left/right: group  B back");
}

static void musInput(u32 down, u32 rep) {
    if (!musOk) { if (down & KEY_B) { musCloseScreen(); homeOpen = 1; } return; }
    if (rep & KEY_DOWN) musSel = nMusList ? (musSel + 1) % nMusList : 0;
    if (rep & KEY_UP)   musSel = nMusList ? (musSel + nMusList - 1) % nMusList : 0;
    if (down & KEY_RIGHT) { musCat = (musCat + 1) % MUS_NCAT; musSel = musScr = 0; musBuildList(); }
    if (down & KEY_LEFT) { musCat = (musCat + MUS_NCAT - 1) % MUS_NCAT; musSel = musScr = 0; musBuildList(); }
    if (down & KEY_A) {
        if (nMusList) {
            int id = musList[musSel];
            if (id == musCur && !musEnded) musPaused = !musPaused; else musPlay(id);
        }
    }
    if (down & KEY_X) musStopSong();
    if (down & KEY_Y) musAuto = !musAuto;
    if (down & KEY_TOUCH) {
        touchPosition t; hidTouchRead(&t);
        if (t.py >= 26 && t.py < 44) { int c; musChipTouch(t.px, &c); if (c >= 0 && c < MUS_NCAT) { musCat = c; musSel = musScr = 0; musBuildList(); } }
        else if (t.py >= 46 && t.py < 198) {
            int k = musScr + (t.py - 46) / 19;
            if (k < nMusList) { if (k == musSel && musList[k] != musCur) musPlay(musList[k]); musSel = k; }
        } else if (t.py >= 202 && t.py < 220) {
            int b = (int)(t.px / 79.5f);
            if (b == 0 && nMusList) { int id = musList[musSel]; if (id == musCur && !musEnded) musPaused = !musPaused; else musPlay(id); }
            else if (b == 1) musStopSong();
            else if (b == 2) musAdvance();
            else if (b == 3) musAuto = !musAuto;
        }
    }
    if (musSel < musScr) musScr = musSel;
    if (musSel >= musScr + 8) musScr = musSel - 7;
    if (down & KEY_B) { musCloseScreen(); homeOpen = 1; }
}

/* ---------- volumes (Menu): music = background tune + music explorer, cries, button sounds ---------- */
#define VOL_CFG SAVE_DIR "/vol.cfg"
static void volLoad(void) {
    FILE *f = fopen(VOL_CFG, "rb");
    if (!f) return;
    int a = fgetc(f), b = fgetc(f), c = fgetc(f);
    fclose(f);
    if (a >= '0' && a <= ':') volMus = a - '0';
    if (b >= '0' && b <= ':') volCry = b - '0';
    if (c >= '0' && c <= ':') volSfx = c - '0';
}
static void volSave(void) {
    mkdir(SAVE_ROOT "/3ds", 0777); mkdir(SAVE_DIR, 0777);
    FILE *f = fopen(VOL_CFG, "wb");
    if (f) { fputc('0' + volMus, f); fputc('0' + volCry, f); fputc('0' + volSfx, f); fclose(f); }
}
static void volApply(int which) {
    float mix[12] = { 0 };
    if (which == 0) {
        if (musReady) { mix[0] = mix[1] = 0.6f * volMus / 10.0f; ndspChnSetMix(1, mix); }
        if (musOk) { memset(mix, 0, sizeof(mix)); mix[0] = mix[1] = fminf(1.0f, volMus * 0.18f); ndspChnSetMix(2, mix); }
    } else if (which == 1) {
        if (cryReady > 0) { mix[0] = mix[1] = fminf(1.0f, volCry * 0.16f); ndspChnSetMix(3, mix); }
    } else if (sndOk && sndData) sndGen();
}
static void menuVol(int row, int dir) {
    int *v = row == 10 ? &volMus : row == 11 ? &volCry : &volSfx;
    if (dir == 2) *v = (*v + 1) % 11;
    else { *v += dir; if (*v < 0) *v = 0; if (*v > 10) *v = 10; }
    volApply(row - 10); volSave();
    if (row == 11 && cryOn) { cryPlay(25); }
}

/* ===================================================================
   COMPANION TOOLS: pages of reference data (romfs/guide.bin) and pages that
   are worked out from your save (today's events, ...). One scrolling list of
   lines per page: style, weekday mask, an event flag to tick, and the text.
   =================================================================== */
#ifndef GUIDE_FILE
#define GUIDE_FILE "romfs:/guide.bin"
#endif
typedef struct { const char *t; unsigned char st, dm; unsigned short flag; unsigned ck, ck2; } GLine;   /* ck2: key of the same event on the Today page */
#define GMAXL 6000
static GLine gl[GMAXL];
static int nGl = 0;
static unsigned char *gBin = NULL;
static long gSz = 0;
static int gNg = 0, gNp = 0;
typedef struct { const char *name; unsigned char grp, dyn; unsigned off, size; } GPage;
#define GMAXP 80
static GPage gp[GMAXP];
static char gDyn[32768];
static int gDynN = 0;
static int toolSel = 0, toolScr = 0, toolRead = 0, toolListScr = 0;
static const char *gErr = "";

static unsigned gU32(const unsigned char *p) { return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24); }
static int toolLoad(void) {
    if (gBin) return 1;
    FILE *f = fopen(GUIDE_FILE, "rb");
    if (!f) { gErr = "guide.bin is missing from the app"; return 0; }
    fseek(f, 0, SEEK_END); gSz = ftell(f); fseek(f, 0, SEEK_SET);
    gBin = (unsigned char *)malloc((size_t)gSz);
    if (!gBin || fread(gBin, 1, (size_t)gSz, f) != (size_t)gSz) { fclose(f); free(gBin); gBin = NULL; gErr = "Could not read guide.bin"; return 0; }
    fclose(f);
    if (gSz < 8 || memcmp(gBin, "GDE1", 4)) { free(gBin); gBin = NULL; gErr = "guide.bin is not valid"; return 0; }
    gNg = gBin[4] | (gBin[5] << 8); gNp = gBin[6] | (gBin[7] << 8);
    if (gNp > GMAXP) gNp = GMAXP;
    const unsigned char *e = gBin + 8 + 24 * gNg;
    for (int i = 0; i != gNp; i++, e += 36) {
        gp[i].name = (const char *)e; gp[i].grp = e[26]; gp[i].dyn = e[27];
        gp[i].off = gU32(e + 28); gp[i].size = gU32(e + 32);
        if (gp[i].off + gp[i].size > (unsigned)gSz) { gp[i].size = 0; }
    }
    return 1;
}
static const char *gGroupName(int g) { return (const char *)(gBin + 8 + 24 * g); }
static int gFind(const char *name) { for (int i = 0; i != gNp; i++) if (!strcmp(gp[i].name, name)) return i; return -1; }

static void gPush(const char *t, int st, int dm, int flag) {
    if (nGl >= GMAXL) return;
    GLine *l = &gl[nGl++];
    l->t = t; l->st = (unsigned char)st; l->dm = (unsigned char)dm; l->flag = (unsigned short)flag; l->ck = 0;
}
/* ---- things you tick yourself on the Today page (reset every day) ---- */
#define TODAY_CFG SAVE_DIR "/today.cfg"
static int tdDay = -1, tdN = 0;
static unsigned tdKey[96];
static int toolCur = -1;
static int tdToday(void) { time_t t = time(NULL); struct tm *lt = localtime(&t); return lt ? (lt->tm_year - 100) * 400 + lt->tm_yday : 0; }
static unsigned tdHash(const char *s) {
    unsigned h = 5381;
    while (*s) h = h * 33 + (unsigned char)*s++;
    return h ? h : 1;
}
static void tdSave(void) {
    FILE *f = fopen(TODAY_CFG, "w");
    if (!f) return;
    fprintf(f, "%d\n", tdDay);
    for (int i = 0; i != tdN; i++) fprintf(f, "%u\n", (unsigned)tdKey[i]);
    fclose(f);
}
static void tdLoad(void) {
    int today = tdToday();
    if (tdDay == today) return;
    tdN = 0; tdDay = today;
    FILE *f = fopen(TODAY_CFG, "r");
    if (!f) return;
    int d = -1;
    if (fscanf(f, "%d", &d) == 1 && d == today) {
        unsigned k;
        while (tdN < 96 && fscanf(f, "%u", &k) == 1) tdKey[tdN++] = k;
    }
    fclose(f);
}
static int tdHas(unsigned k) { for (int i = 0; i != tdN; i++) if (tdKey[i] == k) return 1; return 0; }
static void phTickStamp(int week, unsigned k);
static void tdToggle(unsigned k) {
    phTickStamp(0, k);
    tdLoad();
    for (int i = 0; i != tdN; i++) if (tdKey[i] == k) { tdKey[i] = tdKey[--tdN]; tdSave(); return; }
    if (tdN < 96) { tdKey[tdN++] = k; tdSave(); }
}
/* ---- This week page: ticks last until the week is over (week.cfg) ---- */
#define WEEK_CFG SAVE_DIR "/week.cfg"
static int twWeek = -1, twN = 0, gWeekPg = 0, gTickPg = 0;   /* gWeekPg: the page on screen is "This week"; gTickPg: it has tick boxes */
static unsigned twKey[160];
static void twSave(void) {
    FILE *f = fopen(WEEK_CFG, "w");
    if (!f) return;
    fprintf(f, "%d\n", twWeek);
    for (int i = 0; i != twN; i++) fprintf(f, "%u\n", (unsigned)twKey[i]);
    fclose(f);
}
static void twLoad(void) {
    time_t t = time(NULL);
    struct tm *lt = localtime(&t);
    int week = tdToday() - (lt ? lt->tm_wday : 0);
    if (twWeek == week) return;
    twN = 0; twWeek = week;
    FILE *f = fopen(WEEK_CFG, "r");
    if (!f) return;
    int d = -1;
    if (fscanf(f, "%d", &d) == 1 && d == week) {
        unsigned k;
        while (twN < 160 && fscanf(f, "%u", &k) == 1) twKey[twN++] = k;
    }
    fclose(f);
}
static int twHas(unsigned k) { twLoad(); for (int i = 0; i != twN; i++) if (twKey[i] == k) return 1; return 0; }
static void twToggle(unsigned k) {
    phTickStamp(1, k);
    twLoad();
    for (int i = 0; i != twN; i++) if (twKey[i] == k) { twKey[i] = twKey[--twN]; twSave(); return; }
    if (twN < 160) { twKey[twN++] = k; twSave(); }
}
static void gTick(const GLine *l) { if (l->ck2) tdToggle(l->ck2); else if (gWeekPg) twToggle(l->ck); else tdToggle(l->ck); }
/* a line is done when the save says so, flipped by every manual tick (so a wrong auto tick can be undone) */
/* line flags: event flag + 1, or 0xF000 + Johto badge, 0xF100 + Kanto badge, 0xF200 champion */
static int gFlagSet(unsigned f) {
    if (!f || !svGen) return 0;
    if (f >= 0xF200) return svGen[0x81] & 1;
    if (f >= 0xF100) return (svGen[0x83] >> (f & 7)) & 1;
    if (f >= 0xF000) return (svGen[0x7E] >> (f & 7)) & 1;
    return evFlag((int)f - 1);
}
static int gDone(const GLine *l) {
    int sv = gFlagSet(l->flag);
    int man = l->ck2 ? tdHas(l->ck2) : gWeekPg ? twHas(l->ck) : tdHas(l->ck);
    return sv ^ man;
}
/* adds text built at run time, broken into lines of at most 56 characters */
static void gAdd(int st, int flag, const char *fmt, ...) {
    char tmp[256];
    va_list ap;
    va_start(ap, fmt); vsnprintf(tmp, sizeof tmp, fmt, ap); va_end(ap);
    int len = (int)strlen(tmp), pos = 0, first = 1;
    do {
        int per = first ? 56 : 52, n = len - pos < per ? len - pos : per;
        if (pos + n < len) { int k = n; while (k > per / 2 && tmp[pos + k] != ' ') k--; if (tmp[pos + k] == ' ') n = k + 1; }
        if (gDynN + n + 6 >= (int)sizeof gDyn) return;
        char *d = gDyn + gDynN;
        int o = 0;
        if (!first) { memcpy(d, "    ", 4); o = 4; }
        memcpy(d + o, tmp + pos, (size_t)n); d[o + n] = 0;
        gDynN += o + n + 1;
        gPush(d, st, 0x7F, (first && flag > 0) ? flag : 0);
        pos += n; first = 0;
    } while (pos < len);
}
static const char *const gDayName[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };

static void buildEvIv(void) {
    if (!svGen) { gAdd(2, -1, "Load your game save to check IVs and EVs."); return; }
    gAdd(1, -1, "EV AND IV CHECKER");
    gAdd(2, -1, "Name colour shows how many IVs are 31. A gold IV is 31, a cyan EV is 252.");
    gAdd(2, -1, "MAX at the end of a row: 510 EVs, that Pokemon cannot earn any more.");
    gPush("\1", 14, 0x7F, 0);
    int n = 0, perfect = 0;
    for (int pass = 0; pass != 2; pass++) {
        gAdd(1, -1, pass ? "PC BOXES" : "PARTY");
        for (int code = pass ? 0x100 : 1; code < (pass ? 0x100 + 18 * 30 : 7); code++) {
            Mon m;
            if (!monFromCode(code, &m) || !m.ok || m.species < 1 || m.egg) continue;
            static const int ord[6] = { 0, 1, 2, 4, 5, 3 };
            int it = 0, p31 = 0;
            char pay[64];
            int pl = 0;
            for (int k = 0; k != 6; k++) { int a = m.iv[ord[k]]; it += a; p31 += a == 31; pl += snprintf(pay + pl, sizeof pay - (size_t)pl, "%d ", a); }
            pl += snprintf(pay + pl, sizeof pay - (size_t)pl, "|");
            for (int k = 0; k != 6; k++) pl += snprintf(pay + pl, sizeof pay - (size_t)pl, " %d", m.ev[ord[k]]);
            char nm[40], left[96];
            const char *sp = dexNameOf(m.species);
            snprintf(nm, sizeof nm, "%s", sp ? sp : "?");
            if (pass) snprintf(left, sizeof left, "B%d.%d %s L%d (%d)", (code - 0x100) / 30 + 1, (code - 0x100) % 30 + 1, nm, m.level, it);
            else snprintf(left, sizeof left, "P%d %s L%d (%d)", code, nm, m.level, it);
            n++; perfect += p31 >= 5;
            if (gDynN + (int)strlen(left) + (int)strlen(pay) + 6 >= (int)sizeof gDyn) continue;
            char *d = gDyn + gDynN;
            gDynN += snprintf(d, sizeof gDyn - (size_t)gDynN, "%s\1%s", left, pay) + 1;
            gPush(d, 7 + p31, 0x7F, 0);
        }
    }
    gAdd(2, -1, "Name colours: 6 perfect IVs, 5, 4, 3, 2 (grey-blue); fewer is plain.");
    char *d = gDyn + gDynN;
    gDynN += snprintf(d, sizeof gDyn - (size_t)gDynN, "%d Pokemon checked, %d with 5+ perfect IVs", n, perfect) + 1;
    gPush(d, 1, 0x7F, 0);
}
static void buildDash(void) {
    if (!svGen) { gAdd(2, -1, "Load your game save to see your progress."); return; }
    const unsigned char *g = svGen;
    char name[24], buf[40];
    g4text(g + 0x64, 8, name, sizeof name);
    gAdd(1, -1, "PROGRESS DASHBOARD");
    gAdd(0, -1, "Trainer %s   Play time %u:%02u:%02u", name, rd16(g + 0x86), g[0x88], g[0x89]);
    fmtNum(buf, sizeof buf, (double)rd32(g + 0x78));
    gAdd(0, -1, "Money $%s   Coins %u   Battle Points %u", buf, rd16(g + 0x84), rd16(g + 0x5BB8));
    int jn = 0, kn = 0;
    for (int i = 0; i != 8; i++) { jn += (g[0x7E] >> i) & 1; kn += (g[0x83] >> i) & 1; }
    gAdd(1, -1, "MAIN STORY");
    gAdd(jn == 8 ? 3 : 0, -1, "Johto badges: %d / 8", jn);
    gAdd(g[0x81] & 1 ? 3 : 2, -1, "Elite Four and Champion: %s", g[0x81] & 1 ? "cleared" : "not yet");
    gAdd(kn == 8 ? 3 : 0, -1, "Kanto badges: %d / 8", kn);
    gAdd(g[0x81] & 2 ? 3 : 2, -1, "National Pokedex: %s", g[0x81] & 2 ? "unlocked" : "not yet");
    static const char *const rn[4] = { "Kanto", "Johto", "Hoenn", "Sinnoh" };
    static const int rs[4] = { 1, 152, 252, 387 }, re[4] = { 151, 251, 386, 493 };
    int se, ca;
    dexCounts(1, 493, &se, &ca);
    gAdd(1, -1, "POKEDEX   caught %d (%d%%)   seen %d of 493", ca, ca * 100 / 493, se);
    for (int r = 0; r != 4; r++) {
        dexCounts(rs[r], re[r], &se, &ca);
        gAdd(ca == re[r] - rs[r] + 1 ? 3 : 0, -1, "%s: caught %d of %d, seen %d", rn[r], ca, re[r] - rs[r] + 1, se);
    }
    int n = 0, shiny = 0, eggs = 0;
    for (int code = 1; code < 0x100 + 18 * 30; code++) {
        if (code == 7) code = 0x100;
        Mon m;
        if (!monFromCode(code, &m) || !m.ok || m.species < 1) continue;
        if (m.egg) { eggs++; continue; }
        n++; shiny += m.shiny;
    }
    gAdd(1, -1, "YOUR POKEMON");
    gAdd(0, -1, "In party and boxes: %d   Eggs: %d   Shiny: %d", n, eggs, shiny);
    unsigned long wsteps = rd32(g + HG_WALKER), ww = rd32(g + HG_WALKER + 4);
    gAdd(1, -1, "POKEWALKER");
    gAdd(0, -1, "Steps %lu   Watts %lu", wsteps, ww);
}

/* ---- breeding helper: egg group data comes from the hidden "~egg" page (one line per species) ---- */
static const char *const brGroup[16] = { "None", "Monster", "Water 1", "Bug", "Flying", "Field", "Fairy", "Grass", "Human-Like", "Water 3", "Mineral", "Amorphous", "Water 2", "Ditto", "Dragon", "Undiscovered" };
static unsigned char brG1[494], brG2[494], brRt[494], brCyc[494], brEvo[494], brCat[494];
static const char *brLoc[494];
static int brReady = 0, brSp = 0, brAlpha = 0;
static short brOrd[494];                 /* species in alphabetical order */
static int brCmp(const void *a, const void *b) {
    const char *x = dexNameOf(*(const short *)a), *y = dexNameOf(*(const short *)b);
    return strcasecmp(x ? x : "", y ? y : "");
}
static int brPos(int sp) { for (int i = 0; i != 493; i++) if (brOrd[i] == sp) return i; return 0; }
/* move the chosen species by d places (in dex or alphabetical order) */
static void brStep(int d) {
    if (!brOrd[0]) { for (int i = 0; i != 493; i++) brOrd[i] = (short)(i + 1); qsort(brOrd, 493, sizeof(short), brCmp); }
    if (brSp < 1) brSp = 25;
    if (brAlpha) { int p = (brPos(brSp) + d % 493 + 493) % 493; brSp = brOrd[p]; }
    else { brSp += d; if (brSp > 493) brSp -= 493; if (brSp < 1) brSp += 493; }
}
/* jump to the first species of the next / previous starting letter (alphabetical order) */
static void brLetter(int dir) {
    if (!brOrd[0]) brStep(0);
    int p = brPos(brSp);
    const char *n = dexNameOf(brOrd[p]);
    char c = (char)toupper((unsigned char)(n ? n[0] : 'A'));
    for (int k = 0; k != 493; k++) {
        p = (p + dir + 493) % 493;
        const char *m = dexNameOf(brOrd[p]);
        char c2 = (char)toupper((unsigned char)(m ? m[0] : 'A'));
        if (c2 != c) {
            if (dir < 0) {                      /* go to the first of that letter */
                while (p > 0) { const char *q = dexNameOf(brOrd[p - 1]); if (toupper((unsigned char)(q ? q[0] : 'A')) != c2) break; p--; }
            }
            brSp = brOrd[p];
            return;
        }
    }
}
static int brLoad(void) {
    if (brReady) return 1;
    int e = gFind("~egg");
    if (e < 0) return 0;
    const unsigned char *p = gBin + gp[e].off, *end = p + gp[e].size;
    int n = 1;
    while (p + 4 <= end && n <= 493) {
        const char *tx = (const char *)p + 4;
        int a, b, c, d, f, g;
        if (sscanf(tx, "%d %d %d %d %d %d", &a, &b, &c, &d, &f, &g) == 6) {
            brG1[n] = (unsigned char)a; brG2[n] = (unsigned char)b; brRt[n] = (unsigned char)c;
            brCyc[n] = (unsigned char)d; brEvo[n] = (unsigned char)f; brCat[n] = (unsigned char)g;
            const char *bar = strchr(tx, '|');
            brLoc[n] = bar ? bar + 1 : "";
        }
        p += 4 + strlen(tx) + 1; n++;
    }
    brReady = n > 493;
    return brReady;
}
/* can species a breed with species t?  (genders are checked separately) */
static int brCompat(int a, int t) {
    if (a == 132 && t == 132) return 0;
    if (brG1[a] == 15 || brG1[t] == 15) return 0;
    if (a == 132 || t == 132) return 1;
    if (brRt[a] == 255 || brRt[t] == 255) return 0;
    for (int i = 0; i != 2; i++)
        for (int j = 0; j != 2; j++) {
            int x = i ? brG2[a] : brG1[a], y = j ? brG2[t] : brG1[t];
            if (x && x == y) return 1;
        }
    return 0;
}
static void buildBreed(void) {
    if (!brLoad()) { gAdd(2, -1, "Breeding data is missing from guide.bin."); return; }
    if (brSp < 1 || brSp > 493) {
        brSp = 25;
        Mon m;
        if (svGen && monFromCode(1, &m) && m.ok && m.species >= 1 && m.species <= 493) brSp = m.species;
    }
    int t = brSp;
    const char *tn = dexNameOf(t);
    gAdd(1, -1, "BREEDING HELPER");
    gAdd(2, -1, "Press A, then left/right changes the Pokemon. Y: dex or A-Z order, X: next letter.");
    gAdd(1, -1, "#%03d %s", t, tn ? tn : "?");
    if (brG2[t] && brG2[t] != brG1[t]) gAdd(0, -1, "Egg groups: %s and %s", brGroup[brG1[t]], brGroup[brG2[t]]);
    else gAdd(0, -1, "Egg group: %s", brGroup[brG1[t]]);
    const char *gs = brRt[t] == 255 ? "genderless" : brRt[t] == 0 ? "always male" : brRt[t] == 254 ? "always female" : "male or female";
    gAdd(0, -1, "Gender: %s.  Egg cycles: %d (about %d steps).", gs, brCyc[t], brCyc[t] * 257);
    if (brG1[t] == 15) { gAdd(4, -1, "This Pokemon cannot breed (Undiscovered egg group)."); return; }
    if (t == 132) gAdd(0, -1, "Ditto breeds with any Pokemon that can breed, except another Ditto.");
    else if (brRt[t] == 255) gAdd(0, -1, "Genderless: it can only breed with a Ditto.");
    /* what gender the partner needs */
    int need = -1;   /* 0 male, 1 female */
    if (brRt[t] == 0) need = 1; else if (brRt[t] == 254) need = 0;
    if (need == 1) gAdd(2, -1, "It is always male, so the partner must be female (or a Ditto).");
    if (need == 0) gAdd(2, -1, "It is always female, so the partner must be male (or a Ditto).");
    if (brRt[t] != 255 && t != 132 && need < 0) gAdd(2, -1, "The partner needs to be the opposite gender (or a Ditto).");
    gAdd(1, -1, "YOU HAVE");
    int have = 0;
    if (!svGen) gAdd(2, -1, "Load your game save to see your Pokemon.");
    else {
        for (int pass = 0; pass != 2; pass++)
            for (int code = pass ? 0x100 : 1; code < (pass ? 0x100 + 18 * 30 : 7); code++) {
                Mon m;
                if (!monFromCode(code, &m) || !m.ok || m.species < 1 || m.species > 493 || m.egg) continue;
                if (!brCompat(m.species, t)) continue;
                if (m.species != 132 && need >= 0 && m.gender != need) continue;
                if (m.species != 132 && need < 0 && m.gender > 1) continue;
                char w[24], left[64], right[40];
                if (pass) snprintf(w, sizeof w, "Box %d #%d", (code - 0x100) / 30 + 1, (code - 0x100) % 30 + 1);
                else snprintf(w, sizeof w, "Party %d", code);
                const char *sn = dexNameOf(m.species);
                snprintf(left, sizeof left, "%s  L%d", sn ? sn : "?", m.level);
                snprintf(right, sizeof right, "%s  %s", m.gender == 0 ? "male" : m.gender == 1 ? "female" : "-", w);
                if (gDynN + 120 >= (int)sizeof gDyn) continue;
                char *d = gDyn + gDynN;
                gDynN += snprintf(d, sizeof gDyn - (size_t)gDynN, "%s\1%s", left, right) + 1;
                gPush(d, m.species == 132 ? 5 : 3, 0x7F, 0);
                have++;
            }
        if (!have) gAdd(4, -1, "You do not have a compatible Pokemon yet.");
    }
    if (have) return;
    gAdd(1, -1, "EASY TO CATCH PARTNERS");
    gAdd(2, -1, "Sorted by how easy they are to catch. HG and SS can differ.");
    int shown = 0;
    unsigned char used[494];
    memset(used, 0, sizeof used);
    while (shown < 8) {
        int best = 0;
        for (int s = 1; s <= 493; s++) {
            if (used[s] || s == t || !brLoc[s][0] || s == 132 || !brCompat(s, t)) continue;
            if (need == 1 && brRt[s] == 0) continue;
            if (need == 0 && brRt[s] == 254) continue;
            if (!best || brCat[s] > brCat[best]) best = s;
        }
        if (best < 1 || best > 493) break;
        used[best] = 1;
        char *d = gDyn + gDynN;
        const char *sn = dexNameOf(best);
        if (gDynN + 140 >= (int)sizeof gDyn) break;
        gDynN += snprintf(d, sizeof gDyn - (size_t)gDynN, "%s\1%s", sn ? sn : "?", brLoc[best]) + 1;
        gPush(d, 0, 0x7F, 0);
        shown++;
    }
    if (!shown) gAdd(2, -1, "No wild partners found for this one. Try a Ditto.");
}
static void buildToday(void) {
    time_t t = time(NULL);
    struct tm *lt = localtime(&t);
    int wd = lt ? lt->tm_wday : 0, mon = lt ? lt->tm_mon : 0, md = lt ? lt->tm_mday : 1;
    static const char *const mn[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    gAdd(1, -1, "TODAY: %s, %s %d", gDayName[wd], mn[mon % 12], md);
    gAdd(2, -1, svGen ? "[x] = done. Ticked from your last save where the game records it; press A, pick one, then A for details or Y to tick." : "Load your game save to see what you have already done.");
    int ev = gFind("~events");
    if (ev < 0) return;
    int done = 0, total = 0;
    tdLoad();
    const unsigned char *p = gBin + gp[ev].off, *end = p + gp[ev].size;
    int first = nGl;
    while (p + 4 <= end) {
        int st = p[0], dm = p[1], fl = p[2] | (p[3] << 8);
        const char *tx = (const char *)p + 4;
        p += 4 + strlen(tx) + 1;
        if (!((dm >> wd) & 1)) continue;
        gPush(tx, st, 0x7F, fl);
        if (st == 0 && tx[0]) {
            gl[nGl - 1].ck = tdHash(tx);
            total++; if (gDone(&gl[nGl - 1])) done++;
        }
    }
    if (total) {
        char *d = gDyn + gDynN;
        gDynN += snprintf(d, sizeof gDyn - (size_t)gDynN, "Done: %d of %d", done, total) + 1;
        /* put the tally under the header lines */
        GLine tl = { d, 3, 0x7F, 0, 0, 0 };
        memmove(&gl[first + 1], &gl[first], (size_t)(nGl - first) * sizeof(GLine));
        gl[first] = tl; nGl++;
    }
    if (nGl == first) gAdd(2, -1, "Nothing special today.");
}
/* WALKTHROUGH > Recommended next actions (built from the save) */
static void buildNextActions(void) {
    if (!svGen) {
        gAdd(1, 0, "RECOMMENDED NEXT ACTIONS");
        gAdd(0, 0, "Load your save to get suggestions that fit your game.");
        gAdd(2, 0, "Use Menu > Sync from game cart with a cartridge in the slot.");
        return;
    }
    char a[64], b2[96];
    storyNext(a, sizeof a, b2, sizeof b2);
    gAdd(1, 0, "RECOMMENDED NEXT ACTIONS");
    gAdd(6, 0, "STORY");
    gAdd(0, 0, "%s", a);
    gAdd(2, 0, "%s", b2);
    int n = (int)(sizeof(storyList) / sizeof(storyList[0])), bound = -1;
    for (int i = 0; i != n; i++) {
        const StoryEnt *e = &storyList[i];
        if (e->k != 'J' && e->k != 'K' && e->k != 'C' && e->k != 'N') continue;
        int kn, d = storyDone(e, &kn);
        if (kn && !d) { bound = i; break; }
    }
    if (bound < 0) bound = n;
    int shown = 0;
    gAdd(6, 0, "SKIPPED OR MISSED SO FAR");
    for (int i = 0; i < bound && shown < 8; i++) {
        const StoryEnt *e = &storyList[i];
        if (e->k != 'F' || !e->w[0]) continue;
        int kn, d = storyDone(e, &kn);
        if (!kn || d) continue;
        gAdd(0, 0, "%s (%s)", e->n, e->w);
        shown++;
    }
    if (!shown) gAdd(2, 0, "Nothing left from the part of the story you finished.");
    shown = 0;
    gAdd(6, 0, "COMING UP");
    for (int i = bound; i < n && shown < 8; i++) {
        const StoryEnt *e = &storyList[i];
        if (e->k != 'F' && e->k != 'J' && e->k != 'K' && e->k != 'C' && e->k != 'N') continue;
        if (!e->w[0] && e->k == 'F') continue;
        int kn, d = storyDone(e, &kn);
        if (!kn || d) continue;
        gAdd(0, 0, "%s%s%s%s", e->n, e->w[0] ? " (" : "", e->w, e->w[0] ? ")" : "");
        shown++;
    }
    if (!shown) gAdd(2, 0, "That is every tracked story event.");
    /* pokedex and other housekeeping */
    int caught = 0, seen = 0;
    for (int i = 0; i != 493; i++) { caught += (svGen[HG_DEX + 4 + (i >> 3)] >> (i & 7)) & 1; seen += (svGen[HG_DEX + 4 + 0x40 + (i >> 3)] >> (i & 7)) & 1; }
    gAdd(6, 0, "POKEDEX");
    gAdd(0, 0, "%d caught, %d seen of 493", caught, seen);
    gAdd(2, 0, "Open the Pokedex (SELECT menu) for what you can catch now.");
    if (rd32(svGen + 0x15FC + 472)) gAdd(3, 0, "A Day Care Egg is waiting to be picked up.");
    gAdd(6, 0, "EVERY DAY");
    gAdd(2, 0, "Check Daily and weekly events on the main menu for today.");
}

static void tmBuildIdx(int dyn);
static void toolBuild(void) {
    nGl = 0; gDynN = 0;
    if (!gBin) return;
    const GPage *g = &gp[toolSel];
    gWeekPg = !strcmp(g->name, "This week");
    gTickPg = g->dyn == 1 || gWeekPg;
    if (g->dyn == 1) buildToday();
    else if (g->dyn == 2) buildEvIv();
    else if (g->dyn == 3) buildDash();
    else if (g->dyn == 4) buildBreed();
    else if (g->dyn == 5) buildNextActions();
    else {
        const unsigned char *p = gBin + g->off, *end = p + g->size;
        char head[40] = "";
        time_t tn = time(NULL);
        struct tm *ltn = localtime(&tn);
        int wdn = ltn ? ltn->tm_wday : 0;
        while (p + 4 <= end && nGl < GMAXL) {
            const char *tx = (const char *)p + 4;
            gPush(tx, p[0], p[1], p[2] | (p[3] << 8));
            if (gWeekPg) {
                if (p[0] == 1) snprintf(head, sizeof head, "%s", tx);
                else if (p[0] == 0 && tx[0] && head[0]) {
                    char kb[200];
                    snprintf(kb, sizeof kb, "%s|%s", head, tx);
                    gl[nGl - 1].ck = tdHash(kb);
                    if (!strcasecmp(head, gDayName[wdn])) {   /* today's section: the save knows what is done, and the tick is shared with the Today page */
                        gl[nGl - 1].ck2 = tdHash(tx); tdLoad();
                        int ev = gFind("~events");
                        if (ev >= 0) {
                            const unsigned char *q = gBin + gp[ev].off, *qe = q + gp[ev].size;
                            while (q + 4 <= qe) {
                                const char *qt = (const char *)q + 4;
                                if (q[0] == 0 && !strcmp(qt, tx)) { gl[nGl - 1].flag = (unsigned short)(q[2] | (q[3] << 8)); break; }
                                q += 4 + strlen(qt) + 1;
                            }
                        }
                    }
                }
            }
            p += 4 + strlen(tx) + 1;
        }
    }
    if (g->dyn == 6 || g->dyn == 7) tmBuildIdx(g->dyn);
    if (toolScr > nGl - 1) toolScr = nGl > 0 ? nGl - 1 : 0;
    if (toolScr < 0) toolScr = 0;
}
/* items of the page list: group headers and pages (hidden "~" pages are skipped) */
typedef struct { int page, grp; } GItem;
static GItem gItems[GMAXP + 16];
static int toolCat = -1, toolCatSel = 0;   /* Companion tools: -1 = the category menu, else the group shown */
static int nGItems = 0, toolMode = 0;   /* toolMode 1: only the daily and weekly events group (HOME menu), 0: every other group (Companion tools) */
static void toolItems(void) {
    nGItems = 0;
    for (int g = 0; g != gNg; g++) {
        if ((toolMode == 1) != (g == 0)) continue;
        if (toolMode == 0 && toolCat >= 0 && g != toolCat) continue;
        int any = toolMode == 0 && toolCat >= 0;
        for (int i = 0; i != gNp; i++) {
            if (gp[i].grp != g || gp[i].name[0] == '~') continue;
            if (!any) { gItems[nGItems].page = -1; gItems[nGItems++].grp = g; any = 1; }
            gItems[nGItems].page = i; gItems[nGItems++].grp = g;
        }
    }
}
static void toolGoPage(int pg) { toolCat = gp[pg].grp; toolItems(); toolSel = pg; toolRead = 1; toolScr = 0; toolBuild(); }
static void toolOpenScreen(int mode) {
    toolMode = mode;
    if (mode == 0) toolCat = -1;
    toolOpen = 1; toolRead = 0; toolScr = 0;
    if (!toolLoad()) { statusMsg = gErr; return; }
    toolItems();
    int ok = 0;
    for (int i = 0; i != nGItems; i++) if (gItems[i].page == toolSel) ok = 1;
    if (!ok) { toolSel = 0; for (int i = 0; i != nGItems; i++) if (gItems[i].page >= 0) { toolSel = gItems[i].page; break; } }
    toolBuild();
}
static void toolCloseScreen(void) { toolOpen = 0; toolRead = 0; }
static int toolItemIdx(void) { for (int i = 0; i != nGItems; i++) if (gItems[i].page == toolSel) return i; return 1; }
static void toolMove(int dir) {
    if (!nGItems) return;
    int i = toolItemIdx();
    do { i = (i + dir + nGItems) % nGItems; } while (gItems[i].page < 0);
    toolSel = gItems[i].page; toolScr = 0; toolBuild();
}
#define TOOL_LINES 14
#define TOOL_PITCH 15.0f
static u32 gStyleCol(int st) {
    switch (st) {
        case 1: return cGold; case 2: return cDim; case 3: return cGC; case 4: return cRed; case 5: return cCyan; case 6: return cGold;
        case 9: return RGB(176, 206, 232);    /* 2 perfect IVs */
        case 10: return RGB(150, 220, 170);   /* 3 */
        case 11: return RGB(120, 226, 120);   /* 4 */
        case 12: return RGB(238, 204, 104);   /* 5 */
        case 13: return RGB(250, 150, 190);   /* 6 */
        default: return cText;
    }
}
/* ---- TMs and HMs (dyn 6): list on the top screen with Renewable / Not renewable, every source on the bottom screen ---- */
static int tmIdx[512], nTm = 0, tmSel = 0, tmTop = 0, tmScr = 0, tmRows = 0, tmLastDyn = -1;
static void tmBuildIdx(int dyn) {
    nTm = 0;
    if (dyn != tmLastDyn) { tmLastDyn = dyn; tmSel = tmTop = 0; }       /* TMs and HMs (6) and Items (7) share the list */
    for (int i = 0; i != nGl && nTm < 512; i++)
        if (gl[i].st == 1 && strchr(gl[i].t, '\1')) tmIdx[nTm++] = i;      /* one header per entry: 'Name\1Label' */
    if (tmSel >= nTm) tmSel = nTm ? nTm - 1 : 0;
    tmScr = 0;
}
static void tmMove(int d) {
    if (!nTm) return;
    if (d == 1 && tmSel == nTm - 1) tmSel = 0;
    else if (d == -1 && tmSel == 0) tmSel = nTm - 1;
    else { tmSel += d; if (tmSel < 0) tmSel = 0; if (tmSel >= nTm) tmSel = nTm - 1; }
    if (tmSel < tmTop) tmTop = tmSel;
    if (tmSel >= tmTop + TOOL_LINES) tmTop = tmSel - TOOL_LINES + 1;
    if (tmTop < 0) tmTop = 0;
    tmScr = 0;
}
/* 0 = not renewable, 1 = renewable, 2 = only the Pokewalker gives more copies */
static int tmKind(int k) { const char *sep = strchr(gl[k].t, '\1'); return !sep ? 0 : sep[1] == 'R' ? 1 : sep[1] == 'P' ? 2 : 0; }
static const char *tmKindName(int k) { const char *sep = strchr(gl[k].t, '\1'); return sep ? sep + 1 : ""; }
static u32 tmKindCol(int kd) { return kd == 1 ? cGC : kd == 2 ? cCyan : cGold; }
static void tmName(int k, char *o, size_t n) {
    const char *sep = strchr(gl[k].t, '\1');
    size_t l = sep ? (size_t)(sep - gl[k].t) : strlen(gl[k].t);
    if (l > n - 1) l = n - 1;
    memcpy(o, gl[k].t, l); o[l] = 0;
}
static void tmDrawList(void) {
    for (int r = 0; r != TOOL_LINES; r++) {
        int i = tmTop + r;
        if (i >= nTm) break;
        float y = 28.0f + (float)r * TOOL_PITCH;
        char nm[48];
        tmName(tmIdx[i], nm, sizeof nm);
        if (i == tmSel) C2D_DrawRectSolid(0, y - 1, Z_ROW, 396, 14, cSel);
        TF(8, y, 0.36f, 250, i == tmSel ? cText : cDim, "%s", nm);
        int kd = tmKind(tmIdx[i]);
        TRF(392, y, 0.34f, 120, tmKindCol(kd), "%s", tmKindName(tmIdx[i]));
    }
    if (nTm > TOOL_LINES) {
        float h = TOOL_LINES * TOOL_PITCH * (float)TOOL_LINES / (float)nTm, y0 = 28.0f + TOOL_LINES * TOOL_PITCH * (float)tmTop / (float)nTm;
        C2D_DrawRectSolid(397, y0, Z_MARK, 3, h < 6 ? 6 : h, cDim);
    }
}
static void tmDrawDetail(void) {
    if (!nTm) return;
    int k = tmIdx[tmSel], isItem = gp[toolSel].dyn == 7;
    char nm[48];
    tmName(k, nm, sizeof nm);
    int kd = tmKind(k);
    TF(8, 30, 0.46f, 304, cGold, "%s", nm);
    TF(8, 48, 0.38f, 304, kd == 1 ? cGC : kd == 2 ? cCyan : cDim, "%s", kd == 1 ? "Renewable: you can get more copies later." : kd == 2 ? "Pokewalker only: more copies need the Pokewalker." : isItem ? "One time: every copy listed here is a one-off." : "Not renewable: only the copies listed here exist.");
    float y = 66.0f;
    int row = 0, vis = 10;
    for (int i = k + 1; i < nGl && gl[i].st != 1; i++) {
        const char *t = gl[i].t;
        float x = 8;
        const char *tg = strchr(t, '\1');                       /* 'text\1O': a one time award, \1R: renewable, \1P: renewable through the Pokewalker */
        int first = 1;
        size_t len = tg ? (size_t)(tg - t) : strlen(t), pos = 0;
        int per = gl[i].flag ? 46 : 52;
        if (gl[i].flag) x = 30;
        if (tg) per -= 10;
        while (pos < len) {
            size_t n = len - pos < (size_t)per ? len - pos : (size_t)per;
            if (pos + n < len) { size_t q = n; while (q > (size_t)per / 2 && t[pos + q] != ' ') q--; if (t[pos + q] == ' ') n = q + 1; }
            if (row >= tmScr && y < 205.0f) {
                if (first) {
                    if (gl[i].flag) { int d = gFlagSet(gl[i].flag); TF(8, y, 0.34f, 24, d ? cGC : cDim, "%s", d ? "[x]" : "[ ]"); }
                    if (tg) { int one = tg[1] == 'O'; TRF(312, y + 1, 0.32f, 62, one ? cGold : tg[1] == 'P' ? cCyan : cGC, "%s", one ? "One time" : "Renewable"); }
                }
                char buf[64];
                size_t m = n > sizeof buf - 1 ? sizeof buf - 1 : n;
                memcpy(buf, t + pos, m); buf[m] = 0;
                TF(x, y, 0.36f, 312 - x - (tg ? 58 : 0), gl[i].st == 2 ? cDim : cText, "%s%s", pos ? "  " : "", buf);
                y += 15.0f;
            }
            first = 0;
            row++; pos += n;
        }
    }
    tmRows = row;
    if (row > vis) {
        float h = 139.0f * (float)vis / (float)row, y0 = 66.0f + 139.0f * (float)tmScr / (float)row;
        C2D_DrawRectSolid(316, y0, Z_MARK, 3, h < 6 ? 6 : h, cDim);
    }
    TF(8, 214, 0.34f, 304, cDim, row > vis ? "up/down: choose   L/R: scroll   B: back" : "up/down: choose   left/right: jump 10   B: back");
}
static const char *tmTitle(void) {
    if (toolRead && gBin && (gp[toolSel].dyn == 6 || gp[toolSel].dyn == 7) && nTm) { static char b[48]; tmName(tmIdx[tmSel], b, sizeof b); return b; }
    return toolMode == 1 ? "DAILY AND WEEKLY EVENTS" : "TOOLS";
}
/* ---- Companion tools: a menu of categories, then the pages of the category ---- */
static int toolCatList[16], nToolCat = 0;
static void toolCatBuild(void) {
    nToolCat = 0;
    for (int g = 1; g < gNg && nToolCat < 16; g++) {
        int n = 0;
        for (int i = 0; i != gNp; i++) if (gp[i].grp == g && gp[i].name[0] != '~') n++;
        if (n) toolCatList[nToolCat++] = g;
    }
    if (toolCatSel >= nToolCat) toolCatSel = 0;
}
static int toolCatCount(int g) { int n = 0; for (int i = 0; i != gNp; i++) if (gp[i].grp == g && gp[i].name[0] != '~') n++; return n; }
static void toolCatOpen(int k) {
    if (k < 0 || k >= nToolCat) return;
    toolCatSel = k; toolCat = toolCatList[k]; toolItems();
    toolSel = 0; for (int i = 0; i != nGItems; i++) if (gItems[i].page >= 0) { toolSel = gItems[i].page; break; }
    toolRead = 0; toolScr = 0; toolBuild();
}
/* ---- Natures page: the same layout in all three apps (what each nature raises, lowers, likes and dislikes) ---- */
#define NAT_ROWS 26                     /* the heading row and the 25 natures */
static int natCur = 0, natScr = 0;
static void natFix(void) {
    if (natCur < 0) natCur = 0;
    if (natCur >= NAT_ROWS) natCur = NAT_ROWS - 1;
    if (natCur < natScr) natScr = natCur;
    if (natCur >= natScr + 9) natScr = natCur - 8;
    if (natScr < 0) natScr = 0;
}
static void natInput(u32 down, u32 rep) {      /* B is handled by the caller */
    (void)down;
    if (rep & KEY_DOWN) natCur = natCur >= NAT_ROWS - 1 ? 0 : natCur + 1;        /* one step past either end wraps around */
    if (rep & KEY_UP) natCur = natCur <= 0 ? NAT_ROWS - 1 : natCur - 1;
    if (rep & KEY_RIGHT) natCur += 9;
    if (rep & KEY_LEFT) natCur -= 9;
    natFix();
}
static void natDrawTop(void) {                 /* the caller draws the title */
    static const char *const st[5] = { "Atk", "Def", "Spe", "SpA", "SpD" };
    static const char *const fl[5] = { "Spicy", "Sour", "Sweet", "Dry", "Bitter" };
    static const char *const hd[4] = { "raises", "lowers", "likes", "dislikes" };
    static const float xs[4] = { 134, 190, 246, 316 };
    TR(392, 6, 0.4f, cDim, "%d / %d", natCur + 1, NAT_ROWS);
    natFix();
    for (int i = 0; i != 9 && natScr + i < NAT_ROWS; i++) {
        int k = natScr + i, n = k - 1;
        float y = 30.0f + (float)i * 20;
        if (k == 0) {
            C2D_DrawRectSolid(2, y - 1, Z_ROW, 396, 20, cPanel);
            TF(10, y, 0.45f, 118, cGold, "NATURE");
            for (int c = 0; c != 4; c++) TF(xs[c], y, 0.4f, c < 3 ? xs[c + 1] - xs[c] - 3 : 76, cDim, "%s", hd[c]);
            continue;
        }
        if (k == natCur) C2D_DrawRectSolid(2, y - 1, Z_ROW, 396, 20, cCursor);
        TF(10, y, 0.45f, 118, cText, "%s", natureNames[n]);
        int up = n / 5, dn = n % 5;
        if (up == dn) { TRF(392, y, 0.4f, 200, cText, "no change"); continue; }
        char b[8];
        snprintf(b, sizeof b, "+%s", st[up]); TF(xs[0], y, 0.4f, xs[1] - xs[0] - 3, cGC, "%s", b);
        snprintf(b, sizeof b, "-%s", st[dn]); TF(xs[1], y, 0.4f, xs[2] - xs[1] - 3, cText, "%s", b);
        TF(xs[2], y, 0.4f, xs[3] - xs[2] - 3, cText, "%s", fl[up]);
        TF(xs[3], y, 0.4f, 76, cText, "%s", fl[dn]);
    }
    TF(6, 214, 0.34f, 388, cDim, "up/down: scroll   left/right: +-9   B: back");
}
static void natDrawBottom(void) {              /* under the caller's title bar */
    TF(8, 40, 0.4f, 304, cText, "A nature raises one stat by 10% and");
    TF(8, 56, 0.4f, 304, cText, "lowers another by 10%.");
    TF(8, 78, 0.36f, 304, cDim, "Hardy, Docile, Serious, Bashful and");
    TF(8, 92, 0.36f, 304, cDim, "Quirky change nothing.");
    TF(6, 214, 0.34f, 308, cDim, "B: back to the page list");
}
static void drawToolTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    if (!gBin) { T(8, 1, 0.7f, cText, "TOOLS"); TC(200, 110, 0.42f, cDim, "%s", statusMsg[0] ? statusMsg : gErr); return; }
    if (toolMode == 0 && toolCat < 0) {
        toolCatBuild();
        TF(8, 1, 0.7f, 380, cText, "COMPANION TOOLS");
        if (nToolCat) {
            int g = toolCatList[toolCatSel], r = 0;
            C2D_DrawRectSolid(0, 27, Z_ROW, 396, 14, cDark);
            TF(8, 28, 0.4f, 380, cGold, "%s", gGroupName(g));
            for (int i = 0; i != gNp && r < 13; i++) if (gp[i].grp == g && gp[i].name[0] != '~') { TF(14, 46.0f + (float)r * 14.0f, 0.36f, 370, cText, "%s", gp[i].name); r++; }
        }
        return;
    }
    if (evDet) { drawEvDetail(); return; }
    TF(8, 1, 0.7f, 380, cText, "%s", gp[toolSel].name);
    if (gp[toolSel].dyn == 8) { natDrawTop(); return; }
    if (gp[toolSel].dyn == 6 || gp[toolSel].dyn == 7) { tmDrawList(); return; }
    for (int r = 0; r != TOOL_LINES; r++) {
        int k = toolScr + r;
        if (k >= nGl) break;
        const GLine *l = &gl[k];
        float y = 28.0f + (float)r * TOOL_PITCH;
        float x = 8;
        if (l->st == 1) C2D_DrawRectSolid(0, y - 1, Z_ROW, 396, 14, cDark);
        if (toolRead && gTickPg && k == toolCur) C2D_DrawRectSolid(0, y - 1, Z_ROW, 396, 14, cSel);
        if (l->flag || l->ck) {
            int d = l->ck ? gDone(l) : gFlagSet(l->flag);
            TF(8, y, 0.36f, 24, d ? cGC : cDim, "%s", d ? "[x]" : "[ ]");
            x = 30;
        }
        const char *sep = strchr(l->t, '\1');
        u32 col = gStyleCol(l->st);
        if (gp[toolSel].dyn == 2 && l->st >= 7 && l->st <= 14 && sep) {   /* EV and IV rows: coloured name, numbers in cells */
            static const char *const sn[6] = { "HP", "Atk", "Def", "SpA", "SpD", "Spe" };
            if (l->st == 14) {
                TF(8, y, 0.32f, 160, cDim, "IV (31 is perfect)");
                TF(268, y, 0.3f, 100, cDim, "EV (252 per stat)");
                for (int k = 0; k != 6; k++) TR(172.0f + 15.0f * (float)(k + 1) - 2, y + 0.5f, 0.26f, cDim, "%s", sn[k]);
                continue;
            }
            char left[96];
            size_t n = (size_t)(sep - l->t);
            if (n > 95) n = 95;
            memcpy(left, l->t, n); left[n] = 0;
            TF(x, y, 0.36f, 162 - (x - 8), col, "%s", left);
            int iv[6] = { 0 }, ev[6] = { 0 };
            if (sscanf(sep + 1, "%d %d %d %d %d %d |%d %d %d %d %d %d", &iv[0], &iv[1], &iv[2], &iv[3], &iv[4], &iv[5], &ev[0], &ev[1], &ev[2], &ev[3], &ev[4], &ev[5]) == 12) {
                int et = 0;
                for (int k = 0; k != 6; k++) {
                    et += ev[k];
                    TR(172.0f + 15.0f * (float)(k + 1) - 2, y, 0.34f, iv[k] == 31 ? cGold : cDim, "%d", iv[k]);
                    TR(268.0f + 18.0f * (float)(k + 1) - 2, y, 0.34f, ev[k] >= 252 ? cCyan : (ev[k] ? cText : cDim), "%d", ev[k]);
                }
                if (et >= 510) TR(394, y + 1, 0.28f, cCyan, "MAX");
            }
            continue;
        }
        if (sep) {
            char left[96];
            size_t n = (size_t)(sep - l->t);
            if (n > 95) n = 95;
            memcpy(left, l->t, n); left[n] = 0;
            TF(x, y, 0.36f, 290 - (x - 8), col, "%s", left);
            TRF(392, y, 0.34f, 250, col == cText ? cDim : col, "%s", sep + 1);
        } else {
            TF(x, y, 0.36f, 392 - x, col, "%s", l->t);
        }
    }
    if (nGl > TOOL_LINES) {
        float h = TOOL_LINES * TOOL_PITCH * (float)TOOL_LINES / (float)nGl, y0 = 28.0f + TOOL_LINES * TOOL_PITCH * (float)toolScr / (float)nGl;
        C2D_DrawRectSolid(397, y0, Z_MARK, 3, h < 6 ? 6 : h, cDim);
    }
}
static void drawToolBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "%s", tmTitle());
    if (!gBin) { TF(8, 40, 0.42f, 304, cDim, "%s", statusMsg[0] ? statusMsg : gErr); TF(8, 220, 0.36f, 304, cDim, "B: back"); return; }
    if (evDet) {
        TF(8, 40, 0.42f, 304, cText, "%s", evDetLine >= 0 && gl[evDetLine].ck && gDone(&gl[evDetLine]) ? "[x] Done" : "[ ] Not done yet");
        TF(8, 70, 0.4f, 304, cDim, "Y: tick or untick");
        TF(8, 90, 0.4f, 304, cDim, "X: show on the map");
        TF(8, 110, 0.4f, 304, cDim, "up/down: scroll");
        TF(8, 130, 0.4f, 304, cDim, "B: back to the list");
        return;
    }
    if (toolMode == 0 && toolCat < 0) {
        toolCatBuild();
        for (int k = 0; k != nToolCat && k != 10; k++) {
            float y = 27.0f + (float)k * 18.5f;
            C2D_DrawRectSolid(2, y, Z_ROW, 316, 17, k == toolCatSel ? cCursor : ((k & 1) ? cRow : cPanel));
            TF(12, y + 2, 0.4f, 240, k == toolCatSel ? cText : cDim, "%s", gGroupName(toolCatList[k]));
            TRF(308, y + 2, 0.36f, 60, cDim, "%d", toolCatCount(toolCatList[k]));
        }
        TF(4, 214, 0.32f, 312, cDim, "up/down: pick a category   A: open   B: back");
        return;
    }
    if (toolRead && gp[toolSel].dyn == 8) { natDrawBottom(); return; }
    if (toolRead && (gp[toolSel].dyn == 6 || gp[toolSel].dyn == 7)) { tmDrawDetail(); return; }
    int cur = toolItemIdx(), rows = 10;
    if (cur < toolListScr) toolListScr = cur;
    if (cur >= toolListScr + rows) toolListScr = cur - rows + 1;
    for (int r = 0; r != rows; r++) {
        int k = toolListScr + r;
        if (k >= nGItems) break;
        float y = 27.0f + (float)r * 18.5f;
        if (gItems[k].page < 0) {
            C2D_DrawRectSolid(0, y, Z_ROW, 320, 17, cDark);
            TF(8, y + 2, 0.4f, 300, cGold, "%s", gGroupName(gItems[k].grp));
        } else {
            C2D_DrawRectSolid(2, y, Z_ROW, 316, 17, k == cur ? (toolRead ? cSel : cCursor) : ((k & 1) ? cRow : cPanel));
            TF(16, y + 2, 0.4f, 296, k == cur ? cText : cDim, "%s", gp[gItems[k].page].name);
        }
    }
    TF(4, 214, 0.32f, 312, cDim, toolRead ? (gTickPg ? "up/down: choose  A: details  Y: tick  X: map  L/R: heading  B: back" : gp[toolSel].dyn == 6 ? "up/down: choose a TM or HM   left/right: jump 10   B: back" : gp[toolSel].dyn == 7 ? "up/down: choose an item   left/right: jump 10   B: back" : gp[toolSel].dyn == 4 ? "left/right: Pokemon  Y: dex/A-Z order  X: next letter" : "up/down: scroll   left/right: page   X/Y: next/prev heading") : "up/down: page   A: read   B: categories");
    TF(4, 226, 0.32f, 312, cDim, "Circle Pad also scrolls the text");
}
static void toolHeading(int dir) {
    int k = toolScr;
    for (int n = 0; n != nGl; n++) {
        k += dir;
        if (k < 0 || k >= nGl) return;
        if (gl[k].st == 1) { toolScr = k; return; }
    }
}

/* ---- event detail screen: A on a tick line ---- */
typedef struct { char t[64]; unsigned char st; } EvL;
static EvL evL[48];
static int nEvL = 0, evDetScr = 0;
static char evTitle[100], evWhere[100], evMap[80];
static void evAdd(int st, const char *t) {
    if (nEvL < 48) { snprintf(evL[nEvL].t, sizeof evL[nEvL].t, "%s", t); evL[nEvL].st = (unsigned char)st; nEvL++; }
}
static int evLineDay(int k) {
    if (!gWeekPg) { time_t t = time(NULL); struct tm *lt = localtime(&t); return lt ? lt->tm_wday : 0; }
    for (int i = k; i >= 0; i--) if (gl[i].st == 1) for (int d = 0; d != 7; d++) if (!strcasecmp(gl[i].t, gDayName[d])) return d;
    return 0;
}
static void evBuild(int k) {
    nEvL = 0; evDetScr = 0; evMap[0] = 0;
    const char *tx = gl[k].t, *sep = strchr(tx, '\1');
    size_t n = sep ? (size_t)(sep - tx) : strlen(tx);
    if (n > sizeof evTitle - 1) n = sizeof evTitle - 1;
    memcpy(evTitle, tx, n); evTitle[n] = 0;
    snprintf(evWhere, sizeof evWhere, "%s", sep ? sep + 1 : "");
    int day = evLineDay(k);
    int dt = gFind("~detail");
    int found = 0;
    if (dt >= 0) {
        const unsigned char *p = gBin + gp[dt].off, *end = p + gp[dt].size;
        int on = 0, reqHdr = 0, txtHdr = 0;
        while (p + 4 <= end) {
            int st = p[0];
            const char *t = (const char *)p + 4;
            p += 4 + strlen(t) + 1;
            if (st == 1) { if (on) break; on = !strcmp(t, evTitle); found = on; continue; }
            if (!on) continue;
            if (!strncmp(t, "@map:", 5)) { snprintf(evMap, sizeof evMap, "%s", t + 5); continue; }
            if (st == 4 && !reqHdr) { evAdd(6, "NEEDS FIRST"); reqHdr = 1; }
            if (st == 0 && !txtHdr) { evAdd(6, "DETAILS"); txtHdr = 1; }
            evAdd(st, t);
        }
    }
    int ev = gFind("~events");
    if (ev >= 0) {
        const unsigned char *p = gBin + gp[ev].off, *end = p + gp[ev].size;
        int on = 0, hdr = 0;
        while (p + 4 <= end) {
            int st = p[0], dm = p[1];
            const char *t = (const char *)p + 4;
            p += 4 + strlen(t) + 1;
            int isEv = st == 0 && t[0] && t[0] != ' ';
            if (isEv) on = (dm >> day & 1) && !strncmp(t, evTitle, strlen(evTitle)) && (t[strlen(evTitle)] == '\1' || !t[strlen(evTitle)]);
            else if (on && t[0] && (dm >> day & 1)) {
                if (!hdr) { evAdd(6, "NOTES FOR THIS DAY"); hdr = 1; }
                while (*t == ' ') t++;
                evAdd(st == 1 ? 6 : st == 0 ? 0 : st, t);
            }
        }
    }
    if (!found) {
        evAdd(2, "Rematch trainers call you on the day shown, once");
        evAdd(2, "their number is in your PokeGear.");
    }
    evDetLine = k;
}
static int evFindLoc(const char *name) {
    for (int i = 0; i != NUM_MAPLOC; i++) if (!strcasecmp(mapLoc[i].name, name)) return i;
    return -1;
}
static void showMapTag(const char *mapTag, const char *evWhere, int ret) {
    char tag[100];
    snprintf(tag, sizeof tag, "%s", mapTag);
    if (!tag[0]) {
        /* guess from the "where" text: the part before the first comma */
        char w[100];
        snprintf(w, sizeof w, "%s", evWhere);
        char *c = strchr(w, ',');
        if (c) *c = 0;
        if (!strcmp(w, "Saffron Dojo")) snprintf(tag, sizeof tag, "Saffron City|Fighting Dojo");
        else snprintf(tag, sizeof tag, "%s", w);
    }
    char *bar = strchr(tag, '|');
    if (bar) *bar++ = 0;
    int loc = evFindLoc(tag);
    if (loc < 0) { statusMsg = "No map spot for this one"; return; }
    mapPick(loc);
    toolOpen = 0; infoOpen = 0; mapOpen = 1; mapOv = 0; evRet = ret; mapView = 3;
    if (worldN[loc]) {
        detailEnter();
        if (bar) for (int f = 0; f != worldN[loc]; f++) if (wLow(worldEnt[worldFirst[loc] + f].lab, bar)) { worldVar = f; wFilter = 0; wFirstSel(); break; }
    }
}
static void evShowMap(void) { showMapTag(evMap, evWhere, 1); }
static void drawEvDetail(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    TF(8, 1, 0.55f, 384, cText, "%s", evTitle);
    float y = 30;
    if (evWhere[0]) { TF(8, y, 0.4f, 384, cCyan, "Where: %s", evWhere); y += 18; }
    int shown = 0;
    for (int i = evDetScr; i < nEvL && shown < 12; i++, shown++) {
        const EvL *l = &evL[i];
        if (l->st == 6) { C2D_DrawRectSolid(0, y - 1, Z_ROW, 396, 13, cDark); TF(8, y, 0.36f, 384, cGold, "%s", l->t); }
        else TF(12, y, 0.36f, 380, l->st == 4 ? cRed : gStyleCol(l->st), "%s", l->t);
        y += 15.5f;
    }
    if (evDetScr + shown < nEvL) TR(394, 222, 0.34f, cDim, "more...");
}
static void toolInput(u32 down, u32 rep) {
    if (!gBin) { if (down & KEY_B) { toolCloseScreen(); homeOpen = 1; } return; }
    if (evDet) {
        if (down & KEY_B) { evDet = 0; return; }
        if (rep & KEY_DOWN) { if (evDetScr + 12 < nEvL) evDetScr++; }
        if (rep & KEY_UP) { if (evDetScr > 0) evDetScr--; }
        if ((down & KEY_Y) && evDetLine >= 0 && gl[evDetLine].ck) { gTick(&gl[evDetLine]); toolBuild(); }
        if (down & KEY_X) evShowMap();
        return;
    }
    if (toolMode == 0 && toolCat < 0) {
        toolCatBuild();
        if (rep & KEY_DOWN) toolCatSel = nToolCat ? (toolCatSel + 1) % nToolCat : 0;
        if (rep & KEY_UP) toolCatSel = nToolCat ? (toolCatSel + nToolCat - 1) % nToolCat : 0;
        if (down & KEY_A) toolCatOpen(toolCatSel);
        if (down & KEY_TOUCH) { touchPosition t; hidTouchRead(&t); if (t.py >= 27 && t.py < 27 + 10 * 18.5f) toolCatOpen((int)((t.py - 27) / 18.5f)); }
        if (down & KEY_B) { toolCloseScreen(); homeOpen = 1; }
        return;
    }
    int maxScr = nGl > TOOL_LINES ? nGl - TOOL_LINES : 0;
    if (down & KEY_B) { if (toolRead) toolRead = 0; else if (toolMode == 0 && toolCat >= 0 && !toolRet) { toolCat = -1; toolItems(); } else if (toolRet) { toolRet = 0; toolCloseScreen(); infoOpen = 1; infoMenu = 0; infoSec = 6; infoBuild(); } else { toolCloseScreen(); homeOpen = 1; } return; }
    if (toolRead && gTickPg) {
        if (toolCur < 0 || toolCur >= nGl || !gl[toolCur].ck) { toolCur = -1; for (int i = toolScr; i != nGl; i++) if (gl[i].ck) { toolCur = i; break; } }
        int dir = (rep & KEY_DOWN) ? 1 : (rep & KEY_UP) ? -1 : 0;
        if (dir) {
            /* the view moves one line at a time; the highlight jumps to the next tick box only while that one is on screen */
            int j = -1;
            for (int i = toolCur + dir; i >= 0 && i < nGl; i += dir) if (gl[i].ck) { j = i; break; }
            if (toolCur < 0) for (int i = 0; i != nGl; i++) if (gl[i].ck) { j = i; break; }
            if (j >= 0 && j >= toolScr && j < toolScr + TOOL_LINES) toolCur = j;
            else {
                toolScr += dir;
                if (toolScr > maxScr) toolScr = maxScr;
                if (toolScr < 0) toolScr = 0;
                if (j >= 0 && j >= toolScr && j < toolScr + TOOL_LINES) toolCur = j;
            }
        }
        if (toolCur >= 0 && gl[toolCur].ck && toolCur >= toolScr && toolCur < toolScr + TOOL_LINES) {
            if (down & KEY_Y) { gTick(&gl[toolCur]); toolBuild(); }
            if (down & KEY_A) { evBuild(toolCur); evDet = 1; }
            if (down & KEY_X) { evBuild(toolCur); evShowMap(); }
        }
    } else if (toolRead && gp[toolSel].dyn == 8) {
        natInput(down, rep);
    } else if (toolRead && gp[toolSel].dyn == 4) {
        int d = 0;
        if (rep & KEY_RIGHT) d = 1;
        if (rep & KEY_LEFT) d = -1;
        if (d) { brStep(d); toolScr = 0; toolBuild(); }
        if (down & KEY_Y) { brAlpha = !brAlpha; brStep(0); toolScr = 0; toolBuild(); }
        if (down & KEY_X) { brAlpha = 1; brLetter(1); toolScr = 0; toolBuild(); }
        if (rep & KEY_DOWN) toolScr++;
        if (rep & KEY_UP) toolScr--;
    } else if (toolRead && (gp[toolSel].dyn == 6 || gp[toolSel].dyn == 7)) {
        if (down & KEY_R) tmScr += 4;
        if (down & KEY_L) tmScr -= 4;
        { int mx = tmRows > 10 ? tmRows - 10 : 0; if (tmScr > mx) tmScr = mx; if (tmScr < 0) tmScr = 0; }
        if (rep & KEY_DOWN) tmMove(1);
        if (rep & KEY_UP) tmMove(-1);
        if (rep & KEY_RIGHT) { tmSel += 10; if (tmSel >= nTm) tmSel = nTm - 1; tmMove(0); }
        if (rep & KEY_LEFT) { tmSel -= 10; if (tmSel < 0) tmSel = 0; tmMove(0); }
    } else if (toolRead) {
        if (rep & KEY_DOWN) toolScr++;
        if (rep & KEY_UP) toolScr--;
    } else {
        if (rep & KEY_DOWN) toolMove(1);
        if (rep & KEY_UP) toolMove(-1);
        if (down & KEY_A) { toolRead = 1; if (gp[toolSel].dyn == 8) natCur = natScr = 0; }
    }
    if (!(toolRead && (gp[toolSel].dyn == 4 || gp[toolSel].dyn == 8))) {
        if (rep & KEY_RIGHT) toolScr += TOOL_LINES - 1;
        if (rep & KEY_LEFT) toolScr -= TOOL_LINES - 1;
    }
    if (!(toolRead && gp[toolSel].dyn == 4)) {
        if (toolRead && gTickPg) { if (down & KEY_R) toolHeading(1); if (down & KEY_L) toolHeading(-1); }
        else { if (down & KEY_Y) toolHeading(1); if (down & KEY_X) toolHeading(-1); }
    }
    circlePosition cp;
    hidCircleRead(&cp);
    if (cp.dy > 25 || cp.dy < -25) toolScr -= cp.dy / 30;
    if (down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        if (t.py >= 27 && t.py < 27 + 10 * 18.5f) {
            int k = toolListScr + (int)((t.py - 27) / 18.5f);
            if (k < nGItems && gItems[k].page >= 0) {
                if (gItems[k].page == toolSel) toolRead = !toolRead;
                else { toolSel = gItems[k].page; toolScr = 0; toolBuild(); }
            }
        }
    }
    if (toolScr > maxScr) toolScr = maxScr;
    if (toolScr < 0) toolScr = 0;
}

/* ---------- Standalone Pokedex: every species, no save needed ---------- */
#ifndef DEX_FILE
#define DEX_FILE "romfs:/pokedex.bin"
#endif
#ifndef DEXSPR_FILE
#define DEXSPR_FILE "romfs:/dexspr.bin"
#endif
#define DX_LIST_ROWS 8       /* rows of the Pokedex list: fewer rows, bigger text */
#define DX_ROWS 8            /* rows of the detail pages and the Move / Ability lists */
static int dxSel = 1, dxScr = 0, dxDetail = 0, dxPage = 0, dxPgScr = 0, dxSlot = 0, dxTexSlot = -1, dxTexOk = 0;
static u8 *dxBin = NULL;
static size_t dxLen = 0;
static const char *dxErr = "";
static u8 *dxSprTab = NULL;          /* slot table of dexspr.bin: 20 bytes per slot */
static int dxNSlots = 0;
static short dxSlotFirst[495], dxSlotN[495], dxPre[495];
static C3D_Tex dxTex[2];
static const char *const dxTypeName[18] = { "Normal", "Fighting", "Flying", "Poison", "Ground", "Rock", "Bug", "Ghost", "Steel", "???", "Fire", "Water", "Grass", "Electric", "Psychic", "Ice", "Dragon", "Dark" };
static const char *const dxEggName[16] = { "-", "Monster", "Water 1", "Bug", "Flying", "Field", "Fairy", "Grass", "Human-Like", "Water 3", "Mineral", "Amorphous", "Water 2", "Ditto", "Dragon", "No Eggs" };
static const char *const dxGrowName[6] = { "Medium Fast", "Erratic", "Fluctuating", "Medium Slow", "Fast", "Slow" };
static const char *const dxStatName[6] = { "HP", "Attack", "Defense", "Speed", "Sp. Atk", "Sp. Def" };
static const char *const dxCatName[3] = { "Phys", "Spec", "Status" };
static u32 dxTypeCol(int t) {
    static const unsigned char c[18][3] = { {168,168,120}, {192,48,40}, {168,144,240}, {160,64,160}, {224,192,104}, {184,160,56}, {168,184,32}, {112,88,152}, {184,184,208}, {104,160,144},
                                            {240,128,48}, {104,144,240}, {120,200,80}, {248,208,48}, {248,88,136}, {152,216,216}, {112,56,248}, {112,88,72} };
    if (t < 0 || t > 17) t = 9;
    return C2D_Color32(c[t][0], c[t][1], c[t][2], 255);
}
static u16 dxRd16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }
static const u8 *dxRec(int sp) {
    if (!dxBin || sp < 1 || sp > 493) return NULL;
    return dxBin + 10 + 4 * 493 + (size_t)(dxBin[10 + 4 * (sp - 1)] | (dxBin[11 + 4 * (sp - 1)] << 8) | (dxBin[12 + 4 * (sp - 1)] << 16) | ((size_t)dxBin[13 + 4 * (sp - 1)] << 24));
}
static const u8 *dxTmList(void) { return dxBin + (dxBin[6] | (dxBin[7] << 8) | (dxBin[8] << 16) | ((size_t)dxBin[9] << 24)); }
static const u8 *dxMoveTab(void) { return dxTmList() + 200; }
/* offsets inside a record */
#define DX_LVL 37
static const u8 *dxLvlMoves(const u8 *r, int *n) { *n = r[DX_LVL]; return r + DX_LVL + 1; }
static const u8 *dxEggMoves(const u8 *r, int *n) { int a; const u8 *p = dxLvlMoves(r, &a); p += 3 * a; *n = p[0]; return p + 1; }
static const u8 *dxEvos(const u8 *r, int *n) { int a, b; const u8 *p = dxEggMoves(r, &a); p += 2 * a; (void)b; *n = p[0]; return p + 1; }
static int dxLoad(void) {
    if (dxBin) return 1;
    FILE *f = fopen(DEX_FILE, "rb");
    if (!f) { dxErr = "pokedex.bin is missing from the app"; return 0; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    u8 *b = (u8 *)malloc((size_t)n);
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n || memcmp(b, "DPX1", 4) != 0) { fclose(f); free(b); dxErr = "pokedex.bin is damaged"; return 0; }
    fclose(f);
    dxBin = b; dxLen = (size_t)n;
    memset(dxPre, 0, sizeof dxPre);
    for (int sp = 1; sp <= 493; sp++) {
        int ne; const u8 *e = dxEvos(dxRec(sp), &ne);
        for (int i = 0; i != ne; i++) { int t = dxRd16(e); if (t >= 1 && t <= 493 && !dxPre[t]) dxPre[t] = (short)sp; e += 3 + e[2]; }
    }
    f = fopen(DEXSPR_FILE, "rb");
    memset(dxSlotFirst, 0, sizeof dxSlotFirst); memset(dxSlotN, 0, sizeof dxSlotN);
    if (f) {
        u8 hd[8];
        if (fread(hd, 1, 8, f) == 8 && !memcmp(hd, "DSP2", 4)) {
            int ns = hd[4] | (hd[5] << 8);
            u8 *t = (u8 *)malloc((size_t)ns * 20);
            if (t && fread(t, 1, (size_t)ns * 20, f) == (size_t)ns * 20) {
                dxSprTab = t; dxNSlots = ns;
                for (int i = 0; i != ns; i++) { int sp = t[i * 20] | (t[i * 20 + 1] << 8); if (sp < 1 || sp > 493) continue; if (!dxSlotN[sp]) dxSlotFirst[sp] = (short)i; dxSlotN[sp]++; }
            } else free(t);
        }
        fclose(f);
    }
    return 1;
}
static void dxFreeTex(void) {
    if (dxTexOk) { C3D_TexDelete(&dxTex[0]); C3D_TexDelete(&dxTex[1]); }
    dxTexOk = 0; dxTexSlot = -1;
}
/* build the two textures (normal, shiny) of one sprite slot */
static int dxBackView = 0;           /* 0 front, 1 back */
static void dxLoadSprite(int slot) {
    if (slot * 2 + dxBackView == dxTexSlot) return;
    dxFreeTex();
    if (!dxSprTab || slot < 0 || slot >= dxNSlots) return;
    FILE *f = fopen(DEXSPR_FILE, "rb");
    if (!f) return;
    u32 off = (u32)(dxSprTab[slot * 20 + 14] | (dxSprTab[slot * 20 + 15] << 8) | (dxSprTab[slot * 20 + 16] << 16) | ((u32)dxSprTab[slot * 20 + 17] << 24));
    static u8 buf[6464];
    int ok = fseek(f, (long)off, SEEK_SET) == 0 && fread(buf, 1, sizeof buf, f) == sizeof buf;
    fclose(f);
    if (!ok) return;
    if (!C3D_TexInit(&dxTex[0], 128, 128, GPU_RGBA5551)) return;
    if (!C3D_TexInit(&dxTex[1], 128, 128, GPU_RGBA5551)) { C3D_TexDelete(&dxTex[0]); return; }
    for (int k = 0; k != 2; k++) {
        u16 pal[16];
        const u8 *pix4 = buf + (dxBackView ? 3200 : 0);
        for (int i = 0; i != 16; i++) {
            u16 v = dxRd16(buf + 6400 + 32 * k + 2 * i);
            pal[i] = (u16)(((v & 31) << 11) | (((v >> 5) & 31) << 6) | (((v >> 10) & 31) << 1) | 1);
        }
        u16 *dst = (u16 *)dxTex[k].data;
        memset(dst, 0, 128 * 128 * 2);
        for (int y = 0; y != 80; y++) for (int x = 0; x != 80; x++) {
            int j = y * 80 + x, v = (pix4[j >> 1] >> ((j & 1) * 4)) & 15;
            if (!v) continue;
            int m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
            dst[((y >> 3) * 16 + (x >> 3)) * 64 + m] = pal[v];
        }
        GSPGPU_FlushDataCache(dst, 128 * 128 * 2);
        C3D_TexSetFilter(&dxTex[k], GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetWrap(&dxTex[k], GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    }
    dxTexOk = 1; dxTexSlot = slot * 2 + dxBackView;
}
static void dxDrawSprite(int k, float x, float y, float z) {
    if (!dxTexOk) return;
    Tex3DS_SubTexture sub;
    sub.width = 80; sub.height = 80;
    sub.left = 0.0f; sub.right = 80.0f / 128; sub.top = 1.0f; sub.bottom = 1.0f - 80.0f / 128;
    C2D_Image img = { &dxTex[k], &sub };
    C2D_DrawImageAt(img, x, y, Z_ROW, NULL, z, z);
}
static int dxPicIdx(void) { int n = dxSlotN[dxSel] * 2; return n ? (dxSlot % n + n) % n : 0; }
static int dxSlotCur(void) { if (!dxSlotN[dxSel]) return -1; dxBackView = dxPicIdx() & 1; return dxSlotFirst[dxSel] + dxPicIdx() / 2; }
static const char *dxSlotLabel(int slot) {
    static char b[16];
    memcpy(b, dxSprTab + slot * 20 + 3, 11); b[11] = 0;
    return b[0] == 'F' && b[1] == ':' ? b + 2 : b;
}
/* version of the wild encounters: 1 HG only, 2 SS only, 3 both, 0 not wild */
static unsigned char dxVerC[495], dxVerOk;
static int dxVersion(int sp) {
    if (sp < 0 || sp > 493) return 0;
    if (!dxVerOk) {                                   /* one pass over mapEnc, then a table lookup */
        for (int i = 0; i != NUM_MAPENC; i++) if (mapEnc[i].sp <= 493) dxVerC[mapEnc[i].sp] |= mapEnc[i].vt & 3 ? (mapEnc[i].vt & 3) : 3;
        dxVerOk = 1;
    }
    return dxVerC[sp];
}
static int dxHomeRet = 0;
static int dxAct = 0, dxActId = 0, dxAux = 0, dxAuxId = 0, dxCur = 0, dxFilt = 0, dxMvType = -1, dxSave = 0;
static void dxCurFix(void);
static int dxCaught(int sp), dxSeen(int sp);
typedef struct { char l[56]; char r[40]; u32 col; short hdr, act; int id; } DxRow;
#define DX_MAXROWS 1400
static DxRow dxr[DX_MAXROWS];
static int dxN = 0;
static void dxAdd(u32 col, int hdr, const char *l, const char *fmt, ...) {
    if (dxN >= DX_MAXROWS) return;
    DxRow *r = &dxr[dxN++];
    snprintf(r->l, sizeof r->l, "%s", l);
    r->r[0] = 0;
    if (fmt) { va_list ap; va_start(ap, fmt); vsnprintf(r->r, sizeof r->r, fmt, ap); va_end(ap); }
    r->col = col; r->hdr = (short)hdr; r->act = (short)dxAct; r->id = dxActId;
    dxAct = 0; dxActId = 0;
}
static void dxMoveRow(u32 col, const char *pre, int mv) {
    char l[56];
    snprintf(l, sizeof l, "%s%s", pre, mv > 0 && mv < 468 ? moveNames[mv] : "?");
    const u8 *m = dxMoveTab() + 5 * mv;
    if (mv > 0 && mv < 468) {
        char pw[8], ac[8];
        if (m[2]) snprintf(pw, sizeof pw, "%d", m[2]); else snprintf(pw, sizeof pw, "-");
        if (m[3]) snprintf(ac, sizeof ac, "%d", m[3]); else snprintf(ac, sizeof ac, "-");
        dxAct = 1; dxActId = mv;
        dxAdd(col, 0, l, "%s %s %s %s %dpp", dxTypeName[m[0] > 17 ? 9 : m[0]], dxCatName[m[1] > 2 ? 2 : m[1]], pw, ac, m[4]);
    } else dxAdd(col, 0, l, NULL);
}
static void dxFamily(int sp, int depth, int from) {
    char l[56];
    int ne; const u8 *e = dxEvos(dxRec(sp), &ne);
    snprintf(l, sizeof l, "%*s%s%s", depth * 2, "", sp == dxSel ? "> " : "", dexNameOf(sp));
    if (sp != dxSel) { dxAct = 3; dxActId = sp; }
    if (dxSave) dxAdd(sp == dxSel ? cGold : (dxCaught(sp) ? cGC : cText), 0, l, "#%03d  %s", sp, dxCaught(sp) ? "caught" : dxSeen(sp) ? "seen" : "");
    else dxAdd(sp == dxSel ? cGold : cText, 0, l, from ? "#%03d" : "#%03d", sp);
    for (int i = 0; i != ne; i++) {
        int t = dxRd16(e), n = e[2];
        char tx[48]; memcpy(tx, e + 3, n < 47 ? n : 47); tx[n < 47 ? n : 47] = 0;
        snprintf(l, sizeof l, "%*s-> %s", depth * 2 + 1, "", tx);
        dxAdd(cDim, 0, l, NULL);
        if (t >= 1 && t <= 493) dxFamily(t, depth + 1, 1);
        e += 3 + n;
    }
}
/* ---- Pokedex entries, move and ability descriptions (romfs/dexflv.bin) ---- */
#ifndef DEXFLV_FILE
#define DEXFLV_FILE "romfs:/dexflv.bin"
#endif
static u8 *dxFlv = NULL;
static int dxFlvTried = 0;
/* kind: 0 HeartGold entry, 1 SoulSilver entry, 2 move, 3 ability */
static const char *dxFlvTxt(int kind, int i) {
    static const int base[4] = { 0, 494, 988, 1456 }, cnt[4] = { 494, 494, 468, 124 };
    if (!dxFlvTried) {
        dxFlvTried = 1;
        FILE *f = fopen(DEXFLV_FILE, "rb");
        if (f) {
            fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
            u8 *b = (u8 *)malloc((size_t)n);
            if (b && fread(b, 1, (size_t)n, f) == (size_t)n && n > 10 + 4 * 1580 && !memcmp(b, "DFL1", 4)) dxFlv = b; else free(b);
            fclose(f);
        }
    }
    if (!dxFlv || kind < 0 || kind > 3 || i < 0 || i >= cnt[kind]) return "";
    const u8 *t = dxFlv + 10 + 4 * (base[kind] + i);
    u32 o = (u32)(t[0] | (t[1] << 8) | (t[2] << 16) | ((u32)t[3] << 24));
    return (const char *)(dxFlv + 10 + 4 * 1580 + o);
}
/* adds text broken into rows of at most w characters */
static void dxWrap(u32 col, const char *txt, int w) {
    w = w * 19 / 25;                  /* the rows use bigger text, so fewer characters fit */
    int n = (int)strlen(txt), p = 0;
    while (p < n) {
        int e = p + w;
        if (e >= n) e = n; else { while (e > p && txt[e] != ' ') e--; if (e == p) e = p + w; }
        char l[56]; int len = e - p; if (len > 55) len = 55;
        memcpy(l, txt + p, (size_t)len); l[len] = 0;
        dxAdd(col, 0, l, NULL);
        p = e; while (txt[p] == ' ') p++;
    }
}
/* who hands over a gift Pokemon and where, shown under the gift rows of the WHERE page */
static const char *dxGiftNote(int sp, const char *loc, int area) {
    const char *a = area ? mapAreaName[area] : "";
    if (!strcmp(loc, "New Bark Town")) return "Professor Elm's lab: choose one of the three Poke Balls on the table.";
    if (!strcmp(loc, "Pallet Town")) return "Professor Oak's lab: choose one of the three Poke Balls, after you beat Red.";
    if (!strcmp(loc, "Saffron City")) return "Silph Co.: the president gives you one Hoenn starter, after you beat Red and have a Kanto starter.";
    if (!strcmp(loc, "Pewter City")) return "Pewter Museum of Science: hand the matching fossil to the scientist to have it revived.";
    if (!strcmp(loc, "Celadon City")) return "Celadon Game Corner Prize Corner: trade in coins for it.";
    if (!strcmp(loc, "Violet City")) {
        if (sp == 175) return "Poke Mart: Elm's assistant gives you the Egg after you win the Zephyr Badge.";
        return "Pokemon Center: give the Ruins of Alph password to get an Egg (Mareep, Wooper or Slugma).";
    }
    if (!strcmp(loc, "Goldenrod City")) {
        if (!strcmp(a, "Bill's House")) return "Bill's house: Bill gives you Eevee.";
        if (!strcmp(a, "North Gate")) return "North Gate: an officer gives you a Spearow carrying a letter to deliver on Route 31.";
        return "Goldenrod Game Corner prize counter: trade in coins for it.";
    }
    if (!strcmp(loc, "Cianwood City")) return sp == 213 ? "Kirk's house: the Mania gives you Shuckle." : "Cianwood Pokemon Center: a visitor gives you Tentacool.";
    if (!strcmp(loc, "Mt. Mortar")) return "Lower cave: beat the Karate King and he gives you Tyrogue.";
    if (!strcmp(loc, "Dragon's Den")) return "Shrine in the den: the elder gives you a Dratini after you answer his questions.";
    return NULL;
}
/* type chart, generation IV: attacker, defender, 0 no effect / 1 not very effective / 2 super effective */
static const signed char dxChart[][3] = {
    {0,5,1},{0,8,1},{0,7,0},
    {10,10,1},{10,11,1},{10,12,2},{10,15,2},{10,6,2},{10,5,1},{10,16,1},{10,8,2},
    {11,10,2},{11,11,1},{11,12,1},{11,4,2},{11,5,2},{11,16,1},
    {13,11,2},{13,13,1},{13,12,1},{13,4,0},{13,2,2},{13,16,1},
    {12,10,1},{12,11,2},{12,12,1},{12,3,1},{12,4,2},{12,2,1},{12,6,1},{12,5,2},{12,16,1},{12,8,1},
    {15,10,1},{15,11,1},{15,12,2},{15,15,1},{15,4,2},{15,2,2},{15,16,2},{15,8,1},
    {1,0,2},{1,15,2},{1,3,1},{1,2,1},{1,14,1},{1,6,1},{1,5,2},{1,7,0},{1,17,2},{1,8,2},
    {3,12,2},{3,3,1},{3,4,1},{3,5,1},{3,7,1},{3,8,0},
    {4,10,2},{4,13,2},{4,12,1},{4,3,2},{4,2,0},{4,6,1},{4,5,2},{4,8,2},
    {2,13,1},{2,12,2},{2,1,2},{2,6,2},{2,5,1},{2,8,1},
    {14,1,2},{14,3,2},{14,14,1},{14,17,0},{14,8,1},
    {6,10,1},{6,12,2},{6,1,1},{6,3,1},{6,2,1},{6,14,2},{6,7,1},{6,17,2},{6,8,1},
    {5,10,2},{5,15,2},{5,1,1},{5,4,1},{5,2,2},{5,6,2},{5,8,1},
    {7,0,0},{7,14,2},{7,7,2},{7,17,1},{7,8,1},
    {16,16,2},{16,8,1},
    {17,1,1},{17,14,2},{17,7,2},{17,17,1},{17,8,1},
    {8,10,1},{8,11,1},{8,13,1},{8,15,2},{8,5,2},{8,8,1}
};
static int dxMul(int atk, int def) {   /* x4 scale: 0, 2 (half), 4, 8 */
    for (unsigned i = 0; i != sizeof dxChart / sizeof dxChart[0]; i++)
        if (dxChart[i][0] == atk && dxChart[i][1] == def) return dxChart[i][2] == 0 ? 0 : dxChart[i][2] == 1 ? 2 : 8;
    return 4;
}
static const unsigned char dxAtkTypes[17] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15, 16, 17 };
static int dxAbilIs(int id, const char *nm) { return id > 0 && id < 319 && !strcasecmp(abilityNames[id], nm); }
static void dxTypeRow(u32 col, const char *head, int mask) {
    char l[200]; int n = snprintf(l, sizeof l, "%s", head);
    int first = 1;
    for (int i = 0; i != 17; i++) if (mask & (1 << i)) { n += snprintf(l + n, sizeof l - (size_t)n, "%s%s", first ? "" : ", ", dxTypeName[dxAtkTypes[i]]); first = 0; }
    dxWrap(col, l, 50);
}
static void dxBuildMatch(const u8 *r) {
    int t1 = r[6] > 17 ? 9 : r[6], t2 = r[7] > 17 ? 9 : r[7];
    int g[5] = { 0, 0, 0, 0, 0 };   /* x4, x2, x1/2, x1/4, x0 */
    for (int i = 0; i != 17; i++) {
        int m = dxMul(dxAtkTypes[i], t1);
        if (t2 != t1) m = m * dxMul(dxAtkTypes[i], t2) / 4;
        if (m == 0) g[4] |= 1 << i; else if (m >= 16) g[0] |= 1 << i; else if (m == 8) g[1] |= 1 << i; else if (m == 2) g[2] |= 1 << i; else if (m == 1) g[3] |= 1 << i;
    }
    dxAdd(cGold, 1, "DAMAGE TAKEN", "%s%s%s", dxTypeName[t1], t2 != t1 ? " / " : "", t2 != t1 ? dxTypeName[t2] : "");
    static const char *const hd[5] = { "Takes x4 from", "Takes x2 from", "Takes x1/2 from", "Takes x1/4 from", "Immune to" };
    static const int ordr[5] = { 0, 1, 2, 3, 4 };
    int any = 0;
    for (int k = 0; k != 5; k++) if (g[ordr[k]]) { dxAdd(k < 2 ? cRed : k == 4 ? cCyan : cGC, 0, hd[k], NULL); dxTypeRow(cText, "  ", g[ordr[k]]); any = 1; }
    if (!any) dxAdd(cDim, 0, "Takes normal damage from everything.", NULL);
    int shown = 0;
    for (int a = 0; a != 2; a++) {
        int id = r[8 + a];
        if (!id || (a && id == r[8])) continue;
        const char *tx = NULL;
        if (dxAbilIs(id, "Levitate")) tx = "Immune to Ground moves.";
        else if (dxAbilIs(id, "Flash Fire")) tx = "Immune to Fire moves (and powers up its own).";
        else if (dxAbilIs(id, "Volt Absorb")) tx = "Immune to Electric moves (heals instead).";
        else if (dxAbilIs(id, "Motor Drive")) tx = "Immune to Electric moves (Speed up instead).";
        else if (dxAbilIs(id, "Water Absorb")) tx = "Immune to Water moves (heals instead).";
        else if (dxAbilIs(id, "Dry Skin")) tx = "Immune to Water (heals); Fire does x1.25.";
        else if (dxAbilIs(id, "Wonder Guard")) tx = "Only super effective moves can hit it.";
        else if (dxAbilIs(id, "Thick Fat")) tx = "Fire and Ice damage is halved.";
        else if (dxAbilIs(id, "Heatproof")) tx = "Fire damage is halved.";
        else if (dxAbilIs(id, "Filter") || dxAbilIs(id, "Solid Rock")) tx = "Super effective damage is x0.75.";
        if (!tx) continue;
        if (!shown) { dxAdd(cGold, 1, "ABILITY EFFECTS", NULL); shown = 1; }
        dxAct = 2; dxActId = id;
        dxAdd(cText, 0, abilityNames[id], NULL);
        dxWrap(cDim, tx, 50);
    }
}
static void dxBuildBreed(const u8 *r) {
    int g1 = r[18] & 15, g2 = r[19] & 15, root = dxSel;
    for (int g = 0; g != 8 && dxPre[root]; g++) root = dxPre[root];
    dxAdd(cGold, 1, "BREEDING", NULL);
    if (r[14] == 255) dxAdd(cText, 0, "Gender", "none"); else dxAdd(cText, 0, "Gender", "%d%% male  %d%% female", (254 - r[14]) * 1000 / 2540, r[14] * 1000 / 2540);
    dxAdd(cText, 0, "Egg groups", "%s%s%s", dxEggName[g1], g2 != g1 ? " / " : "", g2 != g1 ? dxEggName[g2] : "");
    dxAdd(cText, 0, "Egg steps to hatch", "%d", (r[15] + 1) * 255);
    if (g1 != 15) {
        dxAct = 3; dxActId = root;
        dxAdd(cText, 0, "Egg hatches as", "%s", dexNameOf(root));
    }
    { int n; dxEggMoves(r, &n); dxAdd(cText, 0, "Egg moves", "%d (see EGG, TM, HM)", n); }
    if (g1 == 15) { dxAdd(cRed, 0, "Cannot breed.", NULL); return; }
    if (g1 == 13) { dxWrap(cDim, "Ditto breeds with any Pokemon that can have eggs (except another Ditto). The baby is the other parent's species.", 50); return; }
    if (r[14] == 255) { dxAdd(cDim, 0, "Genderless: can only breed with a Ditto.", NULL); return; }
    if (r[14] == 0) dxAdd(cDim, 0, "Male only: needs a female partner or a Ditto.", NULL);
    if (r[14] == 254) dxAdd(cDim, 0, "Female only: needs a male partner or a Ditto.", NULL);
    for (int gi = 0; gi != 2; gi++) {
        int grp = gi ? g2 : g1;
        if (gi && g2 == g1) break;
        int n = 0, hdr = dxN;
        dxAdd(cCyan, 1, dxEggName[grp], NULL);
        for (int sp = 1; sp <= 493; sp++) {
            const u8 *o = dxRec(sp);
            if (sp == dxSel || o[14] == 255) continue;
            if ((o[18] & 15) != grp && (o[19] & 15) != grp) continue;
            if ((o[18] & 15) == 15 || (o[18] & 15) == 13) continue;
            if (r[14] == 0 && o[14] == 0) continue;
            if (r[14] == 254 && o[14] == 254) continue;
            dxAct = 3; dxActId = sp;
            dxAdd(cText, 0, dexNameOf(sp), "#%03d", sp);
            n++;
        }
        if (hdr < dxN) snprintf(dxr[hdr].r, sizeof dxr[hdr].r, "%d Pokemon", n);
    }
}
static unsigned char dxEff[495];
/* how a Pokemon is obtained in HGSS: 1 wild, 2 static encounter, 4 gift, 8 in-game trade, 16 roaming, 32 event (Ranger) */
static int dxWalkerHas(int sp) {
    const char *nm = dexNameOf(sp);
    if (!nm) return 0;
    for (int c = 0; c != NUM_COURSES; c++)
        for (int i = 0; i != courses[c].nPokemon; i++) if (!strcasecmp(courses[c].pokemon[i].name, nm)) return 1;
    return 0;
}
static unsigned char dxHowC[495], dxHowOk;
static int dxHowBits(int sp) {
    if (sp < 0 || sp > 493) return 0;
    if (!dxHowOk) {                                   /* one pass over mapEnc and the courses, then a table lookup */
        for (int i = 0; i != NUM_MAPENC; i++) {
            int q = mapEnc[i].sp, m = mapEnc[i].method;
            if (q > 493) continue;
            dxHowC[q] |= m <= 8 ? 1 : m == 9 ? 16 : (m == 10 || m == 11 || m == 12) ? 2 : (m == 13 || m == 14) ? 4 : m == 15 ? 8 : 32;
        }
        for (int q = 1; q <= 493; q++) if (dxWalkerHas(q)) dxHowC[q] |= 64;
        dxHowOk = 1;
    }
    return dxHowC[sp];
}
static int dxOneTime(int sp) { return sp == 144 || sp == 145 || sp == 146 || sp == 150 || sp == 249 || sp == 250 || (sp >= 377 && sp <= 384); }
static void dxBuildOther(void);
static void dxBuildPg(void) {
    const u8 *r = dxRec(dxSel);
    if (!r) return;
    if (dxPage == 0) {
        dxAdd(cGold, 1, "POKEDEX ENTRY", NULL);
        { const char *hg = dxFlvTxt(0, dxSel), *ss = dxFlvTxt(1, dxSel);
          if (!hg[0]) dxAdd(cDim, 0, "(dexflv.bin is missing from the app)", NULL);
          else if (!strcmp(hg, ss)) dxWrap(cText, hg, 52);
          else { dxAdd(cRed, 0, "HeartGold", NULL); dxWrap(cText, hg, 52); dxAdd(cGC, 0, "SoulSilver", NULL); dxWrap(cText, ss, 52); } }
        dxAdd(cGold, 1, "ABILITIES", NULL);
        for (int a = 0; a != 2; a++) {
            if (a && r[8 + a] == r[8]) continue;
            if (r[8 + a]) { dxAct = 2; dxActId = r[8 + a]; dxAdd(cText, 0, abilityNames[r[8 + a]], a ? "ability 2" : "ability 1"); }
        }
        if (!r[8] && !r[9]) dxAdd(cDim, 0, "None", NULL);
        dxAdd(cGold, 1, "BREEDING", NULL);
        if (r[14] == 255) dxAdd(cText, 0, "Gender", "none"); else dxAdd(cText, 0, "Gender", "%d%% male  %d%% female", (254 - r[14]) * 1000 / 2540, r[14] * 1000 / 2540);
        dxAdd(cText, 0, "Egg groups", "%s%s%s", dxEggName[r[18] & 15], r[19] != r[18] ? " / " : "", r[19] != r[18] ? dxEggName[r[19] & 15] : "");
        dxAdd(cText, 0, "Egg steps to hatch", "%d", (r[15] + 1) * 255);
        dxAdd(cGold, 1, "TRAINING", NULL);
        dxAdd(cText, 0, "Catch rate", "%d", r[10]);
        dxAdd(cText, 0, "Base friendship", "%d", r[16]);
        dxAdd(cText, 0, "Growth rate", "%s", dxGrowName[r[17] > 5 ? 0 : r[17]]);
        dxAdd(cText, 0, "Base experience", "%d", r[11]);
        { int ev = dxRd16(r + 12); char s[40] = ""; for (int i = 0; i != 6; i++) if ((ev >> (2 * i)) & 3) { size_t n = strlen(s); snprintf(s + n, sizeof s - n, "%s%d %s", n ? ", " : "", (ev >> (2 * i)) & 3, dxStatName[i]); }
          dxAdd(cText, 0, "EVs when beaten", "%s", s[0] ? s : "none"); }
    } else if (dxPage == 1) {
        dxBuildMatch(r);
    } else if (dxPage == 2) {
        int n; const u8 *p = dxLvlMoves(r, &n);
        dxAdd(cGold, 1, "LEVEL-UP MOVES", "%d", n);
        for (int i = 0; i != n; i++) { char pre[16]; snprintf(pre, sizeof pre, "Lv %2d  ", p[3 * i + 2]); dxMoveRow(cText, pre, dxRd16(p + 3 * i)); }
    } else if (dxPage == 3) {
        int n; const u8 *p = dxEggMoves(r, &n);
        dxAdd(cGold, 1, "EGG MOVES", "%d", n);
        for (int i = 0; i != n; i++) dxMoveRow(cText, "", dxRd16(p + 2 * i));
        if (!n) dxAdd(cDim, 0, "None", NULL);
        const u8 *tm = dxTmList();
        int c = 0;
        for (int i = 0; i != 100; i++) if ((r[24 + i / 8] >> (i % 8)) & 1) c++;
        dxAdd(cGold, 1, "TM / HM MOVES", "%d", c);
        for (int i = 0; i != 100; i++) if ((r[24 + i / 8] >> (i % 8)) & 1) {
            char pre[16];
            if (i < 92) snprintf(pre, sizeof pre, "TM%02d  ", i + 1); else snprintf(pre, sizeof pre, "HM%02d  ", i - 91);
            dxMoveRow(cText, pre, dxRd16(tm + 2 * i));
        }
        if (!c) dxAdd(cDim, 0, "None", NULL);
    } else if (dxPage == 4) {
        dxBuildBreed(r);
    } else if (dxPage == 5) {
        int root = dxSel;
        for (int g = 0; g != 8 && dxPre[root]; g++) root = dxPre[root];
        dxAdd(cGold, 1, "EVOLUTION FAMILY", NULL);
        dxFamily(root, 0, 0);
        int ne; dxEvos(r, &ne);
        if (!ne && !dxPre[dxSel]) dxAdd(cDim, 0, "Does not evolve.", NULL);
    } else if (dxPage == 7) {
        dxBuildOther();
    } else {
        int v = dxVersion(dxSel), hb = dxHowBits(dxSel), pre = dxPre[dxSel];
        dxAdd(cGold, 1, "HOW TO GET IT IN HGSS", v == 0 ? "" : v == 3 ? "both versions" : v == 1 ? "HeartGold only" : "SoulSilver only");
        if (hb & 1) dxAdd(cGC, 0, "Wild: it can be caught again and again.", NULL);
        if (hb & 2) {
            dxAdd(cGold, 0, "Static encounter: one set Pokemon, not random.", NULL);
            dxAdd(cDim, 0, dxOneTime(dxSel) ? "  Usually a one-time catch: save before the battle." : "  Save first; a faint or a run may cost you the chance.", NULL);
        }
        if (hb & 4) dxAdd(cGold, 0, "Gift: handed to you, usually only once.", NULL);
        if (hb & 8) dxAdd(cGold, 0, "In-game trade: you hand over a specific Pokemon.", NULL);
        if (hb & 16) dxAdd(cGold, 0, "Roaming: it moves between routes (a chase).", NULL);
        if (hb & 32) dxAdd(cGold, 0, "Event: Pokemon Ranger or a special distribution.", NULL);
        if (hb & 64) dxAdd(cGold, 0, "Pokewalker: walk a course with it (see below).", NULL);
        if (pre) {
            int ne; const u8 *ev = dxEvos(dxRec(pre), &ne);
            char tx[48] = "";
            for (int i = 0; i != ne; i++) { if (dxRd16(ev) == dxSel) { int n = ev[2]; memcpy(tx, ev + 3, n < 47 ? (size_t)n : 47); tx[n < 47 ? n : 47] = 0; break; } ev += 3 + ev[2]; }
            char l[56]; snprintf(l, sizeof l, "%s %s", hb ? "Also evolves from" : "Must evolve from", dexNameOf(pre));
            dxAct = 3; dxActId = pre;
            dxAdd(cCyan, 0, l, "%s", tx);
        } else if (!hb) {
            int ne; const u8 *ev = dxEvos(r, &ne);
            if (ne && dxEff[dxSel] >= 12 && dxEff[dxSel] <= 19) { char l[56]; snprintf(l, sizeof l, "Breed: hatch from an Egg of %s", dexNameOf(dxRd16(ev))); dxAct = 3; dxActId = dxRd16(ev); dxAdd(cCyan, 0, l, NULL); }
        }
        int found = 0;
        for (int li = 0; li != NUM_MAPLOC; li++) {
            const MapLoc *L = &mapLoc[li];
            int any = 0;
            const char *lastGn = NULL;
            for (int i = L->first; i != L->first + L->n; i++) {
                const MapEnc *e = &mapEnc[i];
                if (e->sp != dxSel) continue;
                if (!any) { dxAdd(cCyan, 1, L->name, NULL); any = 1; }
                int ver = e->vt & 3, tm = e->vt >> 2;
                char x[80] = "";
                if (tm != 7 && tm) snprintf(x, sizeof x, "%s%s%s", (tm & 1) ? "Morn " : "", (tm & 2) ? "Day " : "", (tm & 4) ? "Night " : "");
                if (e->cond) { size_t n = strlen(x); snprintf(x + n, sizeof x - n, "%s", mapCondName[e->cond]); }
                if (ver && ver != 3) { size_t n = strlen(x); snprintf(x + n, sizeof x - n, "%s%s only", n ? " " : "", ver == 1 ? "HG" : "SS"); }
                char l[56], rt[40];
                snprintf(l, sizeof l, "%s%s%s", e->area ? mapAreaName[e->area] : "", e->area ? ": " : "", mapMethodName[e->method]);
                if (e->method >= 10) snprintf(rt, sizeof rt, e->lo == e->hi ? "Lv %d" : "Lv %d-%d", e->lo, e->hi);
                else if (e->lo == e->hi) snprintf(rt, sizeof rt, "Lv %d %d%%", e->lo, e->rate);
                else snprintf(rt, sizeof rt, "Lv %d-%d %d%%", e->lo, e->hi, e->rate);
                dxAdd(cText, 0, l, "%s", rt);
                if (x[0]) { char y[60]; snprintf(y, sizeof y, "    %s", x); dxAdd(cDim, 0, y, NULL); }
                if (e->method == 13 || e->method == 14) {
                    const char *gn = dxGiftNote(dxSel, L->name, e->area);
                    if (gn && gn != lastGn) dxWrap(cGC, gn, 50);
                    lastGn = gn;
                }
                found++;
            }
        }
        {
            const char *nm = dexNameOf(dxSel);
            for (int c = 0; nm && c != NUM_COURSES; c++) for (int i = 0; i != courses[c].nPokemon; i++) {
                const Entry *en = &courses[c].pokemon[i];
                if (strcasecmp(en->name, nm)) continue;
                dxAdd(cCyan, 1, courses[c].name, "Pokewalker");
                char l[56], rt[40];
                if (en->steps) snprintf(l, sizeof l, "Lv %d, needs %d steps", en->level, en->steps); else snprintf(l, sizeof l, "Lv %d, no step minimum", en->level);
                snprintf(rt, sizeof rt, "%d%%", en->weight);
                dxAdd(cText, 0, l, "%s", rt);
                found++;
            }
        }
        if (!found && !pre && !(dxEff[dxSel] >= 12 && dxEff[dxSel] <= 19)) {
            dxAdd(cRed, 0, "Not available in HGSS by itself.", NULL);
            dxAdd(cDim, 0, "See OTHER GAMES for where else to get it.", NULL);
        }
    }
}
/* where else a Pokemon can be had: Platinum, Emerald, FireRed / LeafGreen, one-off gifts and events (romfs/dexobt.bin) */
#ifndef DEXOBT_FILE
#define DEXOBT_FILE "romfs:/dexobt.bin"
#endif
static u8 *dxObt = NULL;
static const u8 *dxLocStr[600];
static const u8 *dxObtBody = NULL, *dxObtOff = NULL;
static int dxObtN = 0, dxSortMode = 0;
static const char *const dxGameName[5] = { "Platinum", "Emerald", "FireRed", "LeafGreen", "Event" };
static const char *const dxGameShort[5] = { "Pt", "E", "FR", "LG", "Ev" };
static const char *const dxObtMeth[14] = { "Grass", "Grass (day)", "Grass (night)", "Swarm", "PokeRadar", "Surf", "Old Rod", "Good Rod", "Super Rod", "Rock Smash", "Honey Tree", "Trophy Garden", "Great Marsh", "" };
static int dxEntryEffort(int g, int m) {
    static const unsigned char mc[14] = { 0, 1, 1, 3, 3, 1, 2, 2, 2, 2, 3, 3, 2, 2 };
    int base = g == 0 ? 20 : g == 4 ? 70 : 30;
    return base + mc[m > 13 ? 13 : m];
}
static const u8 *dxObtList(int sp, int *n) {
    const u8 *o = dxObtOff + 4 * (sp - 1);
    const u8 *p = dxObtBody + (o[0] | (o[1] << 8) | (o[2] << 16) | ((size_t)o[3] << 24));
    *n = p[0] | (p[1] << 8);
    return p + 2;
}
static void dxObtLoad(void) {
    FILE *f = fopen(DEXOBT_FILE, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    u8 *b = (u8 *)malloc((size_t)n);
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n || memcmp(b, "DOB1", 4) != 0) { fclose(f); free(b); return; }
    fclose(f);
    int nl = b[4] | (b[5] << 8);
    u32 sl = (u32)(b[6] | (b[7] << 8) | (b[8] << 16) | ((u32)b[9] << 24));
    if (nl > 600) { free(b); return; }
    const u8 *p = b + 10;
    for (int i = 0; i != nl; i++) { dxLocStr[i] = p; p += 1 + p[0]; }
    dxObtOff = b + 10 + sl; dxObtBody = dxObtOff + 4 * 493; dxObt = b; dxObtN = nl;
}
static void dxEffort(void) {
    for (int i = 0; i != 495; i++) dxEff[i] = 255;
    for (int i = 0; i != NUM_MAPENC; i++) if (mapEnc[i].sp >= 1 && mapEnc[i].sp <= 493) dxEff[mapEnc[i].sp] = 10;
    for (int sp = 1; sp <= 493; sp++) if (dxEff[sp] > 11 && dxWalkerHas(sp)) dxEff[sp] = 11;
    if (dxObt) for (int sp = 1; sp <= 493; sp++) {
        int n; const u8 *e = dxObtList(sp, &n);
        for (int i = 0; i != n; i++) { int ef = dxEntryEffort(e[6 * i], e[6 * i + 1]); if (ef < dxEff[sp]) dxEff[sp] = (unsigned char)ef; }
    }
    for (int pass = 0; pass != 8; pass++) {
        for (int sp = 1; sp <= 493; sp++) {
            if (dxEff[sp] == 255) continue;
            int ne; const u8 *e = dxEvos(dxRec(sp), &ne);
            for (int i = 0; i != ne; i++) {
                int t = dxRd16(e);
                if (t >= 1 && t <= 493) { int c = dxEff[sp] + 2 + (!strncmp((const char *)e + 3, "Trade", 5) ? 3 : 0); if (c < dxEff[t]) dxEff[t] = (unsigned char)(c > 254 ? 254 : c); }
                e += 3 + e[2];
            }
        }
        for (int sp = 1; sp <= 493; sp++) {          /* a baby is bred from its evolved form */
            if (dxPre[sp]) continue;
            int ne; const u8 *e = dxEvos(dxRec(sp), &ne);
            for (int i = 0; i != ne; i++) { int t = dxRd16(e); if (t >= 1 && t <= 493 && dxEff[t] != 255 && dxEff[t] + 3 < dxEff[sp] && dxEff[sp] > 10) dxEff[sp] = (unsigned char)(dxEff[t] + 3); e += 3 + e[2]; }
        }
    }
}
static const char *dxEffortLabel(int e) {
    return e <= 12 ? "this game" : e <= 19 ? "this game (evolve or breed)" : e <= 29 ? "Platinum, then trade" : e <= 39 ? "GBA game, Pal Park, then trade" : e <= 69 ? "other game" : e < 255 ? "event only" : "unknown";
}
static const char *dxHowLabel(int sp) {
    int b = dxHowBits(sp), e = dxEff[sp];
    if (b & 1) return "Wild in HGSS";
    if (b & 2) return dxOneTime(sp) ? "Static encounter (one chance)" : "Static encounter";
    if (b & 4) return "Gift";
    if (b & 8) return "In-game trade";
    if (b & 16) return "Roaming";
    if (b & 32) return "Event (Ranger)";
    if (b & 64) return "Pokewalker course";
    if (dxPre[sp] && e <= 19) return "Must evolve";
    if (e >= 12 && e <= 19) return "Breed from an Egg";
    return dxEffortLabel(e);
}
typedef struct { int ef, g, m, lo, hi, loc; } DxSrc;
static int dxCmp0(const void *a, const void *b) { const DxSrc *x = a, *y = b; return x->g != y->g ? x->g - y->g : x->m != y->m ? x->m - y->m : x->loc - y->loc; }
static int dxCmp1(const void *a, const void *b) { const DxSrc *x = a, *y = b; return x->ef != y->ef ? x->ef - y->ef : x->g != y->g ? x->g - y->g : x->loc - y->loc; }
static void dxBuildOther(void) {
    char l[128];
    int e = dxEff[dxSel];
    dxAdd(cGold, 1, "EASIEST WAY TO GET IT", NULL);
    dxAdd(e <= 19 ? cGC : e >= 70 ? cRed : cText, 0, dxHowLabel(dxSel), NULL);
    if (dxEff[dxSel] <= 10) dxAdd(cDim, 0, "See WHERE (HGSS) for the places and how.", NULL);
    int pre = dxPre[dxSel];
    if (pre) {
        int ne; const u8 *ev = dxEvos(dxRec(pre), &ne);
        for (int i = 0; i != ne; i++) {
            if (dxRd16(ev) == dxSel) { char tx[48]; int n = ev[2]; memcpy(tx, ev + 3, n < 47 ? n : 47); tx[n < 47 ? n : 47] = 0; snprintf(l, sizeof l, "Evolve %s: %s", dexNameOf(pre), tx); dxAdd(cText, 0, l, NULL); }
            ev += 3 + ev[2];
        }
    } else {
        int ne; const u8 *ev = dxEvos(dxRec(dxSel), &ne);
        if (ne && dxEff[dxSel] > 10 && dxEff[dxSel] < 255) { int t = dxRd16(ev); snprintf(l, sizeof l, "Hatch from an Egg of %s", dexNameOf(t)); dxAdd(cText, 0, l, NULL); }
    }
    DxSrc src[200]; int ns = 0, n = 0;
    if (dxObt) {
        const u8 *p = dxObtList(dxSel, &n);
        for (int i = 0; i != n && ns < 200; i++) { src[ns].g = p[6 * i]; src[ns].m = p[6 * i + 1]; src[ns].lo = p[6 * i + 2]; src[ns].hi = p[6 * i + 3]; src[ns].loc = dxRd16(p + 6 * i + 4); src[ns].ef = dxEntryEffort(src[ns].g, src[ns].m); ns++; }
    }
    qsort(src, (size_t)ns, sizeof src[0], dxSortMode ? dxCmp1 : dxCmp0);
    dxAdd(cGold, 1, dxSortMode ? "OTHER GAMES: least effort first (X: by game)" : "OTHER GAMES: by game (X: least effort)", NULL);
    if (!ns) dxAdd(cDim, 0, "Not found in the games checked.", NULL);
    int lastg = -1;
    for (int i = 0; i != ns; i++) {
        const DxSrc *s = &src[i];
        if (!dxSortMode && s->g != lastg) { dxAdd(cCyan, 1, dxGameName[s->g], s->g == 0 ? "trade to HGSS" : s->g == 4 ? "" : "Pal Park, then trade"); lastg = s->g; }
        const u8 *loc = dxLocStr[s->loc];
        char nm[80]; memcpy(nm, loc + 1, loc[0] < 79 ? loc[0] : 79); nm[loc[0] < 79 ? loc[0] : 79] = 0;
        char rt[40];
        if (s->m == 13) rt[0] = 0;
        else if (s->lo && s->lo != s->hi) snprintf(rt, sizeof rt, "%s Lv %d-%d", dxObtMeth[s->m], s->lo, s->hi);
        else if (s->lo) snprintf(rt, sizeof rt, "%s Lv %d", dxObtMeth[s->m], s->lo);
        else snprintf(rt, sizeof rt, "%s", dxObtMeth[s->m]);
        if (dxSortMode) snprintf(l, sizeof l, "[%s] %s", dxGameShort[s->g], nm); else snprintf(l, sizeof l, "%s", nm);
        dxAdd(s->g == 4 ? cRed : cText, 0, l, "%s", rt);
    }
}
/* ================= Pokedex engine: list, filters, marks, Move Dex, Ability Dex and the save-data features ================= */
static const char *const dxPageName[8] = { "INFO", "MATCHUPS", "LEVEL UP", "EGG, TM, HM", "BREEDING", "EVOLUTION", "WHERE (HGSS)", "OTHER GAMES" };
#define DX_NP 8
/* The detail view is one list: every page is a section that A folds or unfolds. Only INFO starts open. */
static int dxFlat = 1, dxSecInit = 0;
static unsigned char dxSecOpen[DX_NP];
static void dxBuild(void) {
    dxN = 0;
    if (!dxFlat) { dxBuildPg(); dxCurFix(); return; }
    int save = dxPage;
    for (int sc = 0; sc != DX_NP; sc++) {
        int h = dxN;
        dxAct = 9; dxActId = sc;
        dxAdd(cCyan, 2, "", NULL);
        dxPage = sc; dxBuildPg();
        int cnt = dxN - h - 1;
        if (!dxSecInit) dxSecOpen[sc] = (unsigned char)(sc == 0);
        if (h < DX_MAXROWS && dxr[h].act == 9) {
            snprintf(dxr[h].l, sizeof dxr[h].l, "%s %s  (%d)", dxSecOpen[sc] ? "-" : "+", dxPageName[sc], cnt);
            snprintf(dxr[h].r, sizeof dxr[h].r, "%s", dxSecOpen[sc] ? "A: collapse" : "A: expand");
        }
        if (!dxSecOpen[sc]) dxN = h + 1;
    }
    dxSecInit = 1; dxPage = save;
    dxCurFix();
}
/* the section the cursor row belongs to */
static int dxCurSec(void) {
    for (int k = dxCur < dxN ? dxCur : dxN - 1; k >= 0; k--) if (dxr[k].act == 9 && dxr[k].hdr == 2) return dxr[k].id;
    return 0;
}
static const unsigned short dxJoSp[256] = {152,153,154,155,156,157,158,159,160,16,17,18,21,22,163,164,19,20,161,162,172,25,26,10,11,12,13,14,15,165,166,167,168,74,75,76,41,42,169,173,35,36,174,39,40,175,176,27,28,23,24,206,179,180,181,194,195,92,93,94,201,95,208,69,70,71,187,188,189,46,47,60,61,62,186,129,130,118,119,79,80,199,43,44,45,182,96,97,63,64,65,132,204,205,29,30,31,32,33,34,193,469,191,192,102,103,185,202,48,49,123,212,127,214,109,110,88,89,81,82,100,101,190,424,209,210,37,38,58,59,234,183,184,50,51,56,57,52,53,54,55,66,67,68,236,106,107,237,203,128,241,240,126,238,124,239,125,122,235,83,177,178,211,72,73,98,99,213,120,121,90,91,222,223,224,170,171,86,87,108,463,114,465,133,134,135,136,196,197,116,117,230,207,225,220,221,473,216,217,231,232,226,227,84,85,77,78,104,105,115,111,112,198,228,229,218,219,215,200,137,233,113,242,131,138,139,140,141,142,143,1,2,3,4,5,6,7,8,9,144,145,146,243,244,245,147,148,149,246,247,248,249,250,150,151,251};
static int dxRegion = 0;   /* 0 National dex, 1 HGSS (Johto) dex */
static short dxJoNo[494];
static int dxCount(void) { return dxRegion ? 256 : 493; }
static int dxSpAt(int pos) { return dxRegion ? dxJoSp[pos - 1] : pos; }
static int dxPosOf(int sp) {
    if (!dxRegion) return sp;
    if (!dxJoNo[151] && !dxJoNo[1]) for (int i = 0; i != 256; i++) dxJoNo[dxJoSp[i]] = (short)(i + 1);
    return dxJoNo[sp];
}
static int dxNo(int sp) { return dxRegion ? dxPosOf(sp) : sp; }
static short dxList[500];
static int dxLN = 0;
static char dxTopL[8][90];
static int dxTopN = 0;
static void dxTop(const char *fmt, ...) {
    if (dxTopN >= 8) return;
    va_list ap; va_start(ap, fmt); vsnprintf(dxTopL[dxTopN++], sizeof dxTopL[0], fmt, ap); va_end(ap);
}
/* ---- marks (checklist) and settings ---- */
#define DX_MARKS SAVE_DIR "/dexmarks.cfg"
static u8 dxMark[494];            /* bit 0 want to catch, bit 1 on my team */
static int dxMyVer = 0;           /* 0 either, 1 HeartGold, 2 SoulSilver */
static int themeEff(void) {
    if (theme >= 1 && theme <= 3) return theme - 1;
    if (dxMyVer >= 1 && dxMyVer <= 2) return dxMyVer - 1;
    return 2;
}
static const char *themeLabel(void) {
    static char b[32];
    static const char *const nm[3] = { "HeartGold", "SoulSilver", "Classic" };
    if (theme) snprintf(b, sizeof b, "%s", nm[theme - 1]); else snprintf(b, sizeof b, "Auto: %s", nm[themeEff()]);
    return b;
}
static void themeApply(void) {
    switch (themeEff()) {
    case 0: cRed = RGB(0xc9, 0x96, 0x2a); cRed2 = RGB(0x8c, 0x65, 0x16); cCursor = RGB(0x8a, 0x6a, 0x2a); break;
    case 1: cRed = RGB(0x8d, 0x9b, 0xb5); cRed2 = RGB(0x5a, 0x67, 0x85); cCursor = RGB(0x56, 0x65, 0x8a); break;
    default: break;
    }
}
static int dxMarksLoaded = 0;
static void dxMarksLoad(void) {
    if (dxMarksLoaded) return;
    dxMarksLoaded = 1;
    FILE *f = fopen(DX_MARKS, "rb");
    if (!f) return;
    int v = fgetc(f);
    if (v >= 0 && v <= 2) dxMyVer = v;
    if (fread(dxMark + 1, 1, 493, f) != 493) memset(dxMark, 0, sizeof dxMark);
    for (int i = 0; i != 494; i++) dxMark[i] &= 3;
    fclose(f);
}
static void phStampMarks(void);
static void dxMarksSave(void) {
    phStampMarks();
    FILE *f = fopen(DX_MARKS, "wb");
    if (!f) return;
    fputc(dxMyVer, f); fwrite(dxMark + 1, 1, 493, f); fclose(f);
}
static int dxCaught(int sp) { if (!svGen || sp < 1 || sp > 493) return 0; int i = sp - 1; return (svGen[HG_DEX + 4 + (i >> 3)] >> (i & 7)) & 1; }
static int dxSeen(int sp) { if (!svGen || sp < 1 || sp > 493) return 0; int i = sp - 1; return (svGen[HG_DEX + 4 + 0x40 + (i >> 3)] >> (i & 7)) & 1; }
static const char *const dxFiltName[29] = { "All", "Normal", "Fighting", "Flying", "Poison", "Ground", "Rock", "Bug", "Ghost", "Steel", "Fire", "Water", "Grass", "Electric", "Psychic", "Ice", "Dragon", "Dark",
    "HeartGold exclusives", "SoulSilver exclusives", "Wild in HGSS", "Not found in HGSS", "Want to catch", "On my team",
    "Not caught", "Caught", "Seen, not caught", "Catchable now", "Needs evolve or trade" };
static int dxFiltCount(void) { return dxSave ? 29 : 24; }
/* is this Pokemon found in the wild of my version (any time, any place)? */
static int dxWildMine(int sp) {
    for (int i = 0; i != NUM_MAPENC; i++) {
        if (mapEnc[i].sp != sp) continue;
        int v = mapEnc[i].vt & 3;
        if (!dxMyVer || !v || v == dxMyVer) return 1;
    }
    return 0;
}
/* can it be caught right now: version, time of day, badges (Kanto after 8 badges, Surf after the Fog Badge) */
static int dxCatchNow(int sp) {
    if (!svGen) return 0;
    int jb = svGen[0x7E], nb = 0;
    for (int i = 0; i != 8; i++) nb += (jb >> i) & 1;
    int band = todNow(), bit = band == 1 ? 1 : band == 4 ? 4 : 2;
    for (int li = 0; li != NUM_MAPLOC; li++) {
        const MapLoc *L = &mapLoc[li];
        if (L->region && nb < 8) continue;
        for (int i = L->first; i != L->first + L->n; i++) {
            const MapEnc *e = &mapEnc[i];
            if (e->sp != sp || e->cond) continue;
            int v = e->vt & 3, tm = e->vt >> 2;
            if (dxMyVer && v && v != dxMyVer) continue;
            if (tm && tm != 7 && !(tm & bit)) continue;
            if (e->method == 1 && !((jb >> 3) & 1)) continue;
            return 1;
        }
    }
    return 0;
}
/* what a Pokemon the save has not caught needs: 0 nothing special (catch it), 1 evolve now, 2 trade-evolve now, 3 get the earlier stage first, 4 trade from the other version, 5 breed, 6 other game or event */
static int dxNeedCat(int sp) {
    if (dxCaught(sp) || dxWildMine(sp)) return 0;
    int pre = dxPre[sp];
    if (pre) {
        if (!dxCaught(pre)) return 3;
        int ne; const u8 *e = dxEvos(dxRec(pre), &ne);
        for (int i = 0; i != ne; i++) { if (dxRd16(e) == sp) return !strncmp((const char *)e + 3, "Trade", 5) ? 2 : 1; e += 3 + e[2]; }
        return 1;
    }
    if (dxVersion(sp) != 0) return 4;
    return dxEff[sp] >= 12 && dxEff[sp] <= 19 ? 5 : 6;
}
static int dxPass(int sp) {
    int f = dxFilt;
    if (f == 0) return 1;
    const u8 *r = dxRec(sp);
    if (f <= 17) { int t = dxAtkTypes[f - 1]; return r[6] == t || r[7] == t; }
    switch (f) {
        case 18: return dxVersion(sp) == 1;
        case 19: return dxVersion(sp) == 2;
        case 20: return dxVersion(sp) != 0;
        case 21: return dxVersion(sp) == 0;
        case 22: return dxMark[sp] & 1;
        case 23: return dxMark[sp] & 2;
        case 24: return !dxCaught(sp);
        case 25: return dxCaught(sp);
        case 26: return dxSeen(sp) && !dxCaught(sp);
        case 27: return !dxCaught(sp) && dxCatchNow(sp);
        case 28: { int c = dxNeedCat(sp); return c >= 1 && c <= 4; }
        default: return 1;
    }
}
static void dxRebuildList(void) {
    dxLN = 0;
    for (int pos = 1; pos <= dxCount(); pos++) { int sp = dxSpAt(pos); if (dxPass(sp)) dxList[dxLN++] = (short)sp; }
}
static int dxIdx(int sp) { for (int i = 0; i != dxLN; i++) if (dxList[i] == sp) return i + 1; return 0; }
static void dxListFix(void) {
    int pos = dxIdx(dxSel);
    if (!pos) { if (dxLN) { dxSel = dxList[0]; pos = 1; } else pos = 1; }
    if (pos < dxScr) dxScr = pos;
    if (pos >= dxScr + DX_LIST_ROWS) dxScr = pos - DX_LIST_ROWS + 1;
    if (dxScr < 1) dxScr = 1;
}
/* ---- navigation stack ---- */
typedef struct { short aux, id, cur, scr, sel, detail, page, pgscr, lscr, sec; } DxNav;
static DxNav dxStk[8];
static int dxSP = 0;
static void dxBuildAux(void);
static void dxPush(void) {
    if (dxSP == 8) { memmove(dxStk, dxStk + 1, 7 * sizeof dxStk[0]); dxSP = 7; }
    DxNav *n = &dxStk[dxSP++];
    n->aux = (short)dxAux; n->id = (short)dxAuxId; n->cur = (short)dxCur; n->scr = (short)dxPgScr; n->sel = (short)dxSel;
    n->detail = (short)dxDetail; n->page = (short)dxPage; n->pgscr = (short)dxPgScr; n->lscr = (short)dxScr;
    n->sec = 0; for (int i = 0; i != DX_NP; i++) n->sec = (short)(n->sec | (dxSecOpen[i] << i));
}
static void dxPop(void) {
    if (!dxSP) return;
    DxNav *n = &dxStk[--dxSP];
    dxAux = n->aux; dxAuxId = n->id; dxSel = n->sel; dxDetail = n->detail; dxPage = n->page; dxScr = n->lscr;
    dxCur = n->cur; dxPgScr = n->scr;
    for (int i = 0; i != DX_NP; i++) dxSecOpen[i] = (unsigned char)((n->sec >> i) & 1);
    dxSecInit = 1;
    if (dxAux) dxBuildAux(); else if (dxDetail) dxBuild();
}
static void dxGo(int aux, int id) { dxPush(); dxAux = aux; dxAuxId = id; dxCur = 0; dxPgScr = 0; dxBuildAux(); }
static void dxGoSp(int sp) { dxPush(); dxAux = 0; dxSel = sp; dxSlot = 0; dxDetail = 1; dxPage = 0; dxCur = 0; dxPgScr = 0; dxSecInit = 0; dxBuild(); }
static void dxApplyFilter(int f) {
    dxSP = 0; dxAux = 0; dxDetail = 0; dxFilt = f;
    dxRebuildList();
    dxScr = 1;
    if (dxLN) dxSel = dxList[0];
    dxListFix();
}
static void dxCurFix(void) {
    if (dxCur >= dxN) dxCur = dxN - 1;
    if (dxCur < 0) dxCur = 0;
    if (dxCur < dxPgScr) dxPgScr = dxCur;
    if (dxCur >= dxPgScr + (dxAux == 1 ? 7 : DX_ROWS)) dxPgScr = dxCur - (dxAux == 1 ? 6 : DX_ROWS - 1);   /* the move table shows 7 rows */
    int mx = dxN > (dxAux == 1 ? 7 : DX_ROWS) ? dxN - (dxAux == 1 ? 7 : DX_ROWS) : 0;
    if (dxPgScr > mx) dxPgScr = mx;
    if (dxPgScr < 0) dxPgScr = 0;
}
/* ---- party and boxes: what the save really holds ---- */
static void dxOwned(u8 *own) {
    memset(own, 0, 494);
    if (!svGen) return;
    int n = svGen[0x94]; if (n > 6) n = 6;
    for (int i = 0; i != n; i++) { Mon m; if (pk4Decode(svGen + 0x98 + 236 * i, 1, &m) && !m.egg && m.species >= 1 && m.species <= 493) own[m.species] = (u8)(own[m.species] < 250 ? own[m.species] + 1 : 250); }
    if (svBoxOk && svSto) for (int b = 0; b != 18; b++) for (int s = 0; s != 30; s++) { Mon m; if (pk4Decode(svSto + b * 0x1000 + s * 136, 0, &m) && !m.egg && m.species >= 1 && m.species <= 493) own[m.species] = (u8)(own[m.species] < 250 ? own[m.species] + 1 : 250); }
}
/* ---- search by typing ---- */
static int dxAskText(const char *hint, char *buf, size_t n) {
    SwkbdState kb;
    swkbdInit(&kb, SWKBD_TYPE_WESTERN, 2, (int)n - 1);
    swkbdSetHintText(&kb, hint);
    swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
    buf[0] = 0;
    return swkbdInputText(&kb, buf, n) == SWKBD_BUTTON_CONFIRM && buf[0];
}
static int dxNameMatch(const char *nm, const char *q) {   /* 2 starts with, 1 contains, 0 no */
    size_t n = strlen(q);
    if (!strncasecmp(nm, q, n)) return 2;
    for (const char *p = nm; *p; p++) if (!strncasecmp(p, q, n)) return 1;
    return 0;
}
static int dxFindSpecies(const char *q) {
    int best = 0, bs = 0;
    for (int sp = 1; sp <= 493; sp++) { int m = dxNameMatch(dexNameOf(sp), q); if (m > bs) { bs = m; best = sp; if (m == 2) break; } }
    return best;
}
static void dxSearchSpecies(const char *q) {
    int sp = dxFindSpecies(q);
    if (!sp) return;
    if (!dxIdx(sp)) { dxFilt = 0; dxRebuildList(); }
    dxSel = sp; dxSlot = 0; dxScr = 1; dxListFix();
}
/* ---- move and ability ordering ---- */
static short dxMvOrd[467], dxAbOrd[123];
static int dxOrdDone = 0;
static int dxCmpMv(const void *a, const void *b) { return strcasecmp(moveNames[*(const short *)a], moveNames[*(const short *)b]); }
static int dxCmpAb(const void *a, const void *b) { return strcasecmp(abilityNames[*(const short *)a], abilityNames[*(const short *)b]); }
static void dxOrdInit(void) {
    if (dxOrdDone) return;
    dxOrdDone = 1;
    for (int i = 0; i != 467; i++) dxMvOrd[i] = (short)(i + 1);
    for (int i = 0; i != 123; i++) dxAbOrd[i] = (short)(i + 1);
    qsort(dxMvOrd, 467, sizeof dxMvOrd[0], dxCmpMv);
    qsort(dxAbOrd, 123, sizeof dxAbOrd[0], dxCmpAb);
}
static void dxMvStats(char *o, size_t n, int mv) {
    const u8 *m = dxMoveTab() + 5 * mv;
    char pw[8], ac[8];
    if (m[2]) snprintf(pw, sizeof pw, "%d", m[2]); else snprintf(pw, sizeof pw, "-");
    if (m[3]) snprintf(ac, sizeof ac, "%d", m[3]); else snprintf(ac, sizeof ac, "-");
    snprintf(o, n, "%s %s %s %s %dpp", dxTypeName[m[0] > 17 ? 9 : m[0]], dxCatName[m[1] > 2 ? 2 : m[1]], pw, ac, m[4]);
}
/* ---- aux pages ---- */
static char dxAuxTitle[48];
static void dxBuildMenu(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "POKEDEX MENU");
    int sp = dxSel;
    dxAct = 10; dxAdd(cText, 0, "Search by name", NULL);
    dxAct = 11; dxAdd(cText, 0, "Filter the list", "%s", dxFiltName[dxFilt]);
    dxAct = 12; dxAdd(cText, 0, (dxMark[sp] & 1) ? "Remove from the catch checklist" : "Add to the catch checklist", "%s", dexNameOf(sp));
    dxAct = 13; dxAdd(cText, 0, (dxMark[sp] & 2) ? "Take off my team" : "Put on my team", "%s", dexNameOf(sp));
    dxAct = 14; dxAdd(cText, 0, "Move Dex", NULL);
    dxAct = 15; dxAdd(cText, 0, "Ability Dex", NULL);
    dxAct = 16; dxAdd(cText, 0, "Catch checklist", NULL);
    dxAct = 17; dxAdd(cText, 0, "My game version", "%s", dxMyVer == 1 ? "HeartGold" : dxMyVer == 2 ? "SoulSilver" : "not set");
    if (dxSave) {
        dxAct = 18; dxAdd(cGC, 0, "Completion", NULL);
        dxAct = 19; dxAdd(cGC, 0, "What can I catch now", NULL);
        dxAct = 20; dxAdd(cGC, 0, "Needed from trade or evolution", NULL);
        dxAct = 21; dxAdd(cGC, 0, "Living Dex guide", NULL);
    }
}
static void dxBuildFilterMenu(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "FILTER");
    for (int f = 0; f != dxFiltCount(); f++) { dxAct = 40 + f; dxAdd(f == dxFilt ? cGold : cText, 0, dxFiltName[f], f == dxFilt ? "(on)" : NULL); }
}
static void dxBuildMoveList(void) {
    dxOrdInit();
    int n = 0;
    for (int i = 0; i != 467; i++) {
        int mv = dxMvOrd[i];
        const u8 *m = dxMoveTab() + 5 * mv;
        if (dxMvType >= 0 && m[0] != dxMvType) continue;
        char st[40]; dxMvStats(st, sizeof st, mv);
        dxAct = 1; dxActId = mv; dxAdd(cText, 0, moveNames[mv], "%s", st);
        n++;
    }
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "MOVE DEX: %s (%d)", dxMvType < 0 ? "all" : dxTypeName[dxMvType], n);
}
static void dxBuildAbilList(void) {
    dxOrdInit();
    for (int i = 0; i != 123; i++) { int a = dxAbOrd[i]; dxAct = 2; dxActId = a; { const char *fn = fieldNote(3, abilityNames[a]); dxAdd(fn ? cGold : cText, 0, abilityNames[a], fn ? "outside battle" : NULL); } }
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "ABILITY DEX (123)");
}
static void dxBuildMoveDet(int mv) {
    if (mv < 1 || mv > 467) return;
    const u8 *m = dxMoveTab() + 5 * mv;
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "%s", moveNames[mv]);
    dxTopN = 0;
    dxTop("%s", moveNames[mv]);
    dxTop("Type: %s     Category: %s", dxTypeName[m[0] > 17 ? 9 : m[0]], m[1] == 0 ? "Physical" : m[1] == 1 ? "Special" : "Status");
    { char pw[8], ac[8]; if (m[2]) snprintf(pw, sizeof pw, "%d", m[2]); else snprintf(pw, sizeof pw, "-"); if (m[3]) snprintf(ac, sizeof ac, "%d", m[3]); else snprintf(ac, sizeof ac, "-");
      dxTop("Power: %s     Accuracy: %s     PP: %d", pw, ac, m[4]); }
    dxAdd(cGold, 1, "DESCRIPTION", NULL);
    dxWrap(cText, dxFlvTxt(2, mv), 52);
    const u8 *tm = dxTmList();
    int tmi = -1;
    for (int i = 0; i != 100; i++) if (dxRd16(tm + 2 * i) == mv) tmi = i;
    if (tmi >= 0) { char t[24]; if (tmi < 92) snprintf(t, sizeof t, "TM%02d", tmi + 1); else snprintf(t, sizeof t, "HM%02d", tmi - 91); dxAdd(cText, 0, "Taught by", "%s", t); }
    for (int pass = 0; pass != 3; pass++) {
        int hdr = dxN, n = 0;
        dxAdd(cGold, 1, pass == 0 ? "LEARNED BY LEVEL UP" : pass == 1 ? "LEARNED BY TM / HM" : "LEARNED BY BREEDING (EGG MOVE)", NULL);
        for (int sp = 1; sp <= 493; sp++) {
            const u8 *r = dxRec(sp);
            char rt[40] = "";
            int has = 0;
            if (pass == 0) { int c; const u8 *p = dxLvlMoves(r, &c); for (int i = 0; i != c; i++) if (dxRd16(p + 3 * i) == mv) { size_t k = strlen(rt); snprintf(rt + k, sizeof rt - k, "%sLv %d", k ? ", " : "", p[3 * i + 2]); has = 1; } }
            else if (pass == 1) { if (tmi >= 0 && ((r[24 + tmi / 8] >> (tmi % 8)) & 1)) has = 1; }
            else { int c; const u8 *p = dxEggMoves(r, &c); for (int i = 0; i != c; i++) if (dxRd16(p + 2 * i) == mv) has = 1; }
            if (!has) continue;
            char l[56]; snprintf(l, sizeof l, "#%03d  %s", sp, dexNameOf(sp));
            dxAct = 3; dxActId = sp;
            dxAdd(dxSave && dxCaught(sp) ? cGC : cText, 0, l, "%s", rt);
            n++;
        }
        if (!n) { dxN = hdr; continue; }
        snprintf(dxr[hdr].r, sizeof dxr[hdr].r, "%d", n);
    }
}
static void dxBuildAbilDet(int ab) {
    if (ab < 1 || ab > 123) return;
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "%s", abilityNames[ab]);
    dxTopN = 0;
    dxTop("%s", abilityNames[ab]);
    dxAdd(cGold, 1, "DESCRIPTION", NULL);
    dxWrap(cText, dxFlvTxt(3, ab), 52);
    { const char *nt = abilityNote(ab); if (nt[0]) { dxAdd(cGold, 1, "IN DETAIL", NULL); dxWrap(cText, nt, 52); } }
    int hdr = dxN, n = 0;
    dxAdd(cGold, 1, "POKEMON WITH THIS ABILITY", NULL);
    for (int sp = 1; sp <= 493; sp++) {
        const u8 *r = dxRec(sp);
        if (r[8] != ab && r[9] != ab) continue;
        char l[56]; snprintf(l, sizeof l, "#%03d  %s", sp, dexNameOf(sp));
        dxAct = 3; dxActId = sp;
        dxAdd(dxSave && dxCaught(sp) ? cGC : cText, 0, l, "%s", r[8] == ab && r[9] == ab ? "both" : r[8] == ab ? "ability 1" : "ability 2");
        n++;
    }
    snprintf(dxr[hdr].r, sizeof dxr[hdr].r, "%d", n);
}
static void dxBuildChecklist(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "CATCH CHECKLIST");
    int want = 0, done = 0;
    for (int sp = 1; sp <= 493; sp++) if (dxMark[sp] & 1) { want++; if (dxCaught(sp)) done++; }
    dxTopN = 0;
    dxTop("Catch checklist");
    dxTop("%d on the list%s", want, dxSave ? "" : "");
    if (dxSave) dxTop("%d caught, %d still to find", done, want - done);
    dxTop("Add Pokemon with SELECT on the list or a page.");
    if (!want) { dxAdd(cDim, 0, "Nothing on the list yet.", NULL); dxAdd(cDim, 0, "Press SELECT on a Pokemon, then Add to the checklist.", NULL); return; }
    static u8 shown[494];
    memset(shown, 0, sizeof shown);
    for (int li = 0; li != NUM_MAPLOC; li++) {
        const MapLoc *L = &mapLoc[li];
        int hdr = -1;
        for (int sp = 1; sp <= 493; sp++) {
            if (!(dxMark[sp] & 1) || (dxSave && dxCaught(sp))) continue;
            for (int i = L->first; i != L->first + L->n; i++) {
                const MapEnc *e = &mapEnc[i];
                if (e->sp != sp) continue;
                if (hdr < 0) { hdr = dxN; dxAdd(cCyan, 1, L->name, NULL); }
                char l[56]; snprintf(l, sizeof l, "%s%s", dexNameOf(sp), (e->vt & 3) == 1 ? " (HG)" : (e->vt & 3) == 2 ? " (SS)" : "");
                dxAct = 3; dxActId = sp;
                dxAdd(cText, 0, l, "%s", mapMethodName[e->method]);
                shown[sp] = 1;
                break;
            }
        }
    }
    int hdr = -1;
    for (int sp = 1; sp <= 493; sp++) {
        if (!(dxMark[sp] & 1) || shown[sp] || (dxSave && dxCaught(sp))) continue;
        if (hdr < 0) { hdr = dxN; dxAdd(cCyan, 1, "Not found in the wild in HGSS", NULL); }
        dxAct = 3; dxActId = sp;
        dxAdd(cText, 0, dexNameOf(sp), "%s", dxHowLabel(sp));
    }
    if (dxSave && done) {
        dxAdd(cGold, 1, "ALREADY CAUGHT", "%d", done);
        for (int sp = 1; sp <= 493; sp++) if ((dxMark[sp] & 1) && dxCaught(sp)) { dxAct = 3; dxActId = sp; dxAdd(cGC, 0, dexNameOf(sp), "caught"); }
    }
}
static void dxBuildCompletion(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "COMPLETION");
    int cj = 0, sj = 0, cn = 0, sn = 0;
    for (int sp = 1; sp <= 493; sp++) { int c = dxCaught(sp), s = dxSeen(sp) || c; cn += c; sn += s; }
    for (int i = 0; i != 256; i++) { int sp = dxJoSp[i], c = dxCaught(sp); cj += c; sj += dxSeen(sp) || c; }
    dxTopN = 0;
    dxTop("Pokedex completion");
    dxTop("HGSS (Johto) dex: %d / 256 caught  (%d%%)", cj, cj * 100 / 256);
    dxTop("National dex: %d / 493 caught  (%d%%)", cn, cn * 100 / 493);
    dxTop("Seen: %d Johto, %d National", sj, sn);
    dxAdd(cGold, 1, "DEXES", NULL);
    dxAdd(cj == 256 ? cCyan : cText, 0, "HGSS (Johto) dex", "caught %d / 256   seen %d", cj, sj);
    dxAdd(cn == 493 ? cCyan : cText, 0, "National dex", "caught %d / 493   seen %d", cn, sn);
    dxAdd(svGen && (svGen[0x81] & 2) ? cCyan : cDim, 0, "National Dex mode", "%s", svGen && (svGen[0x81] & 2) ? "unlocked" : "not yet");
    static const char *const rn[4] = { "Kanto", "Johto", "Hoenn", "Sinnoh" };
    static const int rs[4] = { 1, 152, 252, 387 }, re[4] = { 151, 251, 386, 493 };
    dxAdd(cGold, 1, "BY REGION", NULL);
    for (int r = 0; r != 4; r++) {
        int c = 0, s = 0;
        for (int sp = rs[r]; sp <= re[r]; sp++) { int cc = dxCaught(sp); c += cc; s += dxSeen(sp) || cc; }
        int tot = re[r] - rs[r] + 1;
        dxAdd(c == tot ? cCyan : cText, 0, rn[r], "caught %d / %d   seen %d", c, tot, s);
    }
    dxAdd(cGold, 1, "STILL TO DO", NULL);
    int sk = 0, nc = 0;
    for (int sp = 1; sp <= 493; sp++) { if (!dxCaught(sp)) { nc++; if (dxSeen(sp)) sk++; } }
    dxAct = 40 + 24; dxAdd(cText, 0, "Not caught yet", "%d   (open list)", nc);
    dxAct = 40 + 26; dxAdd(cText, 0, "Seen but not caught", "%d   (open list)", sk);
    dxAct = 40 + 27; dxAdd(cText, 0, "Catchable now", "(open list)", NULL);
    dxAct = 40 + 28; dxAdd(cText, 0, "Needs evolution or trade", "(open list)", NULL);
    if (svGen) {
        const unsigned char *d = svGen + HG_DEX + 4;
        int un = 0;
        for (int i = 0; i != 28; i++) un += d[0x104 + 4 + i] != 0xFF;
        unsigned dv = (unsigned)d[0x3F] | ((unsigned)d[0x7F] << 8);
        int deo = 0;
        for (int i = 0; i != 4; i++) deo += (int)((dv >> (i * 4)) & 15) != 15;
        dxAdd(cGold, 1, "FORMS SEEN", NULL);
        dxAdd(un >= 28 ? cCyan : cText, 0, "Unown", "%d / 28", un);
        dxAdd(deo >= 4 ? cCyan : cText, 0, "Deoxys", "%d / 4", deo);
        int f = dexFormCount(d, 0x334, 3, 6, 1);
        dxAdd(f >= 6 ? cCyan : cText, 0, "Rotom", "%d / 6", f);
        f = dexFormCount(d, 0x104 + 2, 2, 3, 0);
        dxAdd(f >= 3 ? cCyan : cText, 0, "Burmy", "%d / 3", f);
        f = dexFormCount(d, 0x104 + 3, 2, 3, 0);
        dxAdd(f >= 3 ? cCyan : cText, 0, "Wormadam", "%d / 3", f);
        f = dexFormCount(d, 0x334 + 6, 2, 3, 0);
        dxAdd(f >= 3 ? cCyan : cText, 0, "Pichu", "%d / 3", f);
    }
}
static void dxBuildNeeded(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "TRADE OR EVOLVE");
    static const char *const hd[7] = { "", "READY TO EVOLVE (you have the earlier stage)", "READY TO TRADE-EVOLVE (you have the earlier stage)", "GET THE EARLIER STAGE FIRST", "TRADE FROM THE OTHER VERSION", "BREED (hatch from an Egg)", "OTHER GAMES OR EVENTS" };
    int cnt[7] = { 0 };
    for (int sp = 1; sp <= 493; sp++) cnt[dxNeedCat(sp)]++;
    dxTopN = 0;
    dxTop("Needed from trade or evolution");
    dxTop("%d can evolve now, %d need a trade evolution", cnt[1], cnt[2]);
    dxTop("%d need an earlier stage, %d from the other version", cnt[3], cnt[4]);
    dxTop("%d to breed, %d from other games or events", cnt[5], cnt[6]);
    if (!dxMyVer) dxAdd(cDim, 0, "Tip: set My game version in the menu (SELECT).", NULL);
    for (int c = 1; c != 7; c++) {
        if (!cnt[c]) continue;
        dxAdd(c <= 2 ? cGC : cGold, 1, hd[c], "%d", cnt[c]);
        for (int sp = 1; sp <= 493; sp++) {
            if (dxNeedCat(sp) != c) continue;
            char rt[40] = "";
            int pre = dxPre[sp];
            if (c <= 2 && pre) {
                int ne; const u8 *e = dxEvos(dxRec(pre), &ne);
                for (int i = 0; i != ne; i++) { if (dxRd16(e) == sp) { int n = e[2]; memcpy(rt, e + 3, n < 39 ? (size_t)n : 39); rt[n < 39 ? n : 39] = 0; break; } e += 3 + e[2]; }
            } else if (c == 3 && pre) snprintf(rt, sizeof rt, "needs %s", dexNameOf(pre));
            else if (c == 4) snprintf(rt, sizeof rt, "%s", dxVersion(sp) == 1 ? "HeartGold only" : "SoulSilver only");
            else if (c >= 5) snprintf(rt, sizeof rt, "%s", dxHowLabel(sp));
            char l[56]; snprintf(l, sizeof l, "#%03d  %s", sp, dexNameOf(sp));
            dxAct = 3; dxActId = sp;
            dxAdd(cText, 0, l, "%s", rt);
        }
    }
    if (dxN == 0 || (dxN == 1 && !dxMyVer)) dxAdd(cCyan, 0, "Nothing needed. Everything is caught or wild.", NULL);
}
/* ----- Living dex tags (shared/tools/add_living_tags.py): a Pokemon not stored is tagged Evolve (2 or more of
   an earlier stage in its line are stored: a spare to evolve) or Breed (a member of its family that can have Eggs
   is stored), each in its own colour; the still-needed list can show one tag only. Same rules as the phone app. ----- */
#ifdef NSPEC
#define LV_N NSPEC
#else
#define LV_N 493
#endif
#define LV_HAVE 0
#define LV_EVOLVE 1
#define LV_BREED 2
#define LV_MISSING 3
static int lvFilt = 0;                   /* still-needed list: 0 all, 1 Evolve, 2 Breed, 3 Missing */
static short lvRootT[LV_N + 1];          /* first stage of each species' line */
static u32 lvColEvo, lvColBrd;
static void lvPrep(void) {
    int dark = (int)(cBg & 0xff) < 0x80;  /* C2D colours keep red in the low byte */
    lvColEvo = dark ? RGB(0x6c, 0xa6, 0xff) : RGB(0x1f, 0x5a, 0xc0);
    lvColBrd = dark ? RGB(0xff, 0x9f, 0x43) : RGB(0xa8, 0x52, 0x00);
    for (int sp = 1; sp <= LV_N; sp++) { int r = sp; for (int g = 0; g != 8 && dxPre[r]; g++) r = dxPre[r]; lvRootT[sp] = (short)r; }
}
/* can it be a parent? (not the Undiscovered egg group; Ditto only helps another parent) */
static int lvCanBreed(int sp) { const u8 *r = dxRec(sp); return r && sp != 132 && (r[18] & 15) != 15; }
/* genderless or male only: an Egg of its own family needs a Ditto */
static int lvNeedsDitto(int sp) { const u8 *r = dxRec(sp); return r && (r[14] == 255 || r[14] == 0); }
/* another line whose parents give Eggs of this line too: Nidoran F / M, Illumise / Volbeat, Manaphy -> Phione */
static int lvAlsoRoot(int root) {
    switch (root) { case 29: return 32; case 32: return 29; case 313: return 314; case 314: return 313; case 489: return 490; default: return 0; }
}
/* babies that hatch only when a parent holds an incense */
static const char *lvIncense(int sp) {
    switch (sp) {
        case 298: return "Sea Incense"; case 360: return "Lax Incense"; case 406: return "Rose Incense"; case 433: return "Pure Incense";
        case 438: return "Rock Incense"; case 439: return "Odd Incense"; case 440: return "Luck Incense"; case 446: return "Full Incense";
        case 458: return "Wave Incense"; default: return NULL;
    }
}
/* the tag of sp; *who: the spare (Evolve) or the parent (Breed); *ditto: the parents need a Ditto and none is stored */
static int lvTag(const u8 *own, int sp, int *who, int *ditto) {
    *who = 0; *ditto = 0;
    if (own[sp]) return LV_HAVE;
    for (int a = dxPre[sp], g = 0; a >= 1 && a <= LV_N && g != 8; a = dxPre[a], g++) if (own[a] >= 2) { *who = a; return LV_EVOLVE; }
    if (sp == 490) return LV_MISSING;    /* Manaphy's Eggs hatch as Phione */
    int roots[2] = { lvRootT[sp], lvAlsoRoot(lvRootT[sp]) }, best = 0, allDitto = 1;
    for (int k = 0; k != 2; k++) {
        if (roots[k] < 1 || roots[k] > LV_N) continue;
        for (int s = 1; s <= LV_N; s++) if (lvRootT[s] == roots[k] && own[s] && lvCanBreed(s)) { if (!best || s < best) best = s; if (!lvNeedsDitto(s)) allDitto = 0; }
    }
    if (!best) return LV_MISSING;
    *who = best; *ditto = allDitto && !own[132];
    return LV_BREED;
}
/* the right-hand text of a row for sp (not stored) and its colour */
static u32 lvText(const u8 *own, int sp, char *o, size_t n) {
    int who, ditto, t = lvTag(own, sp, &who, &ditto);
    const char *nm = dexNameOf(who) ? dexNameOf(who) : "?";
    if (t == LV_EVOLVE) {
        int want = 0;                    /* missing ones in the line that would use the same spare */
        for (int d = 1; d <= LV_N; d++) {
            if (own[d] || lvRootT[d] != lvRootT[who]) continue;
            for (int a = dxPre[d], g = 0; a >= 1 && a <= LV_N && g != 8; a = dxPre[a], g++) if (own[a] >= 2) { want += a == who; break; }
        }
        if (want > own[who] - 1) snprintf(o, n, "evolve a spare %s (%d for %d)", nm, own[who] - 1, want);
        else snprintf(o, n, "evolve a spare %s", nm);
        return lvColEvo;
    }
    if (t == LV_BREED) {
        const char *inc = lvIncense(sp);
        if (inc) snprintf(o, n, "breed %s + %s", nm, inc);
        else if (ditto) snprintf(o, n, "breed %s + a Ditto", nm);
        else snprintf(o, n, "breed %s", nm);
        return lvColBrd;
    }
    snprintf(o, n, "%s", dxCaught(sp) && dxEff[sp] > 19 ? "registered, trade it back" : dxHowLabel(sp));
    return dxCaught(sp) ? cText : cDim;
}
/* Living Dex: one of every Pokemon in the boxes, in National Dex order, 30 to a box */
static void dxBuildLiving(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "LIVING DEX");
    u8 own[LV_N + 1];
    dxOwned(own);
    lvPrep();
    int have = 0, dup = 0, regNot = 0, cnt[4] = { 0, 0, 0, 0 }, nbox = (LV_N + 29) / 30;
    for (int sp = 1; sp <= LV_N; sp++) {
        int who, ditto;
        cnt[lvTag(own, sp, &who, &ditto)]++;
        if (own[sp]) have++;
        if (own[sp] > 1) dup += own[sp] - 1;
        if (dxCaught(sp) && !own[sp]) regNot++;
    }
    dxTopN = 0;
    dxTop("Living Dex guide");
    dxTop("Stored in your party and boxes: %d / %d", have, LV_N);
    dxTop("Still needed: %d     Spare duplicates: %d", LV_N - have, dup);
    dxTop("Evolve: %d     Breed: %d     Missing: %d", cnt[LV_EVOLVE], cnt[LV_BREED], cnt[LV_MISSING]);
    dxTop("Caught in the Pokedex but not stored: %d", regNot);
    dxAdd(cGold, 1, "WHAT IS A LIVING DEX", NULL);
    char w[200];
    snprintf(w, sizeof w, "One of every Pokemon kept in your boxes, in National Dex order. It needs %d boxes of 30 (box %d holds #%03d-#%03d). The plan below shows which boxes are done.", nbox, nbox, (nbox - 1) * 30 + 1, LV_N);
    dxWrap(cDim, w, 52);
    dxAdd(cGold, 1, "COLOURS", NULL);
    dxAdd(cGC, 0, "Green: stored", NULL);
    dxAdd(lvColEvo, 0, "Blue: Evolve", "2+ of an earlier stage stored");
    dxAdd(lvColBrd, 0, "Orange: Breed", "a family member can have Eggs");
    dxAdd(cGold, 1, "BOX PLAN (A: open a box)", "%d / %d", have, LV_N);
    for (int b = 0; b != nbox; b++) {
        int lo = b * 30 + 1, hi = b * 30 + 30 > LV_N ? LV_N : b * 30 + 30, c = 0;
        for (int sp = lo; sp <= hi; sp++) c += own[sp] != 0;
        char l[56]; snprintf(l, sizeof l, "Box %d   #%03d - #%03d", b + 1, lo, hi);
        dxAct = 30; dxActId = b;
        dxAdd(c == hi - lo + 1 ? cGC : c ? cText : cDim, 0, l, "%d / %d", c, hi - lo + 1);
    }
    /* Evolve first, then Breed, then the rest easiest first */
    static short ord[LV_N + 1];
    static unsigned char tg[LV_N + 1];
    int n = 0;
    for (int sp = 1; sp <= LV_N; sp++) {
        int who, ditto, t = lvTag(own, sp, &who, &ditto);
        tg[sp] = (unsigned char)t;
        if (t == LV_HAVE || (lvFilt && t != lvFilt)) continue;
        ord[n++] = (short)sp;
    }
    for (int i = 1; i < n; i++) {
        short v = ord[i]; int j = i - 1;
        while (j >= 0 && (tg[ord[j]] > tg[v] || (tg[ord[j]] == tg[v] && (dxEff[ord[j]] > dxEff[v] || (dxEff[ord[j]] == dxEff[v] && ord[j] > v))))) { ord[j + 1] = ord[j]; j--; }
        ord[j + 1] = v;
    }
    static const char *const fn[4] = { "All still needed", "Evolve", "Breed", "Missing" };
    dxAdd(cGold, 1, "STILL NEEDED: EVOLVE, BREED, THEN EASIEST", "%d", n);
    dxAct = 31; dxActId = 0;
    dxAdd(lvFilt == 1 ? lvColEvo : lvFilt == 2 ? lvColBrd : cText, 0, "Show (A: change)", "%s", fn[lvFilt]);
    for (int i = 0; i != n; i++) {
        int sp = ord[i];
        char l[56], rt[48]; snprintf(l, sizeof l, "#%03d  %.40s", sp, (dexNameOf(sp) ? dexNameOf(sp) : "?"));
        u32 col = lvText(own, sp, rt, sizeof rt);
        dxAct = 3; dxActId = sp;
        dxAdd(col, 0, l, "%s", rt);
    }
    if (!n) dxAdd(cGC, 0, lvFilt ? "None with this tag." : "Living Dex complete!", NULL);
}
static void dxBuildBox(int b) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "LIVING DEX BOX %d", b + 1);
    u8 own[LV_N + 1];
    dxOwned(own);
    lvPrep();
    int lo = b * 30 + 1, hi = b * 30 + 30 > LV_N ? LV_N : b * 30 + 30, c = 0, ne = 0, nb = 0;
    for (int sp = lo; sp <= hi; sp++) { int who, ditto, t = lvTag(own, sp, &who, &ditto); c += t == LV_HAVE; ne += t == LV_EVOLVE; nb += t == LV_BREED; }
    dxTopN = 0;
    dxTop("Living Dex: box %d", b + 1);
    dxTop("#%03d - #%03d    %d / %d stored", lo, hi, c, hi - lo + 1);
    dxTop("Evolve: %d     Breed: %d", ne, nb);
    for (int sp = lo; sp <= hi; sp++) {
        char l[56], rt[48]; snprintf(l, sizeof l, "%02d  #%03d  %.28s", sp - lo + 1, sp, (dexNameOf(sp) ? dexNameOf(sp) : "?"));
        u32 col = cGC;
        if (own[sp]) snprintf(rt, sizeof rt, "%s", own[sp] > 1 ? "stored (+spare)" : "stored");
        else { col = lvText(own, sp, rt, sizeof rt); if (col == cDim) col = cText; }
        dxAct = 3; dxActId = sp;
        dxAdd(col, 0, l, "%s", rt);
    }
}
static void dxBuildAux(void) {
    dxN = 0; dxTopN = 0; dxAct = 0;
    switch (dxAux) {
        case 1: dxBuildMoveList(); break;
        case 2: dxBuildMoveDet(dxAuxId); break;
        case 3: dxBuildAbilList(); break;
        case 4: dxBuildAbilDet(dxAuxId); break;
        case 5: dxBuildMenu(); break;
        case 6: dxBuildFilterMenu(); break;
        case 7: dxBuildChecklist(); break;
        case 8: dxBuildCompletion(); break;
        case 9: dxBuildNeeded(); break;
        case 10: dxBuildLiving(); break;
        case 11: dxBuildBox(dxAuxId); break;
        default: break;
    }
    dxCurFix();
}
/* ---- opening and leaving ---- */
static void dxOpenCommon(void) {
    dxOpen = 1;
    dxMarksLoad();
    dxSP = 0; dxAux = 0; dxAuxId = 0; dxCur = 0;
}
static void dxOpenAt(int sp) {
    dxOpenCommon();
    if (!dxLoad()) return;
    if (!dxObt) { dxObtLoad(); dxEffort(); }
    dxRegion = 0; dxFilt = 0; dxRebuildList();
    dxSel = sp; dxSlot = 0; dxDetail = 1; dxPage = 0; dxPgScr = 0; dxSecInit = 0; dxScr = sp > DX_LIST_ROWS / 2 ? sp - DX_LIST_ROWS / 2 : 1;
    dxBuild();
}
static void dxOpenScreen(void) {
    dxFromSave = 0; dxSave = 0; dxHomeRet = 0;
    dxOpenCommon();
    if (!dxLoad()) return;
    if (!dxObt) { dxObtLoad(); dxEffort(); }
    dxDetail = 0; dxSlot = 0;
    dxRebuildList(); dxListFix();
}
static void dxOpenSave(void) {
    dxFromSave = 0; dxSave = 1;
    dxOpenCommon();
    if (!dxLoad()) return;
    if (!dxObt) { dxObtLoad(); dxEffort(); }
    dxDetail = 0; dxSlot = 0;
    dxRebuildList(); dxListFix();
}
static void drawDexAuxTop(void);
static void drawDexTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    if (!dxBin) { T(8, 1, 0.7f, cText, "POKEDEX"); TC(200, 110, 0.42f, cDim, "%s", dxErr); return; }
    if (dxAux && dxAux != 5 && dxAux != 6) { drawDexAuxTop(); return; }
    const u8 *r = dxRec(dxSel);
    T(8, 1, 0.7f, cText, "#%03d  %s", dxSel, dexNameOf(dxSel));
    if (dxRegion && dxPosOf(dxSel)) TR(392, 6, 0.45f, cGold, "HGSS dex #%03d", dxPosOf(dxSel));
    if ((dxFromSave || dxSave) && svGen) {
        int i0 = dxSel - 1, cg = (svGen[HG_DEX + 4 + (i0 >> 3)] >> (i0 & 7)) & 1, sn = (svGen[HG_DEX + 4 + 0x40 + (i0 >> 3)] >> (i0 & 7)) & 1;
        TR(392, 6, 0.45f, cg ? cGC : sn ? cGold : cDim, "%s", cg ? "CAUGHT" : sn ? "SEEN" : "NOT SEEN");
    }
    int slot = dxSlotCur();
    if (slot >= 0) dxLoadSprite(slot);
    float sx = 8;
    C2D_DrawRectSolid(sx, 30, Z_PANEL, 124, 124, cPanel);
    C2D_DrawRectSolid(sx + 130, 30, Z_PANEL, 124, 124, cPanel);
    if (dxTexOk) { dxDrawSprite(0, sx + 12, 36, 1.2f); dxDrawSprite(1, sx + 142, 36, 1.2f); }
    else TC(sx + 62, 85, 0.4f, cDim, "no picture");
    TC(sx + 62, 155, 0.4f, cText, "Normal");
    TC(sx + 192, 155, 0.4f, cGold, "Shiny");
    if (slot >= 0) {
        const char *lb = dxSlotLabel(slot);
        char cap[40];
        snprintf(cap, sizeof cap, "%s%s%s", lb, lb[0] ? " - " : "", dxBackView ? "Back" : "Front");
        TC(sx + 62, 167, 0.36f, cDim, "%s", cap);
        TC(sx + 192, 167, 0.36f, cDim, "%s", cap);
        if (dxDetail) TC(sx + 128, 178, 0.34f, cDim, "Y: next picture  (%d of %d)", dxPicIdx() + 1, dxSlotN[dxSel] * 2);
        else TC(sx + 128, 178, 0.34f, cDim, "%d pictures  (open the entry to browse)", dxSlotN[dxSel] * 2);
    }
    /* types */
    float tpx = 8;
    for (int i = 0; i != 2; i++) {
        if (i && r[7] == r[6]) break;
        int t = r[6 + i] > 17 ? 9 : r[6 + i];
        C2D_DrawRectSolid(tpx, 188, Z_PANEL, 64, 16, dxTypeCol(t));
        TC(tpx + 32, 189, 0.4f, RGB(255, 255, 255), "%s", dxTypeName[t]);
        tpx += 70;
    }
    if (dxMark[dxSel]) TR(392, 190, 0.42f, cGold, "%s%s", (dxMark[dxSel] & 1) ? "WANT " : "", (dxMark[dxSel] & 2) ? "TEAM" : "");
    int v = dxVersion(dxSel);
    if (v == 1) TF(8, 210, 0.42f, 250, cRed, "HeartGold exclusive");
    else if (v == 2) TF(8, 210, 0.42f, 250, cGC, "SoulSilver exclusive");
    else if (v == 3) TF(8, 210, 0.4f, 250, cDim, "Wild in both versions");
    else TF(8, 210, 0.4f, 250, cDim, "Not found in the wild");
    TF(8, 224, 0.38f, 250, cGold, "How: %s", dxHowLabel(dxSel));
    /* base stats */
    int tot = 0;
    for (int i = 0; i != 6; i++) tot += r[i];
    T(268, 30, 0.4f, cGold, "BASE STATS");
    for (int i = 0; i != 6; i++) {
        float y = 50.0f + (float)i * 22;
        T(268, y, 0.36f, cDim, "%s", dxStatName[i]);
        TR(390, y, 0.4f, cText, "%d", r[i]);
        float w = (float)r[i] * 120.0f / 255.0f;
        C2D_DrawRectSolid(268, y + 14, Z_ROW, 122, 4, cPanel);
        C2D_DrawRectSolid(268, y + 14, Z_MARK, w, 4, r[i] >= 100 ? cGC : r[i] >= 60 ? cGold : cRed);
    }
    TR(390, 184, 0.4f, cText, "Total %d", tot);
}
static void dxDrawMoveTable(void) {
    C2D_DrawRectSolid(0, 27, Z_ROW, 320, 16, cDark);
    TF(6, 28, 0.38f, 104, cGold, "MOVE"); TF(112, 28, 0.38f, 50, cGold, "TYPE"); TF(164, 28, 0.38f, 46, cGold, "KIND");
    TRF(252, 28, 0.38f, 38, cGold, "POWER"); TRF(284, 28, 0.38f, 30, cGold, "ACC"); TRF(314, 28, 0.38f, 26, cGold, "PP");
    for (int i = 0; i != 7; i++) {
        int k = dxPgScr + i;
        if (k >= dxN) break;
        const DxRow *r = &dxr[k];
        float y = 44.0f + (float)i * 24;
        char t[16] = "", c[16] = "", pw[8] = "", ac[8] = "", pp[8] = "";
        sscanf(r->r, "%15s %15s %7s %7s %7s", t, c, pw, ac, pp);
        char *q = strstr(pp, "pp"); if (q) *q = 0;
        C2D_DrawRectSolid(0, y, Z_ROW, 320, 23, k == dxCur ? cCursor : ((i & 1) ? cRow : cPanel));
        TF(6, y + 3, 0.5f, 104, r->col, "%s", r->l); TF(112, y + 4, 0.4f, 50, cDim, "%s", t); TF(164, y + 4, 0.4f, 46, cDim, "%s", c);
        TRF(252, y + 4, 0.46f, 38, cText, "%s", pw); TRF(284, y + 4, 0.46f, 30, cText, "%s", ac); TRF(314, y + 4, 0.46f, 26, cText, "%s", pp);
    }
}
static void dxDrawRows(void) {
    if (dxAux == 1) { dxDrawMoveTable(); return; }
    for (int i = 0; i != DX_ROWS; i++) {
        int k = dxPgScr + i;
        if (k >= dxN) break;
        const DxRow *r = &dxr[k];
        float y = 27.0f + (float)i * 23.5f;
        float lm = 306, rm = 150;
        if (r->r[0]) { int a = (int)strlen(r->l), b = (int)strlen(r->r); lm = 304.0f * (float)a / (float)(a + b); if (lm < 40) lm = 40; rm = 304.0f - lm; }
        C2D_DrawRectSolid(0, y, Z_ROW, 320, 22.5f, k == dxCur ? cCursor : (r->hdr ? cDark : ((i & 1) ? cRow : cPanel)));
        TF(6, y + 3, 0.5f, lm, r->hdr == 2 ? cCyan : r->hdr ? cGold : r->col, "%s", r->l);
        if (r->r[0]) TRF(314, y + 4, 0.46f, rm, r->hdr == 2 ? cCyan : r->hdr ? cGold : cDim, "%s", r->r);
    }
}
static void dxDrawWrap(float x, float y, float sc, u32 col, const char *txt, int w, int maxl) {
    int n = (int)strlen(txt), p = 0;
    for (int k = 0; p < n && k < maxl; k++) {
        int e = p + w;
        if (e >= n) e = n; else { while (e > p && txt[e] != ' ') e--; if (e == p) e = p + w; }
        char l[100]; int len = e - p; if (len > 98) len = 98;
        memcpy(l, txt + p, (size_t)len); l[len] = 0;
        TF(x, y + (float)k * 18, sc, 376, col, "%s", l);
        p = e; while (txt[p] == ' ') p++;
    }
}
static void drawDexAuxTop(void) {
    TF(8, 1, 0.6f, 380, cText, "%s", dxAuxTitle);
    if ((dxAux == 1 || dxAux == 3) && dxN) {
        int id = dxr[dxCur].id;
        if (dxAux == 1 && id > 0 && id < 468) {
            const u8 *m = dxMoveTab() + 5 * id;
            T(12, 34, 0.7f, cGold, "%s", moveNames[id]);
            C2D_DrawRectSolid(12, 66, Z_PANEL, 64, 16, dxTypeCol(m[0] > 17 ? 9 : m[0]));
            TC(44, 67, 0.4f, RGB(255, 255, 255), "%s", dxTypeName[m[0] > 17 ? 9 : m[0]]);
            T(86, 66, 0.45f, cText, "%s", m[1] == 0 ? "Physical" : m[1] == 1 ? "Special" : "Status");
            { char pw[8], ac[8]; if (m[2]) snprintf(pw, sizeof pw, "%d", m[2]); else snprintf(pw, sizeof pw, "-"); if (m[3]) snprintf(ac, sizeof ac, "%d", m[3]); else snprintf(ac, sizeof ac, "-");
              T(12, 90, 0.45f, cText, "Power %s   Accuracy %s   PP %d", pw, ac, m[4]); }
            dxDrawWrap(12, 116, 0.45f, cDim, dxFlvTxt(2, id), 58, 4); { const char *fn = fieldNote(1, moveNames[id]); if (fn) { T(12, 178, 0.4f, cGold, "Outside battle"); dxDrawWrap(12, 192, 0.42f, cText, fn, 62, 2); } }
        } else if (dxAux == 3 && id > 0 && id < 124) {
            T(12, 34, 0.7f, cGold, "%s", abilityNames[id]);
            dxDrawWrap(12, 76, 0.5f, cText, dxFlvTxt(3, id), 52, 4); { const char *fn = fieldNote(3, abilityNames[id]); if (fn) { T(12, 156, 0.4f, cGold, "Outside battle"); dxDrawWrap(12, 170, 0.42f, cText, fn, 62, 3); } }
        }
    } else for (int i = 0; i != dxTopN; i++) TF(12, 38 + (float)i * 22, i ? 0.5f : 0.65f, 376, i ? cText : cGold, "%s", dxTopL[i]);
}
static void drawDexBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    if (!dxBin) { TC(160, 3, 0.5f, cText, "POKEDEX"); TF(8, 40, 0.42f, 304, cDim, "%s", dxErr); return; }
    if (dxAux) {
        TF(6, 3, 0.5f, 308, cText, "%s", dxAuxTitle);
        dxDrawRows();
        const char *h = dxAux == 1 ? (dxHomeRet ? "up/down: scroll   A: open   Y: type   X: abilities   SELECT: search   B: back" : "up/down: scroll   A: open   Y: type   SELECT: search   B: back")
                      : dxAux == 3 ? (dxHomeRet ? "up/down: scroll   A: open   X: moves   SELECT: search   B: back" : "up/down: scroll   A: open   SELECT: search   B: back")
                      : dxAux == 5 || dxAux == 6 ? "up/down: pick   A: choose   B: back"
                      : "up/down: scroll   A: open   B: back";
        TF(6, 216, 0.34f, 308, cDim, "%s", h);
        TF(6, 228, 0.34f, 308, cDim, "%d / %d", dxN ? dxCur + 1 : 0, dxN);
        return;
    }
    if (!dxDetail) {
        TF(4, 3, 0.46f, 312, cText, "%s%s", dxRegion ? "HGSS DEX" : "NATIONAL DEX", dxSave ? " (SAVE)" : "");
        if (dxFilt) TRF(316, 6, 0.38f, 150, cGold, "%s", dxFiltName[dxFilt]);
        if (!dxLN) TC(160, 100, 0.45f, cDim, "No Pokemon match this filter. Press Y.");
        for (int i = 0; i != DX_LIST_ROWS; i++) {
            int idx = dxScr + i;
            if (idx < 1 || idx > dxLN) continue;
            int sp = dxList[idx - 1];
            float y = 27.0f + (float)i * 24;
            C2D_DrawRectSolid(2, y, Z_ROW, 316, 23, sp == dxSel ? cCursor : ((i & 1) ? cRow : cPanel));
            const u8 *r = dxRec(sp);
            float nx = 8;
            if (dxSave) {
                int c = dxCaught(sp), s = dxSeen(sp);
                if (c) C2D_DrawRectSolid(9, y + 6, Z_MARK, 11, 11, cGC);
                else if (s) { C2D_DrawRectSolid(9, y + 6, Z_MARK, 11, 11, cGold); C2D_DrawRectSolid(11, y + 8, Z_MARK + 0.01f, 7, 7, sp == dxSel ? cCursor : ((i & 1) ? cRow : cPanel)); }
                else C2D_DrawRectSolid(13, y + 10, Z_MARK, 3, 3, cDim);
                nx = 26;
            }
            TF(nx, y + 2, 0.52f, 176 - (nx - 8), sp == dxSel ? cText : (dxSave && !dxCaught(sp) ? cDim : cText), "#%03d  %s", dxNo(sp), dexNameOf(sp));
            if (dxMark[sp]) TR(202, y + 3, 0.46f, cGold, "%s%s", (dxMark[sp] & 1) ? "*" : "", (dxMark[sp] & 2) ? "T" : "");
            for (int t = 0; t != 2; t++) {
                if (t && r[7] == r[6]) break;
                int ty = r[6 + t] > 17 ? 9 : r[6 + t];
                C2D_DrawRectSolid(206.0f + (float)t * 56, y + 2, Z_MARK, 54, 19, dxTypeCol(ty));
                tx(2, 233.0f + (float)t * 56, y + 4, 0.4f, 50, RGB(255, 255, 255), "%s", dxTypeName[ty]);
            }
        }
        TF(4, 226, 0.34f, 312, cDim, "A: details  X: dex  Y: filter  SELECT: menu  B: back");
        return;
    }
    int cs = dxFlat ? dxCurSec() : dxPage;
    TC(160, 3, 0.5f, cText, dxPageName[cs]);
    dxDrawRows();
    if (dxFlat) {
        TF(6, 216, 0.34f, 308, cDim, "A: open / expand  SELECT: menu%s%s  B: back", dxSlotN[dxSel] > 0 ? "  Y: pic" : "", cs == 7 ? "  X: sort" : "");
        TF(6, 228, 0.34f, 308, cDim, "up/down: scroll   left/right: +-10   L/R: section");
    } else {
        TF(6, 216, 0.34f, 308, cDim, "left/right: page  A: open  SELECT: menu%s%s  B: back", dxSlotN[dxSel] > 0 ? "  Y: pic" : "", dxPage == 7 ? "  X: sort" : "");
        TF(6, 228, 0.34f, 308, cDim, "%d / %d  %s", dxPage + 1, DX_NP, dxPageName[dxPage]);
    }
}
static void dxMenuCmd(int c) {
    int sp = dxSel;
    char q[32];
    switch (c) {
        case 10: if (dxAskText("Pokemon name", q, sizeof q)) { dxSearchSpecies(q); dxSP = 0; dxAux = 0; dxDetail = 0; } break;
        case 11: dxGo(6, 0); dxCur = dxFilt; dxCurFix(); break;
        case 12: dxMark[sp] ^= 1; dxMarksSave(); if (dxFilt == 22) { dxRebuildList(); dxListFix(); } break;
        case 13: dxMark[sp] ^= 2; dxMarksSave(); if (dxFilt == 23) { dxRebuildList(); dxListFix(); } break;
        case 14: dxGo(1, 0); break;
        case 15: dxGo(3, 0); break;
        case 16: dxGo(7, 0); break;
        case 17: dxMyVer = (dxMyVer + 1) % 3; dxMarksSave(); dxRebuildList(); dxListFix(); break;
        case 18: dxGo(8, 0); break;
        case 19: dxApplyFilter(27); break;
        case 20: dxGo(9, 0); break;
        case 21: dxGo(10, 0); break;
        default: break;
    }
}
static void dxRowAct(void) {
    if (!dxN || dxCur < 0 || dxCur >= dxN) return;
    int a = dxr[dxCur].act, id = dxr[dxCur].id;
    if (a == 9 && dxr[dxCur].hdr == 2) {
        dxSecOpen[id] ^= 1; dxBuild();
        for (int k = 0; k != dxN; k++) if (dxr[k].act == 9 && dxr[k].hdr == 2 && dxr[k].id == id) { dxCur = k; break; }
        dxPgScr = dxCur; dxCurFix();
        return;
    }
    if (a == 1) dxGo(2, id);
    else if (a == 2) dxGo(4, id);
    else if (a == 3) dxGoSp(id);
    else if (a == 30) dxGo(11, id);
    else if (a == 31) { lvFilt = (lvFilt + 1) % 4; int c = dxCur; dxBuildAux(); dxCur = c; dxCurFix(); }
    else if (a >= 40 && a < 70) dxApplyFilter(a - 40);
    else if (a >= 10 && a <= 21) { dxPop(); dxMenuCmd(a); }
}
static void dxSecJump(int d) {
    int c = dxCur < 0 ? 0 : dxCur, t = -1;
    if (d > 0) {
        for (int k = c + 1; k < dxN; k++) if (dxr[k].act == 9 && dxr[k].hdr == 2) { t = k; break; }
        if (t < 0) for (int k = 0; k < dxN; k++) if (dxr[k].act == 9 && dxr[k].hdr == 2) { t = k; break; }
    } else {
        for (int k = c - 1; k >= 0; k--) if (dxr[k].act == 9 && dxr[k].hdr == 2) { t = k; break; }
        if (t < 0) for (int k = dxN - 1; k >= 0; k--) if (dxr[k].act == 9 && dxr[k].hdr == 2) { t = k; break; }
    }
    if (t >= 0) { dxCur = t; dxCurFix(); }
}
static void dxRowsMove(u32 rep) {
    if ((rep & KEY_DOWN) && dxN > 1 && dxCur >= dxN - 1) dxCur = -1;       /* past the last row: wrap to the top */
    if ((rep & KEY_UP) && dxN > 1 && dxCur <= 0) dxCur = dxN;              /* above the first row: wrap to the bottom */
    if (rep & KEY_DOWN) dxCur++;
    if (rep & KEY_UP) dxCur--;
    if (rep & KEY_RIGHT) dxCur += 10;
    if (rep & KEY_LEFT) dxCur -= 10;
    dxCurFix();
}
static void dxLeave(void) { dxOpen = 0; if (dxSave) { dxSave = 0; infoOpen = 1; } else homeOpen = 1; }
static void dexInput(u32 down, u32 rep) {
    if (!dxBin) { if (down & KEY_B) dxLeave(); return; }
    if (dxAux) {
        dxRowsMove(rep);
        if (down & KEY_A) { dxRowAct(); return; }
        if (down & KEY_B) { if (dxSP) dxPop(); else if (dxHomeRet) { dxHomeRet = 0; dxAux = 0; dxLeave(); } else dxAux = 0; return; }
        if (dxHomeRet && !dxSP && (dxAux == 1 || dxAux == 3) && (down & KEY_X)) { dxAux = dxAux == 1 ? 3 : 1; dxCur = 0; dxPgScr = 0; dxBuildAux(); return; }   /* X: moves <-> abilities */
        if (dxAux == 1 && (down & KEY_Y)) { dxMvType = dxMvType >= 17 ? -1 : dxMvType + 1; dxCur = 0; dxPgScr = 0; dxBuildAux(); return; }
        if ((dxAux == 1 || dxAux == 3) && (down & KEY_SELECT)) {
            char q[32];
            if (dxAskText(dxAux == 1 ? "Move name" : "Ability name", q, sizeof q)) {
                int best = -1, bs = 0;
                for (int k = 0; k != dxN; k++) { int m = dxNameMatch(dxr[k].l, q); if (m > bs) { bs = m; best = k; if (m == 2) break; } }
                if (best >= 0) { dxCur = best; dxCurFix(); }
            }
        }
        return;
    }
    if (!dxDetail) {
        if (down & KEY_SELECT) { dxGo(5, 0); return; }
        if (down & KEY_Y) { dxGo(6, 0); dxCur = dxFilt; dxCurFix(); return; }
        if (down & KEY_B) { dxLeave(); return; }
        if (down & KEY_X) {
            dxRegion = !dxRegion;
            dxRebuildList();
            if (!dxIdx(dxSel) && dxLN) dxSel = dxList[0];
            dxScr = 1; dxListFix();
            int p0 = dxIdx(dxSel); dxScr = p0 > DX_LIST_ROWS / 2 ? p0 - DX_LIST_ROWS / 2 : 1; dxListFix();
        }
        if (!dxLN) return;
        int prev = dxSel, pos = dxIdx(dxSel);
        if (!pos) pos = 1;
        if ((rep & KEY_DOWN) && pos >= dxLN) pos = 0;                 /* one step past either end wraps around */
        if ((rep & KEY_UP) && pos <= 1) pos = dxLN + 1;
        if (rep & KEY_DOWN) pos++;
        if (rep & KEY_UP) pos--;
        if (rep & KEY_RIGHT) pos += 10;
        if (rep & KEY_LEFT) pos -= 10;
        if (pos < 1) pos = 1;
        if (pos > dxLN) pos = dxLN;
        dxSel = dxList[pos - 1];
        if (dxSel != prev) dxSlot = 0;
        if (pos < dxScr) dxScr = pos;
        if (pos >= dxScr + DX_LIST_ROWS) dxScr = pos - DX_LIST_ROWS + 1;
        if (down & KEY_A) { dxDetail = 1; dxPage = 0; dxPgScr = 0; dxCur = 0; dxSecInit = 0; dxBuild(); }
        return;
    }
    if (down & KEY_SELECT) { dxGo(5, 0); return; }
    if ((down & KEY_Y) && dxSlotN[dxSel] > 0) dxSlot++;
    int pp = dxPage, rb = 0;
    if (dxFlat) { if (down & KEY_R) dxSecJump(1); if (down & KEY_L) dxSecJump(-1); }
    if (!dxFlat) {
    }
    if ((down & KEY_X) && (dxFlat ? dxCurSec() == 7 : dxPage == 7)) { dxSortMode = !dxSortMode; if (!dxFlat) { dxPgScr = 0; dxCur = 0; } rb = 1; }
    if (dxPage != pp) { dxPgScr = 0; dxCur = 0; rb = 1; }
    if (rb) dxBuild();
    dxRowsMove(rep);
    if (down & KEY_A) { dxRowAct(); return; }
    if (down & KEY_B) {
        if (dxFromSave) { dxFromSave = 0; dxOpen = 0; infoOpen = 1; return; }
        if (dxSP) dxPop(); else { dxDetail = 0; dxListFix(); }
    }
}

#include "oak.h"
/* what the app gives Professor Oak's Challenge: names, the Pokedex flags, the save's boxes and party, the game version */
static const char *oakHookName(int sp) { const char *n = dexNameOf(sp); return n ? n : "?"; }
static int oakHookCaught(int sp) { return dxCaught(sp); }
static int oakHookTid(void) { return svGen ? (int)rd16(svGen + 0x74) : -1; }
static int oakHookVerGet(void) { return dxMyVer >= 1 && dxMyVer <= 2 ? dxMyVer - 1 : -1; }
static void oakHookVerSet(int i) { dxMyVer = i + 1; dxMarksSave(); }
static void oakNote(OakScan *sc, const Mon *m) {
    if (m->egg || m->species < 1 || m->species > 493) return;
    int sp = m->species;
    if (sc->own[sp] < 250) sc->own[sp]++;
    if (m->gender < 2) sc->gen[sp] |= (unsigned char)(1 << m->gender);
    if (sp == 201) {                                   /* Unown: the letter comes from the personality value */
        unsigned long p = m->pid;
        sc->frm[sp] |= 1ul << ((((p & 0x3000000ul) >> 18) | ((p & 0x30000ul) >> 12) | ((p & 0x300ul) >> 6) | (p & 3ul)) % 28);
    }
}
static void oakHookScan(OakScan *sc) {
    if (!svGen) return;
    int n = svGen[0x94]; if (n > 6) n = 6;
    for (int i = 0; i != n; i++) { Mon m; if (pk4Decode(svGen + 0x98 + 236 * i, 1, &m)) oakNote(sc, &m); }
    if (svBoxOk && svSto) for (int b = 0; b != 18; b++) for (int sl = 0; sl != 30; sl++) { Mon m; if (pk4Decode(svSto + b * 0x1000 + sl * 136, 0, &m)) oakNote(sc, &m); }
}

/* ---------- HOME hub (START) ---------- */
#define HOME_ROWS 11
#define HOME_Y0 26
#define HOME_PITCH 34
#define HOME_VIS 6
static int homeScr = 0;   /* first row shown: the list scrolls */
static void homeFollow(void) {
    if (homeRow < homeScr) homeScr = homeRow;
    if (homeRow >= homeScr + HOME_VIS) homeScr = homeRow - HOME_VIS + 1;
    if (homeScr < 0) homeScr = 0;
}
static const char *const homeName[HOME_ROWS] = { "Pokedex", "Move Dex", "Ability Dex", "Encounter map", "Daily and weekly events", "Music explorer", "Game save tools", "Companion tools", "Settings and backup", "Professor Oak's Challenge", "Exit app" };
static const char *const homeSub[HOME_ROWS] = { "every Pokemon: stats, moves, evolutions, where to find them", "every move: type, power, who learns it", "every ability and who has it", "Town Map with wild Pokemon", "what is on today and this week (tick them off)",
    "the game's own songs and jingles", "save info, Pokewalker, Hall of Fame, filters", "contests, Safari Zone, breeding, items, moves", "sound, import, export and backup", "track a self-imposed Pokemon challenge", "close the app" };

static void drawHomeTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    T(8, 1, 0.7f, cText, "HOME");
    TR(392, 5, 0.5f, cText, "v" APP_VERSION);
    TC(200, 30, 0.75f, cGold, "HeartGold and SoulSilver");
    TC(200, 56, 0.75f, cGold, "Companion");
    TC(200, 88, 0.38f, cDim, "Pokedex  -  map  -  events  -  music  -  save tools");
    if (svGen) {
        char name[24];
        g4text(svGen + 0x64, 8, name, sizeof(name));
        int jn = 0, kn = 0, se, ca;
        for (int i = 0; i != 8; i++) { jn += (svGen[0x7E] >> i) & 1; kn += (svGen[0x83] >> i) & 1; }
        dexCounts(1, 493, &se, &ca);
        TC(200, 110, 0.55f, cText, "%s", name);
        TC(200, 136, 0.42f, cText, "Play time %u:%02u   Badges %d + %d   Dex %d", rd16(svGen + 0x86), svGen[0x88], jn, kn, ca);
        char a[64], b[96];
        storyNext(a, sizeof(a), b, sizeof(b));
        TC(200, 168, 0.4f, cGold, "Next: %s", a);
        TC(200, 186, 0.36f, cDim, "%s", b);
    } else {
        TC(200, 120, 0.42f, cDim, "No game save loaded.");
        TC(200, 140, 0.38f, cDim, "Game save info > read the cartridge, or turn on auto-import.");
    }
}

/* top screen of Settings and backup: what the app is, and a one-glance look at the loaded save */
/* ----- Sync with phone: what this app shares (Pokedex marks, Pokewalker caught marks, the Today and This week
   ticks, the Pokewalker planner (unlocked courses, wishlist, settings), and to read only: the Story list, its
   suggested next step, Recommended next actions and the watts log; plus the data files the phone asks for). The change times of the marks are kept in dexmarks.time and
   walker.time next to dexmarks.cfg and save.bin (phStamp in phonesend.h). ----- */
#define MARK_TIME SAVE_DIR "/dexmarks.time"
static void phStampMarks(void) { phStamp(DX_MARKS, 0, 1, 3, MARK_TIME, dxMark + 1, 493); }
#ifndef PH_NOTE
#define PH_NOTE 8       /* a line of text in a list, not a tick */
#endif
#define PH_STORY_DET 256
/* appends a, then b with the Story screen's line breaks ('|') as spaces */
static void phCat(char *d, const char *a, const char *b) {
    size_t n = strlen(d);
    while (*a && n + 1 < PH_STORY_DET) d[n++] = *a++;
    for (; *b && n + 1 < PH_STORY_DET; b++) d[n++] = *b == '|' ? ' ' : *b;
    d[n] = 0;
}
/* the Story screen's event list (ticked from the save; the phone cannot change these) and the next step */
static void phStoryLists(PhBuf *b, PhItem *it) {
    int n = (int)(sizeof(storyList) / sizeof(storyList[0])), k = 0;
    char (*det)[PH_STORY_DET] = (char (*)[PH_STORY_DET])calloc((size_t)n, PH_STORY_DET);
    if (!det) { b->bad = 1; return; }
    for (int i = 0; i != n; i++) {
        const StoryEnt *e = &storyList[i];
        if (e->k == 'S') { it[k++] = (PhItem){ 0, 0, PH_HEADER, 0, e->n, "" }; continue; }
        if (e->k == 'M') { it[k++] = (PhItem){ 0, 0, PH_NOTE | PH_LOCKED, 0, e->n, "" }; continue; }
        int kn, d = storyDone(e, &kn);
        char *t = det[i];
        if (!kn) phCat(t, "The save does not record this one.\n", "");
        if (e->w[0]) { phCat(t, "Where: ", e->w); phCat(t, "\n", ""); }
        if (e->rq[0]) { phCat(t, "Needs first: ", e->rq); phCat(t, "\n", ""); }
        if (e->ht[0]) phCat(t, "How: ", e->ht);
        size_t l = strlen(t);
        if (l && t[l - 1] == '\n') t[l - 1] = 0;
        it[k++] = (PhItem){ phKey(e->n, 0), (unsigned char)(kn && d), (unsigned char)(PH_LOCKED | (kn && d ? PH_AUTO : 0)), 0, e->n, t };
    }
    phSyncList(b, "story", "Story", it, k);
    char na[64], nb[96];
    storyNext(na, sizeof na, nb, sizeof nb);
    PhItem nx = { 1, 0, PH_NOTE | PH_LOCKED, 0, na, nb };
    phSyncList(b, "next", "Suggested next step", &nx, 1);
    free(det);
}
/* The Today and This week pages' ticks. A row is done when the save says so, flipped by a manual tick (gDone);
   the phone gets "done" and sends back "done", turned into the manual tick again here. Keys carry the day (Today)
   or the week (This week), so yesterday's ticks never come back. Change times: ticks.time (key, time pairs). */
#define TICK_TIME SAVE_DIR "/ticks.time"
#define PH_NKT 256
#define PH_TKMAX 200
static unsigned long phKTk[PH_NKT], phKTt[PH_NKT];
static int phKTn = -1;
static unsigned long phLe32(const unsigned char *b) { return (unsigned long)b[0] | (unsigned long)b[1] << 8 | (unsigned long)b[2] << 16 | (unsigned long)b[3] << 24; }
static void phKTLoad(void) {
    if (phKTn >= 0) return;
    phKTn = 0;
    FILE *f = fopen(TICK_TIME, "rb");
    if (!f) return;
    unsigned char r[8];
    while (phKTn < PH_NKT && fread(r, 1, 8, f) == 8) { phKTk[phKTn] = phLe32(r); phKTt[phKTn++] = phLe32(r + 4); }
    fclose(f);
}
static void phKTSave(void) {
    phKTLoad();                                         /* (an answer can be applied before anything was read) */
    FILE *f = fopen(TICK_TIME, "wb");
    if (!f) return;
    for (int i = 0; i != phKTn; i++) {
        unsigned char r[8];
        for (int j = 0; j != 4; j++) { r[j] = (unsigned char)(phKTk[i] >> (8 * j)); r[4 + j] = (unsigned char)(phKTt[i] >> (8 * j)); }
        fwrite(r, 1, 8, f);
    }
    fclose(f);
}
static unsigned long phKTGet(unsigned long k) {
    phKTLoad();
    for (int i = 0; i != phKTn; i++) if (phKTk[i] == k) return phKTt[i];
    return 0;
}
static void phKTSet(unsigned long k, unsigned long t) {
    phKTLoad();
    int at = -1, old = 0;
    for (int i = 0; i != phKTn; i++) { if (phKTk[i] == k) { at = i; break; } if (phKTt[i] < phKTt[old]) old = i; }
    if (at < 0) at = phKTn < PH_NKT ? phKTn++ : old;     /* full: the oldest goes */
    phKTk[at] = k; phKTt[at] = t;
}
static int phWeekNo(void) { time_t t = time(NULL); struct tm *lt = localtime(&t); return tdToday() - (lt ? lt->tm_wday : 0); }
static unsigned long phDayKey(unsigned k) { return ((unsigned long)k ^ ((unsigned long)(unsigned)tdToday() * 0x9E3779B1ul)) & 0xFFFFFFFFul; }
static unsigned long phWeekKey(unsigned k) { return ((unsigned long)k ^ ((unsigned long)(unsigned)phWeekNo() * 0x85EBCA77ul)) & 0xFFFFFFFFul; }
/* called by tdToggle / twToggle: a tick changed on the 3DS now */
static void phTickStamp(int week, unsigned k) { phKTSet(week ? phWeekKey(k) : phDayKey(k), phNowSec()); phKTSave(); }
/* "name\1where" as the label and "Where: where" */
static void phSplit(const char *tx, char *lab, char *det) {
    const char *w = strchr(tx, '\1');
    size_t n = w ? (size_t)(w - tx) : strlen(tx);
    if (n > 79) n = 79;
    memcpy(lab, tx, n); lab[n] = 0;
    det[0] = 0;
    if (w && w[1]) phCat(det, "Where: ", w + 1);
}
/* the save flag of a ~events row (the This week page shares today's rows with the Today page) */
static int phEvFlag(const char *tx) {
    int ev = gFind("~events");
    if (ev < 0) return 0;
    const unsigned char *q = gBin + gp[ev].off, *qe = q + gp[ev].size;
    while (q + 4 <= qe) {
        const char *qt = (const char *)q + 4;
        if (q[0] == 0 && !strcmp(qt, tx)) return q[2] | (q[3] << 8);
        q += 4 + strlen(qt) + 1;
    }
    return 0;
}
static int phWday(void) { time_t t = time(NULL); struct tm *lt = localtime(&t); return lt ? lt->tm_wday % 7 : 0; }
/* walks today's rows of the Today page: fn(key, the row's tick key, save flag, text) for each row with a tick */
typedef void (*PhRowFn)(unsigned long key, unsigned k, int flag, const char *tx, void *ctx);
static void phTodayRows(PhRowFn fn, void *ctx) {
    int ev = gBin ? gFind("~events") : -1, wd = phWday();
    if (ev < 0) return;
    const unsigned char *p = gBin + gp[ev].off, *end = p + gp[ev].size;
    while (p + 4 <= end) {
        const char *tx = (const char *)p + 4;
        int st = p[0], dm = p[1], fl = p[2] | (p[3] << 8);
        p += 4 + strlen(tx) + 1;
        if (st == 0 && tx[0] && ((dm >> wd) & 1)) { unsigned k = tdHash(tx); fn(phDayKey(k), k, fl, tx, ctx); }
    }
}
/* the This week page: fn for each row of the other days (today's rows are ticked on the Today page) */
static void phWeekRows(PhRowFn fn, void *ctx) {
    int wk = gBin ? gFind("This week") : -1, wd = phWday();
    if (wk < 0) return;
    const unsigned char *p = gBin + gp[wk].off, *end = p + gp[wk].size;
    char head[40] = "";
    while (p + 4 <= end) {
        const char *tx = (const char *)p + 4;
        int st = p[0], fl = p[2] | (p[3] << 8);
        p += 4 + strlen(tx) + 1;
        if (st == 1) snprintf(head, sizeof head, "%s", tx);
        else if (st == 0 && tx[0] && head[0] && strcasecmp(head, gDayName[wd])) {
            char kb[200];
            snprintf(kb, sizeof kb, "%s|%s", head, tx);
            unsigned k = tdHash(kb);
            fn(phWeekKey(k), k, fl, tx, ctx);
        }
    }
}
static void phTickLists(PhBuf *b, PhItem *it) {
    char (*lab)[80] = (char (*)[80])calloc(PH_TKMAX, 80);
    char (*det)[PH_STORY_DET] = (char (*)[PH_STORY_DET])calloc(PH_TKMAX, PH_STORY_DET);
    if (!lab || !det) { free(lab); free(det); b->bad = 1; return; }
    static const char *const mn[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    int wd = phWday(), n = 0;
    char title[48];
    snprintf(title, sizeof title, "Today: %s, %s %d", gDayName[wd], mn[lt ? lt->tm_mon % 12 : 0], lt ? lt->tm_mday : 1);
    toolLoad(); tdLoad(); twLoad();
    /* Today: the rows of today's weekday, with the notes under them added to their detail */
    int ev = gBin ? gFind("~events") : -1;
    if (ev >= 0) {
        const unsigned char *p = gBin + gp[ev].off, *end = p + gp[ev].size;
        int last = -1, notes = 0;
        while (p + 4 <= end && n < PH_TKMAX) {
            const char *tx = (const char *)p + 4;
            int st = p[0], dm = p[1], fl = p[2] | (p[3] << 8);
            p += 4 + strlen(tx) + 1;
            if (!((dm >> wd) & 1) || !tx[0]) continue;
            if (st == 0) {
                unsigned k = tdHash(tx);
                unsigned long key = phDayKey(k);
                phSplit(tx, lab[n], det[n]);
                it[n] = (PhItem){ key, (unsigned char)(gFlagSet((unsigned)fl) ^ tdHas(k)), 0, phKTGet(key), lab[n], det[n] };
                last = n++; notes = 0;
            } else if (st == 1) {
                snprintf(lab[n], 80, "%s", tx);
                it[n] = (PhItem){ 0, 0, PH_HEADER, 0, lab[n], "" };
                n++; last = -1;
            } else if (last >= 0) {
                const char *t = tx;
                while (*t == ' ') t++;
                phCat(det[last], notes++ ? " " : det[last][0] ? "\n" : "", t);
            }
        }
    }
    phSyncList(b, "today", title, it, n);
    /* This week: each day's heading, then its rows; today's rows show here too but tick on the Today list */
    n = 0;
    int wk = gBin ? gFind("This week") : -1;
    if (wk >= 0) {
        const unsigned char *p = gBin + gp[wk].off, *end = p + gp[wk].size;
        char head[40] = "";
        int isToday = 0;
        while (p + 4 <= end && n < PH_TKMAX) {
            const char *tx = (const char *)p + 4;
            int st = p[0], fl = p[2] | (p[3] << 8);
            p += 4 + strlen(tx) + 1;
            if (st == 1) {
                snprintf(head, sizeof head, "%s", tx);
                isToday = !strcasecmp(head, gDayName[wd]);
                snprintf(lab[n], 80, "%s%s", tx, isToday ? " (today)" : "");
                it[n] = (PhItem){ 0, 0, PH_HEADER, 0, lab[n], "" };
                n++;
            } else if (st == 0 && tx[0] && head[0]) {
                char kb[200];
                snprintf(kb, sizeof kb, "%s|%s", head, tx);
                unsigned k = tdHash(kb);
                unsigned long key = phWeekKey(k);
                phSplit(tx, lab[n], det[n]);
                if (isToday) {
                    phCat(det[n], det[n][0] ? "\n" : "", "Today's row: tick it on the Today list.");
                    it[n] = (PhItem){ key, (unsigned char)(gFlagSet((unsigned)phEvFlag(tx)) ^ tdHas(tdHash(tx))), PH_LOCKED, 0, lab[n], det[n] };
                } else {
                    it[n] = (PhItem){ key, (unsigned char)(gFlagSet((unsigned)fl) ^ twHas(k)), 0, phKTGet(key), lab[n], det[n] };
                }
                n++;
            }
        }
    }
    phSyncList(b, "week", "This week", it, n);
    free(lab); free(det);
}
/* the phone's answer for one Today or This week row */
typedef struct { unsigned long key, time; int want, hit; } PhTickAns;
static void phSetKey(unsigned *a, int *n, int cap, unsigned k, int on) {
    for (int i = 0; i != *n; i++) if (a[i] == k) { if (!on) a[i] = a[--*n]; return; }
    if (on && *n < cap) a[(*n)++] = k;
}
static void phTodayAns(unsigned long key, unsigned k, int flag, const char *tx, void *ctx) {
    PhTickAns *a = (PhTickAns *)ctx;
    (void)tx;
    if (key != a->key || a->hit) return;
    phSetKey(tdKey, &tdN, 96, k, a->want ^ gFlagSet((unsigned)flag));
    if (a->time) phKTSet(key, a->time);
    a->hit = 1;
}
static void phWeekAns(unsigned long key, unsigned k, int flag, const char *tx, void *ctx) {
    PhTickAns *a = (PhTickAns *)ctx;
    (void)tx;
    if (key != a->key || a->hit) return;
    phSetKey(twKey, &twN, 160, k, a->want ^ gFlagSet((unsigned)flag));
    if (a->time) phKTSet(key, a->time);
    a->hit = 1;
}
/* Data files for the phone: game data made from the user's own cartridge (romfs) and tables of this app.
   Every sync lists them with their CRC-32 (list "data", one note row per file: key = file number, label = name,
   detail = CRC in hex). The phone answers with list "need": key = file number, value 2, for the files it lacks
   or that changed; phone apps before 0.8.0 ask key 1 value 1 for the Pokedex pair. Right after the sync each
   wanted file goes in its own transfer (flag 2): "DSD1", app, file count, then per file a 16-byte name, a
   big-endian u32 size and the bytes. */
#ifndef PH_NOTE
#define PH_NOTE 8       /* a line of text in a list, not a tick */
#endif
#ifdef HAVE_OAK          /* Professor Oak's Challenge (oak.h): the data file 12, the lists "oak" and "oak.tick", and applying the phone's answer */
#define PH_OAK_DATA(id) if ((id) == 12) { PhBuf ob = { 0 }; phGenOak(&ob); if (ob.bad || !ob.n) { phBufFree(&ob); return 0; } *p = ob.b; *n = ob.n; *own = 1; return 1; }
#define PH_OAK_LISTS(b) phOakLists(b)
#define PH_OAK_APPLY(list, key, value, time) phOakApply((list), (key), (value), (time))
#define PH_OAK_END() phOakApplyEnd()
#else
#define PH_OAKL 0
#define PH_OAK_DATA(id)
#define PH_OAK_LISTS(b) ((void)0)
#define PH_OAK_APPLY(list, key, value, time) ((void)0)
#define PH_OAK_END() ((void)0)
#endif
#define PH_NDATA 14
static const char *const phDataName[PH_NDATA + 1] = { "", "pokedex.bin", "dexflv.bin", "guide.bin", "dexobt.bin",
    "walker.bin", "mapenc.bin", "dexspr.bin", "cries.bin", "townmap.t3x", "npc.bin", "trteams.bin",
    "oak.bin", "regdex.bin", "places.bin" };
static const char *phDataPath(int id) {
    switch (id) {
    case 1: return DEX_FILE;
    case 2: return DEXFLV_FILE;
    case 3: return GUIDE_FILE;
    case 4: return DEXOBT_FILE;
    case 7: return DEXSPR_FILE;
    case 8: return CRY_FILE;
    case 10: return NPC_FILE;
    case 11: return TRT_FILE;
    default: return NULL;
    }
}
static unsigned long phDataCrc[PH_NDATA + 1], phWantData = 0;
static int phDataOk[PH_NDATA + 1], phDataScanned = 0, phWantPair = 0, phDataSent = 0;
static unsigned long phCrcUp(unsigned long c, const unsigned char *d, unsigned long n) {
    static unsigned long tab[256];
    if (!tab[1]) for (unsigned long i = 0; i != 256; i++) { unsigned long x = i; for (int k = 0; k != 8; k++) x = (x & 1) ? 0xEDB88320ul ^ (x >> 1) : x >> 1; tab[i] = x; }
    while (n--) c = tab[(c ^ *d++) & 255] ^ (c >> 8);
    return c & 0xFFFFFFFFul;
}
static void phPutLStr(PhBuf *o, const char *s) {
    unsigned long l = s ? (unsigned long)strlen(s) : 0;
    if (l > 65535) l = 65535;
    phPut16(o, l); phPutBytes(o, s, l);
}
/* walker.bin: "PWK1", u8 courses, then per course its name, unlock text and advantage types, u8 Pokemon (name,
   u16 steps, u8 level, u8 group, u8 weight, moves, held item), u8 items (name, u16 steps, u8 weight).
   Strings: u16 length + bytes; numbers big-endian. */
static void phGenWalker(PhBuf *o) {
    phPutBytes(o, "PWK1", 4); phPut8(o, (unsigned long)NUM_COURSES);
    for (int c = 0; c != NUM_COURSES; c++) {
        const Course *k = &courses[c];
        phPutLStr(o, k->name); phPutLStr(o, k->unlock); phPutLStr(o, k->advTypes);
        phPut8(o, (unsigned long)k->nPokemon);
        for (int i = 0; i != k->nPokemon; i++) {
            const Entry *e = &k->pokemon[i];
            phPutLStr(o, e->name); phPut16(o, (unsigned long)e->steps); phPut8(o, (unsigned long)e->level);
            phPut8(o, (unsigned long)(unsigned char)e->group); phPut8(o, (unsigned long)e->weight);
            phPutLStr(o, e->moves); phPutLStr(o, e->held);
        }
        phPut8(o, (unsigned long)k->nItems);
        for (int i = 0; i != k->nItems; i++) {
            const Entry *e = &k->items[i];
            phPutLStr(o, e->name); phPut16(o, (unsigned long)e->steps); phPut8(o, (unsigned long)e->weight);
        }
    }
}
/* mapenc.bin: "MEN1", u16 places (name, i16 x, i16 y, u8 kind, u8 region, u16 first, u16 count), u16 encounters
   (u16 species, u8 min level, u8 max level, u8 rate, u8 method, u8 version, u8 condition, u8 area), then the name
   tables of methods, areas and conditions (u8 count + strings). */
static void phGenMapEnc(PhBuf *o) {
    phPutBytes(o, "MEN1", 4);
    phPut16(o, NUM_MAPLOC);
    for (int i = 0; i != NUM_MAPLOC; i++) {
        const MapLoc *l = &mapLoc[i];
        phPutLStr(o, l->name); phPut16(o, (unsigned long)(unsigned short)l->x); phPut16(o, (unsigned long)(unsigned short)l->y);
        phPut8(o, l->kind); phPut8(o, l->region); phPut16(o, l->first); phPut16(o, l->n);
    }
    phPut16(o, NUM_MAPENC);
    for (int i = 0; i != NUM_MAPENC; i++) {
        const MapEnc *e = &mapEnc[i];
        phPut16(o, e->sp); phPut8(o, e->lo); phPut8(o, e->hi); phPut8(o, e->rate); phPut8(o, e->method);
        phPut8(o, e->vt); phPut8(o, e->cond); phPut8(o, e->area);
    }
    int nm = (int)(sizeof mapMethodName / sizeof mapMethodName[0]), na = (int)(sizeof mapAreaName / sizeof mapAreaName[0]),
        nc = (int)(sizeof mapCondName / sizeof mapCondName[0]);
    phPut8(o, (unsigned long)nm); for (int i = 0; i != nm; i++) phPutLStr(o, mapMethodName[i]);
    phPut8(o, (unsigned long)na); for (int i = 0; i != na; i++) phPutLStr(o, mapAreaName[i]);
    phPut8(o, (unsigned long)nc); for (int i = 0; i != nc; i++) phPutLStr(o, mapCondName[i]);
}
/* regdex.bin: "REG1", u8 lists, per list: str name, u8 version mask (bit = version id: HeartGold 0, SoulSilver 1), u16 n,
   u16 species[n] (the regional number of a species is its position + 1). Strings: u16 length + bytes. */
static void phGenRegDex(PhBuf *o) {
    phPutBytes(o, "REG1", 4); phPut8(o, 1);
    phPutLStr(o, "Johto"); phPut8(o, 3); phPut16(o, 256);
    for (int i = 0; i != 256; i++) phPut16(o, dxJoSp[i]);
}
/* places.bin: "PLC1", u16 places (the same order as mapenc.bin), per place: str name; u16 trainers { u16 id, u16 event flag,
   str class, str name, str floor, u8 n, n x { u16 species, u8 level } }; u16 item balls { str item, str floor };
   u16 hidden items { str item, str floor }; u16 buildings { str name }; u8 pictures { str label, u16 w, u16 h, u16 points
   { i16 x, i16 y, u8 kind, u16 ref, str label, kind 4: str class, str name, u8 n, n x { u16 species, u8 level }; kind 6: str shop text } }.
   Strings: u16 length + bytes; numbers big-endian. */
static void phPlMons(PhBuf *o, int n, const unsigned char *lv, const unsigned short *sp) {
    phPut8(o, (unsigned long)n);
    for (int k = 0; k != n; k++) { phPut16(o, sp[k]); phPut8(o, lv[k]); }
}
static void phGenPlaces(PhBuf *o) {
    phPutBytes(o, "PLC1", 4); phPut16(o, NUM_MAPLOC);
    for (int i = 0; i != NUM_MAPLOC; i++) {
        const MapInfo *I = &mapInfo[i];
        phPutLStr(o, mapLoc[i].name);
        phPut16(o, I->tn);
        for (int k = I->t0; k != I->t0 + I->tn; k++) {
            const MapTr *t = &mapTr[k];
            phPut16(o, t->id); phPut16(o, (unsigned long)(0x550 + t->id));
            phPutLStr(o, t->cls); phPutLStr(o, t->name); phPutLStr(o, t->fl); phPlMons(o, t->n, t->lv, t->sp);
        }
        phPut16(o, I->in);
        for (int k = I->i0; k != I->i0 + I->in; k++) { phPutLStr(o, mapBall[k].name); phPutLStr(o, mapBall[k].fl); }
        phPut16(o, I->hn);
        for (int k = I->h0; k != I->h0 + I->hn; k++) { phPutLStr(o, mapHid[k].name); phPutLStr(o, mapHid[k].fl); }
        phPut16(o, I->bn);
        for (int k = I->b0; k != I->b0 + I->bn; k++) phPutLStr(o, mapBld[k]);
        phPut8(o, worldN[i]);
        for (int f = 0; f != worldN[i]; f++) {
            const WorldEnt *E = &worldEnt[worldFirst[i] + f];
            phPutLStr(o, E->lab); phPut16(o, E->w); phPut16(o, E->h); phPut16(o, E->ptn);
            for (int q = 0; q != E->ptn; q++) {
                const WorldPt *p = &worldPt[E->pt0 + q];
                int ref = p->ref;
                if (p->kind == 3) { int g = ref - 1 - (int)worldFirst[i]; ref = g >= 0 && g < worldN[i] ? g + 1 : 0; }     /* the picture it leads to, 1-based, 0 = none */
                phPut16(o, (unsigned long)(unsigned short)p->px); phPut16(o, (unsigned long)(unsigned short)p->py);
                phPut8(o, p->kind); phPut16(o, (unsigned long)ref); phPutLStr(o, p->lab);
                if (p->kind == 4) { const SpTr *t = &spTr[p->ref]; phPutLStr(o, t->cls); phPutLStr(o, t->name); phPlMons(o, t->n, t->lv, t->sp); }
                else if (p->kind == 6) phPutLStr(o, shopList[p->ref]);
            }
        }
    }
}
/* the bytes of data file id (made now for 5, 6 and 9); *own: the caller frees *p */
static int phDataGet(int id, unsigned char **p, unsigned long *n, int *own) {
    *p = NULL; *n = 0; *own = 0;
    PH_OAK_DATA(id)
    if (id == 9) { *p = (unsigned char *)townmap_t3x; *n = (unsigned long)townmap_t3x_size; return 1; }
    if (id == 5 || id == 6 || id == 13 || id == 14) {
        PhBuf b = { 0 };
        if (id == 5) phGenWalker(&b); else if (id == 13) phGenRegDex(&b); else if (id == 14) phGenPlaces(&b); else phGenMapEnc(&b);
        if (b.bad || !b.n) { phBufFree(&b); return 0; }
        *p = b.b; *n = b.n; *own = 1;
        return 1;
    }
    const char *path = phDataPath(id);
    FILE *f = path ? fopen(path, "rb") : NULL;
    if (!f) return 0;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *m = sz > 0 ? (unsigned char *)malloc((size_t)sz) : NULL;
    if (!m || fread(m, 1, (size_t)sz, f) != (size_t)sz) { fclose(f); free(m); return 0; }
    fclose(f);
    *p = m; *n = (unsigned long)sz; *own = 1;
    return 1;
}
/* CRC-32 of every data file, once per run of the app (the romfs files are read in small pieces) */
static void phDataScan(void) {
    if (phDataScanned) return;
    phDataScanned = 1;
    for (int id = 1; id <= PH_NDATA; id++) {
        const char *path = phDataPath(id);
        if (path) {
            FILE *f = fopen(path, "rb");
            if (!f) continue;
            unsigned char buf[4096];
            unsigned long c = 0xFFFFFFFFul, tot = 0;
            size_t k;
            while ((k = fread(buf, 1, sizeof buf, f)) > 0) { c = phCrcUp(c, buf, (unsigned long)k); tot += (unsigned long)k; }
            fclose(f);
            if (tot) { phDataCrc[id] = c ^ 0xFFFFFFFFul; phDataOk[id] = 1; }
        } else {
            unsigned char *p; unsigned long n; int own;
            if (phDataGet(id, &p, &n, &own)) { phDataCrc[id] = phCrcUp(0xFFFFFFFFul, p, n) ^ 0xFFFFFFFFul; phDataOk[id] = 1; if (own) free(p); }
        }
    }
}
static void phDataList(PhBuf *b, PhItem *it) {
    static char hex[PH_NDATA + 1][12];
    int k = 0;
    phDataScan();
    for (int id = 1; id <= PH_NDATA; id++) {
        if (!phDataOk[id]) continue;
        snprintf(hex[id], sizeof hex[id], "%08lx", phDataCrc[id] & 0xFFFFFFFFul);
        it[k++] = (PhItem){ (unsigned long)id, 0, PH_NOTE | PH_LOCKED, 0, phDataName[id], hex[id] };
    }
    phSyncList(b, "data", "Data files", it, k);
}
static int phPkgFile(PhBuf *o, int id) {
    unsigned char *p; unsigned long n; int own;
    if (!phDataGet(id, &p, &n, &own)) return 0;
    char nm[16];
    memset(nm, 0, sizeof nm);
    memcpy(nm, phDataName[id], strlen(phDataName[id]) < 15 ? strlen(phDataName[id]) : 15);
    phPutBytes(o, nm, 16); phPut32(o, n); phPutBytes(o, p, n);
    if (own) free(p);
    return !o->bad;
}
/* after a good sync and after each data transfer: start the next transfer the phone asked for */
static int phoneMore(void) {
    PhBuf b = { 0 };
    char nm[64];
    if (phWantPair) {                                   /* phone apps before 0.8.0 */
        phWantPair = 0;
        phPutBytes(&b, "DSD1", 4); phPut8(&b, 1); phPut8(&b, 2);
        if (!phPkgFile(&b, 1) || !phPkgFile(&b, 2)) { phBufFree(&b); statusMsg = "Synced; the Pokedex data could not be read from the app"; return 0; }
        snprintf(nm, sizeof nm, "HGSS Companion %s Pokedex data", APP_VERSION);
    } else {
        int id = 1;
        while (id <= PH_NDATA && !(phWantData & (1ul << id))) id++;
        if (id > PH_NDATA) {
            if (phDataSent) {
                snprintf(phMsg, sizeof phMsg, "Synced; %d data file%s sent to the phone", phDataSent, phDataSent == 1 ? "" : "s");
                statusMsg = phMsg;
                phDataSent = 0;
            }
            return 0;
        }
        phWantData &= ~(1ul << id);
        phPutBytes(&b, "DSD1", 4); phPut8(&b, 1); phPut8(&b, 1);
        if (!phPkgFile(&b, id)) { phBufFree(&b); return phoneMore(); }   /* not in this app: skip it */
        snprintf(nm, sizeof nm, "HGSS Companion %s %s", APP_VERSION, phDataName[id]);
        phDataSent++;
    }
    char ip[24], code[16];
    phCfgLoad(PH_CFG, ip, sizeof ip, code, sizeof code);
    struct sockaddr_in to = phS.sa;                     /* where the sync went (found on the Wi-Fi or typed) */
    phClose(&phS); phRelease(&phS);
    free(phImg); phImg = b.b;                           /* freed by phoneEnd */
    phStartSync(&phS, ip, PH_PORT, (unsigned long)phParseCode(code), 1, 2, nm, b.b, b.n, NULL, 0);
    if (phS.state == PH_FIND && to.sin_addr.s_addr) phConnectTo(&phS, (unsigned long)to.sin_addr.s_addr, ntohs(to.sin_port));
    return phBusy(&phS);
}
#define WALKER_TIME SAVE_DIR "/walker.time"
#define PH_NWALK (NUM_COURSES * MAX_POKE)
/* The Pokewalker planner on the phone: unlocked courses, the wishlist and the planner settings sync both ways
   (newest change wins); the watts log goes to the phone to read. Change times: wunlock.time, wish.time and
   wplan.time; wish.prev and wplan.prev keep the last saved values to see what changed. */
#define UNLOCK_TIME SAVE_DIR "/wunlock.time"
#define WISH_PREV SAVE_DIR "/wish.prev"
#define WISH_TIME SAVE_DIR "/wish.time"
#define PLAN_PREV SAVE_DIR "/wplan.prev"
#define PLAN_TIME SAVE_DIR "/wplan.time"
#define PH_NWISH (2 * MAX_NAMES)
#define PH_NPLAN 8
/* planner settings as bytes: watts (4, little-endian), weaken strategy, steps per stroll, steps per day, type bonus */
static void phPlanBytes(unsigned char *p) {
    for (int i = 0; i != 4; i++) p[i] = (unsigned char)((planWatts >> (8 * i)) & 255);
    p[4] = (unsigned char)planStrat; p[5] = (unsigned char)planMode; p[6] = (unsigned char)planSpd; p[7] = (unsigned char)advOn;
}
static void phPrevSave(const char *path, const unsigned char *p, int n) {
    FILE *f = fopen(path, "wb");
    if (!f) return;
    if (fwrite(p, 1, (size_t)n, f) != (size_t)n) {}
    fclose(f);
}
/* save.bin: 6 header bytes, then caught[course][slot], then unlocked[course] */
static void phStampWalker(void) {
    phStamp(SAVE_PATH, 0, 6, 1, WALKER_TIME, &caught[0][0], PH_NWALK);
    phStamp(SAVE_PATH, 0, 6 + PH_NWALK, 1, UNLOCK_TIME, unlocked, NUM_COURSES);
    phStamp(WISH_PREV, 0, 0, 1, WISH_TIME, &wish[0][0], PH_NWISH);
    phPrevSave(WISH_PREV, &wish[0][0], PH_NWISH);
    unsigned char pl[PH_NPLAN];
    phPlanBytes(pl);
    phStamp(PLAN_PREV, 0, 0, 0xFF, PLAN_TIME, pl, PH_NPLAN);
    phPrevSave(PLAN_PREV, pl, PH_NPLAN);
}
static unsigned long phNameKey(const char *what, const char *name) {
    char k[96];
    snprintf(k, sizeof k, "%s/%s", what, name);
    return phKey(k, 0);
}
static void phPlannerLists(PhBuf *b, PhItem *it) {
    unsigned long *t = (unsigned long *)calloc(PH_NWISH, sizeof *t);
    if (!t) { b->bad = 1; return; }
    int k = 0;
    phTimesLoad(UNLOCK_TIME, t, NUM_COURSES);
    for (int ci = 0; ci != NUM_COURSES; ci++) {
        int def = strncmp(courses[ci].unlock, "Default", 7) == 0;
        it[k++] = (PhItem){ phNameKey("unlock", courses[ci].name), unlocked[ci] ? 1 : 0, (unsigned char)(def ? PH_LOCKED : 0), t[ci], courses[ci].name, courses[ci].unlock };
    }
    phSyncList(b, "wunlock", "Pokewalker courses unlocked", it, k);
    phTimesLoad(WISH_TIME, t, PH_NWISH);
    k = 0;
    for (int kind = 0; kind != 2; kind++)
        for (int i = 0; i != nNames[kind]; i++)
            it[k++] = (PhItem){ phNameKey(kind == KIND_POKE ? "wish/pokemon" : "wish/item", names[kind][i]), wish[kind][i] ? 1 : 0, 0,
                                t[kind * MAX_NAMES + i], names[kind][i], kind == KIND_POKE ? "Pokemon" : "item" };
    phSyncList(b, "wish", "Pokewalker wishlist", it, k);
    static const char *const pn[PH_NPLAN] = { "watts 0", "watts 1", "watts 2", "watts 3", "weaken to HP", "steps per stroll", "steps per day", "type bonus" };
    unsigned char pl[PH_NPLAN];
    phPlanBytes(pl);
    phTimesLoad(PLAN_TIME, t, PH_NPLAN);
    for (int i = 0; i != PH_NPLAN; i++) it[i] = (PhItem){ (unsigned long)(i + 1), pl[i], 0, t[i], pn[i], "" };
    phSyncList(b, "wplan", "Pokewalker planner", it, PH_NPLAN);
    static char hl[MAX_HIST][28];
    for (int h = 0; h != nHist; h++) {
        snprintf(hl[h], sizeof hl[h], "%ld %ld", histT[h], histW[h]);
        it[h] = (PhItem){ (unsigned long)(h + 1), 0, PH_NOTE | PH_LOCKED, 0, hl[h], "" };
    }
    phSyncList(b, "whist", "Watts log", it, nHist);
    free(t);
}
/* Recommended next actions (WALKTHROUGH), worked out here from the save as the 3DS page shows it: the lines are
   built after the ones in use and taken away again, so an open guide page is not touched. */
static void phNextActions(PhBuf *b, PhItem *it) {
    static char lab[96][64], det[96][64];
    int n0 = nGl, d0 = gDynN, k = 0;
    buildNextActions();
    for (int i = n0; i < nGl && k < 96; i++) {
        const char *t = gl[i].t, *sep = strchr(t, '\1');
        size_t n = sep ? (size_t)(sep - t) : strlen(t);
        if (n > 63) n = 63;
        memcpy(lab[k], t, n); lab[k][n] = 0;
        snprintf(det[k], sizeof det[k], "%s", sep ? sep + 1 : "");
        it[k] = (PhItem){ (unsigned long)(k + 1), gl[i].st, PH_NOTE | PH_LOCKED, 0, lab[k], det[k] };
        k++;
    }
    nGl = n0; gDynN = d0;
    phSyncList(b, "page.nextact", "Recommended next actions", it, k);
}
/* a slot's key: course and Pokemon name (and which of the same pair it is), so the course list can grow */
static unsigned long phWalkerKey(int ci, int i) {
    char k[96]; int occ = 0;
    for (int j = 0; j != i; j++) occ += !strcmp(courses[ci].pokemon[j].name, courses[ci].pokemon[i].name);
    snprintf(k, sizeof k, "%s/%s", courses[ci].name, courses[ci].pokemon[i].name);
    return phKey(k, occ);
}
static int phoneBuildSync(PhBuf *b) {
    dxMarksLoad();
    int cap = NUM_COURSES * (MAX_POKE + 1) > 493 ? NUM_COURSES * (MAX_POKE + 1) : 493;
    if (cap < (int)(sizeof(storyList) / sizeof(storyList[0]))) cap = (int)(sizeof(storyList) / sizeof(storyList[0]));
    if (cap < nNames[0] + nNames[1]) cap = nNames[0] + nNames[1];
    if (cap < MAX_HIST + 96) cap = MAX_HIST + 96;
    PhItem *it = (PhItem *)calloc((size_t)cap, sizeof *it);
    unsigned long *t = (unsigned long *)calloc(PH_NWALK > 494 ? PH_NWALK : 494, sizeof *t);
    char (*det)[40] = (char (*)[40])calloc(PH_NWALK, 40);
    if (!it || !t || !det) { free(it); free(t); free(det); return 0; }
    phSyncBegin(b, 12 + PH_OAKL);
    phTimesLoad(WALKER_TIME, t, PH_NWALK);
    int k = 0;
    for (int ci = 0; ci != NUM_COURSES; ci++) {
        it[k++] = (PhItem){ 0, 0, PH_HEADER, 0, courses[ci].name, courses[ci].unlock };
        for (int i = 0; i != courses[ci].nPokemon && i != MAX_POKE; i++) {
            const Entry *e = &courses[ci].pokemon[i];
            snprintf(det[ci * MAX_POKE + i], 40, "Lv %d, group %c, from %d steps", e->level, e->group, e->steps);
            it[k++] = (PhItem){ phWalkerKey(ci, i), caught[ci][i] ? 1 : 0, 0, t[ci * MAX_POKE + i], e->name, det[ci * MAX_POKE + i] };
        }
    }
    phSyncList(b, "walker", "Pokewalker courses", it, k);
    phTimesLoad(MARK_TIME, t + 1, 493);
    for (int sp = 1; sp <= 493; sp++) it[sp - 1] = (PhItem){ (unsigned long)sp, (unsigned char)(dxMark[sp] & 3), 0, t[sp], "", "" };
    phSyncList(b, "dexmark", "Pokedex marks", it, 493);
    phStoryLists(b, it);
    phTickLists(b, it);
    PH_OAK_LISTS(b);
    phDataList(b, it);
    phPlannerLists(b, it);
    phNextActions(b, it);
    free(it); free(t); free(det);
    return !b->bad;
}
typedef struct { unsigned long *mt, *wt, *ut, *st, *pt; int ticks, plan; unsigned char pl[PH_NPLAN]; } PhApplyCtx;
static void phoneApplyItem(const char *list, unsigned long key, unsigned value, unsigned long time, void *ctx) {
    PhApplyCtx *c = (PhApplyCtx *)ctx;
    PH_OAK_APPLY(list, key, value, time);
    if (!strcmp(list, "dexmark") && key >= 1 && key <= 493) { dxMark[key] = (u8)(value & 3); c->mt[key] = time; }
    else if (!strcmp(list, "need")) {
        if (key == 1 && value == 1) phWantPair = 1;
        else if (key >= 1 && key <= PH_NDATA) phWantData |= 1ul << key;
    }
    else if (!strcmp(list, "today") || !strcmp(list, "week")) {
        PhTickAns a = { key, time, (int)(value & 1), 0 };
        if (list[0] == 't') phTodayRows(phTodayAns, &a); else phWeekRows(phWeekAns, &a);
        c->ticks |= a.hit;
    }
    else if (!strcmp(list, "wunlock")) {
        for (int ci = 0; ci != NUM_COURSES; ci++)
            if (phNameKey("unlock", courses[ci].name) == key) {
                if (strncmp(courses[ci].unlock, "Default", 7)) { unlocked[ci] = (unsigned char)(value & 1); c->ut[ci] = time; }
                return;
            }
    }
    else if (!strcmp(list, "wish")) {
        for (int kind = 0; kind != 2; kind++)
            for (int i = 0; i != nNames[kind]; i++)
                if (phNameKey(kind == KIND_POKE ? "wish/pokemon" : "wish/item", names[kind][i]) == key) {
                    wish[kind][i] = (unsigned char)(value & 1); c->st[kind * MAX_NAMES + i] = time; return;
                }
    }
    else if (!strcmp(list, "wplan") && key >= 1 && key <= PH_NPLAN) { c->pl[key - 1] = (unsigned char)value; c->pt[key - 1] = time; c->plan = 1; }
    else if (!strcmp(list, "walker")) {
        for (int ci = 0; ci != NUM_COURSES; ci++)
            for (int i = 0; i != courses[ci].nPokemon && i != MAX_POKE; i++)
                if (phWalkerKey(ci, i) == key) { caught[ci][i] = (unsigned char)(value & 1); c->wt[ci * MAX_POKE + i] = time; return; }
    }
}
static int phoneApplySync(const unsigned char *p, unsigned long n) {
    dxMarksLoad();
    toolLoad(); tdLoad(); twLoad();
    phWantPair = 0; phWantData = 0; phDataSent = 0;
    PhApplyCtx c;
    c.ticks = 0; c.plan = 0;
    phPlanBytes(c.pl);
    c.mt = (unsigned long *)calloc(494, sizeof *c.mt);
    c.wt = (unsigned long *)calloc(PH_NWALK, sizeof *c.wt);
    c.ut = (unsigned long *)calloc(NUM_COURSES, sizeof *c.ut);
    c.st = (unsigned long *)calloc(PH_NWISH, sizeof *c.st);
    c.pt = (unsigned long *)calloc(PH_NPLAN, sizeof *c.pt);
    int r = -1;
    if (c.mt && c.wt && c.ut && c.st && c.pt) {
        phTimesLoad(MARK_TIME, c.mt + 1, 493);
        phTimesLoad(WALKER_TIME, c.wt, PH_NWALK);
        phTimesLoad(UNLOCK_TIME, c.ut, NUM_COURSES);
        phTimesLoad(WISH_TIME, c.st, PH_NWISH);
        phTimesLoad(PLAN_TIME, c.pt, PH_NPLAN);
        r = phSyncRead(p, n, phoneApplyItem, &c);
        if (r == 0 && c.plan) {                         /* the planner settings from the phone, checked as loadGame does */
            long w = (long)c.pl[0] | ((long)c.pl[1] << 8) | ((long)c.pl[2] << 16) | ((long)c.pl[3] << 24);
            if (w >= 0 && w <= 9999999) planWatts = w;
            if (c.pl[4] < 4) planStrat = c.pl[4];
            if (c.pl[5] < 7) planMode = c.pl[5];
            if (c.pl[6] <= 50) planSpd = c.pl[6];
            advOn = c.pl[7] ? 1 : 0;
        }
        if (r == 0) {
            const char *keep = statusMsg;
            dxMarksSave(); saveGame();                  /* these stamp what changed with the time of now ... */
            statusMsg = keep;                           /* (saveGame says "Saved") */
            phTimesSave(MARK_TIME, c.mt + 1, 493);      /* ... so the merged times are written after them */
            phTimesSave(WALKER_TIME, c.wt, PH_NWALK);
            phTimesSave(UNLOCK_TIME, c.ut, NUM_COURSES);
            phTimesSave(WISH_TIME, c.st, PH_NWISH);
            phTimesSave(PLAN_TIME, c.pt, PH_NPLAN);
            if (c.ticks) { tdSave(); twSave(); phKTSave(); }
            rebuildWish();
            rebuildVis();
        }
    }
    free(c.mt); free(c.wt); free(c.ut); free(c.st); free(c.pt);
    PH_OAK_END();
    return r;
}

static void drawMenuTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    T(8, 1, 0.7f, cText, "SETTINGS AND BACKUP");
    TC(200, 32, 0.6f, cGold, "HeartGold and SoulSilver Companion");
    if (menuRow == MENU_PHONE) phoneHelpTop();
    else {
        TC(200, 56, 0.38f, cText, "A companion for Pokemon HeartGold and SoulSilver:");
        TC(200, 72, 0.38f, cText, "Pokedex, encounter map, daily events, music,");
        TC(200, 88, 0.38f, cText, "walkthrough, save info and Pokewalker planning.");
        TC(200, 108, 0.36f, cDim, "Read your cartridge or import a save to see your own game.");
    }
    if (svGen) {
        char name[24];
        g4text(svGen + 0x64, 8, name, sizeof(name));
        int jn = 0, kn = 0, se, ca;
        for (int i = 0; i != 8; i++) { jn += (svGen[0x7E] >> i) & 1; kn += (svGen[0x83] >> i) & 1; }
        dexCounts(1, 493, &se, &ca);
        int np = svGen[0x94] > 6 ? 6 : svGen[0x94];
        C2D_DrawRectSolid(40, 134, Z_PANEL, 320, 70, cPanel);
        TC(200, 138, 0.5f, cText, "%s", name);
        TC(200, 160, 0.4f, cText, "Play time %u:%02u   Party %d", rd16(svGen + 0x86), svGen[0x88], np);
        TC(200, 178, 0.4f, cText, "Badges %d Johto + %d Kanto   Dex %d seen %d caught", jn, kn, se, ca);
    } else {
        TC(200, 160, 0.4f, cDim, "No game save loaded yet.");
    }
}

static void drawHomeBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "MENU");
    homeFollow();
    for (int v = 0; v != HOME_VIS; v++) {
        int r = homeScr + v;
        if (r >= HOME_ROWS) break;
        float y = (float)(HOME_Y0 + v * HOME_PITCH);
        C2D_DrawRectSolid(2, y, Z_ROW, 306, 32, r == homeRow ? cCursor : cPanel);
        TF(10, y + 1, 0.55f, 292, cText, "%s", homeName[r]);
        TF(10, y + 18, 0.34f, 292, cDim, "%s", homeSub[r]);
    }
    if (HOME_ROWS > HOME_VIS) {
        float h = 204.0f * (float)HOME_VIS / (float)HOME_ROWS, y0 = (float)HOME_Y0 + 204.0f * (float)homeScr / (float)HOME_ROWS;
        C2D_DrawRectSolid(313, y0, Z_MARK, 4, h, cDim);
    }
    TF(6, 229, 0.32f, 308, cGC, "%s", statusMsg);
}

static void homeAct(int r) {
    switch (r) {
    case 0: homeOpen = 0; dxOpenScreen(); break;
    case 1: homeOpen = 0; dxOpenScreen(); if (dxBin) { dxHomeRet = 1; dxAux = 1; dxAuxId = 0; dxCur = 0; dxPgScr = 0; dxBuildAux(); } break;
    case 2: homeOpen = 0; dxOpenScreen(); if (dxBin) { dxHomeRet = 1; dxAux = 3; dxAuxId = 0; dxCur = 0; dxPgScr = 0; dxBuildAux(); } break;
    case 3: homeOpen = 0; mapOpen = 1; mapOv = 1; mapBuild(); break;
    case 4: homeOpen = 0; toolOpenScreen(1); break;
    case 5: homeOpen = 0; musOpenScreen(); break;
    case 6: homeOpen = 0; infoOpen = 1; infoSec = 6; infoMenu = 1; infoMenuRow = 0; storyDet = 0; infoDetail = 0; infoWp = 0; infoCur = infoScr = 0; infoBuild(); break;
    case 7: homeOpen = 0; toolOpenScreen(0); break;
    case 8: homeOpen = 0; menuOpen = 1; menuRow = 0; menuHome = 1; break;
    case 9: homeOpen = 0; oakOpenScreen(); break;
    default: quitReq = 1; break;
    }
}

static void homeInput(u32 down, u32 rep) {
    if ((rep & KEY_DOWN) && homeRow < HOME_ROWS - 1) homeRow++;     /* the main menu stops at its first and last row */
    if ((rep & KEY_UP) && homeRow > 0) homeRow--;
    if (down & KEY_A) homeAct(homeRow);
    if (down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        if (t.py >= HOME_Y0 && t.py < HOME_Y0 + HOME_VIS * HOME_PITCH && homeScr + (t.py - HOME_Y0) / HOME_PITCH < HOME_ROWS) { homeRow = homeScr + (t.py - HOME_Y0) / HOME_PITCH; homeAct(homeRow); }
    }
    if (down & KEY_B) { /* HOME is the top level: B does nothing */ }
}

/* reads the cartridge at launch (or right after the first-launch question); stays quiet when there is none */
static void startupSync(void) {
    ledDefer = 1;
    syncCart();
    ledDefer = 0;
    if (statusMsg == syncMsg && strncmp(syncMsg, "Synced", 6) == 0) {
        snprintf(toastA, sizeof toastA, "Cartridge save data loaded");
        snprintf(toastB, sizeof toastB, "%s", syncMsg);
    } else if (svGen) {
        snprintf(toastA, sizeof toastA, "Cartridge not read");
        snprintf(toastB, sizeof toastB, "Showing the last saved copy of your game data");
    }
    toastT = toastA[0] ? 360 : 0;
    if (strcmp(statusMsg, "No cartridge in the slot") == 0) statusMsg = "";
}
/* first launch: ask once whether to import the save automatically */
static void drawFirstTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    T(8, 1, 0.7f, cText, "WELCOME");
    TC(200, 44, 0.75f, cGold, "HeartGold and SoulSilver");
    TC(200, 72, 0.75f, cGold, "Companion");
    TC(200, 116, 0.4f, cText, "Pokedex, encounter map, daily events, music,");
    TC(200, 134, 0.4f, cText, "walkthrough, save info and Pokewalker planning.");
    TC(200, 170, 0.4f, cGC, "This app never writes anything to your save.");
    TC(200, 188, 0.36f, cDim, "It only reads it.");
}
static void drawFirstBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "AUTO-IMPORT");
    TC(160, 36, 0.46f, cText, "Detect and import your save");
    TC(160, 56, 0.46f, cText, "automatically?");
    TC(160, 82, 0.34f, cDim, "When the app starts it reads the game cartridge");
    TC(160, 96, 0.34f, cDim, "in the slot (if there is one) and loads your save.");
    TC(160, 116, 0.34f, cGC, "Nothing is ever written to the save.");
    C2D_DrawRectSolid(10, 142, Z_ROW, 142 , 40, cCursor);
    C2D_DrawRectSolid(166, 142, Z_ROW, 142, 40, cPanel);
    TC(81, 153, 0.42f, cText, "A: Yes, import");
    TC(237, 153, 0.42f, cText, "B: No, I'll do it");
    TC(160, 196, 0.34f, cDim, "You can change this any time in Settings and backup.");
}
static void firstAnswer(int yes) {
    autoSync = yes ? 1 : 0;
    autoSave();
    firstOpen = 0;
    if (yes) startupSync();
}
static void firstInput(u32 down) {
    if (down & (KEY_A | KEY_Y)) firstAnswer(1);
    else if (down & (KEY_B | KEY_X)) firstAnswer(0);
    else if (down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        if (t.py >= 142 && t.py < 182) firstAnswer(t.px < 160);
    }
}

int main(void) {
    gfxInitDefault();
    romfsInit();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    topT = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    botT = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    tbuf = C2D_TextBufNew(8192);
    initColors();
    filtOpen = 0; quitReq = 0;

    pokeSheet = C2D_SpriteSheetLoadFromMem(pokemon_t3x, pokemon_t3x_size);
    itemSheet = C2D_SpriteSheetLoadFromMem(items_t3x, items_t3x_size);
    sheetsOk = (pokeSheet != NULL && itemSheet != NULL);
    if (sheetsOk) {
        pokeBase = C2D_SpriteSheetGetImage(pokeSheet, 0);
        itemBase = C2D_SpriteSheetGetImage(itemSheet, 0);
        C3D_TexSetFilter(pokeBase.tex, GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetFilter(itemBase.tex, GPU_NEAREST, GPU_NEAREST);
    }

    strollSheet = C2D_SpriteSheetLoadFromMem(stroll_t3x, stroll_t3x_size);   /* every Gen 1-4 species, normal + shiny */
    if (strollSheet) {
        strollBase = C2D_SpriteSheetGetImage(strollSheet, 0);
        C3D_TexSetFilter(strollBase.tex, GPU_LINEAR, GPU_LINEAR);
        strollOk = 1;
    }
    wpSheet = C2D_SpriteSheetLoadFromMem(wallpaper_t3x, wallpaper_t3x_size);
    if (wpSheet) { wpImg = C2D_SpriteSheetGetImage(wpSheet, 0); wpOk = wpImg.tex != NULL; }
    tmSheet = C2D_SpriteSheetLoadFromMem(townmap_t3x, townmap_t3x_size);
    if (tmSheet) { tmImg = C2D_SpriteSheetGetImage(tmSheet, 0); tmOk = tmImg.tex != NULL; }
    iaSheet = C2D_SpriteSheetLoadFromMem(itemall_t3x, itemall_t3x_size);
    if (iaSheet) {
        iaBase = C2D_SpriteSheetGetImage(iaSheet, 0);
        C3D_TexSetFilter(iaBase.tex, GPU_LINEAR, GPU_LINEAR);
        iaOk = 1;
    }

    volLoad();
    soundInit();
    buildNames();
    loadGame();
    svLoad();
    musicInit();
    buildCaps();
    rebuildVis();
    rebuildWish();
    planCacheLoad();
    autoLoad();
    cryLoadCfg();
    if (autoSync) startupSync();
    else if (svGen && !firstOpen) {
        snprintf(toastA, sizeof toastA, "Saved game data loaded");
        snprintf(toastB, sizeof toastB, "From the last cartridge sync (auto-import is off)");
        toastT = 360;
    }

#ifndef NO_HOME_START
    homeOpen = 1;
#endif
    int prevSelected = -1;

    while (aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown();
        u32 rep  = repeatKeys(down, hidKeysHeld());
        if (phoneTick(down)) down = rep = 0;     /* sending the save to the phone: only B (cancel) */
        { static int lastTh = -9; int k = themeEff(); if (k != lastTh) { lastTh = k; initColors(); } }

        if (down & KEY_START) {                 /* START opens / closes the HOME hub */
            if (homeOpen) { }
            else if (mapOpen || infoOpen || dxOpen || filtOpen || menuOpen || logOpen || musOpen || toolOpen || oakOpen) {
                if (musOpen) musCloseScreen();
                toolOpen = 0; evRet = evDet = storyDet = 0; dxOpen = 0; dxFromSave = 0; dxSave = 0; dxAux = 0; dxSP = 0; dxHomeRet = 0; infoMenu = 0; extRet = pwRet = toolRet = 0;
                mapOpen = infoOpen = filtOpen = menuOpen = logOpen = oakOpen = 0; menuHome = 0; homeOpen = 1;
            } else { pwRet = 0; homeOpen = 1; homeRow = 0; }
        }
        if (quitReq) break;

        if (down & KEY_B)                         playSound(SND_BACK);
        else if (down & (KEY_A | KEY_X | KEY_Y | KEY_L | KEY_R | KEY_SELECT | KEY_TOUCH))
                                                  playSound(SND_OK);
        else if (rep & ((mapOpen && mapDetail) ? (KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT) : (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)))
                                                  playSound(SND_MOVE);   /* on the map picture the circle pad only pans */

        if (firstOpen) { firstInput(down); goto synced; }
        if (homeOpen) { homeInput(down, rep); goto synced; }
        if (mapOpen) { mapInput(down, rep); goto synced; }
        if (toolOpen) { toolInput(down, rep); goto synced; }
        if (oakOpen) { oakInput(down, rep); goto synced; }
        if (musOpen) { if (musOk && !mThr) musService(); if (musOk && musAuto && musEnded && musCur >= 0 && !(mPl->cPos < mPl->cN)) musAdvance(); musInput(down, rep); goto synced; }
        if (infoOpen) { infoInput(down, rep); goto synced; }
        if (dxOpen) { dexInput(down, rep); goto synced; }
        if (filtOpen) { filtInput(down, rep); goto synced; }
        if (menuOpen || logOpen) { menuInput(down, rep); goto synced; }

        buildRows();
        int bWasDetail = inDetail;

        /* X: type-match bonus on every tab */
        if ((down & KEY_X) && tab == TAB_COURSES) { toggleBonus(); saveGame(); }
        if ((down & KEY_X) && (tab == TAB_ITEMS || tab == TAB_POKEMON)) {
            sortMode = (sortMode + 1) % 3;
            rebuildVis();
            hitCur = 0; hitScroll = 0;
        }

        if (tab == TAB_COURSES) {
            if (down & KEY_SELECT) showMoves = !showMoves;

            if (!inDetail) {
                /* Course list */
                if (rep & KEY_DOWN)  selected = (selected + 1) % NUM_COURSES;
                if (rep & KEY_UP)    selected = (selected + NUM_COURSES - 1) % NUM_COURSES;
                if (rep & KEY_RIGHT) thrIdx++;
                if (rep & KEY_LEFT)  thrIdx--;
                if (down & KEY_A)    inDetail = 1;
                if (down & KEY_Y) {
                    unlocked[selected] = !unlocked[selected];
                    saveGame();
                }
            } else {
                /* Inside a course */
                int row = (cursor >= 0 && cursor < nRows) ? rowIdx[cursor] : -1;
                if (rep & KEY_DOWN)  cursor++;
                if (rep & KEY_UP)    cursor--;
                if (rep & KEY_RIGHT) thrIdx++;
                if (rep & KEY_LEFT)  thrIdx--;
                if ((down & KEY_A) && row >= 0) {
                    caught[selected][row] = !caught[selected][row];
                    saveGame();
                }
                if ((down & KEY_Y) && row >= 0) {
                    toggleSeen(selected, row);
                    saveGame();
                }
                if (down & KEY_B) { endVisit(); saveGame(); inDetail = 0; }
            }
        } else if (tab == TAB_PLAN) {
            if (rep & KEY_DOWN) planRow = (planRow + 1) % 4;
            if (rep & KEY_UP)   planRow = (planRow + 3) % 4;
            int dir = ((rep & KEY_RIGHT) ? 1 : 0) - ((rep & KEY_LEFT) ? 1 : 0);
            if (dir) {
                if (planRow == 0) {
                    planWatts += dir * wattSteps[wattStepIdx];
                    if (planWatts < 0) planWatts = 0;
                    if (planWatts > 9999999) planWatts = 9999999;
                } else if (planRow == 1) planStrat = clampi(planStrat + dir, 0, 3);
                else if (planRow == 2)   planMode  = clampi(planMode + dir, 0, 6);
                else                     planSpd   = clampi(planSpd + dir, 0, 50);
                planDirty = 1;
            }
            if (down & KEY_SELECT) wattStepIdx = (wattStepIdx + 1) % 5;
            if (planDirty && !(hidKeysHeld() & (KEY_LEFT | KEY_RIGHT))) { histLog(); saveGame(); planDirty = 0; }
        } else if (tab == TAB_NEXT) {
            if (nSug) {
                if (rep & KEY_DOWN) selN = (selN + 1) % nSug;
                if (rep & KEY_UP)   selN = (selN + nSug - 1) % nSug;
                if (down & KEY_A)   { selected = sug[selN].ci; setTab(TAB_COURSES); inDetail = 1; }
            }
        } else if (tab == TAB_WISH) {
            if (down & KEY_SELECT) {
                onlyUnlocked = !onlyUnlocked;
                rebuildVis();
                hitCur = 0; hitScroll = 0;
                inDetail = 0;
            }
            if (!inDetail) {
                if ((rep & KEY_DOWN) && wishN)  { selW = (selW + 1) % wishN;             hitCur = 0; }
                if ((rep & KEY_UP) && wishN)    { selW = (selW + wishN - 1) % wishN;     hitCur = 0; }
                if (rep & KEY_RIGHT)            { selW += 10; hitCur = 0; }
                if (rep & KEY_LEFT)             { selW -= 10; hitCur = 0; }
                if ((down & KEY_A) && wishN)    inDetail = 1;
                if ((down & KEY_Y) && wishN) {
                    toggleWish(wishK[selW], names[wishK[selW]][wishIdx[selW]]);
                    rebuildWish();
                    saveGame();
                }
            } else {
                if ((rep & KEY_DOWN) && nHits) hitCur = (hitCur + 1) % nHits;
                if ((rep & KEY_UP) && nHits)   hitCur = (hitCur + nHits - 1) % nHits;
                if (rep & KEY_RIGHT) capIdx++;
                if (rep & KEY_LEFT)  capIdx--;
                if ((down & KEY_Y) && wishN) {
                    toggleWish(wishK[selW], names[wishK[selW]][wishIdx[selW]]);
                    rebuildWish();
                    saveGame();
                    inDetail = 0;
                }
                if (down & KEY_B) inDetail = 0;
            }
        } else {
            int k = tab - 1;
            if (down & KEY_SELECT) {
                onlyUnlocked = !onlyUnlocked;
                rebuildVis();
                hitCur = 0; hitScroll = 0;
                inDetail = 0;
            }
            if (!inDetail) {
                if (rep & KEY_DOWN)  { sel2[k] = nVis[k] ? (sel2[k] + 1) % nVis[k] : 0; hitCur = 0; }
                if (rep & KEY_UP)    { sel2[k] = nVis[k] ? (sel2[k] + nVis[k] - 1) % nVis[k] : 0; hitCur = 0; }
                if (rep & KEY_RIGHT) { sel2[k] += 10; hitCur = 0; }
                if (rep & KEY_LEFT)  { sel2[k] -= 10; hitCur = 0; }
                if ((down & KEY_A) && nVis[k]) inDetail = 1;
                if ((down & KEY_Y) && nVis[k]) {
                    toggleWish(k, names[k][vis[k][sel2[k]]]);
                    rebuildWish();
                    saveGame();
                }
            } else {
                if ((rep & KEY_DOWN) && nHits) hitCur = (hitCur + 1) % nHits;
                if ((rep & KEY_UP) && nHits)   hitCur = (hitCur + nHits - 1) % nHits;
                if (rep & KEY_RIGHT) capIdx++;
                if (rep & KEY_LEFT)  capIdx--;
                if ((down & KEY_A) && k == KIND_POKE && hitCur >= 0 && hitCur < nHits) {
                    const Hit *h = &hits[hitCur];
                    if (h->idx < MAX_POKE) {
                        caught[h->ci][h->idx] = !caught[h->ci][h->idx];
                        saveGame();
                    }
                }
                if ((down & KEY_Y) && nVis[k]) {
                    toggleWish(k, names[k][vis[k][sel2[k]]]);
                    rebuildWish();
                    saveGame();
                }
                if (down & KEY_B) { inDetail = 0; rebuildVis(); }
            }
        }

        if ((down & KEY_B) && !bWasDetail) {   /* B on a Pokewalker page goes back to Game save tools (or the HOME menu) */
            if (pwRet) { pwRet = 0; infoOpen = 1; infoMenu = 0; infoSec = 5; infoScr = infoCur = 0; infoBuild(); }
            else { homeOpen = 1; homeRow = 0; }
        }

        if (down & KEY_TOUCH) {
            touchPosition t;
            hidTouchRead(&t);
            if (t.py < 24) {
                if (t.px < 2 + NUM_TABS * 46) setTab(clampi(t.px / 46, 0, NUM_TABS - 1));
            } else if (t.py >= 200 && t.py < 215) {
                if (tab == TAB_ITEMS || tab == TAB_PLAN || tab == TAB_NEXT) {
                    menuOpen = 1; menuRow = 0;
                } else if (tab == TAB_POKEMON && t.px >= 100 && t.px < 178) {
                    actLocked();
                } else if (t.px < (tab == TAB_POKEMON ? 100 : 162)) {
                    actCaught();
                } else if (tab == TAB_POKEMON && t.px < 264) {
                    actDex();
                } else {
                    menuOpen = 1; menuRow = 0;
                }
            } else if (tab == TAB_PLAN && t.py >= 28 && t.py < 192) {
                planRow = (t.py - 28) / 41;
                if (planRow > 3) planRow = 3;
            } else if (tab == TAB_NEXT && t.py >= LIST_Y && t.py < LIST_Y + LIST_ROWS * LIST_H) {
                int idx = scrN + (t.py - LIST_Y) / LIST_H;
                if (idx >= 0 && idx < nSug) {
                    if (idx == selN) { selected = sug[selN].ci; setTab(TAB_COURSES); inDetail = 1; }
                    else selN = idx;
                }
            } else if (t.py >= LIST_Y && t.py < LIST_Y + LIST_ROWS * LIST_H) {
                int row = (t.py - LIST_Y) / LIST_H;
                if (tab == TAB_COURSES && !inDetail) {
                    int idx = scroll + row;
                    if (idx >= 0 && idx < NUM_COURSES) {
                        if (idx == selected) inDetail = 1;
                        else selected = idx;
                    }
                } else if (tab == TAB_WISH) {
                    int idx = scrW + row;
                    if (idx >= 0 && idx < wishN) {
                        if (idx == selW && !inDetail) inDetail = 1;
                        else { selW = idx; inDetail = 0; hitCur = 0; }
                    }
                } else if (tab == TAB_ITEMS || tab == TAB_POKEMON) {
                    int k = tab - 1;
                    int idx = scr2[k] + row;
                    if (idx >= 0 && idx < nVis[k]) {
                        if (idx == sel2[k] && !inDetail) inDetail = 1;
                        else { sel2[k] = idx; inDetail = 0; hitCur = 0; }
                    }
                }
            }
        }

synced:
        /* ---- clamp / sync ---- */
        selected = clampi(selected, 0, NUM_COURSES - 1);
        if (selected != prevSelected) {
            buildThresholds(&courses[selected]);       /* step count resets to the first value */
            prevSelected = selected;
            cursor = 0;
        }
        buildRows();
        if (nRows) {
            if (cursor < 0) cursor = nRows - 1;
            if (cursor >= nRows) cursor = 0;
        } else {
            cursor = 0;
        }
        thrIdx = clampi(thrIdx, 0, nThr - 1);
        capIdx = clampi(capIdx, 0, nCap - 1);
        for (int k = 0; k != 2; k++) {
            sel2[k] = clampi(sel2[k], 0, nVis[k] ? nVis[k] - 1 : 0);
            if (sel2[k] < scr2[k]) scr2[k] = sel2[k];
            if (sel2[k] >= scr2[k] + LIST_ROWS) scr2[k] = sel2[k] - LIST_ROWS + 1;
        }
        selW = clampi(selW, 0, wishN ? wishN - 1 : 0);
        if (selW < scrW) scrW = selW;
        if (selW >= scrW + LIST_ROWS) scrW = selW - LIST_ROWS + 1;
        if (selected < scroll) scroll = selected;
        if (selected >= scroll + LIST_ROWS) scroll = selected - LIST_ROWS + 1;
        if (tab != TAB_COURSES) {
            buildHits();
            if (hitCur >= nHits) hitCur = nHits ? nHits - 1 : 0;
            if (hitCur < 0) hitCur = 0;
        }

        if (planCacheDirty && planStep(0) == 0) planCacheSave();
        if (tab == TAB_PLAN) planStep(2);
        if (sortMode && (tab == TAB_ITEMS || tab == TAB_POKEMON)) costStep(1);
        if (tab == TAB_NEXT) { planStep(2); buildNext(); }

        if (ledWait > 0 && --ledWait == 0) ledFlash();

        /* ---- draw ---- */
        C2D_TextBufClear(tbuf);
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        if (firstOpen) drawFirstTop();
        else if (homeOpen) drawHomeTop();
        else if (mapOpen) drawMapTop();
        else if (toolOpen) drawToolTop();
        else if (musOpen) drawMusTop();
        else if (oakOpen) drawOakTop();
        else if (infoOpen) drawInfoTop();
        else if (dxOpen) drawDexTop();
        else if (menuOpen) drawMenuTop();
        else if (tab == TAB_COURSES) drawTopCourse();
        else if (tab == TAB_PLAN) drawTopPlan();
        else if (tab == TAB_NEXT) drawTopNext();
        else                    drawTopSearch();
        drawBottom();
        if (toastT > 0) {
            if ((down & (KEY_A | KEY_B | KEY_TOUCH)) && toastT < 330) toastT = 0;
            else {
                toastT--;
                C2D_SceneBegin(topT); curScrW = 400;
                C2D_DrawRectSolid(20, 196, Z_TOP, 360, 36, cDark);
                C2D_DrawRectSolid(20, 196, Z_TOP + 0.01f, 360, 2, cGreen);
                txZ = Z_TOP + 0.05f;
                TC(200, 201, 0.42f, cText, "%s", toastA);
                TC(200, 216, 0.32f, cDim, "%s", toastB);
                txZ = Z_FG;
            }
        }
        C3D_FrameEnd(0);
        cryFrame();
    }

    if (musOpen) musCloseScreen();
    cryExit();
    soundExit();
    C2D_TextBufDelete(tbuf);
    if (pokeSheet) C2D_SpriteSheetFree(pokeSheet);
    if (itemSheet) C2D_SpriteSheetFree(itemSheet);
    svFree();
    for (int i = 0; i != 8; i++) if (hrSheet[i]) C2D_SpriteSheetFree(hrSheet[i]);
    if (strollSheet) C2D_SpriteSheetFree(strollSheet);
    if (iaSheet) C2D_SpriteSheetFree(iaSheet);
    if (wpSheet) C2D_SpriteSheetFree(wpSheet);
    if (tmSheet) C2D_SpriteSheetFree(tmSheet);
    if (dgSheet) C2D_SpriteSheetFree(dgSheet);
    phoneEnd();
    C2D_Fini();
    C3D_Fini();
    romfsExit();
    if (ledOk == 1) mcuHwcExit();
    gfxExit();
    return 0;
}
