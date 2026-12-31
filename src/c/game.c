#include "game.h"
#define CATALOG_WITHOUT_NAMES
#define SHARED_TABLES /* main.c reads them too */
#include "catalog_data.h"
#include "captured_levels.h"
#include <string.h>
#include <stddef.h>
#define SAVE_VERSION 7u
#define SAVE_V6_SIZE offsetof(GameSave,effect_end)
#define SAVE_V5_SIZE offsetof(GameSave,scrolls) /* 47 of its 48 bytes, the last was padding */
#define CASH_LIMIT 999999999u
/* The bestiary as the server lists it. */
static const char *const names[MOB_COUNT]={
 "Крыса","Матёрый Крыс","Скелет","Злобный Скелет","Ящер","Красный Ящер","Каменный Голем","Ледяной Голем",
 "Механойд солдат","Механойд страж","Минотавр","Минотавр палач","Орк разведчик","Орк воин","Орк шаман","Лич",
 "Верховный Лич","Темный страж","Темный рыцарь","Зорг","Грифон","Боевой зорг","Боевой грифон","Гидра",
 "Болотная гидра","Пещерная гидра","Зеленый Дракон","Красный Дракон","Зомби","Имитатор"
};
/* Prices and powers of the shop's scrolls as recorded from the server, in bronze. */
const ScrollData game_scrolls[GAME_SCROLLS]={
 {FX_HEAL,50,0,0,170},{FX_HEAL,100,0,0,400},{FX_HEAL,200,0,0,1000},
 {FX_POISON,0,2,3,15},{FX_POISON,0,3,4,40},{FX_POISON,0,4,6,100},
 {FX_FIRE,10,0,0,20},{FX_FIRE,20,2,2,60},{FX_FIRE,40,3,3,180},
 {FX_LIGHTNING,20,0,0,50},{FX_LIGHTNING,50,2,4,150},{FX_LIGHTNING,100,3,6,450},
 {FX_HEAL,400,0,0,0},{FX_POISON,0,5,10,0},{FX_FIRE,80,4,5,0},{FX_LIGHTNING,200,4,10,0}
};
/* As the server's shop lists them: price, power, level. The strong and the mighty ones are only won
   and the server never told their power: 15% of the strong stamina is seen on a character (415 to
   477), the rest goes on in the same steps. */
const ElixirData game_elixirs[GAME_ELIXIRS]={
 {ELIXIR_HEALTH,10,1,20},{ELIXIR_HEALTH,20,1,50},{ELIXIR_HEALTH,50,1,150},
 {ELIXIR_REST,25,1,500},{ELIXIR_REST,50,5,1000},{ELIXIR_REST,75,1,0},{ELIXIR_REST,100,1,0},
 {ELIXIR_POWER,8,1,700},{ELIXIR_POWER,10,5,1400},{ELIXIR_POWER,15,1,0},{ELIXIR_POWER,20,1,0},
 {ELIXIR_STAMINA,5,1,700},{ELIXIR_STAMINA,10,5,1400},{ELIXIR_STAMINA,15,1,0},{ELIXIR_STAMINA,20,1,0},
 {ELIXIR_STONE,5,1,1000},{ELIXIR_STONE,10,5,2000},{ELIXIR_STONE,15,1,0},{ELIXIR_STONE,20,1,0}
};
const uint8_t game_shop_elixirs[GAME_SHOP_ELIXIRS]={0,1,2,3,4,7,8,11,12,15,16};
/* percent: damage and bleeding are parts of our own damage, not points */
const ComboEffect game_combo_effects[GAME_COMBOS]={
 {0,2,0,{0}},{0,5,0,{0}},{0,8,0,{0}},{0,12,0,{3,3}},{0,15,0,{4,4}},{0,18,0,{5,5}},
 {0,20,0,{7,5,3}},{0,22,0,{9,7,5}},{0,24,0,{11,9,7}},{0,26,0,{13,11,9}},
 {0,28,10,{0}},{0,30,20,{0}},{0,32,30,{0}},{0,34,40,{0}},{0,36,50,{0}},
 {1,100,60,{25,25}},{1,100,70,{25,25,25}},{1,100,80,{25,25,25}},{1,100,90,{25,25,25}},{1,100,100,{25,25,25}},{1,100,110,{25,25,25}},
 {1,200,120,{50,17}},{1,200,130,{50,17,17}},{1,200,140,{50,17,17}},{1,200,150,{50,17,17}},{1,200,160,{50,17,17}},{1,200,170,{50,17,17}},{1,200,180,{50,17,17}},
 {1,300,190,{50,38,13}},{1,300,200,{50,38,13}}
};
bool game_cloak_owned(const GameSave*s,unsigned i){return i<GAME_CLOAKS&&(s->cloaks>>i&1);}
void game_wear_cloak(GameSave*s,unsigned i){if(!s->opponent&&game_cloak_owned(s,i))s->cloak=(uint8_t)(s->cloak==i+1?0:i+1);}
unsigned game_enemy_level(const GameSave *s,unsigned id){return id<MOB_ZOMBIE?id+1:id<MOB_COUNT?s->level:0;}
const char *game_enemy_ru(unsigned id){return id<MOB_COUNT?names[id]:NULL;}
unsigned game_effect(const GameSave *s,ElixirKind k){return k<GAME_ELIXIR_KINDS&&s->effect[k]?game_elixirs[s->effect[k]-1].power:0;}
static unsigned bare_hp(const GameSave *s){
 unsigned hp=player_base_hp(s->level);
 for(unsigned i=0;i<8;i++)if(s->equipment[i]&&s->equipment[i]<=104)hp+=ELDOR_ITEMS[s->equipment[i]-1].hp;
 return hp;
}
static unsigned bare_damage(const GameSave *s){
 unsigned d=player_base_damage(s->level);
 for(unsigned i=0;i<8;i++)if(s->equipment[i]&&s->equipment[i]<=104)d+=ELDOR_ITEMS[s->equipment[i]-1].damage;
 return d;
}
/* Zombie and mimic copy us, but not our elixirs: these would be of no use otherwise. */
MonsterStat game_enemy(const GameSave *s,unsigned id){
 MonsterStat m={0,0,0};
 if(id==MOB_ZOMBIE||id==MOB_MIMIC){m.hp=(uint16_t)bare_hp(s);m.damage=(uint16_t)bare_damage(s);}
 else monster_stat(game_enemy_level(s,id),&m);
 return m;
}
static unsigned min_u(unsigned a,unsigned b){return a<b?a:b;}
static uint32_t add_cash(uint32_t a,uint32_t b){return a>CASH_LIMIT-b?CASH_LIMIT:a+b;}
static unsigned heal(GameSave*s,unsigned points){
 unsigned after=min_u(game_max_hp(s),s->hp+points),got=after-s->hp;s->hp=(uint16_t)after;return got;
}
void game_init(GameSave *s,uint32_t seed){
 memset(s,0,sizeof(*s));s->version=SAVE_VERSION;s->level=START_LEVEL;s->hp=START_HP;s->money=START_CASH_BRONZE;s->rng=seed?seed:1;s->combo_seed=s->rng;
}
bool game_load(GameSave *s,const void *data,int size){
 memset(s,0,sizeof(*s));
 if(size==(int)sizeof(*s))memcpy(s,data,sizeof(*s));
 else if(size==(int)SAVE_V6_SIZE){
  memcpy(s,data,SAVE_V6_SIZE);
  if(s->version!=6)return false;
  s->version=SAVE_VERSION;
 }else if(size==48){
  memcpy(s,data,SAVE_V5_SIZE);
  if(s->version!=5)return false;
  s->version=SAVE_VERSION;s->combo_seed=s->rng;
  s->opponent=0;s->enemy_hp=0; /* the list of beasts was another one */
 }
 return game_valid(s);
}
bool game_owned(const GameSave *s,unsigned i){return i<104&&(s->owned[i/8]&(1u<<(i%8)));}
bool game_worn(const GameSave *s,unsigned i){
 return i<104&&s->equipment[ELDOR_ITEMS[i].slot_index]==i+1;
}
unsigned game_owned_count(const GameSave *s){unsigned n=0;for(unsigned i=0;i<104;i++)if(game_owned(s,i))n++;return n;}
int game_owned_at(const GameSave *s,unsigned index){for(unsigned i=0;i<104;i++)if(game_owned(s,i)){if(!index)return (int)i;index--;}return -1;}
unsigned game_max_hp(const GameSave *s){unsigned hp=bare_hp(s);return hp+hp*game_effect(s,ELIXIR_STAMINA)/100;}
/* The server counts the percent of the hero's own damage, without his things: +4 for a tenth on level 18. */
unsigned game_damage(const GameSave *s){
 unsigned e=game_effect(s,ELIXIR_POWER),more=player_base_damage(s->level)*e/100;
 return bare_damage(s)+(e&&!more?1:more);
}
bool game_valid(const GameSave *s){
 if(!s||s->version!=SAVE_VERSION||s->level<1||s->level>50||s->money>CASH_LIMIT||!s->rng||!s->combo_seed||s->trail_length>GAME_COMBO_MAX)return false;
 for(unsigned i=0;i<GAME_SCROLLS;i++)if(s->scrolls[i]>99)return false;
 for(unsigned i=0;i<GAME_ELIXIRS;i++)if(s->elixirs[i]>99)return false;
 for(unsigned i=0;i<GAME_ELIXIR_KINDS;i++)if(s->effect[i]>GAME_ELIXIRS||(s->effect[i]&&game_elixirs[s->effect[i]-1].kind!=i))return false;
 if(s->rest_part>99)return false;
 if(s->hint>GAME_COMBOS||s->cloaks>>GAME_CLOAKS||(s->cloak&&!game_cloak_owned(s,s->cloak-1u)))return false;
 const EldorLevelData *l=&ELDOR_LEVEL_DATA[s->level-1];
 if(s->xp<l->exp_min||s->xp>l->exp_max||(s->level<50&&s->xp==l->exp_max))return false;
 for(unsigned i=0;i<8;i++){
  unsigned e=s->equipment[i];
  if(e&&(!game_owned(s,e-1)||ELDOR_ITEMS[e-1].slot_index!=i||ELDOR_ITEMS[e-1].required_level>s->level))return false;
 }
 if(s->hp>game_max_hp(s))return false;
 if(!s->opponent)return s->enemy_hp==0;
 return s->hp>0&&s->opponent<=MOB_COUNT&&s->enemy_hp>0&&s->enemy_hp<=game_enemy(s,s->opponent-1).hp;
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
GameStatus game_buy_scroll(GameSave*s,unsigned i){
 if(s->opponent)return GAME_BUSY;
 if(i>=GAME_SHOP_SCROLLS||s->scrolls[i]>=99)return GAME_INVALID;
 if(s->money<game_scrolls[i].price)return GAME_POOR;
 s->money-=game_scrolls[i].price;s->scrolls[i]++;return GAME_OK;
}
unsigned game_scroll_kinds(const GameSave*s){unsigned n=0;for(unsigned i=0;i<GAME_SCROLLS;i++)if(s->scrolls[i])n++;return n;}
int game_scroll_at(const GameSave*s,unsigned index){for(unsigned i=0;i<GAME_SCROLLS;i++)if(s->scrolls[i]){if(!index)return (int)i;index--;}return -1;}
GameStatus game_buy_elixir(GameSave*s,unsigned i){
 if(s->opponent)return GAME_BUSY;
 if(i>=GAME_ELIXIRS||!game_elixirs[i].price||s->elixirs[i]>=99)return GAME_INVALID;
 if(s->level<game_elixirs[i].level)return GAME_LOCKED;
 if(s->money<game_elixirs[i].price)return GAME_POOR;
 s->money-=game_elixirs[i].price;s->elixirs[i]++;return GAME_OK;
}
unsigned game_elixir_kinds(const GameSave*s){unsigned n=0;for(unsigned i=0;i<GAME_ELIXIRS;i++)if(s->elixirs[i])n++;return n;}
int game_elixir_at(const GameSave*s,unsigned index){for(unsigned i=0;i<GAME_ELIXIRS;i++)if(s->elixirs[i]){if(!index)return (int)i;index--;}return -1;}
GameStatus game_drink(GameSave*s,unsigned i,uint32_t now){
 if(i>=GAME_ELIXIRS||!s->elixirs[i])return GAME_MISSING;
 if(s->opponent)return GAME_BUSY;
 game_rest(s,now);
 if(!s->hp)return GAME_DEAD;
 const ElixirData*e=&game_elixirs[i];
 if(e->kind==ELIXIR_HEALTH){
  if(s->hp>=game_max_hp(s))return GAME_FULL;
  heal(s,e->power);
 }else{
  if(game_effect(s,e->kind)>e->power)return GAME_WEAKER;
  s->effect[e->kind]=(uint8_t)(i+1);s->effect_end[e->kind]=now+GAME_ELIXIR_SECONDS;
 }
 s->elixirs[i]--;return GAME_OK;
}
uint32_t game_effect_left(const GameSave*s,uint32_t now){
 uint32_t left=0;
 for(unsigned i=0;i<GAME_ELIXIR_KINDS;i++)if(s->effect[i]&&s->effect_end[i]>now&&(!left||s->effect_end[i]-now<left))left=s->effect_end[i]-now;
 return left;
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
static void end_fight(GameSave*s){
 s->opponent=0;s->enemy_hp=0;s->trail_length=0;
 memset(s->bleeding,0,sizeof(s->bleeding));memset(s->poison,0,sizeof(s->poison));memset(s->burning,0,sizeof(s->burning));
}
GameStatus game_begin(GameSave*s,unsigned enemy_id){
 if(s->opponent)return GAME_BUSY;
 if(!s->hp)return GAME_DEAD;
 if(enemy_id>=MOB_COUNT)return GAME_INVALID;
 end_fight(s);
 s->opponent=(uint8_t)(enemy_id+1);s->enemy_hp=game_enemy(s,enemy_id).hp;return GAME_OK;
}
static uint32_t next_random(uint32_t *state){
 uint32_t x=*state;x^=x<<13;x^=x>>17;x^=x<<5;*state=x?x:1;return *state;
}
static unsigned roll100(GameSave*s){return next_random(&s->rng)%100u;}
static HitResult roll_hit(GameSave*s,unsigned b,unsigned d){
 unsigned r=roll100(s);
 if(r<b)return BLOCK;
 if(r<b+d)return DODGE;
 return HIT;
}
static bool contains(const Combo*whole,const Combo*part){
 for(unsigned at=0;at+part->length<=whole->length;at++)
  if(!memcmp(whole->zone+at,part->zone,part->length))return true;
 return false;
}
/* Every character has super strikes of his own. As on the server, none contains another,
   so a short one never spoils a long one. */
void game_combo(uint32_t seed,Combo out[GAME_COMBOS]){
 static const uint8_t lengths[GAME_COMBOS]={2,3,3,4,4,4,5,5,5,5,6,6,6,6,6,7,7,7,7,7,7,8,8,8,8,8,8,8,9,9};
 uint32_t state=seed?seed:1;
 for(unsigned n=0;n<GAME_COMBOS;n++){
  bool clash=true;
  while(clash){
   memset(&out[n],0,sizeof(out[n]));out[n].length=lengths[n];
   for(unsigned i=0;i<lengths[n];i++)out[n].zone[i]=(uint8_t)(1+(next_random(&state)>>8)%3);
   clash=false;
   for(unsigned k=0;k<n&&!clash;k++)clash=contains(&out[n],&out[k]);
  }
 }
}
unsigned game_combo_done(const GameSave*s,const Combo*c){
 unsigned n=s->trail_length<c->length?s->trail_length:c->length-1u;
 while(n&&memcmp(s->trail+s->trail_length-n,c->zone,n))n--;
 return n;
}
/* The number of the super strike our latest strikes end with, from one; 0: none. */
static unsigned remember_strike(GameSave*s,int zone){
 if(s->trail_length==GAME_COMBO_MAX){memmove(s->trail,s->trail+1,GAME_COMBO_MAX-1);s->trail_length--;}
 s->trail[s->trail_length++]=(uint8_t)zone;
 Combo all[GAME_COMBOS];game_combo(s->combo_seed,all);
 for(unsigned n=0;n<GAME_COMBOS;n++){
  unsigned l=all[n].length;
  if(l<=s->trail_length&&!memcmp(s->trail+s->trail_length-l,all[n].zone,l)){s->trail_length=0;return n+1;}
 }
 return 0;
}
static uint32_t next_tick(uint16_t*queue,unsigned size){
 uint32_t v=queue[0];memmove(queue,queue+1,(size-1)*sizeof(*queue));queue[size-1]=0;return v;
}
static Event* new_event(Round*r,EventKind kind,bool mine){
 Event*e=&r->event[r->events++];e->kind=(uint8_t)kind;e->mine=mine;return e;
}
static void hurt_enemy(GameSave*s,Event*e,unsigned damage){
 e->damage=(uint16_t)min_u(damage,s->enemy_hp);s->enemy_hp=(uint16_t)(s->enemy_hp-e->damage);
}
static void settle(const GameSave*s,Event*e){e->hp=s->hp;e->enemy_hp=s->enemy_hp;}
/* Only these two leave anything behind. In 32 recorded wins they did so 7 times, 1 to 6 things at
   once: 13 elixirs, strong and mighty, 8 scrolls of the archmage, and the mimic one cloak in 17. */
static void loot(GameSave*s,Round*r,unsigned enemy){
 if(enemy!=MOB_ZOMBIE&&enemy!=MOB_MIMIC)return;
 if(enemy==MOB_MIMIC&&roll100(s)<6&&s->cloaks!=(1u<<GAME_CLOAKS)-1){
  unsigned i;do i=(next_random(&s->rng)>>8)%GAME_CLOAKS;while(game_cloak_owned(s,i));
  s->cloaks|=(uint8_t)(1u<<i);r->loot[r->loots++]=(uint8_t)(LOOT_CLOAK+i);
 }
 if(roll100(s)>=22)return;
 for(unsigned n=1+(next_random(&s->rng)>>8)%5;n;n--){ /* three on the average */
  uint8_t*have;unsigned id;
  if(roll100(s)<62){
   unsigned i=(next_random(&s->rng)>>8)%8;i=5+i/2*4+i%2;have=&s->elixirs[i];id=LOOT_ELIXIR+i;
  }else{
   unsigned i=GAME_SHOP_SCROLLS+(next_random(&s->rng)>>8)%(GAME_SCROLLS-GAME_SHOP_SCROLLS);have=&s->scrolls[i];id=LOOT_SCROLL+i;
  }
  if(*have<99){(*have)++;r->loot[r->loots++]=(uint8_t)id;}
 }
}
static void victory(GameSave*s,Round*r){
 unsigned enemy=s->opponent-1,level=game_enemy_level(s,enemy);Reward w;
 reward_for_win(s->level,level,game_enemy_ru(enemy),&w);end_fight(s);
 r->won=true;r->xp=w.xp;r->bronze=w.bronze;s->money=add_cash(s->money,w.bronze);
 if(s->victories<UINT32_MAX)s->victories++;
 loot(s,r,enemy);
 uint32_t target=s->xp+w.xp,cap=ELDOR_LEVEL_DATA[49].exp_max;s->xp=target>cap?cap:target;
 while(s->level<50&&s->xp>=ELDOR_LEVEL_DATA[s->level-1].exp_max){
  s->level++;r->levels_gained++;s->hp=(uint16_t)min_u(game_max_hp(s),s->hp+20);
  uint32_t b=transition_reward(s->level);s->money=add_cash(s->money,b);r->level_bonus+=b;
 }
}
static void use_scroll(GameSave*s,Round*r,int scroll){
 const ScrollData*d=&game_scrolls[scroll];
 s->scrolls[scroll]--;
 Event*e=new_event(r,EVENT_SCROLL,true);e->fx=(uint8_t)d->kind;
 if(d->kind==FX_HEAL)e->heal=(uint16_t)heal(s,d->power);
 else {
  uint16_t*queue=d->kind==FX_POISON?s->poison:s->burning;
  hurt_enemy(s,e,d->power);
  for(unsigned i=0;i<d->ticks;i++)if(queue[i]<d->tick)queue[i]=d->tick;
 }
 settle(s,e);
}
static void our_strike(GameSave*s,Round*r,int zone){
 Event*e=new_event(r,EVENT_STRIKE,true);
 unsigned power=game_damage(s);
 e->zone=(uint8_t)zone;e->combo=(uint8_t)remember_strike(s,zone);
 e->outcome=(uint8_t)roll_hit(s,MONSTER_BLOCK_PERCENT,MONSTER_DODGE_PERCENT);
 if(e->combo){
  const ComboEffect*c=&game_combo_effects[e->combo-1];
  uint32_t bit=1u<<(e->combo-1);
  e->fresh=!(s->combo_known&bit);s->combo_known|=bit;
  if(e->fresh)s->hint=e->combo;
  e->heal=(uint16_t)heal(s,c->heal);
  if(e->outcome==HIT)for(unsigned i=0;i<3;i++){
   unsigned v=c->percent?(power*c->bleeding[i]+50)/100:c->bleeding[i];
   if(s->bleeding[i]<v)s->bleeding[i]=(uint16_t)v;
  }
  power+=c->percent?power*c->damage/100:c->damage;
 }
 if(e->outcome==HIT&&s->cloak&&roll100(s)<10){ /* all four work once in ten blows, by a tenth of it */
  unsigned tenth=(game_damage(s)+5)/10,kind=s->cloak-1u;e->cloak=true;
  if(kind==CLOAK_POWER||kind==CLOAK_VAMPIRE)power+=tenth;
  if(kind==CLOAK_VAMPIRE)e->heal=(uint16_t)(e->heal+heal(s,tenth));
  if(kind==CLOAK_FIRE||kind==CLOAK_BLOOD){
   uint16_t*queue=kind==CLOAK_FIRE?s->burning:s->bleeding;
   for(unsigned i=0;i<3;i++)if(queue[i]<tenth)queue[i]=(uint16_t)tenth;
  }
 }
 if(e->outcome==HIT)hurt_enemy(s,e,power);
 settle(s,e);
}
Round game_round(GameSave*s,int zone,int scroll){
 Round r;memset(&r,0,sizeof(r));
 if(!s->opponent||!s->hp)return r;
 if(scroll>=0&&scroll<GAME_SCROLLS&&s->scrolls[scroll])use_scroll(s,&r,scroll);
 if(s->enemy_hp&&zone>=ZONE_UP&&zone<=ZONE_DOWN)our_strike(s,&r,zone);
 if(s->enemy_hp){
  Event*e=new_event(&r,EVENT_STRIKE,false);
  e->zone=(uint8_t)(1+(next_random(&s->rng)>>8)%3);
  e->outcome=(uint8_t)roll_hit(s,PLAYER_BLOCK_PERCENT,PLAYER_DODGE_PERCENT);
  if(e->outcome==HIT)e->damage=(uint16_t)min_u((game_enemy(s,s->opponent-1).damage*(100-game_effect(s,ELIXIR_STONE))+50)/100,s->hp);
  s->hp=(uint16_t)(s->hp-e->damage);settle(s,e);
  if(!s->hp){r.lost=true;end_fight(s);return r;}
  uint32_t blood=next_tick(s->bleeding,3),venom=next_tick(s->poison,5),fire=next_tick(s->burning,4);
  if(blood+venom+fire){
   e=new_event(&r,EVENT_AILMENT,true);
   e->fx=(uint8_t)((blood?1:0)|(venom?2:0)|(fire?4:0));
   hurt_enemy(s,e,blood+venom+fire);settle(s,e);
  }
 }
 if(!s->enemy_hp)victory(s,&r);
 return r;
}
void game_rest(GameSave*s,uint32_t now){
 for(unsigned i=0;i<GAME_ELIXIR_KINDS;i++)if(s->effect[i]&&s->effect_end[i]>now+GAME_ELIXIR_SECONDS)s->effect_end[i]=now+GAME_ELIXIR_SECONDS; /* the watch was set back */
 if(!s->clock||s->clock>now)s->clock=now;
 while(1){ /* from one end of an elixir to the next */
  uint32_t to=now;
  for(unsigned i=0;i<GAME_ELIXIR_KINDS;i++)if(s->effect[i]&&s->effect_end[i]<to)to=s->effect_end[i];
  if(to>s->clock){
   if(s->hp&&!s->opponent){
    unsigned v=s->rest_part+min_u(to-s->clock,60000)*(100+game_effect(s,ELIXIR_REST)-game_effect(s,ELIXIR_STONE));
    heal(s,v/100);s->rest_part=(uint8_t)(s->hp<game_max_hp(s)?v%100:0);
   }
   s->clock=to;
  }
  bool ended=false;
  for(unsigned i=0;i<GAME_ELIXIR_KINDS;i++)if(s->effect[i]&&s->effect_end[i]<=s->clock){s->effect[i]=0;s->effect_end[i]=0;ended=true;}
  if(ended)s->hp=(uint16_t)min_u(s->hp,game_max_hp(s));
  else if(s->clock>=now)break;
 }
}
void game_test_restore(GameSave*s){if(!s->opponent)s->hp=(uint16_t)game_max_hp(s);}
