#ifndef TEST_GAME_H
#define TEST_GAME_H
#include "balance.h"
typedef struct {
 uint32_t version, xp, money, rng, victories;
 uint16_t hp, enemy_hp;
 uint8_t level, opponent, equipment[8], owned[13]; /* item id+1; 104 bits owned */
} GameSave;
typedef enum { GAME_OK, GAME_LOCKED, GAME_POOR, GAME_OWNED, GAME_MISSING, GAME_DEAD, GAME_BUSY, GAME_INVALID } GameStatus;
typedef enum { HIT, BLOCK, DODGE } HitResult;
typedef struct {
 HitResult player_hit, enemy_hit;
 uint16_t player_damage,enemy_damage;
 uint32_t xp,bronze,level_bonus;
 uint8_t levels_gained;
 bool won,lost;
} Turn;
void game_init(GameSave *s,uint32_t seed);
bool game_valid(const GameSave *s);
unsigned game_max_hp(const GameSave *s);
unsigned game_damage(const GameSave *s);
bool game_owned(const GameSave *s,unsigned item);
bool game_worn(const GameSave *s,unsigned item);
unsigned game_owned_count(const GameSave *s);
int game_owned_at(const GameSave *s,unsigned index);
GameStatus game_buy(GameSave *s,unsigned item);
GameStatus game_equip(GameSave *s,unsigned item);
unsigned game_enemy_level(unsigned id);
const char *game_enemy_ru(unsigned id);
unsigned game_enemy_count(void);
GameStatus game_begin(GameSave *s,unsigned enemy_id);
Turn game_attack(GameSave *s);
void game_retreat(GameSave *s);
void game_test_restore(GameSave *s);
#endif
