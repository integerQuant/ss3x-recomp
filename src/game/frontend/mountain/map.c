#include "media/title_data.h"
#include "frontend/mountain/map.h"
#include "services/game/game_services.h"
#include "services/modes/game_mode.h"
#include "gameplay/awards/world.h"
#include "services/game/game_configuration.h"
#include <stdio.h>
#include "frontend/riders/character_process.h"
#include "rendering/textures/map_textures.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/context.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/first_state_context.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>

int32_t ssx3_frontend_map_event_type(int32_t course)
{
 static const int8_t types[17]={0,0,0,0,0,1,1,1,3,3,3,2,2,2,12,12,12};
 return course>=0&&course<17?types[course]:12;
}
/* C48F0 publishes into the real title-owned buffer. Languages outside the
 * four authored cases leave the preceding buffer untouched. */
int ssx3_frontend_map_format_time(struct ssx3_game_mode_process *mode,
 const struct ssx3_game_configuration *config,int32_t seconds,const char **out)
{
 if(!mode||!config||!out)return EINVAL;
 unsigned language=(config->current.flags>>22)&7u;
 if(language<4){
  int32_t whole=seconds/60,remainder=seconds%60;
  float minutes=ssx3_native_original_i32_f32(whole);
  float rest=ssx3_native_original_i32_f32(remainder);
  int n=snprintf(mode->map_time_text,sizeof mode->map_time_text,
   (language==0||language==2)?"%02.0f:%02.0f":"%02.0f\'%02.0f\"",(double)minutes,(double)rest);
  if(n<0||(size_t)n>=sizeof mode->map_time_text)return EOVERFLOW;
 }
 *out=mode->map_time_text;return 0;
}
const struct ssx3_frontend_map_event *ssx3_frontend_map_catalog_event(
 const struct ssx3_frontend_map_catalog *catalog,int32_t peak,unsigned row)
{
 if(!catalog)return NULL;
 /* B5E00 defaults an out-of-domain peak to the first authored descriptor. */
 switch(peak){
 case 0:return row<12?&catalog->first[row]:NULL;
 case 1:return row<15?&catalog->second[row]:NULL;
 case 2:return row<24?&catalog->third[row]:NULL;
 default:return &catalog->first[0];
 }
}
int ssx3_frontend_map_image_open(struct ssx3_frontend_map_image *image,struct ssx3_map_textures *textures)
{
 if(!image||!textures)return EINVAL;if(image->owned)return EBUSY;int32_t slot=-1;
 int e=ssx3_map_texture_reserve(textures,image,&slot);if(e)return e;
 *image=(struct ssx3_frontend_map_image){.slot=slot,.owned=1};return 0;
}
int ssx3_frontend_map_image_select(struct ssx3_frontend_map_image *image,struct ssx3_map_textures *textures,int32_t stage,int32_t peak)
{
 if(!image||!textures||!image->owned||image->slot<0||image->slot>=5)return EINVAL;
 int32_t desired;if(stage==0)desired=1;else if(stage>0&&stage<3){
  if(peak<0||peak>=3)return EINVAL;desired=peak+2;
 }else return 0;
 if(image->phase&&image->pending!=desired)return EBUSY;
 if(!image->phase){if(image->displayed==desired)return 0;image->pending=desired;image->phase=1;}
 if(image->phase==1){int e=ssx3_map_texture_release_owned(textures,image,(unsigned)image->slot);if(e)return e;image->phase=2;}
 int e=desired==1?ssx3_map_texture_queue_mountain_owned(textures,image,(unsigned)image->slot,1):
  ssx3_map_texture_queue_peak_owned(textures,image,(unsigned)(desired-2),(unsigned)image->slot,1);
 if(e)return e;image->displayed=desired;image->pending=0;image->phase=0;image->ready=0;return 0;
}
int ssx3_frontend_map_image_close(struct ssx3_frontend_map_image *image,struct ssx3_map_textures *textures)
{
 if(!image||!textures||!image->owned||image->slot<0||image->slot>=5)return EINVAL;
 int e=ssx3_map_texture_release_owned(textures,image,(unsigned)image->slot);if(e)return e;
 e=ssx3_map_texture_unreserve(textures,image,(unsigned)image->slot);if(e)return e;
 *image=(struct ssx3_frontend_map_image){.slot=-1};return 0;
}
static void map_visibility(struct ssx3_ui_screen *screen,const char *name,int visible)
{struct ssx3_ui_object *o=ssx3_ui_context_find(screen->context,ssx3_ui_name_id(name));if(o)ssx3_ui_object_set_visible(o,visible);}
int ssx3_frontend_map_image_update(struct ssx3_frontend_map_image *image,struct ssx3_map_textures *textures,
 struct ssx3_ui_screen *screen,struct ssx3_ui_sprite *sprite,int32_t stage,int32_t context_kind,
 int32_t selected_peak,int map_tab,int closing)
{
 if(!image||!textures||!screen||!sprite||!image->owned||image->slot<0||image->slot>=5)return EINVAL;
 if(image->ready){
  if(ssx3_native_original_compare_f32(image->opacity,1.0f)==SSX3_NUM_LESS)
   image->opacity=ssx3_native_original_add_f32(image->opacity,0.1f);
  sprite->object.color[0]=image->opacity;ssx3_ui_object_set_visible(&sprite->object,1);
 }else {image->opacity=0.0f;ssx3_ui_object_set_visible(&sprite->object,0);}
 if(stage==0){map_visibility(screen,"peak1outline",image->ready);map_visibility(screen,"peak2outline",image->ready);
  map_visibility(screen,"peak3outline   ",image->ready);}
 else map_visibility(screen,"Indicators",image->ready);
 if(closing)return 0;
 static const char *const here[]={"P1you are here","P2you are here","P3you are here"};
 for(int i=0;i<3;i++)map_visibility(screen,here[i],image->ready&&stage==0&&i==selected_peak&&!map_tab&&context_kind!=0&&context_kind!=1);
 if(!image->ready&&ssx3_map_texture_state(textures,(unsigned)image->slot)==3){
  int32_t selector=textures->slots[image->slot].texture;if(selector<0)return EIO;
  sprite->texture=NULL;sprite->fallback_texture_selector=selector;image->ready=1;image->opacity=0.0f;
 }
 return 0;
}

/* B6C60: session two requires both actual profile records to have each
 * peak; the other sessions use the selected live player's mapped record. */
int ssx3_frontend_map_event_completed(struct ssx3_character_settings *settings,
 struct ssx3_character_settings *scores,const struct ssx3_frontend_map_event *event,int32_t peak,int *completed)
{
 if(!settings||!scores||!event||!completed)return EINVAL;
 *completed=0;if(event->id==23)return 0;
 if(event->argument==4||event->argument==5){
  unsigned lane=peak==1?1:peak==2?2:0;
  unsigned bit=(event->argument==4?14u:17u)+lane;
  *completed=((settings->selection_flags>>bit)&1u)==0;return 0;
 }
 struct ssx3_character_score *score=ssx3_character_score_for_event(scores,event->id,event->argument);
 *completed=score&&score->selection!=-1;return 0;
}
int ssx3_frontend_map_challenge_credit(const struct ssx3_frontend_map_catalog *catalog,struct ssx3_character_settings *raw,
 int index,int32_t *amount)
{
 if(!catalog||!raw||!amount||index<0||index>=88)return EINVAL;
 *amount=0;
 if(raw->descriptors[index]&8u)return 0;
 raw->descriptors[index]|=8u;
 int kind=catalog->descriptor_kind[index];*amount=kind==2?4000:kind==3?6000:2000;
 return 0;
}
int ssx3_frontend_map_challenge_retire(const struct ssx3_frontend_map_catalog *catalog,struct ssx3_character_settings *raw,
 int index,int32_t *next)
{
 if(!catalog||!raw||!next||index<0||index>=88)return EINVAL;
 *next=catalog->descriptor_next[index];
 if(*next!=-1)raw->descriptors[index]&=~UINT32_C(0x10);
 return 0;
}
int ssx3_frontend_map_challenge_unlock(const struct ssx3_frontend_map_catalog *catalog,struct ssx3_character_settings *raw,
 int32_t id,int *index)
{
 if(!catalog||!raw||!index)return EINVAL;
 int i=0;while(i<88&&catalog->descriptor_ids[i]!=id)++i;
 if(i==88)return ERANGE;
 if(raw->descriptors[i]&1u)raw->descriptors[i]=(raw->descriptors[i]&~UINT32_C(1))|2u|0x10u;
 *index=i;return 0;
}
/* B5FA0: Event contexts deliberately decline the alternate map unlock;
 * other callers inspect the genuine profile flag bits through 50AA0/50D00. */
int ssx3_frontend_map_career_group(const struct ssx3_frontend_map_catalog *catalog,
 const struct ssx3_character_settings *mapped,const struct ssx3_character_settings *raw,
 int32_t peak,int32_t *items,int32_t *item_total,int32_t *challenges,int32_t *challenge_total)
{
 if(!catalog||!mapped||!raw||!items||!item_total||!challenges||!challenge_total)return EINVAL;
 int32_t found=0,total=0,marked=0,all=0;
 for(unsigned i=0;i<22;i++)if(catalog->course_peak[i]==peak){
  int8_t value;memcpy(&value,&mapped->records[i].enabled,1);found+=value;total+=catalog->course_collectibles[i];}
 for(unsigned i=0;i<88;i++)if(catalog->descriptor_groups[i]==peak){
  ++all;if(raw->descriptors[i]&8u)++marked;}
 *items=found;*item_total=total;*challenges=marked;*challenge_total=all;return 0;
}
int ssx3_frontend_map_career_stats(const struct ssx3_frontend_map_catalog *catalog,
 struct ssx3_character_settings *mapped,struct ssx3_character_settings *raw,
 struct ssx3_frontend_map_career_stats *out)
{
 if(!catalog||!mapped||!raw||!out)return EINVAL;
 struct ssx3_frontend_map_career_stats value={0};
 for(unsigned p=0;p<3;p++)for(unsigned group=0;group<2;group++){
  unsigned count=group==0?(p==2?3u:4u):5u;
  for(unsigned i=0;i<count;i++){
   const struct ssx3_frontend_map_event *e=group==0?&catalog->first[p*4+i]:&catalog->second[p*5+i];
   int v=e->argument;
   if((group==0&&(v==4||v==6||v==7||v==8))||
      (group==1&&(v==5||v==9||v==10||v==11)))continue;
   const struct ssx3_character_score *score=ssx3_character_score_for_event(raw,e->id,v);
   if(score&&(score->selection==0||score->selection==1))value.gold++;
  }
 }
 for(int id=14;id<=16;id++){
  int variants[4]={4,6+(id-14),5,9+(id-14)};
  for(unsigned i=0;i<4;i++){
   const struct ssx3_character_score *score=ssx3_character_score_for_event(raw,id,variants[i]);
   if(score&&score->selection!=-1)value.rival++;
  }
 }
 for(int peak=0;peak<3;peak++){
  int32_t items,total,challenges,all;
  int failure=ssx3_frontend_map_career_group(catalog,mapped,raw,peak,&items,&total,&challenges,&all);
  if(failure)return failure;
  value.items+=items;value.item_total+=total;value.challenges+=challenges;value.challenge_total+=all;
 }
 uint8_t high_bytes[8];memcpy(high_bytes,raw->secondary_counters,sizeof high_bytes);
 for(unsigned i=0;i<8;i++){int8_t n;memcpy(&n,&high_bytes[i],1);value.high+=n;}
 *out=value;return 0;
}
/* B7C30's x87 operations retain PC24 stages until the final F32 store. */
int32_t ssx3_frontend_map_career_percent(const struct ssx3_frontend_map_career_stats *s)
{
 if(!s)return 0;
 float challenges=ssx3_native_original_i32_f32(s->challenges);
 float all=ssx3_native_original_i32_f32(s->challenge_total);
 double sum=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(challenges),all);
 float items=ssx3_native_original_i32_f32(s->items);
 float item_total=ssx3_native_original_i32_f32(s->item_total);
 double next=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(items),item_total);
 sum=ssx3_native_pc24_add_registers(sum,next);
 float high=ssx3_native_original_i32_f32(s->high);
 sum=ssx3_native_pc24_add_registers(sum,ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(high),24.0f));
 float rival=ssx3_native_original_i32_f32(s->rival);
 sum=ssx3_native_pc24_add_registers(sum,ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(rival),12.0f));
 float gold=ssx3_native_original_i32_f32(s->gold);
 sum=ssx3_native_pc24_add_registers(sum,ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(gold),14.0f));
 float result=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(sum,0.05f));
 uint32_t bits;memcpy(&bits,&result,sizeof bits);if(bits==UINT32_C(0x42c80000))return 100;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(result,99.0f);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)return ssx3_float_to_game_int(result);
 return 99;
}
int ssx3_frontend_map_event_unlocked(const struct ssx3_character_settings *settings,
 int32_t context_kind,int32_t mode,int32_t peak,int *unlocked)
{
 if(!settings||!unlocked)return EINVAL;
 *unlocked=0;if(context_kind==0||context_kind==1)return 0;
 unsigned bit;
 if(mode==4||mode==5){if(peak<0||peak>2)return 0;bit=(mode==4?6u:9u)+(unsigned)peak;}
 else if(mode>=6&&mode<=11)bit=14u+(unsigned)(mode-6);
 else return 0;
 *unlocked=(int)((settings->selection_flags>>bit)&1u);return 0;
}
/* B8A20's location data comes from the actual player profile and kind-13
 * leaderboard; the C48F0 buffer remains title-owned across map contexts. */
int ssx3_frontend_map_location_stats(struct ssx3_game_services_owner *services,
 struct ssx3_game_mode_process *mode,const struct ssx3_frontend_map_catalog *catalog,
 struct ssx3_character_settings *mapped,struct ssx3_character_settings *raw,
 const struct ssx3_frontend_map_event *event,unsigned group,
 struct ssx3_frontend_map_location_stats *out,int *error)
{
 if(!error||!out)return 0;*error=0;
 if(!services||!mode||!catalog||!mapped||!raw||!event||group>=3||event->id<0||event->id>=22){*error=EINVAL;return 0;}
 struct ssx3_frontend_map_location_stats value={0};
 value.event_type=event->argument==12?ssx3_frontend_map_event_type(event->id):event->argument;
 const struct ssx3_character_score *score=ssx3_character_score_for_event(raw,event->id,event->argument);
 value.rank=score?score->selection:-1;
 if(group!=2&&!ssx3_game_services_map_highscore(services,raw,event->id,event->argument,&value.high_score,error))return 0;
 int8_t items;memcpy(&items,&mapped->records[event->id].enabled,1);
 value.items=items;value.item_total=catalog->course_collectibles[event->id];
 for(unsigned i=0;i<88;i++)if(catalog->descriptor_courses[i]==event->id){
  value.challenge_total++;if(raw->descriptors[i]&8u)value.challenges++;}
 if(group==0){struct ssx3_game_configuration *config=NULL;
  if(!ssx3_game_services_configuration(services,&config,error))return 0;
  *error=ssx3_frontend_map_format_time(mode,config,value.high_score,&value.time_text);if(*error)return 0;}
 *out=value;return 1;
}
int ssx3_frontend_map_refresh_peaks(struct ssx3_frontend_map_peaks *peaks,
 struct ssx3_game_services_owner *services,int8_t session,int *error)
{
 if(!error)return 0;*error=0;if(!peaks||!services){*error=EINVAL;return 0;}
 struct ssx3_frontend_map_peaks next={{1,1,1}};
 for(unsigned peak=1;peak<=2;peak++){
  int available=0;
  if(session==2){
   int32_t character;if(!ssx3_game_services_current_character(services,0,&character,error))return 0;
   if(character<0||character>=10){*error=EINVAL;return 0;}
   if(!ssx3_game_services_peak_available(services,0,(unsigned)character,(int32_t)peak,&available,error))return 0;
   if(available){if(!ssx3_game_services_current_character(services,1,&character,error))return 0;
    if(character<0||character>=10){*error=EINVAL;return 0;}
    if(!ssx3_game_services_peak_available(services,1,(unsigned)character,(int32_t)peak,&available,error))return 0;}
  }else if(!ssx3_game_services_player_peak_available(services,0,(int32_t)peak,&available,error))return 0;
  if(available)next.unavailable[peak]=0;
 }
 *peaks=next;return 1;
}
int ssx3_frontend_map_world_profiles(const struct ssx3_character_process *characters,unsigned player,
 const struct ssx3_character_settings **mapped,const struct ssx3_character_settings **raw)
{
 if(!characters||!mapped||!raw||player>=2)return EINVAL;
 int32_t slot,profile;
 if(!ssx3_character_find_selection(characters,(int32_t)player,&slot)||slot<0||slot>=6)return ENODATA;
 unsigned active=characters->active_selections[slot],first=characters->active_selections[0];
 if(active>=6||first>=6||!ssx3_character_selected_category(characters,(unsigned)slot,&profile)||
    profile<0||profile>=3)return ERANGE;
 int32_t rider=characters->selections[active].character,lead=characters->selections[first].character;
 if(rider<0||rider>=10||lead<0||lead>=10)return ERANGE;
 *mapped=&characters->profiles[profile][rider];
 *raw=&characters->profiles[0][lead];
 return 0;
}
int ssx3_frontend_map_score_complete(const struct ssx3_frontend_map_catalog *catalog,
 struct ssx3_character_process *characters,const struct ssx3_native_gameplay_state *gameplay,
 unsigned profile,unsigned character,unsigned peak,unsigned kind,int *complete,int *error)
{
 if(!error||!complete)return 0;*error=0;
 if(!catalog||!characters||profile>=3||character>=10||peak>=3){*error=EINVAL;return 0;}
 *complete=0;if(kind>3)return 1;
 struct ssx3_character_settings *settings=&characters->profiles[profile][character];
 if(kind<2){
  for(unsigned i=0;i<5;i++){
   /* 280978 stores (event kind, course). 52C00 reverses their argument
    * order for 58BC0; the typed score owner receives (course, event kind). */
   int event_kind=catalog->score_requirements[peak][kind][i][0];
   int course=catalog->score_requirements[peak][kind][i][1];
   if(event_kind<0)break;
   struct ssx3_character_score *score=ssx3_character_score_for_event(settings,course,event_kind);
   if(!score||score->selection==-1)return 1;
  }
  *complete=1;return 1;
 }
 if(kind==3){
  uint32_t progress=profile<=1?settings->progress[1]:0;
  *complete=progress>=(uint32_t)catalog->progress_thresholds[peak];return 1;
 }
 if(gameplay){
  const struct ssx3_character_settings *mapped,*raw;
  *error=ssx3_frontend_map_world_profiles(characters,profile,&mapped,&raw);
  if(!*error)*error=ssx3_rider_award_world_score_complete(catalog,mapped,raw,(int32_t)peak,complete);
  return !*error;
 }
 uint32_t groups;if(!ssx3_character_local_group_count(characters,profile,character,(int32_t)peak,&groups)){*error=EINVAL;return 0;}
 int32_t marked=0;for(unsigned i=0;i<88;i++)if(catalog->descriptor_groups[i]==(int32_t)peak&&(settings->descriptors[i]&8u))marked++;
 int have_group=0,have_marked=0;
 for(unsigned i=0;i<4;i++){
  if((int32_t)groups>=catalog->group_thresholds[peak][i])have_group=1;
  if(marked>=catalog->marked_thresholds[peak][i])have_marked=1;
 }
 *complete=have_group&&have_marked;return 1;
}
