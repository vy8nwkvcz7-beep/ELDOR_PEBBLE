#include "balance.h"
#include <assert.h>
#include <stdio.h>
static void check(unsigned p,unsigned m,const char *name,unsigned x,unsigned b){
 Reward r;assert(reward_for_win(p,m,name,&r));assert(r.xp==x&&r.bronze==b);
}
int main(void){
 assert(START_HP==100&&START_CASH_BRONZE==6000);
 assert(MONSTER_BLOCK_PERCENT==4&&MONSTER_DODGE_PERCENT==4&&PLAYER_BLOCK_PERCENT==9&&PLAYER_DODGE_PERCENT==9);
 check(1,1,"Крыса",8,10);check(2,1,"Крыса",8,9);check(3,1,"Крыса",7,8);
 check(1,1,NULL,8,10);check(2,1,NULL,8,9);check(3,1,NULL,7,8);
 check(3,3,"Скелет",12,47);check(3,3,"Зомби",8,10);
 check(19,18,NULL,57,209);check(19,19,NULL,69,248);check(19,20,NULL,83,291);
 for(unsigned p=6;p<=50;p++)for(unsigned m=1;m<=28&&m+5<=p;m++)check(p,m,NULL,0,0);
 Reward last={0},next;for(unsigned l=20;l<=50;l++){assert(reward_for_win(l,l,NULL,&next)&&next.xp>last.xp&&next.bronze>last.bronze);last=next;}
 assert(!reward_for_win(50,51,NULL,&next));
 MonsterStat s;assert(monster_stat(27,&s)&&s.hp==1520&&s.damage==275&&s.defense==0);
 assert(!monster_stat(29,&s));
 assert(player_base_hp(1)==100&&player_base_hp(2)==120&&player_base_hp(3)==140&&player_base_hp(4)==160&&player_base_hp(19)==460);
 assert(transition_reward(1)==0&&transition_reward(2)==500&&transition_reward(5)==500&&transition_reward(6)==1000&&transition_reward(10)==1000&&transition_reward(11)==1500&&transition_reward(50)==5000);
 assert(damage_after_block(275,true)==0);assert(damage_after_block(275,false)==275);
 Coins c=split_coins(13600);assert(c.gold==1&&c.silver==36&&c.bronze==0);
 puts("Confirmed observations, zero reward rule, monster data, starting money and currency: OK");
 return 0;
}
