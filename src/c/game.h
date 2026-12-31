#ifndef TEST_GAME_H
#define TEST_GAME_H
#include "balance.h"
#define GAME_ITEMS 104
#define GAME_SCROLLS 16
#define GAME_SHOP_SCROLLS 12 /* the other four, the archmage's, are only won */
#define GAME_CLOAKS 4
#define GAME_ELIXIRS 19
#define GAME_SHOP_ELIXIRS 11 /* health and the two weaker of every other kind */
#define GAME_ELIXIR_KINDS 4 /* those that last */
#define GAME_ELIXIR_SECONDS 3600u
#define GAME_LOOT 6
#define GAME_COMBOS 30
#define GAME_COMBO_MAX 9
#define GAME_TURN_SECONDS 30
enum { MOB_ZOMBIE=28, MOB_MIMIC=29, MOB_COUNT=30 }; /* 0..27: the bestiary, level = id+1 */
enum { NO_SCROLL=-1, NO_STRIKE=0, ZONE_UP=1, ZONE_MIDDLE, ZONE_DOWN };
typedef struct {
 uint32_t version, xp, money, rng, victories;
 uint16_t hp, enemy_hp;
 uint8_t level, opponent, equipment[8], owned[13]; /* item id+1; 104 bits owned */
 /* since version 6; everything above is laid out as in version 5 */
 uint8_t scrolls[GAME_SCROLLS];
 uint8_t trail_length, trail[GAME_COMBO_MAX]; /* our latest strikes, for the super strikes */
 uint32_t combo_seed, combo_known, clock;
 uint16_t bleeding[3], poison[5], burning[4]; /* what the enemy still has to suffer */
 uint8_t hint; /* the super strike shown in a fight, from one; 0: none */
 uint8_t cloak, cloaks; /* the one worn, from one; one bit for each we have */
 /* since version 7 */
 uint32_t effect_end[GAME_ELIXIR_KINDS]; /* when it wears off */
 uint8_t effect[GAME_ELIXIR_KINDS]; /* the elixir at work, from one; 0: none */
 uint8_t elixirs[GAME_ELIXIRS], rest_part; /* rest_part: hundredths of a health point */
} GameSave;
typedef enum { GAME_OK, GAME_LOCKED, GAME_POOR, GAME_OWNED, GAME_MISSING, GAME_DEAD, GAME_BUSY, GAME_INVALID, GAME_FULL, GAME_WEAKER } GameStatus;
typedef enum { HIT, BLOCK, DODGE } HitResult;
typedef enum { FX_NONE, FX_HEAL, FX_POISON, FX_FIRE, FX_LIGHTNING } ScrollKind;
typedef enum { CLOAK_POWER, CLOAK_FIRE, CLOAK_BLOOD, CLOAK_VAMPIRE } CloakKind;
typedef struct { ScrollKind kind; uint16_t power; uint8_t ticks, tick; uint16_t price; } ScrollData;
typedef enum { ELIXIR_REST, ELIXIR_POWER, ELIXIR_STAMINA, ELIXIR_STONE, ELIXIR_HEALTH } ElixirKind;
typedef struct { ElixirKind kind; uint8_t power, level; uint16_t price; } ElixirData; /* power: points of health, else percent */
typedef struct { uint8_t length, zone[GAME_COMBO_MAX]; } Combo;
typedef struct { uint8_t percent; uint16_t damage, heal; uint8_t bleeding[3]; } ComboEffect;
/* One thing seen on the screen: a scroll, a blow, or damage that comes without a blow. */
typedef enum { EVENT_SCROLL, EVENT_STRIKE, EVENT_AILMENT } EventKind;
typedef struct {
 uint8_t kind, mine, zone, outcome, fx, combo; /* combo: number from one, 0: an ordinary strike */
 bool cloak; /* our cloak has done its work */
 bool fresh; /* this super strike has just been discovered */
 uint16_t damage, heal, hp, enemy_hp; /* health after it */
} Event;
enum { LOOT_SCROLL=0, LOOT_CLOAK=GAME_SCROLLS, LOOT_ELIXIR=GAME_SCROLLS+GAME_CLOAKS };
typedef struct {
 Event event[4];
 uint8_t events, levels_gained;
 uint32_t xp, bronze, level_bonus;
 uint8_t loot[GAME_LOOT], loots; /* what the enemy has dropped: LOOT_... + number */
 bool won, lost;
} Round;
extern const ScrollData game_scrolls[GAME_SCROLLS];
extern const ElixirData game_elixirs[GAME_ELIXIRS];
extern const uint8_t game_shop_elixirs[GAME_SHOP_ELIXIRS];
extern const ComboEffect game_combo_effects[GAME_COMBOS];
void game_init(GameSave *s,uint32_t seed);
bool game_load(GameSave *s,const void *data,int size); /* also takes saves of versions 5 and 6 */
bool game_valid(const GameSave *s);
unsigned game_max_hp(const GameSave *s);
unsigned game_damage(const GameSave *s);
bool game_owned(const GameSave *s,unsigned item);
bool game_worn(const GameSave *s,unsigned item);
unsigned game_owned_count(const GameSave *s);
int game_owned_at(const GameSave *s,unsigned index);
unsigned game_scroll_kinds(const GameSave *s);
int game_scroll_at(const GameSave *s,unsigned index);
GameStatus game_buy(GameSave *s,unsigned item);
GameStatus game_buy_scroll(GameSave *s,unsigned scroll);
GameStatus game_buy_elixir(GameSave *s,unsigned elixir);
GameStatus game_drink(GameSave *s,unsigned elixir,uint32_t now);
unsigned game_elixir_kinds(const GameSave *s);
int game_elixir_at(const GameSave *s,unsigned index);
unsigned game_effect(const GameSave *s,ElixirKind kind); /* percent */
uint32_t game_effect_left(const GameSave *s,uint32_t now); /* seconds of the one that ends first, 0: none */
GameStatus game_equip(GameSave *s,unsigned item);
bool game_cloak_owned(const GameSave *s,unsigned cloak);
void game_wear_cloak(GameSave *s,unsigned cloak); /* or takes it off */
unsigned game_combo_done(const GameSave *s,const Combo *c); /* its first strikes we have just made */
unsigned game_enemy_level(const GameSave *s,unsigned id);
MonsterStat game_enemy(const GameSave *s,unsigned id); /* zombie and mimic are as strong as we are */
const char *game_enemy_ru(unsigned id);
GameStatus game_begin(GameSave *s,unsigned enemy_id);
/* A whole turn: the scroll if any, our strike, the answer, bleeding and the like. */
Round game_round(GameSave *s,int zone,int scroll);
void game_combo(uint32_t seed,Combo out[GAME_COMBOS]);
/* Time goes by: out of a fight health comes back by a point a second, elixirs wear off. */
void game_rest(GameSave *s,uint32_t now);
void game_test_restore(GameSave *s);
#endif
