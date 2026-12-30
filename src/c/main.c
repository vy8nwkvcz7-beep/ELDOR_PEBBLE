#include <pebble.h>
#include <stdint.h>
#include <string.h>
#include "original_font.h"
#include "localization.h"
#include "game.h"
#include "captured_levels.h"
#include "catalog_data.h"
#include "catalog_names.h"
#include "game_text.h"
#include <stdio.h>
#define GAME_SAVE_KEY 0x4755
#define LANGUAGE_KEY 0x4c41
#define HOLD_MS 500
#define N_BUILDINGS BUILDING_COUNT
#define VISIBLE 4
static Window *window;
static Layer *canvas;
static GBitmap *tab_parts[6],*pillar[2],*city,*rivets,*orn[10],*buildings[N_BUILDINGS],*portrait,*sword,*shield,*location;
static Tab tab=BUILDINGS;
static Language language=ENGLISH;
static int selected=0,first=0,language_cursor=0,save_status=0;
typedef enum { LIST, BUILDING_INFO, SHOP_CATEGORIES, SHOP_LIST, ITEM_DETAIL, BESTIARY, ENEMY_DETAIL, BATTLE, RESULT } Screen;
static Screen screen=LIST,after_result=LIST;
static GameSave game;
static int shop_cat=0,shop_cat_first=0,item_cursor=0,item_first=0,item_id=0,inv_cursor=0,inv_first=0,enemy_cursor=0,enemy_first=0,action=0;
static bool from_shop=false,save_failed=false,has_turn=false,result_battle=false;
static const char *result_text="";
static Turn last_turn;
static const GameText *gt(void){return &game_text[language];}
static void save_game(void){save_failed=persist_write_data(GAME_SAVE_KEY,&game,sizeof(game))!=(int)sizeof(game);}

static const uint32_t tid[6]={RESOURCE_ID_TAB_PART_0,RESOURCE_ID_TAB_PART_1,RESOURCE_ID_TAB_PART_2,
 RESOURCE_ID_TAB_PART_3,RESOURCE_ID_TAB_PART_4,RESOURCE_ID_TAB_PART_5};
static const uint32_t bid[N_BUILDINGS]={
 RESOURCE_ID_BUILDING_0,RESOURCE_ID_BUILDING_2,RESOURCE_ID_BUILDING_3,
 RESOURCE_ID_BUILDING_4,RESOURCE_ID_BUILDING_6,RESOURCE_ID_BUILDING_7,
 RESOURCE_ID_BUILDING_8,RESOURCE_ID_BUILDING_9,RESOURCE_ID_BUILDING_10
};
static const uint32_t oid[10]={RESOURCE_ID_ORN_24,RESOURCE_ID_ORN_25,RESOURCE_ID_ORN_26,RESOURCE_ID_ORN_27,RESOURCE_ID_ORN_28,
 RESOURCE_ID_ORN_29,RESOURCE_ID_ORN_30,RESOURCE_ID_ORN_31,RESOURCE_ID_ORN_32,RESOURCE_ID_ORN_33};
static uint16_t decode(const char **p){
 const unsigned char *s=(const unsigned char*)*p;unsigned int c=*s++;
 if(c>=0xC0&&c<0xE0&&*s){c=((c&31)<<6)|(*s++&63);}
 *p=(const char*)s;return c;
}
static const Glyph *lookup(uint16_t code){
 for(unsigned int i=0;i<sizeof(original_font)/sizeof(original_font[0]);i++)if(original_font[i].code==code)return &original_font[i];
 return NULL;
}
static int advance(uint16_t code){const Glyph *f=lookup(code);return f?f->w+1:6;}
static int text_width(const char *str){int w=0;while(*str)w+=advance(decode(&str));return w?w-1:0;}
static void rect(GContext *c,int x,int y,int w,int h,GColor col){
 graphics_context_set_fill_color(c,col);graphics_fill_rect(c,GRect(x,y,w,h),0,GCornerNone);
}
static void glyph(GContext *c,uint16_t code,int x,int y){
 const Glyph *f=lookup(code);if(!f)return;
 for(int yy=0;yy<f->h;yy++){
  for(int xx=0;xx<f->w;xx++)if(f->bits[yy]&(1<<xx))graphics_draw_pixel(c,GPoint(x+xx,y+f->dy+yy));
 }
}
static void text_at(GContext *c,const char *str,int x,int y,int w,bool center){
 int width=text_width(str),cursor=x;
 graphics_context_set_stroke_color(c,GColorWhite);
 if(center&&width<=w)cursor+=(w-width)/2;
 bool cut=width>w;
 int dots=3*advance('.');
 while(*str){
  uint16_t code=decode(&str);int a=advance(code);
  if(cursor+a-1>x+w-1-(cut?dots:0))break;
  glyph(c,code,cursor,y);cursor+=a;
 }
 if(cut){for(int i=0;i<3;i++){glyph(c,'.',cursor,y);cursor+=advance('.');}}
}
static void bmp(GContext *c,GBitmap *b,int x,int y){
 if(!b)return;
 GRect r=gbitmap_get_bounds(b);
 graphics_draw_bitmap_in_rect(c,b,GRect(x,y,r.size.w,r.size.h));
}
static void tile(GContext *c,GBitmap *b,int x,int y,int w,int h){
 if(!b)return;
 /* Pebble repeats the bitmap when the destination is larger; clipping keeps the edge exact. */
 graphics_draw_bitmap_in_rect(c,b,GRect(x,y,w,h));
}
static void hooks(GContext *c,int y){
 rect(c,24,y+2,151,34,GColorFromHEX(0x555500));
 tile(c,orn[4],17,y+7,4,24);bmp(c,orn[0],15,y);bmp(c,orn[1],15,y+31);
 tile(c,orn[4],177,y+7,4,24);bmp(c,orn[2],175,y);bmp(c,orn[3],175,y+31);
}
static void rail(GContext *c){
 int y=59,h=162;
 tile(c,orn[4],184,y+6,4,h-12);
 bmp(c,orn[5],183,y);bmp(c,orn[6],183,y+h-6);
 int knob=y+7+selected*(h-30)/(N_BUILDINGS-1);
 bmp(c,orn[7],182,knob);bmp(c,orn[9],182,knob+5);bmp(c,orn[8],182,knob+11);
}
/* Keep all 5 tabs visible at 200px. Active labels are never abbreviated.
   Expand inactive names whenever the selected language leaves room. */
static void title_strip(GContext *c){
 const Strings *t=&locales[language];
 const char *label[TAB_COUNT];
 int widths[TAB_COUNT], total=0;
 for(int i=0;i<TAB_COUNT;i++){
  label[i]=i==tab?t->tabs[i]:t->short_tabs[i];
  widths[i]=text_width(label[i])+5;
  total+=widths[i];
 }
 const int priority[TAB_COUNT]={SETTINGS,BUILDINGS,CHARACTER,INVENTORY,LOCATIONS};
 for(int j=0;j<TAB_COUNT;j++){
  int i=priority[j];
  if(i==tab)continue;
  int extra=text_width(t->tabs[i])+5-widths[i];
  if(total+extra<=200){label[i]=t->tabs[i];widths[i]+=extra;total+=extra;}
 }
 int spare=200-total,x=0;
 tile(c,rivets,0,0,200,5);
 for(int i=0;i<TAB_COUNT;i++){
  int w=widths[i]+spare/TAB_COUNT+(i<spare%TAB_COUNT?1:0);
  int base=i==tab?0:3;
  GBitmap *left=tab_parts[base],*right=tab_parts[base+1],*mid=tab_parts[base+2];
  int lw=gbitmap_get_bounds(left).size.w,rw=gbitmap_get_bounds(right).size.w;
  bmp(c,left,x,5);tile(c,mid,x+lw,5,w-lw-rw,19);bmp(c,right,x+w-rw,5);
  text_at(c,label[i],x,7,w,true);
  x+=w;
 }
 tile(c,rivets,0,24,200,5);
}
static void draw_settings(GContext *c,const Strings *t){
 text_at(c,t->language,15,42,170,true);
 for(int i=0;i<LANGUAGE_COUNT;i++){
  int y=64+i*40;
  if(i==language_cursor)hooks(c,y);
  text_at(c,language_names[i],32,y+13,126,false);
  if(i==language){
   graphics_context_set_stroke_color(c,GColorWhite);
   graphics_draw_line(c,GPoint(157,y+20),GPoint(161,y+24));
   graphics_draw_line(c,GPoint(161,y+24),GPoint(168,y+15));
  }
 }
 text_at(c,save_status==1?t->language_saved:(save_status==2?t->language_not_saved:t->select_language),15,197,170,true);
}
static void wrapped(GContext *c,const char *str,int x,int y,int w,int lines){
 while(*str&&lines--){
  const char *end=str,*lastspace=NULL,*q=str;int width=0;
  while(*q){
   const char *at=q;int a=advance(decode(&q));
   if(width+a>w){if(lastspace&&lastspace>str)end=lastspace;break;}
   width+=a;end=q;if(*at==' ')lastspace=at;
  }
  if(end==str){end=q;if(end==str)break;}
  char line[160];size_t n=(size_t)(end-str);if(n>=sizeof(line))n=sizeof(line)-1;
  memcpy(line,str,n);line[n]=0;text_at(c,line,x,y,w,true);
  y+=15;str=end;while(*str==' ')str++;
 }
}
static void money_text(uint32_t b,char *out,size_t size){
 Coins c=split_coins(b);
 if(language==ENGLISH)snprintf(out,size,"%luG %uS %uB",(unsigned long)c.gold,c.silver,c.bronze);
 else snprintf(out,size,"%luз %uс %uб",(unsigned long)c.gold,c.silver,c.bronze);
}
static void draw_stat(GContext *c,const char *label,unsigned value,int y){
 char b[24];snprintf(b,sizeof(b),"%u",value);
 text_at(c,label,20,y,102,false);text_at(c,b,120,y,62,true);
}
static void bar(GContext *c,const char *label,unsigned val,unsigned max,int y,GColor co){
 char b[32];snprintf(b,sizeof(b),"%u/%u",val,max);
 text_at(c,label,20,y,82,false);text_at(c,b,100,y,80,true);
 rect(c,22,y+13,156,7,GColorDarkGray);
 if(max&&val)rect(c,23,y+14,(int)(154u*(val>max?max:val)/max),5,co);
}
static void footer(GContext *c,const char *s){text_at(c,save_failed?gt()->save_error:s,14,208,172,true);}
static void money_footer(GContext *c){char b[48];money_text(game.money,b,sizeof(b));footer(c,b);}
static const char *item_name(unsigned id){
 if(id>=104)return "";
 return language==ENGLISH?item_en[id]:language==UKRAINIAN?item_uk[id]:ELDOR_ITEMS[id].name;
}
static const char *enemy_name(unsigned id){
 return id<10?gt()->enemy_names[id]:gt()->test_opponent;
}
static void line_row(GContext *c,int row,bool active,const char *title,const char *sub){
 int y=49+row*39;
 if(active)hooks(c,y);
 text_at(c,title,25,y+6,150,false);text_at(c,sub,25,y+20,150,false);
}
static void page_mark(GContext *c,int cur,int count){char b[48];snprintf(b,sizeof(b),"%d / %d",cur+1,count);footer(c,b);}
static void character_page(GContext *c){
 const GameText *t=gt();
 bmp(c,portrait,23,36);text_at(c,locales[language].tabs[CHARACTER],54,40,126,false);
 draw_stat(c,t->level,game.level,61);
 bar(c,t->health,game.hp,game_max_hp(&game),82,GColorDarkCandyAppleRed);
 const EldorLevelData *l=&ELDOR_LEVEL_DATA[game.level-1];
 bar(c,t->xp,game.xp-l->exp_min,l->exp_max-l->exp_min,111,GColorIslamicGreen);
 draw_stat(c,t->damage,game_damage(&game),140);
 char b[48];money_text(game.money,b,sizeof(b));text_at(c,t->money,20,164,100,false);
 text_at(c,b,20,183,160,true);footer(c,t->offline);
}
static void shop_categories(GContext *c){
 const GameText *t=gt();text_at(c,t->all_items,14,34,172,true);
 for(int i=0;i<4&&shop_cat_first+i<8;i++){
  int id=shop_cat_first+i,y=49+39*i;
  if(id==shop_cat)hooks(c,y);
  text_at(c,t->slots[id],25,y+13,150,true);
 }
 page_mark(c,shop_cat,8);
}
static void shop_list(GContext *c){
 const GameText *t=gt();text_at(c,t->slots[shop_cat],14,34,172,true);
 for(int i=0;i<4&&item_first+i<13;i++){
  int k=item_first+i,id=k*8+shop_cat;const EldorItemData *v=&ELDOR_ITEMS[id];char m[32],b[80];
  money_text(v->price,m,sizeof(m));
  if(game_owned(&game,id))snprintf(b,sizeof(b),"%s",t->owned);
  else snprintf(b,sizeof(b),"%s %u  %s",t->level,v->required_level,m);
  line_row(c,i,k==item_cursor,item_name(id),b);
 }
 money_footer(c);
}
static void inventory_page(GContext *c){
 const GameText *t=gt();unsigned n=game_owned_count(&game);
 text_at(c,locales[language].tabs[INVENTORY],14,34,172,true);
 if(!n){text_at(c,t->inventory_empty,15,118,170,true);money_footer(c);return;}
 for(int i=0;i<4&&inv_first+i<(int)n;i++){
  int j=inv_first+i,id=game_owned_at(&game,(unsigned)j);
  if(id<0)continue;
  line_row(c,i,j==inv_cursor,item_name(id),game_worn(&game,id)?t->equipped:t->owned);
 }
 page_mark(c,inv_cursor,n);
}
static void item_detail(GContext *c){
 const GameText *t=gt();const EldorItemData *v=&ELDOR_ITEMS[item_id];
 wrapped(c,item_name(item_id),15,34,170,2);
 draw_stat(c,t->level,v->required_level,66);draw_stat(c,t->health,v->hp,83);
 draw_stat(c,t->damage,v->damage,100);draw_stat(c,t->durability,v->durability,117);
 char b[48];money_text(v->price,b,sizeof(b));text_at(c,b,14,139,172,true);
 const char *act=from_shop?(game_owned(&game,item_id)?t->owned:game.level<v->required_level?t->locked:t->buy):(game_worn(&game,item_id)?t->remove:t->equip);
 hooks(c,159);text_at(c,act,24,172,151,true);
 footer(c,t->back);
}
static void bestiary_page(GContext *c){
 const GameText *t=gt();text_at(c,locales[language].buildings[BESTIARY_HOUSE],14,34,172,true);
 unsigned n=game_enemy_count();
 for(int i=0;i<4&&enemy_first+i<(int)n;i++){
  int id=enemy_first+i;char b[48];snprintf(b,sizeof(b),"%s %u",t->level,game_enemy_level(id));
  line_row(c,i,id==enemy_cursor,enemy_name(id),b);
 }
 page_mark(c,enemy_cursor,n);
}
static void enemy_detail(GContext *c){
 const GameText *t=gt();unsigned l=game_enemy_level(enemy_cursor);MonsterStat m;monster_stat(l,&m);
 wrapped(c,enemy_name(enemy_cursor),15,36,170,2);
 draw_stat(c,t->level,l,67);draw_stat(c,t->health,m.hp,84);draw_stat(c,t->damage,m.damage,101);
 Reward r;reward_for_win(game.level,l,game_enemy_ru(enemy_cursor),&r);
 char b[48],coins[32];money_text(r.bronze,coins,sizeof(coins));
 snprintf(b,sizeof(b),"+%lu XP  %s",(unsigned long)r.xp,coins);
 text_at(c,b,14,134,172,true);
 hooks(c,159);text_at(c,t->fight,24,172,151,true);
 footer(c,t->back);
}
static const char *hit_label(HitResult h){return h==BLOCK?gt()->block:h==DODGE?gt()->dodge:gt()->hit;}
static void battle_page(GContext *c){
 const GameText *t=gt();unsigned id=game.opponent-1;MonsterStat m;monster_stat(game_enemy_level(id),&m);
 char b[80];snprintf(b,sizeof(b),"%s %u",enemy_name(id),game_enemy_level(id));text_at(c,b,14,34,172,true);
 bar(c,t->enemy,game.enemy_hp,m.hp,52,GColorDarkCandyAppleRed);
 bar(c,t->you,game.hp,game_max_hp(&game),80,GColorIslamicGreen);
 if(has_turn){
  snprintf(b,sizeof(b),"%s: %s %u",t->you,hit_label(last_turn.player_hit),last_turn.player_damage);
  text_at(c,b,14,108,172,true);
  snprintf(b,sizeof(b),"%s: %s %u",t->enemy,hit_label(last_turn.enemy_hit),last_turn.enemy_damage);
  text_at(c,b,14,124,172,true);
 }
 for(int i=0;i<2;i++){
  int y=142+i*35;if(action==i)hooks(c,y);
  text_at(c,i?t->retreat:t->attack,24,y+13,151,true);
 }
}
static void result_page(GContext *c){
 const GameText *t=gt();wrapped(c,result_text,15,55,170,3);
 if(last_turn.won&&result_battle){
  char b[48],m[32];snprintf(b,sizeof(b),"+%lu XP",(unsigned long)last_turn.xp);
  text_at(c,b,14,106,172,true);money_text(last_turn.bronze,m,sizeof(m));text_at(c,m,14,122,172,true);
  if(last_turn.levels_gained){text_at(c,t->lvlup,14,145,172,true);money_text(last_turn.level_bonus,m,sizeof(m));text_at(c,m,14,160,172,true);}
 }
 footer(c,t->continue_label);
}
static void building_info(GContext *c){
 const GameText *t=gt();bmp(c,buildings[selected],86,42);
 wrapped(c,locales[language].buildings[selected],15,76,170,2);
 if(selected==TEMPLE){hooks(c,130);text_at(c,t->test_heal,24,143,151,true);footer(c,t->back);}
 else{wrapped(c,t->unavailable,15,125,170,2);footer(c,t->back);}
}
static void draw(Layer *layer,GContext *c){
 (void)layer;const Strings *t=&locales[language];
 graphics_context_set_compositing_mode(c,GCompOpSet);rect(c,0,0,200,228,GColorBlack);
 tile(c,pillar[0],0,29,12,194);tile(c,pillar[1],188,29,12,194);title_strip(c);tile(c,rivets,0,223,200,5);
 switch(screen){
 case SHOP_CATEGORIES:shop_categories(c);return;
 case SHOP_LIST:shop_list(c);return;
 case ITEM_DETAIL:item_detail(c);return;
 case BESTIARY:bestiary_page(c);return;
 case ENEMY_DETAIL:enemy_detail(c);return;
 case BATTLE:battle_page(c);return;
 case RESULT:result_page(c);return;
 case BUILDING_INFO:building_info(c);return;
 default:break;
 }
 if(tab==BUILDINGS){
  bmp(c,city,12,29);
  for(int i=0;i<VISIBLE&&first+i<N_BUILDINGS;i++){
   int idx=first+i,y=59+i*40;if(idx==selected)hooks(c,y);
   bmp(c,buildings[idx],24,y+5);text_at(c,t->buildings[idx],54,y+13,126,false);
  }
  rail(c);
 }else if(tab==SETTINGS)draw_settings(c,t);
 else if(tab==CHARACTER)character_page(c);
 else if(tab==INVENTORY)inventory_page(c);
 else {bmp(c,location,86,76);text_at(c,gt()->locations_wait,15,120,170,true);footer(c,gt()->offline);}
}
static void refresh(void){if(canvas)layer_mark_dirty(canvas);}
static void list_step(int *cur,int *begin,int n,int d){
 if(n<=0){*cur=*begin=0;return;}
 *cur+=d;if(*cur<0)*cur=0;if(*cur>=n)*cur=n-1;
 if(*cur<*begin)*begin=*cur;
 if(*cur>=*begin+4)*begin=*cur-3;
}
static void step(int d){
 switch(screen){
 case BATTLE:action=(action+d+2)%2;break;
 case SHOP_CATEGORIES:list_step(&shop_cat,&shop_cat_first,8,d);break;
 case SHOP_LIST:list_step(&item_cursor,&item_first,13,d);break;
 case BESTIARY:list_step(&enemy_cursor,&enemy_first,game_enemy_count(),d);break;
 case LIST:
  if(tab==SETTINGS){language_cursor=(language_cursor+d+LANGUAGE_COUNT)%LANGUAGE_COUNT;save_status=0;}
  else if(tab==BUILDINGS)list_step(&selected,&first,N_BUILDINGS,d);
  else if(tab==INVENTORY)list_step(&inv_cursor,&inv_first,game_owned_count(&game),d);
  break;
 default:break;
 }
 refresh();
}
static void change_tab(int d){
 if(screen==BATTLE)return;
 tab=(Tab)((tab+d+TAB_COUNT)%TAB_COUNT);screen=LIST;
 if(tab==SETTINGS){language_cursor=language;save_status=0;}
 refresh();
}
static void up(ClickRecognizerRef r,void *c){(void)r;(void)c;step(-1);}
static void down(ClickRecognizerRef r,void *c){(void)r;(void)c;step(1);}
static void long_up(ClickRecognizerRef r,void *c){(void)r;(void)c;change_tab(-1);}
static void long_down(ClickRecognizerRef r,void *c){(void)r;(void)c;change_tab(1);}
static void result(const char *text,Screen target,bool battle){
 result_text=text;after_result=target;result_battle=battle;screen=RESULT;
}
static const char *status_text(GameStatus status){
 const GameText *t=gt();
 return status==GAME_LOCKED?t->locked:status==GAME_POOR?t->poor:status==GAME_OWNED?t->already:status==GAME_DEAD?t->dead:t->unavailable;
}
static void ok(ClickRecognizerRef r,void *c){
 (void)r;(void)c;const GameText *t=gt();GameStatus s;
 switch(screen){
 case RESULT:screen=after_result;break;
 case BUILDING_INFO:
  if(selected==TEMPLE){game_test_restore(&game);save_game();result(t->test_healed,LIST,false);}else screen=LIST;
  break;
 case SHOP_CATEGORIES:item_cursor=item_first=0;screen=SHOP_LIST;break;
 case SHOP_LIST:item_id=item_cursor*8+shop_cat;from_shop=true;screen=ITEM_DETAIL;break;
 case ITEM_DETAIL:
  s=from_shop?game_buy(&game,item_id):game_equip(&game,item_id);
  if(s==GAME_OK)save_game();
  result(s==GAME_OK?(from_shop?t->bought:t->equip_done):status_text(s),from_shop?SHOP_LIST:LIST,false);break;
 case BESTIARY:screen=ENEMY_DETAIL;break;
 case ENEMY_DETAIL:
  s=game_begin(&game,enemy_cursor);
  if(s==GAME_OK){screen=BATTLE;action=0;has_turn=false;save_game();}
  else result(status_text(s),BESTIARY,false);
  break;
 case BATTLE:
  if(action){game_retreat(&game);save_game();result(t->flee,BESTIARY,false);}
  else {
   last_turn=game_attack(&game);has_turn=true;save_game();
   if(last_turn.won||last_turn.lost)result(last_turn.won?t->victory:t->defeat,BESTIARY,true);
  }
  break;
 case LIST:
  if(tab==SETTINGS){language=(Language)language_cursor;save_status=persist_write_int(LANGUAGE_KEY,(int32_t)language)==(status_t)sizeof(int32_t)?1:2;}
  else if(tab==BUILDINGS){screen=selected==SHOP?SHOP_CATEGORIES:selected==BESTIARY_HOUSE?BESTIARY:BUILDING_INFO;}
  else if(tab==INVENTORY){int id=game_owned_at(&game,inv_cursor);if(id>=0){item_id=id;from_shop=false;screen=ITEM_DETAIL;}}
  break;
 }
 refresh();
}
static void back(ClickRecognizerRef r,void *c){
 (void)r;(void)c;
 switch(screen){
 case BATTLE:action=1;break;
 case SHOP_LIST:screen=SHOP_CATEGORIES;break;
 case ITEM_DETAIL:screen=from_shop?SHOP_LIST:LIST;break;
 case ENEMY_DETAIL:screen=BESTIARY;break;
 case RESULT:screen=after_result;break;
 case LIST:window_stack_pop(true);return;
 default:screen=LIST;break;
 }
 refresh();
}
static void clicks(void *ctx){
 (void)ctx;window_single_click_subscribe(BUTTON_ID_UP,up);window_single_click_subscribe(BUTTON_ID_DOWN,down);
 window_long_click_subscribe(BUTTON_ID_UP,HOLD_MS,long_up,NULL);window_long_click_subscribe(BUTTON_ID_DOWN,HOLD_MS,long_down,NULL);
 window_single_click_subscribe(BUTTON_ID_SELECT,ok);window_single_click_subscribe(BUTTON_ID_BACK,back);
}
static void load(Window *w){
 canvas=layer_create(layer_get_bounds(window_get_root_layer(w)));layer_set_update_proc(canvas,draw);layer_add_child(window_get_root_layer(w),canvas);
}
static void unload(Window *w){(void)w;layer_destroy(canvas);canvas=NULL;}
int main(void){
 if(persist_read_data(GAME_SAVE_KEY,&game,sizeof(game))!=(int)sizeof(game)||!game_valid(&game)){game_init(&game,(uint32_t)time(NULL));save_game();}
 if(game.opponent){screen=BATTLE;selected=BESTIARY_HOUSE;first=N_BUILDINGS-VISIBLE;enemy_cursor=game.opponent-1;}

 if(persist_exists(LANGUAGE_KEY)){
  int32_t stored=persist_read_int(LANGUAGE_KEY);
  if(stored>=0&&stored<LANGUAGE_COUNT)language=(Language)stored;
 }
 language_cursor=language;
 for(int i=0;i<6;i++)tab_parts[i]=gbitmap_create_with_resource(tid[i]);
 for(int i=0;i<N_BUILDINGS;i++)buildings[i]=gbitmap_create_with_resource(bid[i]);
 for(int i=0;i<10;i++)orn[i]=gbitmap_create_with_resource(oid[i]);
 pillar[0]=gbitmap_create_with_resource(RESOURCE_ID_PILLAR_0);pillar[1]=gbitmap_create_with_resource(RESOURCE_ID_PILLAR_1);
 city=gbitmap_create_with_resource(RESOURCE_ID_CITY);rivets=gbitmap_create_with_resource(RESOURCE_ID_RIVETS);
 portrait=gbitmap_create_with_resource(RESOURCE_ID_PORTRAIT);sword=gbitmap_create_with_resource(RESOURCE_ID_SWORD);
 shield=gbitmap_create_with_resource(RESOURCE_ID_SHIELD);location=gbitmap_create_with_resource(RESOURCE_ID_LOCATION);
 window=window_create();window_set_window_handlers(window,(WindowHandlers){.load=load,.unload=unload});window_set_click_config_provider(window,clicks);window_stack_push(window,true);
 app_event_loop();window_destroy(window);
 for(int i=0;i<6;i++)gbitmap_destroy(tab_parts[i]);
 for(int i=0;i<N_BUILDINGS;i++)gbitmap_destroy(buildings[i]);
 for(int i=0;i<10;i++)gbitmap_destroy(orn[i]);
 gbitmap_destroy(pillar[0]);gbitmap_destroy(pillar[1]);gbitmap_destroy(city);gbitmap_destroy(rivets);
 gbitmap_destroy(portrait);gbitmap_destroy(sword);gbitmap_destroy(shield);gbitmap_destroy(location);
}
