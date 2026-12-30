#include "game.h"
#include "catalog_data.h"
#include "captured_levels.h"
#include <string.h>
#include <stddef.h>
#define SAVE_VERSION 5u
#define CASH_LIMIT 999999999u
// Names are only those supplied in the user's spreadsheet. For other levels
// the UI explicitly labels them as unnamed test opponents, not original NPCs.
typedef struct { uint8_t level; const char *name; } Enemy;
static const Enemy named[]={
 {1,"Крыса"},{1,"Зомби"},{1,"Имитатор"},{2,"Матёрый Крыс"},{2,"Зомби"},{2,"Имитатор"},
 {3,"Скелет"},{3,"Зомби"},{3,"Имитатор"},{4,"Злобный Скелет"}
};
#define NAMED_COUNT (sizeof(named)/sizeof(named[0]))
unsigned game_enemy_count(void){return NAMED_COUNT+24;}
unsigned game_enemy_level(unsigned id){if(id<NAMED_COUNT)return named[id].level;if(id<game_enemy_count())return 5+id-NAMED_COUNT;return 0;}
const char *game_enemy_ru(unsigned id){return id<NAMED_COUNT?named[id].name:NULL;}
static unsigned min_u(unsigned a,unsigned b){return a<b?a:b;}
static uint32_t add_cash(uint32_t a,uint32_t b){return a>CASH_LIMIT-b?CASH_LIMIT:a+b;}
void game_init(GameSave *s,uint32_t seed){
 memset(s,0,sizeof(*s));s->version=SAVE_VERSION;s->level=START_LEVEL;s->hp=START_HP;s->money=START_CASH_BRONZE;s->rng=seed?seed:1;
}
bool game_owned(const GameSave *s,unsigned i){return i<104&&(s->owned[i/8]&(1u<<(i%8)));}
bool game_worn(const GameSave *s,unsigned i){
 return i<104&&s->equipment[ELDOR_ITEMS[i].slot_index]==i+1;
}
unsigned game_owned_count(const GameSave *s){unsigned n=0;for(unsigned i=0;i<104;i++)if(game_owned(s,i))n++;return n;}
int game_owned_at(const GameSave *s,unsigned index){for(unsigned i=0;i<104;i++)if(game_owned(s,i)){if(!index)return (int)i;index--;}return -1;}
unsigned game_max_hp(const GameSave *s){
 unsigned hp=player_base_hp(s->level);
 for(unsigned i=0;i<8;i++)if(s->equipment[i]&&s->equipment[i]<=104)hp+=ELDOR_ITEMS[s->equipment[i]-1].hp;
 return hp;
}
unsigned game_damage(const GameSave *s){
 unsigned d=player_base_damage(s->level);
 for(unsigned i=0;i<8;i++)if(s->equipment[i]&&s->equipment[i]<=104)d+=ELDOR_ITEMS[s->equipment[i]-1].damage;
 return d;
}
bool game_valid(const GameSave *s){
 if(!s||s->version!=SAVE_VERSION||s->level<1||s->level>50||s->money>CASH_LIMIT||!s->rng)return false;
 const EldorLevelData *l=&ELDOR_LEVEL_DATA[s->level-1];
 if(s->xp<l->exp_min||s->xp>l->exp_max||(s->level<50&&s->xp==l->exp_max))return false;
 for(unsigned i=0;i<8;i++){
  unsigned e=s->equipment[i];
  if(e&&(!game_owned(s,e-1)||ELDOR_ITEMS[e-1].slot_index!=i||ELDOR_ITEMS[e-1].required_level>s->level))return false;
 }
 if(s->hp>game_max_hp(s))return false;
 if(!s->opponent)return s->enemy_hp==0;
 MonsterStat m;
 return s->hp>0&&monster_stat(game_enemy_level(s->opponent-1),&m)&&s->enemy_hp>0&&s->enemy_hp<=m.hp;
}
GameStatus game_buy(GameSave*s,unsigned i){
 if(s->opponent)return GAME_BUSY;
 if(i>=104)return GAME_INVALID;
 const EldorItemData *t=&ELDOR_ITEMS[i];
 if(s->level<t->required_level)return GAME_LOCKED;
 if(game_owned(s,i))return GAME_OWNED;
 if(s->money<t->price)return GAME_POOR;
 s->money-=t->price;s->owned[i/8]|=1u<<(i%8);return GAME_OK;
}
GameStatus game_equip(GameSave*s,unsigned i){
 if(s->opponent)return GAME_BUSY;
 if(!game_owned(s,i))return GAME_MISSING;
 const EldorItemData *t=&ELDOR_ITEMS[i];
 if(s->level<t->required_level)return GAME_LOCKED;
 s->equipment[t->slot_index]=game_worn(s,i)?0:(uint8_t)(i+1);
 // Changing equipment changes max HP and damage, not current HP. This
 // avoids healing by repeated equipment swaps. Removing gear clamps HP.
 s->hp=(uint16_t)min_u(s->hp,game_max_hp(s));
 return GAME_OK;
}
GameStatus game_begin(GameSave*s,unsigned enemy_id){
 if(s->opponent)return GAME_BUSY;
 if(!s->hp)return GAME_DEAD;
 MonsterStat m;if(!monster_stat(game_enemy_level(enemy_id),&m))return GAME_INVALID;
 s->opponent=(uint8_t)(enemy_id+1);s->enemy_hp=m.hp;return GAME_OK;
}
static unsigned roll100(GameSave*s){
 uint32_t x=s->rng;x^=x<<13;x^=x>>17;x^=x<<5;s->rng=x?x:1;return s->rng%100u;
}
static HitResult roll_hit(GameSave*s,unsigned b,unsigned d){
 unsigned r=roll100(s);
 if(r<b)return BLOCK;
 if(r<b+d)return DODGE;
 return HIT;
}
static void end_fight(GameSave*s){s->opponent=0;s->enemy_hp=0;}
Turn game_attack(GameSave*s){
 Turn t={0};if(!s->opponent||!s->hp)return t;
 unsigned enemy=s->opponent-1,level=game_enemy_level(enemy);MonsterStat m;
 if(!monster_stat(level,&m))return t;
 t.player_hit=roll_hit(s,MONSTER_BLOCK_PERCENT,MONSTER_DODGE_PERCENT);
 t.player_damage=t.player_hit==HIT?(uint16_t)min_u(game_damage(s),s->enemy_hp):0;
 s->enemy_hp-=t.player_damage;
 if(!s->enemy_hp){
  Reward r;reward_for_win(s->level,level,game_enemy_ru(enemy),&r);end_fight(s);
  t.won=true;t.xp=r.xp;t.bronze=r.bronze;s->money=add_cash(s->money,r.bronze);
  if(s->victories<UINT32_MAX)s->victories++;
  uint32_t target=s->xp+r.xp,cap=ELDOR_LEVEL_DATA[49].exp_max;s->xp=target>cap?cap:target;
  while(s->level<50&&s->xp>=ELDOR_LEVEL_DATA[s->level-1].exp_max){
   s->level++;t.levels_gained++;s->hp=(uint16_t)min_u(game_max_hp(s),s->hp+20);
   uint32_t b=transition_reward(s->level);s->money=add_cash(s->money,b);t.level_bonus+=b;
  }
  return t;
 }
 t.enemy_hit=roll_hit(s,PLAYER_BLOCK_PERCENT,PLAYER_DODGE_PERCENT);
 t.enemy_damage=t.enemy_hit==HIT?(uint16_t)min_u(m.damage,s->hp):0;
 s->hp-=t.enemy_damage;
 if(!s->hp){t.lost=true;end_fight(s);}
 return t;
}
void game_retreat(GameSave*s){end_fight(s);}
void game_test_restore(GameSave*s){if(!s->opponent)s->hp=(uint16_t)game_max_hp(s);}
