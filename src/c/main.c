#include <pebble.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "original_font.h"
#include "localization.h"
#include "game.h"
#define TABLES_ELSEWHERE /* game.c keeps them */
#define CATALOG_WITHOUT_NAMES
#include "captured_levels.h"
#include "catalog_data.h"
#include "game_text.h"
#include "figure_ids.h"
#define GAME_SAVE_KEY 0x4755
#define LANGUAGE_KEY 0x4c41
#define HOLD_MS 500
#define N_BUILDINGS BUILDING_COUNT
#define VISIBLE 4
#define WIDTH 200
#define HEIGHT 228
#define FOOT_TOP 206
#define ROW 34
#define ARENA_TOP 24
#define ARENA_END 151
#define FEET 152
#define TICK_MS 100
#define SECTIONS 10 /* eight kinds of items, elixirs and scrolls */
#define ELIXIR_SECTION 8
#define SCROLL_SECTION 9
#define ROOM_WIDTH 63
#define HERO_X (-4)
#define HERO_PANE 63 /* what the hero takes from the list of his clothes */
static Window *window;
static Layer *canvas;
static GBitmap *tab_parts[6],*pillar[2],*rivets,*orn[10],*head,*foot,*coins;
static GBitmap *city,*buildings[N_BUILDINGS],*location;
static GBitmap *beast_icons,*band,*popup_box[4],*menu_on,*menu_off;
static GBitmap *room,*bonuses,*sword,*long_xp,*long_hp,*arena,*bar_box,*bar_fill,*heart,*signs;
static Tab tab=BUILDINGS;
static Language language=ENGLISH;
static int selected=0,first=0,language_cursor=0,save_status=0;
typedef enum { LIST, BUILDING_INFO, SHOP_LIST, BESTIARY, MONSTER, BATTLE, BACKPACK, STRIKES, SPOILS } Screen;
static Screen screen=LIST;
typedef enum { NO_POPUP, NOTE, BUY_QUESTION, FIGHT_RESULT } Popup;
static Popup popup=NO_POPUP;
static bool menu_open=false;
static int menu_cursor=0;
static GameSave game;
/* the original's order of the shop's tabs; the values are the catalog's slots */
static const uint8_t section_slot[SECTIONS]={1,0,4,5,2,3,7,6,ELIXIR_SECTION,SCROLL_SECTION};
static int section=0,item_cursor=0,item_first=0,inv_cursor=0,inv_first=0,enemy_cursor=0,enemy_first=0,pack_cursor=0,pack_first=0,strike_cursor=0,strike_first=0,spoil_cursor=0,spoil_first=0;
static bool inv_things=false; /* the inventory shows elixirs and scrolls, not clothes */
static bool save_failed=false;
static int slide=0; /* ticks since the choice moved */
static char note_title[64],note_text[160];
static const GameText *gt(void){return &game_text[language];}
static void save_game(void){save_failed=persist_write_data(GAME_SAVE_KEY,&game,sizeof(game))!=(int)sizeof(game);}
static void refresh(void){if(canvas)layer_mark_dirty(canvas);}

/* ---- pictures ---- */
static const uint32_t tid[6]={RESOURCE_ID_TAB_PART_0,RESOURCE_ID_TAB_PART_1,RESOURCE_ID_TAB_PART_2,
 RESOURCE_ID_TAB_PART_3,RESOURCE_ID_TAB_PART_4,RESOURCE_ID_TAB_PART_5};
static const uint32_t bid[N_BUILDINGS]={
 RESOURCE_ID_BUILDING_0,RESOURCE_ID_BUILDING_2,RESOURCE_ID_BUILDING_3,RESOURCE_ID_BUILDING_4,
 RESOURCE_ID_BUILDING_6,RESOURCE_ID_BUILDING_7,RESOURCE_ID_BUILDING_8,RESOURCE_ID_BUILDING_9,RESOURCE_ID_BUILDING_10
};
static const uint32_t oid[10]={RESOURCE_ID_ORN_24,RESOURCE_ID_ORN_25,RESOURCE_ID_ORN_26,RESOURCE_ID_ORN_27,RESOURCE_ID_ORN_28,
 RESOURCE_ID_ORN_29,RESOURCE_ID_ORN_30,RESOURCE_ID_ORN_31,RESOURCE_ID_ORN_32,RESOURCE_ID_ORN_33};
/* Out of memory the system may hand over a picture without a body: such a one is none. */
static GBitmap *whole(GBitmap *b){
 if(b&&!gbitmap_get_data(b)){gbitmap_destroy(b);b=NULL;}
 return b;
}
/* Memory is short: a picture is read when its screen opens and dropped when it closes. */
static bool releasing=false; /* the first pass over the pictures only lets go */
static void want(GBitmap **b,uint32_t id,bool wanted){
 if(wanted&&!*b&&!releasing)*b=whole(gbitmap_create_with_resource(id));
 else if(!wanted&&*b){gbitmap_destroy(*b);*b=NULL;}
}
/* A figure: an atlas of body parts and the record of figures.bin that puts them together. */
typedef struct { GBitmap *atlas; uint8_t *record; } Figure;
enum { ANIM_IDLE=0, ANIM_BLOCK=4, ANIM_DODGE=5, ANIM_HURT=6, ANIM_DOWN=7 }; /* 1..3: the strikes */
static unsigned u16(const uint8_t *p){return (unsigned)(p[0]|p[1]<<8);}
static int s16(const uint8_t *p){return (int16_t)u16(p);}
static void figure_drop(Figure *f){
 if(f->atlas)gbitmap_destroy(f->atlas);
 free(f->record);f->atlas=NULL;f->record=NULL;
}
static uint8_t *read_bytes(uint32_t resource,uint32_t from,uint32_t to){
 uint8_t *b=malloc(to-from);
 if(b&&resource_load_byte_range(resource_get_handle(resource),from,b,to-from)!=to-from){free(b);b=NULL;}
 return b;
}
#define SPARE_MEMORY 4000
/* If memory runs out the figure is simply not drawn. */
static void figure_load(Figure *f,unsigned n){
 uint32_t at[3]; /* where the record and the picture begin, where they end */
 figure_drop(f);
 if(resource_load_byte_range(resource_get_handle(RESOURCE_ID_FIGURES),8*n,(uint8_t*)at,sizeof(at))!=sizeof(at)||at[1]==at[0])return;
 uint8_t *png=read_bytes(RESOURCE_ID_FIGURES,at[1],at[2]);
 if(!png)return;
 /* the header of the picture tells how much it takes unpacked */
 size_t wide=png[18]<<8|png[19],high=png[22]<<8|png[23],need=(wide*png[24]+7)/8*high+at[1]-at[0];
 if(heap_bytes_free()<need+SPARE_MEMORY){free(png);return;}
 f->atlas=whole(gbitmap_create_from_png_data(png,at[2]-at[1]));free(png);
 f->record=read_bytes(RESOURCE_ID_FIGURES,at[0],at[1]);
 if(!f->atlas||!f->record)figure_drop(f);
}
static const uint8_t *figure_anims(const Figure *f){return f->record+4+6*f->record[1];}
static int figure_steps(const Figure *f,int anim){
 if(!f->record||anim>=(f->record[0]&127))return 0;
 const uint8_t *p=figure_anims(f);while(anim--)p+=1+2*p[0];
 return p[0];
}
static int figure_step(const Figure *f,int anim,int step,int *ms){
 const uint8_t *p=figure_anims(f);while(anim--)p+=1+2*p[0];
 *ms=p[2+2*step]*10;return p[1+2*step];
}
/* Copies a part of a bitmap to the screen, mirrored if asked. The screen buffer is held by the caller. */
static GBitmap *held;
static int clip_top=0,clip_bottom=HEIGHT;
static void copy_part(const GBitmap *b,int sx,int sy,int w,int h,int x,int y,bool mirror){
 if(!held||!b)return;
 const uint8_t *from=gbitmap_get_data(b);uint8_t *to=gbitmap_get_data(held);
 int pitch=gbitmap_get_bytes_per_row(b),wide=gbitmap_get_bytes_per_row(held),bits=8;
 const GColor8 *palette=gbitmap_get_palette(b);
 switch(gbitmap_get_format(b)){case GBitmapFormat1BitPalette:bits=1;break;case GBitmapFormat2BitPalette:bits=2;break;case GBitmapFormat4BitPalette:bits=4;break;default:palette=NULL;break;}
 int per=8/bits,mask=(1<<bits)-1;
 for(int r=0;r<h;r++){
  int yy=y+r;if(yy<clip_top||yy>=clip_bottom)continue;
  const uint8_t *line=from+(sy+r)*pitch;uint8_t *out=to+yy*wide;
  for(int k=0;k<w;k++){
   int xx=x+(mirror?w-1-k:k);if(xx<0||xx>=WIDTH)continue;
   int at=sx+k;GColor8 v;
   if(palette)v=palette[line[at/per]>>(8-bits-at%per*bits)&mask];else v.argb=line[at];
   if(v.argb>>6)out[xx]=v.argb;
  }
 }
}
static void hold(GContext *c){held=graphics_capture_frame_buffer(c);}
static void release(GContext *c){if(held)graphics_release_frame_buffer(c,held);held=NULL;}
static void figure_frame(const Figure *f,unsigned frame,int x,int y,bool mirror){
 if(!f->record||frame>=u16(f->record+2))return;
 const uint8_t *sprites=f->record+4,*p=figure_anims(f);
 int size=f->record[0]&128?3:5; /* offsets of one byte or of two */
 for(int a=f->record[0]&127;a>0;a--)p+=1+2*p[0];
 while(frame--)p+=1+size*p[0];
 int n=*p++;
 for(;n>0;n--,p+=size){
  const uint8_t *s=sprites+6*p[0];int dx=size==3?(int8_t)p[1]:s16(p+1),dy=size==3?(int8_t)p[2]:s16(p+3);
  copy_part(f->atlas,(int)u16(s),(int)u16(s+2),s[4],s[5],mirror?x-dx-s[4]:x+dx,y+dy,mirror);
 }
}
static void icon(GContext *c,const GBitmap *strip,int n,int size,int x,int y){
 hold(c);copy_part(strip,0,n*size,size,size,x,y,false);release(c);
}
/* Pictures of things: read when a row shows them, the one unseen for longest makes room. */
enum { ICON_ITEMS=0, ICON_SCROLLS=104, ICON_CLOAKS=120, ICON_ELIXIRS=124 };
static struct { GBitmap *b; int id; unsigned seen; } thing[6];
static void things_drop(void){for(int i=0;i<6;i++)if(thing[i].b){gbitmap_destroy(thing[i].b);thing[i].b=NULL;}}
static void thing_icon(GContext *c,int id,int x,int y){
 static unsigned now=0;int k=0;now++;
 for(int i=0;i<6;i++){
  if(thing[i].b&&thing[i].id==id){k=i;break;}
  if(thing[k].b&&(!thing[i].b||thing[i].seen<thing[k].seen))k=i;
 }
 if(!thing[k].b||thing[k].id!=id){
  uint8_t at[4],*png;
  if(thing[k].b){gbitmap_destroy(thing[k].b);thing[k].b=NULL;}
  if(resource_load_byte_range(resource_get_handle(RESOURCE_ID_ICONS),2*(uint32_t)id,at,4)!=4||!(png=read_bytes(RESOURCE_ID_ICONS,u16(at),u16(at+2))))return;
  thing[k].b=whole(gbitmap_create_from_png_data(png,u16(at+2)-u16(at)));thing[k].id=id;free(png);
 }
 thing[k].seen=now;icon(c,thing[k].b,0,28,x,y);
}
/* The hero with everything he wears, in the Java client's order of layers. */
static Figure body,hair,cloak,gear[8];
static bool hero_loaded=false;
static bool armed(void){return gear[7].record!=NULL;}
/* each piece has a record for bare hands and another for a weapon */
static void gear_load(int slot){figure_load(&gear[slot],(unsigned)(FIGURE_GEAR_0+2*(game.equipment[slot]-1)+(game.equipment[7]?1:0)));}
static void hero_load(bool wanted){
 if(wanted==hero_loaded||(releasing&&wanted))return;
 hero_loaded=wanted;
 figure_drop(&body);figure_drop(&hair);figure_drop(&cloak);for(int i=0;i<8;i++)figure_drop(&gear[i]);
 if(!wanted)return;
 if(game.equipment[7])gear_load(7);
 figure_load(&body,armed()?FIGURE_BODY_ARMED:FIGURE_BODY);
 /* the biggest first: they need whole stretches of memory; last what is missed least */
 static const uint8_t order[7]={4,6,2,5,1,3,0};
 if(game.cloak)figure_load(&cloak,(unsigned)(FIGURE_CLOAK_0+2*(game.cloak-1)+(armed()?1:0)));
 for(int i=0;i<7;i++)if(game.equipment[order[i]])gear_load(order[i]);
 if(!game.equipment[0])figure_load(&hair,FIGURE_HAIR);
}
/* one piece put on or taken off; another weapon changes the pose, and so all of him */
static void hero_change(int slot){
 if(!hero_loaded)return;
 if(slot==7){hero_load(false);return;}
 if(slot==8){
  figure_drop(&cloak);
  if(game.cloak)figure_load(&cloak,(unsigned)(FIGURE_CLOAK_0+2*(game.cloak-1)+(armed()?1:0)));
  return;
 }
 figure_drop(&gear[slot]);if(game.equipment[slot])gear_load(slot);
 if(slot==0){if(game.equipment[0])figure_drop(&hair);else figure_load(&hair,FIGURE_HAIR);}
}
static void hero_draw(int step,int x,int y,bool mirror){
 static const uint8_t over[6]={1,4,5,2,3,0}; /* breastplate, leggings, boots, shoulders, bracers, helmet */
 int whole=step+(armed()?FIG_SPLIT:0);
 for(int layer=0;layer<4;layer++){
  unsigned at=(unsigned)(step*4+layer);
  figure_frame(&cloak,at,x,y,mirror);
  figure_frame(&gear[6],at,x,y,mirror);
  figure_frame(&gear[7],at,x,y,mirror);
  figure_frame(&body,at,x,y,mirror);
  if(layer==1)figure_frame(&hair,(unsigned)whole,x,y,mirror);
  for(int i=0;i<6;i++)figure_frame(&gear[over[i]],at,x,y,mirror);
 }
}

/* ---- the fight on the screen ---- */
typedef struct { int anim,step,left; } Actor;
static Figure foe,effect,flash,selector;
static int foe_loaded=-1,effect_loaded=0;
static Actor hero_actor,foe_actor,effect_actor;
static bool playing=false,landed=false;
static Round current_round;
static int event_at=0,shown_ticks=0,turn_ms=0,zone=ZONE_UP,chosen_scroll=NO_SCROLL,fight_enemy=0,end_ticks=0;
static unsigned shown_hp=0,shown_enemy=0;
static AppTimer *ticker=NULL;
static bool hero_due=false;
static void foe_load(int id){ /* -1: none; the mimic is our own picture */
 if(id==foe_loaded||(releasing&&id>=0))return;
 foe_loaded=id;figure_drop(&foe);
 if(id>=0&&id!=MOB_MIMIC)figure_load(&foe,(unsigned)id);
}
static const Figure *foe_figure(void){return foe_loaded==MOB_MIMIC?&body:&foe;}
static void play(Actor *a,const Figure *f,int anim){
 a->anim=anim;a->step=0;a->left=0;
 if(figure_steps(f,anim))figure_step(f,anim,0,&a->left);
}
static void animate(Actor *a,const Figure *f){
 int steps=figure_steps(f,a->anim);
 if(!steps){a->anim=ANIM_IDLE;a->step=0;return;}
 a->left-=TICK_MS;
 while(a->left<=0){
  if(++a->step>=steps){
   a->step=0;
   if(a->anim!=ANIM_IDLE&&a->anim!=ANIM_DOWN){a->anim=ANIM_IDLE;steps=figure_steps(f,ANIM_IDLE);if(!steps)return;}
  }
  int ms;figure_step(f,a->anim,a->step,&ms);a->left+=ms>0?ms:TICK_MS;
 }
}
static void effect_load(int kind){
 if(kind==effect_loaded)return;
 effect_loaded=kind;figure_drop(&effect);
 if(kind)figure_load(&effect,(unsigned)(FIGURE_FX_1+kind-1));
}
static void tick(void *data);
static void keep_ticking(void){if(!ticker)ticker=app_timer_register(screen==LIST&&tab==CHARACTER&&!hero_due?1000:TICK_MS,tick,NULL);}
/* Everything a screen needs is read here and the rest is dropped, first of all the biggest. */
static void sort_pictures(void){
 bool fight=screen==BATTLE,pack=screen==BACKPACK,monster=screen==MONSTER;
 bool lists=screen==LIST;
 bool clothes=lists&&tab==INVENTORY&&!inv_things,hero=lists&&tab==CHARACTER;
 want(&city,RESOURCE_ID_CITY,lists&&tab==BUILDINGS);
 for(int i=0;i<N_BUILDINGS;i++)want(&buildings[i],bid[i],(lists&&tab==BUILDINGS)||(screen==BUILDING_INFO&&i==selected));
 want(&location,RESOURCE_ID_LOCATION,lists&&tab==LOCATIONS);
 want(&beast_icons,RESOURCE_ID_BEAST_ICONS,screen==BESTIARY);
 if(!pack&&screen!=SHOP_LIST&&screen!=SPOILS&&!(lists&&tab==INVENTORY))things_drop();
 want(&room,RESOURCE_ID_ROOM,clothes||hero);want(&bonuses,RESOURCE_ID_BONUSES,hero);want(&sword,RESOURCE_ID_SWORD,hero);
 want(&long_xp,RESOURCE_ID_LONG_XP,hero);want(&long_hp,RESOURCE_ID_LONG_HP,hero);
 if(!fight){want(&arena,0,false);figure_drop(&selector);}
 if(fight)want(&arena,(game.victories+game.xp)%2?RESOURCE_ID_ARENA_1:RESOURCE_ID_ARENA_0,true);
 if(fight&&!releasing&&!selector.record)figure_load(&selector,FIGURE_SELECTOR);
 foe_load(fight?fight_enemy:monster?enemy_cursor:-1);
 want(&bar_box,RESOURCE_ID_BAR,fight);
 want(&bar_fill,RESOURCE_ID_BAR_FILL,fight);want(&heart,RESOURCE_ID_HEART,fight);want(&signs,RESOURCE_ID_SIGNS,fight);
 want(&head,RESOURCE_ID_HEAD,!fight);want(&coins,RESOURCE_ID_COINS,!fight||popup!=NO_POPUP);
 /* dressing him takes up to a second: his pages open without him, he steps in at the next tick */
 hero_due=(clothes||hero)&&!hero_loaded;
 if(!hero_due)hero_load(fight||clothes||hero||(monster&&enemy_cursor==MOB_MIMIC));
 want(&band,RESOURCE_ID_BAND,monster);
 if(!fight){effect_load(0);figure_drop(&flash);}
 static const uint32_t pid[4]={RESOURCE_ID_POPUP_TOP,RESOURCE_ID_POPUP_BOTTOM,RESOURCE_ID_POPUP_LEFT,RESOURCE_ID_POPUP_RIGHT};
 for(int i=0;i<4;i++)want(&popup_box[i],pid[i],popup!=NO_POPUP);
 want(&menu_on,RESOURCE_ID_MENU_ON,menu_open);want(&menu_off,RESOURCE_ID_MENU_OFF,menu_open);
 if(fight||monster||screen==SHOP_LIST||screen==SPOILS||(lists&&tab==INVENTORY)||hero_due||(hero&&game_effect_left(&game,(uint32_t)time(NULL))))keep_ticking();
}
static void load_pictures(void){releasing=true;sort_pictures();releasing=false;sort_pictures();}
static void go(Screen to){slide=0;screen=to;menu_open=false;popup=NO_POPUP;load_pictures();refresh();}
static void show_popup(Popup kind){popup=kind;menu_open=false;load_pictures();refresh();}
static void note(const char *title,const char *text){
 snprintf(note_title,sizeof(note_title),"%s",title);snprintf(note_text,sizeof(note_text),"%s",text);show_popup(NOTE);
}
static void start_event(void){
 const Event *e=&current_round.event[event_at];
 Actor *a=e->mine?&hero_actor:&foe_actor,*d=e->mine?&foe_actor:&hero_actor;
 const Figure *af=e->mine?&body:foe_figure(),*df=e->mine?foe_figure():&body;
 playing=true;landed=false;shown_ticks=0;
 if(e->kind==EVENT_STRIKE){
  play(a,af,e->zone);
  play(d,df,e->outcome==DODGE?ANIM_DODGE:e->outcome==BLOCK?ANIM_BLOCK:ANIM_HURT);
  if(e->combo&&!flash.record)figure_load(&flash,FIGURE_SUPER);
 }else if(e->damage)play(d,df,ANIM_HURT);
 effect_load(e->kind==EVENT_SCROLL?e->fx:0);
 if(effect.record)play(&effect_actor,&effect,0);
}
static void next_turn(void){playing=false;turn_ms=GAME_TURN_SECONDS*1000;end_ticks=0;}
static void enter_fight(void){
 fight_enemy=game.opponent-1;shown_hp=game.hp;shown_enemy=game.enemy_hp;chosen_scroll=NO_SCROLL;
 go(BATTLE);play(&hero_actor,&body,ANIM_IDLE);play(&foe_actor,foe_figure(),ANIM_IDLE);next_turn();
}
static void catch_up(void){game_rest(&game,(uint32_t)time(NULL));}
static void take_turn(int with_zone){
 catch_up();
 current_round=game_round(&game,with_zone,chosen_scroll);
 chosen_scroll=NO_SCROLL;save_game();
 if(!current_round.events)return;
 event_at=0;start_event();
}
/* one tick of the fight; the numbers change when the blow is seen to land */
static void act(void){
 if(end_ticks){
  animate(&hero_actor,&body);animate(&foe_actor,foe_figure());
  if(!popup&&--end_ticks==0){end_ticks=1;show_popup(FIGHT_RESULT);}
  return;
 }
 if(playing){
  const Event *e=&current_round.event[event_at];
  const Actor *a=e->mine?&hero_actor:&foe_actor;const Figure *af=e->mine?&body:foe_figure();
  if(effect.record){
   int steps=figure_steps(&effect,0);effect_actor.left-=TICK_MS;
   while(effect.record&&effect_actor.left<=0){
    if(++effect_actor.step>=steps){effect_load(0);break;}
    int ms;figure_step(&effect,0,effect_actor.step,&ms);effect_actor.left+=ms>0?ms:TICK_MS;
   }
  }
  if(!landed)landed=e->kind==EVENT_STRIKE?a->anim==ANIM_IDLE||a->step>=figure_steps(af,a->anim)*3/5:!effect.record||effect_actor.step*2>=figure_steps(&effect,0);
  if(landed){shown_hp=e->hp;shown_enemy=e->enemy_hp;shown_ticks++;}
  animate(&hero_actor,&body);animate(&foe_actor,foe_figure());
  if(landed&&shown_ticks>(e->combo?14:7)&&hero_actor.anim==ANIM_IDLE&&foe_actor.anim==ANIM_IDLE&&!effect.record){
   if(++event_at<current_round.events)start_event();
   else if(current_round.won||current_round.lost){
    playing=false;end_ticks=9;shown_hp=current_round.lost?0:shown_hp;
    if(current_round.won)play(&foe_actor,foe_figure(),ANIM_DOWN);else play(&hero_actor,&body,ANIM_DOWN);
   }else next_turn();
  }
  return;
 }
 animate(&hero_actor,&body);animate(&foe_actor,foe_figure());
 turn_ms-=TICK_MS;
 if(turn_ms<=0)take_turn(NO_STRIKE); /* the turn is lost, as in the original */
}
static void tick(void *data){
 (void)data;ticker=NULL;
 if(hero_due){hero_due=false;hero_load(true);}
 if(screen==BATTLE){act();keep_ticking();refresh();}
 else if(screen==MONSTER){
  if(foe_loaded==MOB_MIMIC)animate(&hero_actor,&body);else animate(&foe_actor,&foe);
  keep_ticking();refresh();
 }else if(screen==LIST&&tab==CHARACTER){
  catch_up();if(game_effect_left(&game,(uint32_t)time(NULL)))keep_ticking();
  refresh();
 }else if(screen==SHOP_LIST||screen==SPOILS||(screen==LIST&&tab==INVENTORY)){slide++;keep_ticking();if(!popup&&!menu_open)refresh();}
}

/* ---- names, kept in resources; each is good until the next call for the same kind ---- */
enum { NAME_ITEMS=0, NAME_ENEMIES=104, NAME_SCROLLS=134, NAME_CLOAKS=150, NAME_ELIXIRS=154, NAMES=173 };
static const char *name_read(char *to,size_t size,unsigned n){
 uint8_t at[4];ResHandle h=resource_get_handle(RESOURCE_ID_NAMES);
 to[0]=0;
 if(resource_load_byte_range(h,2*((unsigned)language*NAMES+n),at,4)==4){
  size_t length=u16(at+2)-u16(at);
  if(length<size)to[resource_load_byte_range(h,u16(at),(uint8_t*)to,length)]=0;
 }
 return to;
}
static const char *item_name(unsigned id){static char b[80];return name_read(b,sizeof(b),NAME_ITEMS+id);}
static const char *enemy_name(unsigned id){static char b[48];return name_read(b,sizeof(b),NAME_ENEMIES+id);}
static const char *scroll_name(unsigned id){static char b[64];return name_read(b,sizeof(b),NAME_SCROLLS+id);}
static const char *cloak_name(unsigned id){static char b[48];return name_read(b,sizeof(b),NAME_CLOAKS+id);}
static const char *elixir_name(unsigned id){static char b[80];return name_read(b,sizeof(b),NAME_ELIXIRS+id);}

/* ---- letters and frames ---- */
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
static int ink_left=0,ink_right=WIDTH;
static void glyph(GContext *c,uint16_t code,int x,int y){
 const Glyph *f=lookup(code);if(!f)return;
 const uint8_t *row=font_rows+f->at;
 for(int yy=0;yy<f->h;yy++){
  unsigned bits=*row++;if(f->w>8)bits|=(unsigned)*row++<<8;
  for(int xx=0;xx<f->w;xx++)if((bits&(1u<<xx))&&x+xx>=ink_left&&x+xx<ink_right)graphics_draw_pixel(c,GPoint(x+xx,y+f->dy+yy));
 }
}
static GColor ink;
static void text_at(GContext *c,const char *str,int x,int y,int w,bool center){
 int width=text_width(str),cursor=x;
 graphics_context_set_stroke_color(c,ink);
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
/* over a picture: with a black edge */
static void text_over(GContext *c,const char *str,int x,int y,int w,GColor col){
 static const int8_t edge[4][2]={{-1,0},{1,0},{0,-1},{0,1}};
 ink=GColorBlack;for(int i=0;i<4;i++)text_at(c,str,x+edge[i][0],y+edge[i][1],w,true);
 ink=col;text_at(c,str,x,y,w,true);ink=GColorWhite;
}
/* A long name in the chosen row slides, as in the original; the others end in dots. */
static void name_at(GContext *c,const char *str,int x,int y,int w,bool chosen){
 int extra=text_width(str)-w;
 if(!chosen||extra<=0){text_at(c,str,x,y,w,false);return;}
 int at=slide*3%(extra+60)-20;if(at<0)at=0;if(at>extra)at=extra;
 graphics_context_set_stroke_color(c,ink);ink_left=x;ink_right=x+w;
 for(int cursor=x-at;*str;){uint16_t code=decode(&str);glyph(c,code,cursor,y);cursor+=advance(code);}
 ink_left=0;ink_right=WIDTH;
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
static void rail(GContext *c,int y,int h,int at,int count){
 tile(c,orn[4],184,y+6,4,h-12);
 bmp(c,orn[5],183,y);bmp(c,orn[6],183,y+h-6);
 int knob=y+7+(count>1?at*(h-30)/(count-1):0);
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
/* Gold, silver and bronze with their coins, as everywhere in the original. */
static int coins_width(uint32_t amount){
 Coins v=split_coins(amount);unsigned long part[3]={v.gold,v.silver,v.bronze};int w=0;
 for(int i=0;i<3;i++)if(part[i]||(i==2&&!w)){char b[16];snprintf(b,sizeof(b),"%lu",part[i]);w+=text_width(b)+16;}
 return w;
}
static void money_at(GContext *c,uint32_t amount,int x,int y,int w,bool center){
 Coins v=split_coins(amount);unsigned long part[3]={v.gold,v.silver,v.bronze};bool any=false;
 if(center)x+=(w-coins_width(amount))/2;
 for(int i=0;i<3;i++)if(part[i]||(i==2&&!any)){
  char b[16];snprintf(b,sizeof(b),"%lu",part[i]);any=true;
  text_at(c,b,x,y,60,false);x+=text_width(b)+2;icon(c,coins,i,12,x,y);x+=14;
 }
}
static void footer(GContext *c,const char *left,const char *right){
 bmp(c,foot,0,FOOT_TOP);
 text_at(c,left,4,FOOT_TOP+4,76,false);
 int w=text_width(right);text_at(c,right,w<76?196-w:120,FOOT_TOP+4,76,false);
 char b[8];time_t now=time(NULL);struct tm *t=localtime(&now);
 strftime(b,sizeof(b),clock_is_24h_style()?"%H:%M":"%I:%M",t);text_at(c,b,80,FOOT_TOP+4,40,true);
}
static void header(GContext *c,const char *title){bmp(c,head,0,0);text_at(c,title,10,6,180,true);}
static void pillars(GContext *c,int y){tile(c,pillar[0],0,y,12,FOOT_TOP-y);tile(c,pillar[1],188,y,12,FOOT_TOP-y);}
static void hint(GContext *c,const char *s){text_at(c,save_failed?gt()->save_error:s,14,208,172,true);}
/* A row of a list: the chosen one lies on the brown plate between two chains. */
static int row_left=0; /* the rows of the clothes begin farther right, beside the hero */
static void row_plate(GContext *c,int y,bool active){
 if(!active)return;
 int h=FOOT_TOP-y<30?FOOT_TOP-y:30,l=row_left;
 rect(c,24+l,y,151-l,h,GColorFromHEX(0x555500));
 tile(c,orn[4],17+l,y+4,4,h>8?h-8:1);bmp(c,orn[0],15+l,y-2);bmp(c,orn[1],15+l,y+26);
 tile(c,orn[4],177,y+4,4,h>8?h-8:1);bmp(c,orn[2],175,y-2);bmp(c,orn[3],175,y+26);
}
/* The hero in what he wears stands before the wall. He comes last, so that a long blade or a wide
   shield lies over the frame and is not cut off. */
static void hero_pane(GContext *c){
 GColor gold=GColorFromHEX(0xAAAA55);int right=12+ROOM_WIDTH;
 rect(c,right,29,184-right,194,GColorBlack);bmp(c,room,12,29);
 rect(c,12,141,ROOM_WIDTH,2,gold);rect(c,right,29,2,114,gold);
 hold(c);hero_draw(0,HERO_X,137,false);release(c);
 tile(c,pillar[0],0,29,12,194);
}
static void long_bar(GContext *c,const GBitmap *b,unsigned val,unsigned max,int y){
 int end=max?(int)(16+144u*(val<max?val:max)/max):16;char s[32];
 if(max&&val>=max)end=176;
 hold(c);copy_part(b,0,29,176,29,12,y,false);copy_part(b,0,0,end,29,12,y,false);release(c);
 snprintf(s,sizeof(s),"%u / %u",val,max);text_over(c,s,20,y+7,160,GColorWhite);
}
static void side_line(GContext *c,const char *label,const char *value,int y){
 text_at(c,label,82,y,60,false);text_at(c,value,184-text_width(value),y,112,false);
}
static void character_page(GContext *c){
 const GameText *t=gt();char b[48];
 uint32_t left=game_effect_left(&game,(uint32_t)time(NULL));
 hero_pane(c);tile(c,pillar[1],188,29,12,194);
 snprintf(b,sizeof(b),"%u",game.level);side_line(c,t->level,b,35);
 bmp(c,sword,81,54);if(game.effect[ELIXIR_POWER])ink=GColorGreen;
 snprintf(b,sizeof(b),"%u",game_damage(&game));text_at(c,b,100,55,80,false);ink=GColorWhite;
 money_at(c,game.money,81,75,0,false);
 if(left){ /* the time of the bonus that ends first, as in the original, and all their signs */
  snprintf(b,sizeof(b),"%u:%02u:%02u",(unsigned)(left/3600),(unsigned)(left/60%60),(unsigned)(left%60));side_line(c,t->bonus,b,98);
  for(int i=0,x=82;i<GAME_ELIXIR_KINDS;i++)if(game.effect[i]){icon(c,bonuses,i,13,x,116);x+=15;}
 }
 const EldorLevelData *l=&ELDOR_LEVEL_DATA[game.level-1];
 long_bar(c,long_xp,game.xp-l->exp_min,l->exp_max-l->exp_min,143);
 long_bar(c,long_hp,game.hp,game_max_hp(&game),174);
 unsigned known=0;for(uint32_t k=game.combo_known;k;k&=k-1)known++;
 snprintf(b,sizeof(b),"%s: %u / %u",t->super_strikes,known,GAME_COMBOS);hint(c,b);
}
static unsigned cloak_count(void){unsigned n=0;for(unsigned i=0;i<GAME_CLOAKS;i++)n+=game_cloak_owned(&game,i);return n;}
static int cloak_at(int index){for(int i=0;i<GAME_CLOAKS;i++)if(game_cloak_owned(&game,(unsigned)i)&&!index--)return i;return -1;}
/* The inventory has two parts, as in the original: clothes with cloaks, and the things that are used up. */
typedef enum { ROW_ITEM, ROW_CLOAK, ROW_SCROLL, ROW_ELIXIR } RowKind;
static RowKind inventory_row(int j,int *id){
 int before=(int)(inv_things?game_elixir_kinds(&game):game_owned_count(&game));
 if(j<before){*id=inv_things?game_elixir_at(&game,(unsigned)j):game_owned_at(&game,(unsigned)j);return inv_things?ROW_ELIXIR:ROW_ITEM;}
 j-=before;*id=inv_things?game_scroll_at(&game,(unsigned)j):cloak_at(j);return inv_things?ROW_SCROLL:ROW_CLOAK;
}
static int inventory_count(void){return (int)(inv_things?game_elixir_kinds(&game)+game_scroll_kinds(&game):game_owned_count(&game)+cloak_count());}
/* "a strong elixir" above, "of stone skin" and the number below; count 0: no number */
static void stack_row(GContext *c,int picture,const char *name,unsigned count,int y){
 char b[96],line[80];const char *last=strrchr(name,' ');
 if(picture>=ICON_ELIXIRS&&last){last=strchr(name,' ');if(strchr(last+1,' '))last=strchr(last+1,' ');}
 snprintf(line,sizeof(line),"%s",name);if(last)line[last-name]=0;
 if(count)snprintf(b,sizeof(b),"%s x%u",last?last+1:"",count);else snprintf(b,sizeof(b),"%s",last?last+1:"");
 thing_icon(c,picture,25,y+1);text_at(c,line,56,y+1,118,false);text_at(c,b,56,y+16,118,false);
}
static void scroll_row(GContext *c,int scroll,int y){stack_row(c,ICON_SCROLLS+scroll,scroll_name((unsigned)scroll),game.scrolls[scroll],y);}
static void inventory_page(GContext *c){
 const GameText *t=gt();int n=inventory_count(),l=inv_things?0:HERO_PANE;
 if(!inv_things)hero_pane(c);
 if(!n)text_at(c,t->inventory_empty,15+l,118,170-l,true);
 row_left=l;
 for(int i=0;i<5&&inv_first+i<n;i++){
  int j=inv_first+i,y=36+i*ROW,id;RowKind kind=inventory_row(j,&id);char b[80];
  row_plate(c,y,j==inv_cursor);
  if(kind==ROW_SCROLL){scroll_row(c,id,y);continue;}
  if(kind==ROW_ELIXIR){stack_row(c,ICON_ELIXIRS+id,elixir_name((unsigned)id),game.elixirs[id],y);continue;}
  bool worn=kind==ROW_CLOAK?game.cloak==id+1:game_worn(&game,(unsigned)id);
  thing_icon(c,kind==ROW_CLOAK?ICON_CLOAKS+id:id,25+l,y+1);
  if(worn)ink=GColorLightGray; /* the original dims what is worn */
  /* the kind of the thing goes to the second line: the first is short beside the hero */
  const char *name=kind==ROW_CLOAK?cloak_name((unsigned)id):item_name((unsigned)id),*last=kind==ROW_CLOAK?strchr(name,' '):strrchr(name,' ');
  snprintf(b,sizeof(b),"%s",name);if(last)b[last-name]=0;
  name_at(c,b,56+l,y+1,118-l,j==inv_cursor);
  if(last)name_at(c,last+1,56+l,y+16,118-l,j==inv_cursor);
  ink=GColorWhite;
 }
 row_left=0;
 if(n)rail(c,34,172,inv_cursor,n);
 char b[48];snprintf(b,sizeof(b),"%s: %d / %d",inv_things?t->things:t->clothes,n?inv_cursor+1:0,n);hint(c,b);
}
/* Tabs as wide as their words; they slide so that the chosen one is always whole. */
static void tab_row(GContext *c,const char *const *words,int count,int active,int y){
 int from=0,x=0;
 for(int sum=0,i=active;i>=0;i--){sum+=text_width(words[i])+16;if(sum>WIDTH-(active<count-1?12:0)){from=i+1;break;}}
 rect(c,0,y,WIDTH,19,GColorBlack);
 for(int i=from;i<count&&x<WIDTH;i++){
  int base=i==active?0:3,w=text_width(words[i])+16;
  GBitmap *left=tab_parts[base],*right=tab_parts[base+1],*mid=tab_parts[base+2];
  int lw=gbitmap_get_bounds(left).size.w,rw=gbitmap_get_bounds(right).size.w;
  bmp(c,left,x,y);tile(c,mid,x+lw,y,w-lw-rw,19);bmp(c,right,x+w-rw,y);
  const char *word=words[i];int cursor=x+8;
  graphics_context_set_stroke_color(c,GColorWhite);
  while(*word){uint16_t code=decode(&word);glyph(c,code,cursor,y+2);cursor+=advance(code);}
  x+=w;
 }
 tile(c,rivets,0,y+19,WIDTH,5);
}
static void shop_tabs(GContext *c){
 const char *words[SECTIONS];for(int i=0;i<SECTIONS;i++)words[i]=gt()->slots[section_slot[i]];
 tab_row(c,words,SECTIONS,section,26);
}
static void fight_tabs(GContext *c,int active){
 const char *words[2]={gt()->fight_tab,gt()->backpack};tab_row(c,words,2,active,0);
}
static int section_count(void){int s=section_slot[section];return s==SCROLL_SECTION?GAME_SHOP_SCROLLS:s==ELIXIR_SECTION?GAME_SHOP_ELIXIRS:13;}
static int shop_item(void){return item_cursor*8+section_slot[section];}
static uint32_t shop_price(int cursor){
 int s=section_slot[section];
 return s==SCROLL_SECTION?game_scrolls[cursor].price:s==ELIXIR_SECTION?game_elixirs[game_shop_elixirs[cursor]].price:ELDOR_ITEMS[cursor*8+section_slot[section]].price;
}
static const char *shop_name(int cursor){
 int s=section_slot[section];
 return s==SCROLL_SECTION?scroll_name((unsigned)(cursor)):s==ELIXIR_SECTION?elixir_name(game_shop_elixirs[cursor]):item_name((unsigned)(cursor*8+section_slot[section]));
}
static void shop_list(GContext *c){
 const GameText *t=gt();int slot=section_slot[section];
 pillars(c,50);
 for(int i=0;i<5&&item_first+i<section_count();i++){
  int k=item_first+i,y=53+i*ROW;
  row_plate(c,y,k==item_cursor);
  clip_bottom=FOOT_TOP;thing_icon(c,slot==SCROLL_SECTION?ICON_SCROLLS+k:slot==ELIXIR_SECTION?ICON_ELIXIRS+game_shop_elixirs[k]:k*8+slot,25,y+1);clip_bottom=HEIGHT;
  name_at(c,shop_name(k),56,y+1,118,k==item_cursor);
  if(y+16<FOOT_TOP){
   money_at(c,shop_price(k),56,y+16,0,false);
   unsigned have=slot==SCROLL_SECTION?game.scrolls[k]:slot==ELIXIR_SECTION?game.elixirs[game_shop_elixirs[k]]:0;
   if(have){char b[8];snprintf(b,sizeof(b),"x%u",have);text_at(c,b,140,y+16,34,false);}
   else if(slot<8&&game_owned(&game,(unsigned)(k*8+slot)))text_at(c,t->owned,122,y+16,54,false);
  }
 }
 rail(c,51,154,item_cursor,section_count());
 bmp(c,head,0,0);money_at(c,game.money,10,6,180,true);shop_tabs(c);footer(c,t->back,t->menu);
}
static void enemy_title(char *b,size_t n,int id){snprintf(b,n,"%s [%u]",enemy_name((unsigned)(id)),game_enemy_level(&game,(unsigned)id));}
static void bestiary_page(GContext *c){
 pillars(c,26);
 for(int i=0;i<6&&enemy_first+i<MOB_COUNT;i++){
  int id=enemy_first+i,y=30+i*ROW;char b[64];
  if(y>=FOOT_TOP)break;
  row_plate(c,y,id==enemy_cursor);
  clip_bottom=FOOT_TOP;icon(c,beast_icons,id,28,25,y+1);clip_bottom=HEIGHT;
  enemy_title(b,sizeof(b),id);if(y+9<FOOT_TOP-8)text_at(c,b,56,y+9,118,false);
 }
 rail(c,27,178,enemy_cursor,MOB_COUNT);
 header(c,locales[language].buildings[BESTIARY_HOUSE]);footer(c,gt()->back,gt()->menu);
}
static void figure_at(const Figure *f,const Actor *a,int x,int y,bool mirror){
 int ms,steps=figure_steps(f,a->anim);
 if(!steps)return;
 int step=figure_step(f,a->anim,a->step<steps?a->step:0,&ms);
 if(f==&body)hero_draw(step,x,y,mirror);else figure_frame(f,(unsigned)step,x,y,mirror);
}
static void stat_line(GContext *c,const char *label,unsigned value,int y){
 char b[16];snprintf(b,sizeof(b),"%u",value);
 text_at(c,label,108,y,60,false);text_at(c,b,198-text_width(b),y,60,false);
}
static void monster_page(GContext *c){
 const GameText *t=gt();MonsterStat m=game_enemy(&game,(unsigned)enemy_cursor);char b[32];
 tile(c,rivets,0,26,WIDTH,5);
 clip_top=31;clip_bottom=168;hold(c);
 figure_at(foe_figure(),foe_loaded==MOB_MIMIC?&hero_actor:&foe_actor,-17,165,false);
 release(c);clip_top=0;clip_bottom=HEIGHT;
 stat_line(c,t->level,game_enemy_level(&game,(unsigned)enemy_cursor),33);stat_line(c,t->damage,m.damage,48);
 bmp(c,band,0,168);snprintf(b,sizeof(b),"%u / %u",m.hp,m.hp);text_at(c,b,0,176,WIDTH,true);
 header(c,enemy_name((unsigned)(enemy_cursor)));footer(c,t->back,t->menu);
}
static void health_bar(GContext *c,int x,unsigned value,unsigned max){
 char b[24];bmp(c,bar_box,x,169);
 int w=max?(int)(82u*(value>max?max:value)/max):0;
 if(value&&!w)w=1;
 if(w)tile(c,bar_fill,x+5,169,w,17);
 snprintf(b,sizeof(b),"%u/%u",value,max);text_at(c,b,x,171,92,true);
}
static void fight_words(GContext *c){
 const GameText *t=gt();const Event *e=&current_round.event[event_at];char b[64];
 if(!playing||!landed)return;
 bool over_foe=e->mine;int x=over_foe?118:14,w=68; /* over the heads */
 if(e->kind==EVENT_STRIKE&&e->outcome!=HIT)text_over(c,e->outcome==BLOCK?t->block:t->dodge,x,40,w,GColorWhite);
 else if(e->damage){snprintf(b,sizeof(b),"-%u",e->damage);text_over(c,b,x,40,w,GColorRed);}
 if(e->heal){snprintf(b,sizeof(b),"+%u",e->heal);text_over(c,b,14,40,w,GColorGreen);}
 if(e->cloak)text_over(c,t->cloak,0,54,WIDTH,GColorYellow);
 if(e->combo){
  snprintf(b,sizeof(b),"%s %u!",e->fresh?t->new_super:t->super,e->combo);text_over(c,b,0,26,WIDTH,GColorYellow);
 }
}
/* The little swords of our N-Gage client: up rises, middle lies flat, down falls. A blow
   already made goes dark. */
static void small_sword(GContext *c,int kind,int x0,int y0,bool used){
 static const char *const slant[8]={"......LL",".....LBd","....LBd.",".g.LBd..",".ggBd...","..gg....",".hhgg...","hh......"};
 static const char *const flat[5]={"...g.......","...gLLLLLL.","hhhgBBBBBBL","...gdddddd.","...g......."};
 static const int8_t edge[5][2]={{-1,0},{1,0},{0,-1},{0,1},{0,0}};
 for(int pass=0;pass<5;pass++)for(int y=0;y<11;y++)for(int x=0;x<11;x++){
  char k='.';
  if(kind==ZONE_MIDDLE){if(y>=3&&y<8)k=flat[y-3][x];}
  else if(y>=1&&y<9&&x>=1&&x<9)k=slant[kind==ZONE_UP?y-1:8-y][x-1];
  if(k=='.')continue;
  GColor v=GColorBlack;
  if(pass==4)v=used?(k=='L'?GColorLightGray:GColorDarkGray):k=='L'?GColorFromHEX(0xAAFFFF):k=='B'?GColorFromHEX(0x55AAFF):k=='d'?GColorFromHEX(0x0055AA):k=='g'?GColorFromHEX(0xFFAA55):GColorFromHEX(0xAAAA55);
  graphics_context_set_stroke_color(c,v);graphics_draw_pixel(c,GPoint(x0+x+edge[pass][0],y0+y+edge[pass][1]));
 }
}
static void sword_row(GContext *c,const Combo *k,int x,int y,unsigned done){
 for(unsigned i=0;i<k->length;i++,x+=14)small_sword(c,k->zone[i],x,y,i<done);
}
/* The super strike to follow, over the arena while the blow is chosen. */
static void hint_swords(GContext *c){
 if(!game.hint)return;
 Combo all[GAME_COMBOS];game_combo(game.combo_seed,all);const Combo *k=&all[game.hint-1];
 int x=(WIDTH-k->length*14+3)/2;
 rect(c,x-3,ARENA_TOP+1,k->length*14+3,14,GColorBlack);
 sword_row(c,k,x,ARENA_TOP+3,game_combo_done(&game,k));
}
static void ailments(GContext *c){
 int y=30;const uint16_t now[3]={game.bleeding[0],game.poison[0],game.burning[0]};
 if(end_ticks)return;
 for(int i=0;i<3;i++)if(now[i]){icon(c,signs,i,13,184,y);y+=14;}
}
static void battle_page(GContext *c){
 const GameText *t=gt();char b[64];
 bmp(c,arena,0,ARENA_TOP);
 clip_top=ARENA_TOP;clip_bottom=ARENA_END;hold(c);
 figure_at(foe_figure(),&foe_actor,217,FEET,true);
 figure_at(&body,&hero_actor,-17,FEET,false);
 const Event *e=&current_round.event[event_at];
 if(playing&&body.record&&e->combo&&e->mine&&hero_actor.anim>=1&&hero_actor.anim<=3){
  int ms,step=figure_step(&body,hero_actor.anim,hero_actor.step,&ms)+(armed()?FIG_SPLIT:0);
  figure_frame(&flash,(unsigned)step,-17,FEET,false);
 }
 if(playing&&effect.record){
  int ms,step=figure_step(&effect,0,effect_actor.step,&ms);bool ours=e->fx==FX_HEAL;
  figure_frame(&effect,(unsigned)step,ours?0:WIDTH,FEET,!ours);
 }
 if(!playing&&!end_ticks)figure_frame(&selector,(unsigned)(zone-1),76,104,false);
 release(c);clip_top=0;clip_bottom=HEIGHT;
 ailments(c);fight_words(c);
 fight_tabs(c,0);
 if(!playing&&!end_ticks){
  int s=(turn_ms+999)/1000;snprintf(b,sizeof(b),"%d",s);text_at(c,b,166,2,34,true);
  rect(c,0,20,WIDTH*s/GAME_TURN_SECONDS,3,GColorRed);
  hint_swords(c);
 }
 tile(c,rivets,0,ARENA_END,WIDTH,5);
 snprintf(b,sizeof(b),"%s [%u]",t->you,game.level);text_at(c,b,0,156,76,true);
 enemy_title(b,sizeof(b),fight_enemy);text_at(c,b,78,156,122,true);
 health_bar(c,0,shown_hp,game_max_hp(&game));bmp(c,heart,92,169);
 health_bar(c,108,shown_enemy,game_enemy(&game,(unsigned)fight_enemy).hp);
 bmp(c,foot,0,FOOT_TOP);
 if(chosen_scroll!=NO_SCROLL)text_at(c,scroll_name((unsigned)(chosen_scroll)),0,189,WIDTH,true);
 if(!playing&&!end_ticks)footer(c,t->backpack,t->turn);
}
static void backpack_page(GContext *c){
 const GameText *t=gt();int n=(int)game_scroll_kinds(&game);
 pillars(c,24);
 if(!n)text_at(c,t->inventory_empty,15,108,170,true);
 for(int i=0;i<5&&pack_first+i<n;i++){
  int j=pack_first+i,y=28+i*ROW;row_plate(c,y,j==pack_cursor);scroll_row(c,game_scroll_at(&game,(unsigned)j),y);
 }
 if(n)rail(c,25,180,pack_cursor,n);
 fight_tabs(c,1);footer(c,t->back,n?t->choose:"");
}
/* The school keeps the super strikes we have discovered; the chosen one is the hint of a fight. */
static void strikes_page(GContext *c){
 const GameText *t=gt();Combo all[GAME_COMBOS];game_combo(game.combo_seed,all);
 pillars(c,26);
 for(int i=0;i<5&&strike_first+i<GAME_COMBOS;i++){
  int n=strike_first+i,y=30+i*ROW;char b[48];const ComboEffect *e=&game_combo_effects[n];
  row_plate(c,y,n==strike_cursor);
  snprintf(b,sizeof(b),"%d.",n+1);text_at(c,b,26,y+1,24,false);
  if(!(game.combo_known>>n&1)){text_at(c,t->unknown,48,y+1,124,false);continue;}
  sword_row(c,&all[n],48,y+2,0);
  snprintf(b,sizeof(b),e->percent?"%s +%u%%":"%s +%u",t->damage,e->damage);text_at(c,b,48,y+16,108,false);
  if(game.hint==n+1){graphics_context_set_stroke_color(c,GColorYellow);graphics_draw_line(c,GPoint(160,y+21),GPoint(164,y+25));graphics_draw_line(c,GPoint(164,y+25),GPoint(171,y+16));}
 }
 rail(c,27,178,strike_cursor,GAME_COMBOS);
 header(c,t->super_strikes);footer(c,t->back,game.combo_known>>strike_cursor&1?t->choose:"");
}
/* what the beast has left, after the fight */
static void spoils_page(GContext *c){
 pillars(c,26);
 for(int i=0;i<5&&spoil_first+i<current_round.loots;i++){
  int k=spoil_first+i,y=30+i*ROW,id=current_round.loot[k];row_plate(c,y,k==spoil_cursor);
  if(id>=LOOT_ELIXIR)stack_row(c,ICON_ELIXIRS+id-LOOT_ELIXIR,elixir_name((unsigned)(id-LOOT_ELIXIR)),0,y);
  else if(id>=LOOT_CLOAK)stack_row(c,ICON_CLOAKS+id-LOOT_CLOAK,cloak_name((unsigned)(id-LOOT_CLOAK)),0,y);
  else stack_row(c,ICON_SCROLLS+id,scroll_name((unsigned)id),0,y);
 }
 rail(c,27,178,spoil_cursor,current_round.loots);header(c,gt()->found);footer(c,"",gt()->ok);
}
static void building_info(GContext *c){
 const GameText *t=gt();bmp(c,buildings[selected],86,42);
 wrapped(c,locales[language].buildings[selected],15,76,170,2);
 if(selected==TEMPLE){hooks(c,130);text_at(c,t->test_heal,24,143,151,true);hint(c,t->back);}
 else{wrapped(c,t->unavailable,15,125,170,2);hint(c,t->back);}
}
/* ---- windows over a screen ---- */
static int menu_items(const char *out[3]){
 const GameText *t=gt();
 if(screen==BESTIARY){out[0]=t->fight;out[1]=t->info;return 2;}
 if(screen==MONSTER){out[0]=t->fight;return 1;}
 if(screen==SHOP_LIST){out[0]=t->buy;out[1]=t->info;return 2;}
 int id,n=0;
 if(inventory_count()){
  RowKind kind=inventory_row(inv_cursor,&id);
  if(kind==ROW_ELIXIR)out[n++]=t->use;
  else if(kind!=ROW_SCROLL)out[n++]=(kind==ROW_CLOAK?game.cloak==id+1:game_worn(&game,(unsigned)id))?t->remove:t->equip;
  out[n++]=t->info;
 }
 out[n++]=inv_things?t->clothes:t->things;return n; /* the other part of the inventory */
}
static void menu_window(GContext *c){
 const char *s[3];int n=menu_items(s);
 for(int i=0;i<n;i++){
  int y=FOOT_TOP-18*(n-i);
  bmp(c,i==menu_cursor?menu_on:menu_off,44,y);
  ink=i==menu_cursor?GColorWhite:GColorLightGray;text_at(c,s[i],50,y+3,144,true);ink=GColorWhite;
 }
 footer(c,gt()->cancel,gt()->ok);
}
static void popup_window(GContext *c){
 const GameText *t=gt();char b[64];
 rect(c,25,41,150,150,GColorDarkGray);
 bmp(c,popup_box[0],20,36);bmp(c,popup_box[1],20,191);bmp(c,popup_box[2],20,41);bmp(c,popup_box[3],175,41);
 if(popup==NOTE){
  wrapped(c,note_title,28,58,144,3);
  int y=108;const char *s=note_text;
  while(*s){ /* one line of the text to a line of the window */
   const char *end=strchr(s,'\n');size_t n=end?(size_t)(end-s):strlen(s);char line[160];
   if(n>=sizeof(line))n=sizeof(line)-1;
   memcpy(line,s,n);line[n]=0;wrapped(c,line,28,y,144,2);y+=text_width(line)>144?30:15;s=end?end+1:s+strlen(s);
  }
  footer(c,"",t->ok);
 }else if(popup==BUY_QUESTION){
  wrapped(c,t->buy_question,28,66,144,2);wrapped(c,shop_name(item_cursor),28,100,144,3);
  money_at(c,shop_price(item_cursor),28,150,144,true);footer(c,t->cancel,t->ok);
 }else if(popup==FIGHT_RESULT){
  const Round *r=&current_round;
  text_at(c,r->won?t->victory:t->defeat,28,84,144,true);
  if(r->won){
   snprintf(b,sizeof(b),"%s: +%lu",t->xp,(unsigned long)r->xp);text_at(c,b,28,102,144,true);
   money_at(c,r->bronze,28,118,144,true);
   if(r->levels_gained){ink=GColorYellow;text_at(c,t->lvlup,28,142,144,true);ink=GColorWhite;money_at(c,r->level_bonus,28,156,144,true);}
   if(r->loots){snprintf(b,sizeof(b),"%s: %u",t->found,r->loots);ink=GColorYellow;text_at(c,b,28,54,144,true);ink=GColorWhite;}
  }else wrapped(c,t->dead,28,110,144,3);
  footer(c,"",t->ok);
 }
}
static void draw(Layer *layer,GContext *c){
 (void)layer;const Strings *t=&locales[language];ink=GColorWhite;
 graphics_context_set_compositing_mode(c,GCompOpSet);rect(c,0,0,WIDTH,HEIGHT,GColorBlack);
 switch(screen){
 case SHOP_LIST:shop_list(c);break;
 case BESTIARY:bestiary_page(c);break;
 case MONSTER:monster_page(c);break;
 case BATTLE:battle_page(c);break;
 case BACKPACK:backpack_page(c);break;
 case STRIKES:strikes_page(c);break;
 case SPOILS:spoils_page(c);break;
 default:
  tile(c,pillar[0],0,29,12,194);tile(c,pillar[1],188,29,12,194);title_strip(c);tile(c,rivets,0,223,WIDTH,5);
  if(screen==BUILDING_INFO)building_info(c);
  else if(tab==BUILDINGS){
   bmp(c,city,12,29);
   for(int i=0;i<VISIBLE&&first+i<N_BUILDINGS;i++){
    int idx=first+i,y=59+i*40;if(idx==selected)hooks(c,y);
    bmp(c,buildings[idx],24,y+5);text_at(c,t->buildings[idx],54,y+13,120,false);
   }
   rail(c,59,162,selected,N_BUILDINGS);
  }else if(tab==SETTINGS)draw_settings(c,t);
  else if(tab==CHARACTER)character_page(c);
  else if(tab==INVENTORY)inventory_page(c);
  else {bmp(c,location,86,76);text_at(c,gt()->locations_wait,15,120,170,true);hint(c,gt()->offline);}
 }
 if(menu_open)menu_window(c);
 if(popup)popup_window(c);
}
/* ---- buttons ---- */
static void list_step(int *cur,int *begin,int n,int visible,int d){
 if(n<=0){*cur=*begin=0;return;}
 *cur+=d;if(*cur<0)*cur=0;if(*cur>=n)*cur=n-1;
 if(*cur<*begin)*begin=*cur;
 if(*cur>=*begin+visible)*begin=*cur-visible+1;
}
static void step(int d){
 slide=0;
 if(popup)return;
 if(menu_open){const char *s[3];int n=menu_items(s);menu_cursor=(menu_cursor+d+n)%n;refresh();return;}
 switch(screen){
 case BATTLE:if(!playing&&!end_ticks){zone+=d;if(zone<ZONE_UP)zone=ZONE_UP;if(zone>ZONE_DOWN)zone=ZONE_DOWN;}break;
 case BACKPACK:list_step(&pack_cursor,&pack_first,(int)game_scroll_kinds(&game),5,d);break;
 case SHOP_LIST:list_step(&item_cursor,&item_first,section_count(),4,d);break;
 case SPOILS:list_step(&spoil_cursor,&spoil_first,current_round.loots,5,d);break;
 case STRIKES:list_step(&strike_cursor,&strike_first,GAME_COMBOS,5,d);break;
 case BESTIARY:list_step(&enemy_cursor,&enemy_first,MOB_COUNT,5,d);break;
 case LIST:
  if(tab==SETTINGS){language_cursor=(language_cursor+d+LANGUAGE_COUNT)%LANGUAGE_COUNT;save_status=0;}
  else if(tab==BUILDINGS)list_step(&selected,&first,N_BUILDINGS,VISIBLE,d);
  else if(tab==INVENTORY){list_step(&inv_cursor,&inv_first,inventory_count(),5,d);}
  break;
 default:break;
 }
 refresh();
}
static void back(ClickRecognizerRef r,void *c);
static void change_tab(int d){
 if(popup||menu_open)return;
 if(screen==BATTLE||screen==BACKPACK){back(NULL,NULL);return;} /* two tabs: the other one */
 if(screen==SHOP_LIST){section=(section+d+SECTIONS)%SECTIONS;item_cursor=item_first=0;load_pictures();refresh();return;}
 tab=(Tab)((tab+d+TAB_COUNT)%TAB_COUNT);
 if(tab==SETTINGS){language_cursor=language;save_status=0;}
 go(LIST);
}
static void up(ClickRecognizerRef r,void *c){(void)r;(void)c;step(-1);}
static void down(ClickRecognizerRef r,void *c){(void)r;(void)c;step(1);}
static void long_up(ClickRecognizerRef r,void *c){(void)r;(void)c;change_tab(-1);}
static void long_down(ClickRecognizerRef r,void *c){(void)r;(void)c;change_tab(1);}
static const char *status_text(GameStatus status){
 const GameText *t=gt();
 return status==GAME_LOCKED?t->locked:status==GAME_POOR?t->poor:status==GAME_OWNED?t->already:status==GAME_DEAD?t->dead:status==GAME_FULL?t->full:status==GAME_WEAKER?t->weaker:t->unavailable;
}
static void item_note(unsigned id){
 const GameText *t=gt();const EldorItemData *v=&ELDOR_ITEMS[id];char b[160];int n=snprintf(b,sizeof(b),"%s %u",t->level,v->required_level);
 if(v->hp)n+=snprintf(b+n,sizeof(b)-n,"\n%s +%u",t->health,v->hp);
 if(v->damage)n+=snprintf(b+n,sizeof(b)-n,"\n%s +%u",t->damage,v->damage);
 snprintf(b+n,sizeof(b)-n,"\n%s %u",t->durability,v->durability);
 note(item_name(id),b);
}
static void scroll_note(int id){
 const GameText *t=gt();const ScrollData *d=&game_scrolls[id];char b[160]="";int n=0;
 if(d->kind==FX_HEAL)n=snprintf(b,sizeof(b),"%s +%u",t->health,d->power);
 else if(d->power)n=snprintf(b,sizeof(b),"%s +%u",t->damage,d->power);
 if(d->ticks){
  n+=snprintf(b+n,sizeof(b)-n,"%s%s (",n?"\n":"",d->kind==FX_POISON?t->poison:t->burn);
  for(unsigned i=0;i<d->ticks;i++)n+=snprintf(b+n,sizeof(b)-n,i?",%u":"%u",d->tick);
  snprintf(b+n,sizeof(b)-n,")");
 }
 note(scroll_name((unsigned)(id)),b);
}
static void elixir_note(int id){
 const GameText *t=gt();const ElixirData *e=&game_elixirs[id];char b[160];int n=0;
 if(e->price)n=snprintf(b,sizeof(b),"%s %u\n",t->level,e->level);
 if(e->kind==ELIXIR_HEALTH)snprintf(b+n,sizeof(b)-n,"%s +%u",t->health,e->power);
 else{
  n+=snprintf(b+n,sizeof(b)-n,"%s +%u%%\n",e->kind==ELIXIR_REST?t->regeneration:e->kind==ELIXIR_POWER?t->damage:e->kind==ELIXIR_STAMINA?t->health:t->armour,e->power);
  if(e->kind==ELIXIR_STONE)n+=snprintf(b+n,sizeof(b)-n,"%s -%u%%\n",t->regeneration,e->power);
  snprintf(b+n,sizeof(b)-n,"%s",t->lasts);
 }
 note(elixir_name((unsigned)id),b);
}
static void drink(int id){
 const GameText *t=gt();char b[48];GameStatus s=game_drink(&game,(unsigned)id,(uint32_t)time(NULL));
 if(s!=GAME_OK){note(elixir_name((unsigned)id),status_text(s));return;}
 save_game();
 if(game_elixirs[id].kind!=ELIXIR_HEALTH){elixir_note(id);return;}
 snprintf(b,sizeof(b),"%s %u / %u",t->health,game.hp,game_max_hp(&game));note(elixir_name((unsigned)id),b);
}
static void cloak_note(int id){
 const GameText *t=gt();char b[160];int n=snprintf(b,sizeof(b),"%s 10%%",t->chance);
 if(id==CLOAK_POWER||id==CLOAK_VAMPIRE)n+=snprintf(b+n,sizeof(b)-n,"\n%s +10%%",t->damage);
 if(id==CLOAK_VAMPIRE)snprintf(b+n,sizeof(b)-n,"\n%s +10%%",t->health);
 if(id==CLOAK_FIRE||id==CLOAK_BLOOD)snprintf(b+n,sizeof(b)-n,"\n%s\n(10%%,10%%,10%%)",id==CLOAK_FIRE?t->burn:t->bleeding);
 note(cloak_name((unsigned)(id)),b);
}
static void begin_fight(void){
 catch_up();GameStatus s=game_begin(&game,(unsigned)enemy_cursor);
 if(s!=GAME_OK){note(enemy_name((unsigned)(enemy_cursor)),status_text(s));return;}
 save_game();enter_fight();
}
static void show_monster(void){
 go(MONSTER);play(&foe_actor,&foe,ANIM_IDLE);play(&hero_actor,&body,ANIM_IDLE);
}
static void choose_menu(void){
 int pick=menu_cursor;menu_open=false;
 if(screen==BESTIARY){if(pick)show_monster();else begin_fight();}
 else if(screen==MONSTER)begin_fight();
 else if(screen==SHOP_LIST){
  if(!pick)show_popup(BUY_QUESTION);
  else if(section_slot[section]==SCROLL_SECTION)scroll_note(item_cursor);
  else if(section_slot[section]==ELIXIR_SECTION)elixir_note(game_shop_elixirs[item_cursor]);
  else item_note((unsigned)shop_item());
 }else{
  const char *s[3];int id;
  if(pick==menu_items(s)-1){inv_things=!inv_things;inv_cursor=inv_first=slide=0;return;}
  RowKind kind=inventory_row(inv_cursor,&id);
  if(kind==ROW_SCROLL)scroll_note(id);
  else if(kind==ROW_ELIXIR){
   if(pick)elixir_note(id);else{drink(id);list_step(&inv_cursor,&inv_first,inventory_count(),5,0);}
  }else if(pick){if(kind==ROW_CLOAK)cloak_note(id);else item_note((unsigned)id);}
  else if(kind==ROW_CLOAK){game_wear_cloak(&game,(unsigned)id);save_game();hero_change(8);}
  else {
   GameStatus s=game_equip(&game,(unsigned)id);
   if(s==GAME_OK){save_game();hero_change((int)id%8);}else note(item_name((unsigned)id),status_text(s));
  }
 }
}
static void open_menu(void){menu_open=true;menu_cursor=0;load_pictures();}
static void ok(ClickRecognizerRef r,void *c){
 (void)r;(void)c;const GameText *t=gt();GameStatus s;
 if(popup==BUY_QUESTION){
  int kind=section_slot[section];unsigned level=kind<8?ELDOR_ITEMS[shop_item()].required_level:0;
  if(kind==ELIXIR_SECTION){unsigned id=game_shop_elixirs[item_cursor];level=game_elixirs[id].level;s=game_buy_elixir(&game,id);}
  else s=kind==SCROLL_SECTION?game_buy_scroll(&game,(unsigned)item_cursor):game_buy(&game,(unsigned)shop_item());
  if(s==GAME_OK)save_game();
  if(s==GAME_LOCKED){char b[96];snprintf(b,sizeof(b),"%s\n%s %u",t->locked,t->level,level);note(shop_name(item_cursor),b);}
  else note(shop_name(item_cursor),s==GAME_OK?t->bought:status_text(s));
  return;
 }
 if(popup==FIGHT_RESULT){end_ticks=0;catch_up();spoil_cursor=spoil_first=0;go(current_round.won&&current_round.loots?SPOILS:BESTIARY);return;}
 if(popup){popup=NO_POPUP;load_pictures();refresh();return;}
 if(menu_open){choose_menu();load_pictures();refresh();return;}
 switch(screen){
 case BUILDING_INFO:
  if(selected==TEMPLE){game_test_restore(&game);save_game();note(locales[language].buildings[TEMPLE],t->test_healed);}else go(LIST);
  break;
 case SHOP_LIST:case BESTIARY:case MONSTER:open_menu();break;
 case SPOILS:go(BESTIARY);break;
 case STRIKES:if(game.combo_known>>strike_cursor&1){game.hint=(uint8_t)(strike_cursor+1);save_game();}break;
 case BATTLE:if(!playing&&!end_ticks)take_turn(zone);break;
 case BACKPACK:
  if(game_scroll_kinds(&game)){
   int pick=game_scroll_at(&game,(unsigned)pack_cursor);chosen_scroll=chosen_scroll==pick?NO_SCROLL:pick;
   go(BATTLE);
  }
  break;
 case LIST:
  if(tab==SETTINGS){language=(Language)language_cursor;save_status=persist_write_int(LANGUAGE_KEY,(int32_t)language)==(status_t)sizeof(int32_t)?1:2;}
  else if(tab==BUILDINGS){
   if(selected==SHOP){section=item_cursor=item_first=0;go(SHOP_LIST);}
   else go(selected==BESTIARY_HOUSE?BESTIARY:selected==SCHOOL?STRIKES:BUILDING_INFO);
  }
  else if(tab==INVENTORY)open_menu();
  break;
 }
 refresh();
}
static void back(ClickRecognizerRef r,void *c){
 (void)r;(void)c;
 if(popup==FIGHT_RESULT){ok(r,c);return;}
 if(popup||menu_open){popup=NO_POPUP;menu_open=false;load_pictures();refresh();return;}
 switch(screen){
 case BATTLE:if(!playing&&!end_ticks){pack_cursor=pack_first=0;go(BACKPACK);}break;
 case BACKPACK:go(BATTLE);break;
 case MONSTER:case SPOILS:go(BESTIARY);break;
 case LIST:window_stack_pop(true);return;
 default:go(LIST);break;
 }
}
static void clicks(void *ctx){
 (void)ctx;window_single_click_subscribe(BUTTON_ID_UP,up);window_single_click_subscribe(BUTTON_ID_DOWN,down);
 window_long_click_subscribe(BUTTON_ID_UP,HOLD_MS,long_up,NULL);window_long_click_subscribe(BUTTON_ID_DOWN,HOLD_MS,long_down,NULL);
 window_single_click_subscribe(BUTTON_ID_SELECT,ok);window_single_click_subscribe(BUTTON_ID_BACK,back);
}
static void minute(struct tm *now,TimeUnits units){(void)now;(void)units;catch_up();if(!playing&&!end_ticks)shown_hp=game.hp;refresh();}
static void load(Window *w){
 canvas=layer_create(layer_get_bounds(window_get_root_layer(w)));layer_set_update_proc(canvas,draw);layer_add_child(window_get_root_layer(w),canvas);
}
static void unload(Window *w){(void)w;layer_destroy(canvas);canvas=NULL;}
int main(void){
 uint8_t saved[sizeof(GameSave)];int size=persist_read_data(GAME_SAVE_KEY,saved,sizeof(saved));
 if(size<=0||!game_load(&game,saved,size))game_init(&game,(uint32_t)time(NULL));
 catch_up();save_game();
 if(persist_exists(LANGUAGE_KEY)){
  int32_t stored=persist_read_int(LANGUAGE_KEY);
  if(stored>=0&&stored<LANGUAGE_COUNT)language=(Language)stored;
 }
 language_cursor=language;
 for(int i=0;i<6;i++)tab_parts[i]=gbitmap_create_with_resource(tid[i]);
 for(int i=0;i<10;i++)orn[i]=gbitmap_create_with_resource(oid[i]);
 pillar[0]=gbitmap_create_with_resource(RESOURCE_ID_PILLAR_0);pillar[1]=gbitmap_create_with_resource(RESOURCE_ID_PILLAR_1);
 rivets=gbitmap_create_with_resource(RESOURCE_ID_RIVETS);
 foot=gbitmap_create_with_resource(RESOURCE_ID_FOOT);
 window=window_create();window_set_window_handlers(window,(WindowHandlers){.load=load,.unload=unload});window_set_click_config_provider(window,clicks);window_stack_push(window,true);
 if(game.opponent){selected=BESTIARY_HOUSE;first=N_BUILDINGS-VISIBLE;enemy_cursor=game.opponent-1;enemy_first=enemy_cursor>4?enemy_cursor-4:0;enter_fight();}
 else go(LIST);
 tick_timer_service_subscribe(MINUTE_UNIT,minute);
 app_event_loop();
 tick_timer_service_unsubscribe();if(ticker)app_timer_cancel(ticker);
 catch_up();save_game();window_destroy(window);
}
