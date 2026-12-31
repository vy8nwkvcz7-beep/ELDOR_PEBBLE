#include "game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static Round fight(GameSave *s,unsigned enemy){
 Round r;unsigned rounds=0;game_test_restore(s);assert(game_begin(s,enemy)==GAME_OK);
 do{
  r=game_round(s,1+(int)(rounds%3),NO_SCROLL);assert(++rounds<200&&game_valid(s)&&r.events>=1&&r.events<=4);
  assert(r.event[0].mine); /* the player always strikes first */
  for(unsigned i=0;i<r.events;i++)if(r.event[i].outcome!=HIT)assert(r.event[i].damage==0);
 }while(!r.won&&!r.lost);
 return r;
}
int main(void){
 GameSave s;game_init(&s,17231);
 assert(game_valid(&s)&&s.level==1&&s.xp==0&&s.hp==100&&s.money==6000);
 assert(game_max_hp(&s)==100&&game_damage(&s)==10&&game_owned_count(&s)==0);
 assert(game_buy(&s,0)==GAME_LOCKED&&game_buy(&s,4)==GAME_OK&&s.money==5000&&game_buy(&s,4)==GAME_OWNED);
 assert(!game_worn(&s,4)&&game_equip(&s,4)==GAME_OK&&game_max_hp(&s)==105&&s.hp==100&&game_worn(&s,4));
 /* scrolls */
 assert(game_buy_scroll(&s,0)==GAME_OK&&s.money==4830&&s.scrolls[0]==1);
 assert(game_buy_scroll(&s,3)==GAME_OK&&game_buy_scroll(&s,10)==GAME_OK&&game_scroll_kinds(&s)==3&&game_scroll_at(&s,2)==10);
 assert(game_begin(&s,0)==GAME_OK&&game_buy_scroll(&s,0)==GAME_BUSY&&game_buy(&s,5)==GAME_BUSY);
 s.hp=40;Round r=game_round(&s,NO_STRIKE,0);
 assert(r.event[0].kind==EVENT_SCROLL&&r.event[0].heal==50&&r.event[0].hp==90&&!s.scrolls[0]&&!r.event[1].mine);
 r=game_round(&s,NO_STRIKE,3);assert(r.event[0].fx==FX_POISON&&r.event[2].kind==EVENT_AILMENT&&r.event[2].damage==3&&s.enemy_hp==97);
 r=game_round(&s,NO_STRIKE,10);assert(r.event[0].damage==50&&r.event[2].damage==3+4&&s.enemy_hp==40);
 r=game_round(&s,NO_STRIKE,10);assert(r.event[0].kind==EVENT_STRIKE&&r.event[1].damage==4); /* none left; still burning */
 r=game_round(&s,NO_STRIKE,NO_SCROLL);assert(r.events==1);
 /* super strikes: each found by its own strikes, once per discovery */
 Combo c[GAME_COMBOS];
 for(uint32_t seed=1;seed<3000;seed++)game_combo(seed*2654435761u,c);
 game_combo(s.combo_seed,c);
 for(unsigned n=0;n<GAME_COMBOS;n++){
  game_init(&s,17231);s.level=20;s.xp=128001;s.hp=(uint16_t)game_max_hp(&s);
  assert(game_begin(&s,27)==GAME_OK);
  for(unsigned i=0;i<c[n].length;i++){
   s.hp=(uint16_t)game_max_hp(&s);s.enemy_hp=1620;r=game_round(&s,c[n].zone[i],NO_SCROLL);
   assert(r.event[0].combo==(i+1==c[n].length?n+1:0));
  }
  assert(r.event[0].fresh&&s.combo_known==1u<<n&&!s.trail_length);
  const ComboEffect*e=&game_combo_effects[n];unsigned d=game_damage(&s);
  if(r.event[0].outcome==HIT)assert(r.event[0].damage==(e->percent?d+d*e->damage/100:d+e->damage));
 }
 /* zombie and mimic follow the player */
 assert(game_enemy_level(&s,MOB_ZOMBIE)==20&&game_enemy(&s,MOB_MIMIC).hp==game_max_hp(&s)&&game_enemy(&s,MOB_MIMIC).damage==game_damage(&s));
 assert(game_enemy(&s,0).damage==10&&game_enemy_level(&s,27)==28);
 /* levelling: wins over rats and zombies bring what was recorded on the server */
 game_init(&s,99);unsigned won=0,lost=0;
 while(s.level==1){
  uint32_t xp=s.xp,money=s.money;r=fight(&s,won%2?MOB_ZOMBIE:0);
  if(r.lost){lost++;assert(s.hp==0&&s.xp==xp&&s.money==money&&!s.opponent);continue;}
  assert(won%2?(r.xp==12&&r.bronze==47):(r.xp==8&&r.bronze==10));won++;
 }
 assert(r.levels_gained==1&&r.level_bonus==500&&s.xp>=100&&game_damage(&s)==12&&game_max_hp(&s)==120);
 /* loot: only from the zombie and the mimic; cloaks work once in ten blows */
 unsigned scrolls=0,elixirs=0,cloaks=0,fights=0,bundles=0;game_init(&s,4242);
 for(unsigned i=0;i<1600;i++){
  unsigned who=i%4==0?MOB_ZOMBIE:i%4==1?0:MOB_MIMIC;if(s.level>4){uint32_t seed=s.rng;uint8_t c=s.cloaks;game_init(&s,seed);s.cloaks=c;}
  r=fight(&s,who);if(!r.won){assert(!r.loots);continue;}
  if(!who)assert(!r.loots);else fights++;
  unsigned plain=0;
  assert(r.loots<=GAME_LOOT);
  for(unsigned k=0;k<r.loots;k++){
   unsigned l=r.loot[k];
   if(l>=LOOT_ELIXIR){l-=LOOT_ELIXIR;assert(l<GAME_ELIXIRS&&!game_elixirs[l].price&&s.elixirs[l]);elixirs++;plain++;}
   else if(l>=LOOT_CLOAK){assert(who==MOB_MIMIC&&game_cloak_owned(&s,l-LOOT_CLOAK));cloaks++;}
   else{assert(l>=GAME_SHOP_SCROLLS&&s.scrolls[l]);scrolls++;plain++;}
  }
  bundles+=plain>0;
 }
 assert(cloaks==4&&s.cloaks==15&&bundles*100>fights*16&&bundles*100<fights*28&&elixirs>scrolls&&elixirs+scrolls>bundles*2&&elixirs+scrolls<bundles*4);
 for(unsigned k=0;k<GAME_CLOAKS;k++){
  game_init(&s,99);s.level=20;s.xp=128001;s.cloaks=15;s.hp=(uint16_t)game_max_hp(&s);game_wear_cloak(&s,k);assert(s.cloak==k+1&&game_valid(&s));
  assert(game_begin(&s,27)==GAME_OK);unsigned worked=0;
  for(unsigned i=0;i<2000;i++){
   s.hp=300;s.enemy_hp=1620;s.trail_length=0;memset(s.bleeding,0,6);memset(s.burning,0,8);r=game_round(&s,1,NO_SCROLL);
   if(!s.opponent){game_begin(&s,27);continue;}
   const Event*e=&r.event[0];if(!e->cloak)continue;
   worked++;assert(e->damage==48+(k==CLOAK_POWER||k==CLOAK_VAMPIRE?5:0)&&e->heal==(k==CLOAK_VAMPIRE?5:0));
   if(k==CLOAK_FIRE||k==CLOAK_BLOOD)assert(r.event[2].damage==5&&r.event[2].fx==(k==CLOAK_FIRE?4:1));
  }
  assert(worked>120&&worked<280);
 }
 /* the hint follows the strikes already made */
 game_init(&s,17231);game_combo(s.combo_seed,c);assert(game_begin(&s,0)==GAME_OK);
 for(unsigned i=0;i<c[4].length;i++){s.hp=100;s.enemy_hp=100;assert(game_combo_done(&s,&c[4])==i);game_round(&s,c[4].zone[i],NO_SCROLL);}
 assert(s.hint==5&&game_combo_done(&s,&c[4])==0);
 /* rest */
 game_init(&s,5);s.hp=50;game_rest(&s,1000);assert(s.hp==50);game_rest(&s,1030);assert(s.hp==80);game_rest(&s,9000);assert(s.hp==100);
 s.hp=0;game_rest(&s,9900);assert(s.hp==0);
 /* elixirs: the shop's, an hour of work, real time */
 game_init(&s,5);s.money=100000;assert(game_buy_elixir(&s,8)==GAME_LOCKED&&game_buy_elixir(&s,9)==GAME_INVALID);
 for(unsigned i=0;i<GAME_SHOP_ELIXIRS;i++)assert(game_elixirs[game_shop_elixirs[i]].price);
 assert(game_buy_elixir(&s,0)==GAME_OK&&s.money==99980&&game_drink(&s,0,1000)==GAME_FULL);s.hp=85;
 assert(game_drink(&s,0,1000)==GAME_OK&&s.hp==95&&!s.elixirs[0]&&game_drink(&s,0,1000)==GAME_MISSING);
 s.elixirs[13]=2;s.elixirs[11]=1;s.elixirs[10]=1;s.elixirs[6]=1;s.elixirs[18]=1;assert(game_elixir_kinds(&s)==5&&game_elixir_at(&s,1)==10);
 assert(game_drink(&s,13,1000)==GAME_OK&&game_max_hp(&s)==115&&s.hp==95&&game_drink(&s,11,1000)==GAME_WEAKER&&s.elixirs[11]==1);
 assert(game_drink(&s,10,1600)==GAME_OK&&game_damage(&s)==12&&s.hp==115&&game_valid(&s)&&game_effect_left(&s,1600)==3000);
 assert(game_enemy(&s,MOB_MIMIC).hp==100&&game_enemy(&s,MOB_MIMIC).damage==10);
 game_rest(&s,4600);assert(game_max_hp(&s)==100&&s.hp==100&&game_damage(&s)==12);game_rest(&s,5200);assert(game_damage(&s)==10&&!game_effect_left(&s,5200));
 s.hp=10;assert(game_drink(&s,6,6000)==GAME_OK&&s.hp==100);s.hp=10;game_rest(&s,6030);assert(s.hp==70);
 assert(game_drink(&s,18,6030)==GAME_OK);s.hp=10;game_rest(&s,6031);game_rest(&s,6032);game_rest(&s,6033);assert(s.hp==15&&s.rest_part==40); /* 100+100-20 percent */
 assert(game_begin(&s,8)==GAME_OK);{unsigned full=game_enemy(&s,8).damage;do{s.hp=100;s.enemy_hp=50;r=game_round(&s,1,NO_SCROLL);}while(r.event[1].outcome!=HIT);assert(r.event[1].damage==(full*80+50)/100);}
 game_rest(&s,99999);assert(!s.effect[0]&&!s.effect[3]&&game_valid(&s));
 game_init(&s,5);s.elixirs[14]=1;assert(game_drink(&s,14,900000)==GAME_OK);game_rest(&s,1000);assert(game_effect_left(&s,1000)==3600);
 /* a fight may outlast the elixir */
 s.hp=(uint16_t)game_max_hp(&s);assert(s.hp==120&&game_begin(&s,0)==GAME_OK);game_rest(&s,5000);assert(s.hp==100&&s.opponent&&game_valid(&s));
 /* a save of version 6 */
 {game_init(&s,7);s.scrolls[2]=4;s.cloaks=5;s.cloak=1;s.victories=9;unsigned char six[116];memcpy(six,&s,116);six[0]=6;GameSave v;
 assert(game_load(&v,six,116)&&v.version==7&&v.scrolls[2]==4&&v.cloak==1&&v.victories==9&&!game_elixir_kinds(&v));}
 /* a save of version 5 */
 game_init(&s,7);assert(game_buy(&s,4)==GAME_OK);unsigned char old[48]={0};memcpy(old,&s,47);old[0]=5;
 GameSave t;assert(game_load(&t,old,48)&&t.version==7&&game_owned(&t,4)&&t.money==5000&&t.combo_seed);
 assert(game_load(&t,&s,sizeof(s))&&!game_load(&t,old,20));old[0]=4;assert(!game_load(&t,old,48));
 printf("Game tests passed: %u wins and %u losses to reach level 2.\n",won,lost);
}
