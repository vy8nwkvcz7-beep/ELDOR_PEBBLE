// Offline balancing chosen with the owner: exact supplied facts + separately marked estimates.
#ifndef ELDOR_BALANCE_H
#define ELDOR_BALANCE_H
#include <stdint.h>
#include <stdbool.h>
enum { BRONZE_PER_SILVER=100, BRONZE_PER_GOLD=10000, START_LEVEL=1, START_HP=100, START_DAMAGE=10, START_CASH_BRONZE=6000,
       MONSTER_BLOCK_PERCENT=2, MONSTER_DODGE_PERCENT=2, PLAYER_BLOCK_PERCENT=2, PLAYER_DODGE_PERCENT=4 };
typedef struct { uint16_t hp, damage; int16_t defense; } MonsterStat;
typedef struct { uint32_t xp, bronze; bool exact_named_observation; } Reward;
typedef struct { uint32_t gold; uint8_t silver, bronze; } Coins;
// False if given level has no supplied monster stats. Defense is zero (only block and dodge).
bool monster_stat(unsigned level, MonsterStat *stat);
// Owner-confirmed progression: +20 maximum HP and +2 damage per attained level.
uint16_t player_base_hp(unsigned level);
uint16_t player_base_damage(unsigned level);
uint32_t transition_reward(unsigned attained_level);
// Generic model for a monster if specific name/level observation is absent.
// UTF-8 name may be NULL. Returns false outside supported player/monster levels.
bool reward_for_win(unsigned player_level,unsigned monster_level,const char *monster_name,Reward *reward);
// Confirmed by owner: successful block absorbs the entire incoming hit.
uint32_t damage_after_block(uint32_t incoming_damage,bool blocked);
Coins split_coins(uint32_t bronze);
#endif
