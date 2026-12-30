#include "balance.h"
#include "captured_levels.h"
#include <stddef.h>
#include <string.h>
#include "balance_inputs.h"

static uint32_t scale(uint32_t val,unsigned permille){return (val*permille+500u)/1000u;}
static uint32_t interpolate(unsigned pos,unsigned lo,unsigned hi,unsigned from,unsigned to){
 return from+((to-from)*(pos-lo)+(hi-lo)/2u)/(hi-lo);
}
bool monster_stat(unsigned level,MonsterStat *stat){
 if(!stat||level<1||level>28)return false;
 *stat=monster_levels[level-1];stat->defense=0;return true;
}
uint16_t player_base_hp(unsigned level){
 return level>=1&&level<=50?(uint16_t)(START_HP+20u*(level-1)):0;
}
uint16_t player_base_damage(unsigned level){
 return level>=1&&level<=50?(uint16_t)(START_DAMAGE+2u*(level-1)):0;
}
uint32_t transition_reward(unsigned attained_level){
 if(attained_level<2||attained_level>50)return 0;
 // Attained levels 2–5: 5 silver; 6–10: 10; 11–15: 15, etc.
 return 500u*((attained_level+4u)/5u);
}
static void equal_base(unsigned level,uint32_t *xp,uint32_t *bronze){
 static const unsigned early_xp[4]={8,10,12,14};
 static const unsigned early_money[4]={10,15,47,59};
 if(level<=4){*xp=early_xp[level-1];*bronze=early_money[level-1];return;}
 if(level<=19){
  *xp=interpolate(level,4,19,14,69);
  *bronze=interpolate(level,4,19,59,248);
  return;
 }
 // Continue the curve at level 20; 6% per monster level above 20.
 *xp=73;*bronze=261;
 for(unsigned l=21;l<=level;l++){*xp=scale(*xp,1060);*bronze=scale(*bronze,1060);}
}
bool reward_for_win(unsigned player,unsigned monster,const char *name,Reward *r){
 if(!r||player<1||player>50||monster<1||monster>50)return false; // above 28: zombie and mimic only
 *r=(Reward){0};
 int diff=(int)monster-(int)player;
 // Absolute rule supplied by the owner.
 if(diff<=-5)return true;
 if(name)for(size_t i=0;i<sizeof(observed)/sizeof(observed[0]);i++){
  if(observed[i].player==player&&observed[i].level==monster&&!strcmp(observed[i].name,name)){
   *r=(Reward){observed[i].xp,observed[i].bronze,true};return true;
  }
 }
 uint32_t x,b;equal_base(monster,&x,&b);
 unsigned mx=1000,mb=1000;
 if(diff>0){
  unsigned n=(unsigned)diff;if(n>5)n=5;
  mx+=140*n;mb+=115*n;
 }else if(diff<0){
  unsigned n=(unsigned)(-diff);
  static const unsigned xp_small[]={1000,900,875,600,300};
  static const unsigned money_small[]={1000,900,800,600,300};
  static const unsigned xp_large[]={1000,880,750,550,250};
  static const unsigned money_large[]={1000,890,720,500,250};
  mx=player<5?xp_small[n]:xp_large[n];
  mb=player<5?money_small[n]:money_large[n];
  if(player==2&&n==1)mx=1000;
 }
 *r=(Reward){scale(x,mx),scale(b,mb),false};return true;
}
uint32_t damage_after_block(uint32_t incoming_damage,bool blocked){
 return blocked?0u:incoming_damage;
}
Coins split_coins(uint32_t b){
 return (Coins){b/BRONZE_PER_GOLD,(uint8_t)((b%BRONZE_PER_GOLD)/100),(uint8_t)(b%100)};
}
