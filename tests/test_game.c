#include "game.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 GameSave s;game_init(&s,17231);
 assert(game_valid(&s)&&s.level==1&&s.xp==0&&s.hp==100&&s.money==6000);
 assert(game_max_hp(&s)==100&&game_damage(&s)==10&&game_owned_count(&s)==0);
 assert(game_buy(&s,0)==GAME_LOCKED);
 assert(game_buy(&s,4)==GAME_OK&&s.money==5000);
 assert(game_buy(&s,4)==GAME_OWNED);
 assert(game_worn(&s,4)==false&&game_equip(&s,4)==GAME_OK);
 assert(game_max_hp(&s)==105&&s.hp==100&&game_worn(&s,4));
 unsigned blocked=0,dodged=0;
 for(unsigned i=0;i<13;i++){
  game_test_restore(&s);assert(game_begin(&s,0)==GAME_OK);
  assert(game_valid(&s)&&game_buy(&s,5)==GAME_BUSY);
  Turn t;unsigned turns=0;
  do{
   t=game_attack(&s);assert(++turns<100&&game_valid(&s)&&!t.lost);
   if(t.player_hit==BLOCK||t.player_hit==DODGE){assert(t.player_damage==0);blocked+=t.player_hit==BLOCK;dodged+=t.player_hit==DODGE;}
   if(t.enemy_hit==BLOCK||t.enemy_hit==DODGE)assert(t.enemy_damage==0);
  }while(!t.won);
  assert(t.xp==8&&t.bronze==10);
  assert(t.level_bonus==(i==12?500:0));
 }
 assert(s.xp==104&&s.level==2&&s.money==5630&&game_max_hp(&s)==125&&game_damage(&s)==12);
 assert(blocked&&dodged);
 assert(game_equip(&s,4)==GAME_OK&&game_max_hp(&s)==120&&game_valid(&s));
 assert(game_begin(&s,0)==GAME_OK);game_retreat(&s);assert(game_valid(&s));
 printf("Game tests passed: level 2, XP 104, money 5630, HP %u, damage 12, block/dodge verified.\n",s.hp);
}
