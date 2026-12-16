#include "frontend/riders/character_process.h"

int ssx3_character_rider_detail_count(const struct ssx3_character_process *process,unsigned profile,unsigned character,unsigned *count)
{
 if(!process||!count||profile>=3||character>=10)return 0;
 const struct ssx3_character_settings *settings=&process->profiles[profile][character];
 uint32_t bits=(settings->detail[9]>>24)|(settings->detail[10]<<8);
 bits&=UINT32_C(0x000fffff);unsigned result=0;
 for(unsigned i=0;i<20;i++)result+=(bits>>i)&1u;
 *count=result;return 1;
}
#include "scene/particles/actions.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "frontend/riders/character_source_defaults.inc"

static uint32_t read_u32(const unsigned char *p)
{ return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }

void ssx3_character_process_construct(struct ssx3_character_process *p)
{
 static const char names[20][8]={"Brodi","Eddie","JP","Luther","Marisol",
  "Marty","Seeiah","Hiro","Jurgen","Luther","Stretch","Cudmore",
  "Bun San","Churchl","Gutless","Snowbal","Legend","? Rider","Canhuck","Myth"};
 memset(p,0,sizeof *p);
 memcpy(p->variant_names,names,sizeof names);
 for(unsigned profile=0;profile<3;profile++)for(unsigned mode=0;mode<10;mode++)
  for(unsigned i=0;i<0x20d;i++)p->profiles[profile][mode].equipment.entries[i].identifier=-1;
 memcpy(p->defaults.descriptors,source_descriptors,sizeof source_descriptors);
 memcpy(p->defaults.options.choice_count,source_choice_counts,sizeof source_choice_counts);
 memcpy(p->event_groups,source_event_groups,sizeof source_event_groups);
 for(unsigned i=0;i<10;i++) {
  p->defaults.modes[i].first_slot=source_mode_slots[i][0];
  p->defaults.modes[i].second_slot=source_mode_slots[i][1];
  p->defaults.modes[i].third_value=source_mode_slots[i][2];
 }
}

static int decode_database(struct ssx3_character_process *p,const unsigned char *bytes)
{
 for(unsigned i=0;i<10;i++) {
  const unsigned char *src=bytes+i*0x88;
  /* 4DB90 returns this field as a C string. A full-width unterminated
   * serialized value needs its actual following-string consumer converted. */
  if(!memchr(src+0x20,0,16))return 0;
  struct ssx3_character_metadata *out=&p->characters[i];
  memcpy(out->primary,src,32);
  memcpy(out->names[0],src+0x20,16);
  memcpy(out->names[1],src+0x30,16);
  out->attributes[0]=read_u32(src+0x40);
  out->attributes[1]=read_u32(src+0x44);
  out->attributes[2]=read_u32(src+0x48);
  memcpy(out->names[2],src+0x4c,16);
  memcpy(out->names[3],src+0x5c,16);
  out->attributes[3]=read_u32(src+0x6c);
  memcpy(out->names[4],src+0x70,16);
  out->attributes[4]=read_u32(src+0x80);
  out->attributes[5]=read_u32(src+0x84);
 }
 return 1;
}

enum ssx3_bolt_result ssx3_character_profile_reset(
 struct ssx3_character_process *p,unsigned profile,int reset_equipment)
{
 if(!p||profile>=3)return SSX3_BOLT_INVALID;
 for(unsigned mode=0;mode<10;mode++) {
  struct ssx3_character_settings *s=&p->profiles[profile][mode];
  enum ssx3_bolt_result result=ssx3_character_settings_reset(s,&p->defaults,
    p->value_defaults[mode].values,mode,reset_equipment);
  if(result!=SSX3_BOLT_OK)return result;
 }
 return SSX3_BOLT_OK;
}

enum ssx3_bolt_result ssx3_character_profile_copy(
 struct ssx3_character_settings destination[10],
 const struct ssx3_character_settings source[10])
{
 if(!destination||!source)return SSX3_BOLT_INVALID;
 for(unsigned i=0;i<10;i++) {
  struct ssx3_character_settings *d=&destination[i];
  const struct ssx3_character_settings *s=&source[i];
  if(d!=s) {
   d->enabled=s->enabled;
#define COPY_FIELD(field) memcpy(&d->field,&s->field,sizeof d->field)
   COPY_FIELD(current);COPY_FIELD(previous);COPY_FIELD(records);
   COPY_FIELD(descriptors);COPY_FIELD(selection_flags);COPY_FIELD(selection_count);
   COPY_FIELD(progress);COPY_FIELD(scores);COPY_FIELD(counters);
   COPY_FIELD(secondary_counters);COPY_FIELD(mode_slots);COPY_FIELD(values);
   COPY_FIELD(options);COPY_FIELD(results);COPY_FIELD(challenges);
   COPY_FIELD(challenge_flags);COPY_FIELD(result_flags);COPY_FIELD(result_enabled);
   COPY_FIELD(summary);COPY_FIELD(retained_summary);COPY_FIELD(detail);COPY_FIELD(detail_count);
#undef COPY_FIELD
  }
  enum ssx3_bolt_result result=ssx3_bolt_equipment_copy(&d->equipment,&s->equipment);
  if(result!=SSX3_BOLT_OK)return result;
 }
 return SSX3_BOLT_OK;
}

int ssx3_character_profile_reset_mode_slots(struct ssx3_character_process *p,unsigned profile)
{
 if(!p||profile>=3)return 0;
 for(unsigned mode=0;mode<10;mode++)
  ssx3_character_mode_slots_initialize(&p->profiles[profile][mode],&p->defaults,mode);
 return 1;
}

static enum ssx3_bolt_result exchange_equipment_catalog(struct ssx3_character_process *p,struct ssx3_bolt_catalog *next)
{
 struct ssx3_bolt_binding bindings[30]={{0}};
 enum ssx3_bolt_result result=SSX3_BOLT_OK;
 for(unsigned i=0;i<30;i++){
  struct ssx3_bolt_equipment *equipment=&p->profiles[i/10][i%10].equipment;
  if(equipment->catalog!=p->catalog){result=SSX3_BOLT_INVALID;break;}
  result=ssx3_bolt_equipment_prepare_binding(equipment,next,&bindings[i]);
  if(result!=SSX3_BOLT_OK)break;
 }
 if(result==SSX3_BOLT_OK)result=ssx3_bolt_catalog_exchange(p->catalog,next);
 for(unsigned i=0;i<30;i++){
  if(result==SSX3_BOLT_OK)ssx3_bolt_equipment_commit_binding(&p->profiles[i/10][i%10].equipment,&bindings[i]);
  else ssx3_bolt_equipment_discard_binding(&bindings[i]);
 }
 return result;
}
static int release_frontend_catalog(struct ssx3_character_process *p)
{
 if(!p->frontend_catalog)return 0;
 if(ssx3_bolt_catalog_close_decoded(p->frontend_catalog)!=SSX3_BOLT_OK)return EBUSY;
 free(p->frontend_catalog);p->frontend_catalog=NULL;return 0;
}
int ssx3_character_process_restore_active(struct ssx3_character_process *p)
{
 if(!p||!p->catalog||p->profiles_initialized!=30)return EINVAL;
 if(p->frontend_catalog){
  if(p->catalog->borrowers||p->catalog->equipment_owners!=30)return EBUSY;
  enum ssx3_bolt_result result=exchange_equipment_catalog(p,p->frontend_catalog);
  if(result!=SSX3_BOLT_OK)return result==SSX3_BOLT_NOMEM?ENOMEM:EINVAL;
  int e=release_frontend_catalog(p);if(e)return e;
 }
 for(unsigned profile=0;profile<3;profile++)for(unsigned mode=0;mode<10;mode++)
  ssx3_bolt_equipment_restore_active(&p->profiles[profile][mode].equipment);
 return 0;
}

enum ssx3_bolt_result ssx3_character_process_open(
 struct ssx3_character_process *p,struct ssx3_bolt_catalog *catalog,
 struct ssx3_native_file_channel *channel,int priority)
{
 if(!p||!catalog||!catalog->loaded||!channel||p->channel)return SSX3_BOLT_INVALID;
 p->channel=channel;p->catalog=catalog;p->priority=priority;
 enum ssx3_character_rewards_result rewards=ssx3_character_rewards_open(&p->rewards,channel,priority);
 if(rewards!=SSX3_CHARACTER_REWARDS_OK)
  return rewards==SSX3_CHARACTER_REWARDS_FILE?SSX3_BOLT_FILE:
   rewards==SSX3_CHARACTER_REWARDS_NOMEM?SSX3_BOLT_NOMEM:SSX3_BOLT_INVALID;
 for(unsigned i=0;i<19;i++)p->active_selections[i]=0;
 memset(p->selections,0,sizeof p->selections);
 for(unsigned i=0;i<6;i++) {
  p->active_selections[i]=i;p->active_selections[i+6]=i;
  p->selections[i].flags=2;p->selections[i].character=4;
 }
 if(!ssx3_ui_raw_file_load(&p->database_file,channel,"data/be/charDB.dbl",priority))
  return p->database_file.result.native_error==ENOMEM?SSX3_BOLT_NOMEM:SSX3_BOLT_FILE;
 if(!p->database_file.bytes||p->database_file.size<0x550)return SSX3_BOLT_INVALID;
 if(!decode_database(p,p->database_file.bytes))return SSX3_BOLT_INVALID;
 /* 4A670 frees only the copied database bytes. A completed failed CLOSE
  * already occurred inside176340; keep its real file for outer cleanup,
  * without retrying it or changing this startup decision here. */
 free(p->database_file.bytes);p->database_file.bytes=NULL;p->database_file.size=0;
 for(unsigned mode=0;mode<11;mode++) {
  p->value_defaults[mode].mode=(uint8_t)mode;
  for(unsigned i=0;i<7;i++) {
   uint8_t value=(uint8_t)(p->base_values[mode][i]+5u);
   p->value_defaults[mode].values[i]=value;
   p->value_defaults[mode].limits[i]=11;
  }
 }
 p->saved_flags[0]=p->saved_flags[1]=0;
 for(unsigned profile=0;profile<3;profile++)for(unsigned mode=0;mode<10;mode++) {
  struct ssx3_character_settings *s=&p->profiles[profile][mode];
  enum ssx3_bolt_result result=ssx3_bolt_equipment_open(&s->equipment,catalog,mode);
  if(result!=SSX3_BOLT_OK)return result;
  result=ssx3_character_settings_reset(s,&p->defaults,p->value_defaults[mode].values,mode,0);
  if(result!=SSX3_BOLT_OK)return result;
  ++p->profiles_initialized;
 }
 for(size_t i=0;i<sizeof source_threshold_updates/sizeof source_threshold_updates[0];i++) {
  const struct source_threshold_update *u=&source_threshold_updates[i];
  if(u->component)p->thresholds[u->index].second=u->value;
  else p->thresholds[u->index].first=u->value;
 }
 return SSX3_BOLT_OK;
}

struct ssx3_character_settings *ssx3_character_profile_mode(
 struct ssx3_character_process *p,unsigned profile,unsigned mode)
{ return p&&profile<3&&mode<10?&p->profiles[profile][mode]:NULL; }

const struct ssx3_character_metadata *ssx3_character_selected_metadata(
 const struct ssx3_character_process *p,unsigned selection)
{
 if(!p||selection>=19||p->active_selections[selection]>=6)return NULL;
 int index=p->selections[p->active_selections[selection]].character;
 return index>=0&&index<10?&p->characters[index]:NULL;
}

const char *ssx3_character_selected_name(const struct ssx3_character_process *p,unsigned selection)
{
 if(!p||selection>=19||p->active_selections[selection]>=6)return NULL;
 const struct ssx3_character_selection *active=&p->selections[p->active_selections[selection]];
 return ssx3_character_name(p,active->character,active->variant);
}

const char *ssx3_character_name(const struct ssx3_character_process *p,int32_t character,int32_t variant)
{
 if(!p)return NULL;
 if(variant>=10&&variant<30)return p->variant_names[(unsigned)variant-10];
 return character>=0&&character<10?p->characters[character].names[0]:NULL;
}

int ssx3_character_selected_category(const struct ssx3_character_process *p,
 unsigned selection,int32_t *category)
{
 if(!p||!category||selection>=19||p->active_selections[selection]>=6)return 0;
 const struct ssx3_character_selection *s=&p->selections[p->active_selections[selection]];
 *category=s->identity==-1?2:(int32_t)(s->flags&1u);return 1;
}

int ssx3_character_find_selection(const struct ssx3_character_process *p,
 int32_t flag,int32_t *selection)
{
 if(!p||!selection)return 0;
 for(unsigned i=0;i<6;i++) {
  unsigned index=p->active_selections[i];
  if(index>=6)return 0;
  if((int32_t)(p->selections[index].flags&1u)==flag){*selection=(int32_t)i;return 1;}
 }
 *selection=-1;return 1;
}

const struct ssx3_character_threshold *ssx3_character_threshold(
 const struct ssx3_character_process *p,unsigned index)
{return p&&index<85?&p->thresholds[index]:NULL;}

struct ssx3_character_score *ssx3_character_score_for_event(
 struct ssx3_character_settings *s,int32_t event,int32_t variant)
{
 if(!s||event<0||event>=17)return NULL;
 int32_t index=26;
 if(variant>=6&&variant<=11)index=variant-6;
 else for(unsigned i=0;i<2;i++)
  if(source_score_mapping[event][i][0]==variant) {
   index=source_score_mapping[event][i][1];break;
  }
 return index>=0&&index<26?&s->scores[index]:NULL;
}

int ssx3_character_score_update_value(struct ssx3_character_settings *s,
 int32_t event,int32_t variant,uint32_t value)
{
 /*58CD8 ->58CC5 selects higher for1/2/3/5, lower for0/4/6/7/8. */
 static const uint8_t higher_is_better[9]={0,1,1,1,0,1,0,0,0};
 struct ssx3_character_score *score=ssx3_character_score_for_event(s,event,variant);
 if(!score||!value)return 0;
 int higher=(uint32_t)variant>8||higher_is_better[variant];
 if(score->value && (higher?score->value>=value:score->value<=value))return 0;
 score->value=value;return 1;
}

int ssx3_character_score_update_rank(const struct ssx3_character_process *p,struct ssx3_character_settings *s,
 int32_t event,int32_t variant,int32_t rank)
{
 if(!p||rank==-1)return 0;
 struct ssx3_character_score *score=ssx3_character_score_for_event(s,event,variant);
 if(!score)return 0;
 score->state=1;
 if(rank==0||rank==1)++score->flags;
 if(score->selection!=-1&&rank>=score->selection)return 0;
 if(score->selection==-1) {
  if(variant>=0&&variant<=3) {
   int32_t group=p->event_groups[event];
   if(group<0||group>=3)return 0;
   unsigned counter=(unsigned)group*2;
   if(variant==0)++s->counters[counter];
   else ++s->counters[counter+1];
  }
 }
 score->selection=(int8_t)(uint8_t)rank;
 return 1;
}

void ssx3_character_progress_set(struct ssx3_character_settings *s,unsigned bit,int enabled)
{
 uint32_t mask=UINT32_C(1)<<(bit&31);
 if(enabled)s->progress[2]|=mask;else s->progress[2]&=~mask;
}

int ssx3_character_progress_category(const struct ssx3_character_settings *s,unsigned category)
{
 static const uint32_t masks[3]={0x064923,0x18924c,0x21a490};
 return s&&category<3&&(s->progress[2]&masks[category])!=0;
}

int ssx3_character_local_group_count(const struct ssx3_character_process *p,
 unsigned profile,unsigned mode,int32_t group,uint32_t *count)
{
 if(!p||!count||profile>=3||mode>=10)return 0;
 uint32_t result=0;
 const struct ssx3_character_settings *s=&p->profiles[profile][mode];
 for(unsigned i=0;i<22;i++)if(p->event_groups[i]==group) {
  uint32_t first=s->records[i].value[0],second=s->records[i].value[1];
  for(unsigned bit=0;bit<32;bit++)result+=(first>>bit)&1u;
  for(unsigned bit=0;bit<32;bit++)result+=(second>>bit)&1u;
 }
 *count=result;return 1;
}

int ssx3_character_update_particle_actions(struct ssx3_character_process *p,
 struct ssx3_menu_particle_actions *actions,const struct ssx3_ui_engine *ui,
 struct ssx3_render_world *world)
{
 if(actions&&!actions->enabled)return 1;
 if(!p||!p->catalog||p->profiles_initialized!=30)return 0;
 struct ssx3_particle_equipment equipment[30];
 for(unsigned profile=0;profile<3;profile++)for(unsigned mode=0;mode<10;mode++) {
  const struct ssx3_bolt_equipment *owner=&p->profiles[profile][mode].equipment;
  equipment[profile*10+mode]=ssx3_bolt_equipment_view(owner);
 }
 const struct ssx3_particle_action_game_data data={
  p->catalog->action_modes,SSX3_BOLT_MODES,equipment,3,30,ui
 };
 return ssx3_menu_particle_actions_update(actions,&data,world);
}

int ssx3_character_process_close_result(struct ssx3_character_process *p,
 struct ssx3_native_file_result *failure)
{
 if(!p)return 1;
 if(p->catalog&&p->catalog->borrowers)return 0;
 if(release_frontend_catalog(p))return 0;
 for(unsigned profile=0;profile<3;profile++)for(unsigned mode=10;mode>0;mode--)
  ssx3_character_settings_close(&p->profiles[profile][mode-1]);
 if(p->channel&&!ssx3_ui_file_close(&p->database_file,p->channel,p->priority)){
  if(failure)*failure=p->database_file.result;return 0;
 }
 if(!ssx3_character_rewards_close(&p->rewards)){
  if(failure)*failure=p->rewards.result;return 0;
 }
 p->profiles_initialized=0;p->catalog=NULL;p->channel=NULL;
 return 1;
}

int ssx3_character_process_close(struct ssx3_character_process *p)
{ return ssx3_character_process_close_result(p,NULL); }

/* 58460 -> 57D20. Selectors are accessed through the live kind-1 service at
 * their Source call points, after 58460 has performed the profile stores. */
static struct ssx3_menu_asset_identifier *transition_entry(struct ssx3_bolt_equipment *p,int32_t id)
{
 if(!p||!p->admitted||id<0||(size_t)id>=p->reverse_count)return NULL;
 int16_t slot=p->reverse[id];
 return slot<0||(size_t)slot>=p->count?NULL:&p->entries[slot];
}
static enum ssx3_bolt_result transition_mark_mode(struct ssx3_bolt_catalog *catalog,
 struct ssx3_bolt_equipment *equipment,unsigned mode,int selected_player,unsigned char *marked)
{
 struct ssx3_bolt_span span=catalog->primary[mode];
 if(span.first>catalog->record_count||span.count>catalog->record_count-span.first)return SSX3_BOLT_INVALID;
 for(size_t j=0;j<span.count;j++){
  size_t i=span.first+j;if(marked[i])continue;
  const struct ssx3_bolt_detail *detail=&catalog->details[i];
  if(equipment){
   struct ssx3_menu_asset_identifier *entry=transition_entry(equipment,catalog->records[i].equipment_id);
   if(!entry)return SSX3_BOLT_INVALID;
   if(selected_player&&(detail->flags&0xf00u)){
    if(!(entry->attributes&0x10u)&&(entry->attributes&2u))continue;
   }else if(!(entry->attributes&0x10u))continue;
  }
  marked[i]=1;catalog->details[i].flags|=0x80u;
 }
 return SSX3_BOLT_OK;
}
enum ssx3_bolt_result ssx3_character_prepare_game_equipment(struct ssx3_character_process *p,
 const struct ssx3_character_equipment_selectors *selectors,int *native_error)
{
 if(!native_error)return SSX3_BOLT_INVALID;*native_error=0;
 if(!p||!p->catalog||!p->catalog->loaded||p->profiles_initialized!=30||!selectors||
    !selectors->open||!selectors->variant||!selectors->character)
  return SSX3_BOLT_INVALID;
 struct ssx3_bolt_catalog *catalog=p->catalog;
 if(catalog->borrowers||catalog->equipment_owners!=30)return SSX3_BOLT_BUSY;
 for(unsigned i=0;i<30;i++){
  struct ssx3_bolt_equipment *equipment=&p->profiles[i/10][i%10].equipment;
  if(!equipment->admitted||equipment->catalog!=catalog)return SSX3_BOLT_BUSY;
 }
 /* Source performs these stores in profile/mode order, before allocating. */
 for(unsigned profile=0;profile<3;profile++)for(unsigned mode=0;mode<10;mode++){
  struct ssx3_bolt_equipment *equipment=&p->profiles[profile][mode].equipment;
  if(!equipment->admitted||equipment->catalog!=catalog)return SSX3_BOLT_INVALID;
  for(size_t i=0;i<equipment->count;i++)if(equipment->entries[i].attributes&4u)equipment->entries[i].attributes|=0x10u;
  struct ssx3_bolt_span span=catalog->auxiliary_modes[1][mode];
  if(span.first>catalog->auxiliary_count[1]||span.count>catalog->auxiliary_count[1]-span.first||
     (span.count&&!catalog->auxiliary[1]))return SSX3_BOLT_INVALID;
  for(size_t i=0;i<span.count;i++){
   const struct ssx3_bolt_auxiliary *r=&catalog->auxiliary[1][span.first+i];
   struct ssx3_menu_asset_identifier *from=transition_entry(equipment,r->relation);
   if(!from)return SSX3_BOLT_INVALID;
   if((from->attributes&4u)&&r->identifier>=0){
    struct ssx3_menu_asset_identifier *to=transition_entry(equipment,r->identifier);
    if(!to)return SSX3_BOLT_INVALID;to->attributes|=0x10u;
   }
  }
  struct ssx3_menu_asset_identifier *four=transition_entry(equipment,4);
  if(!four)return SSX3_BOLT_INVALID;four->attributes|=0x10u;
 }
 /* 57D2F acquires kind 1 before clearing catalog marks; 51040 and
  * conditional 51000 are then called separately in each player iteration. */
 *native_error=selectors->open(selectors->context);
 if(*native_error)return SSX3_BOLT_INVALID;
 for(size_t i=0;i<catalog->record_count;i++)catalog->details[i].flags&=~0x80u;
 unsigned char *marked=catalog->record_count?calloc(catalog->record_count,1):NULL;
 if(catalog->record_count&&!marked)return SSX3_BOLT_NOMEM;
 enum ssx3_bolt_result result=SSX3_BOLT_OK;
 for(unsigned player=0;player<2;player++){
  int32_t mode=0;
  *native_error=selectors->variant(selectors->context,player,&mode);
  if(*native_error){result=SSX3_BOLT_INVALID;goto done;}
  if(mode<10||mode>=30){
   *native_error=selectors->character(selectors->context,player,&mode);
   if(*native_error){result=SSX3_BOLT_INVALID;goto done;}
  }
  if(mode>=0&&mode<10)result=transition_mark_mode(catalog,&p->profiles[player][mode].equipment,(unsigned)mode,1,marked);
  else if(mode>=10&&mode<30)result=transition_mark_mode(catalog,NULL,(unsigned)mode,1,marked);
  if(result!=SSX3_BOLT_OK)goto done;
 }
 for(unsigned mode=0;mode<10;mode++){
  result=transition_mark_mode(catalog,&p->profiles[2][mode].equipment,mode,0,marked);
  if(result!=SSX3_BOLT_OK)goto done;
 }
 for(unsigned mode=10;mode<30;mode++){
  result=transition_mark_mode(catalog,NULL,mode,0,marked);if(result!=SSX3_BOLT_OK)goto done;
 }
 struct ssx3_bolt_catalog next={0};
 size_t count=0,strings=0;
 for(size_t i=0;i<catalog->record_count;i++)if(marked[i]){
  ++count;const struct ssx3_bolt_detail *d=&catalog->details[i];
  for(unsigned n=0;n<7;n++)if(d->names[n]&&(n|| (d->flags&0xf00u))){
   size_t length=strlen(d->names[n])+1;if(length>SIZE_MAX-strings){result=SSX3_BOLT_INVALID;goto discard;}
   strings+=length;
  }
 }
 next.identifier_count=catalog->identifier_count;next.record_count=count;next.string_bytes=strings;
 next.records=count?calloc(count,sizeof *next.records):NULL;next.details=count?calloc(count,sizeof *next.details):NULL;
 next.strings=strings?malloc(strings):NULL;next.auxiliary_count[1]=catalog->auxiliary_count[1];
 next.auxiliary[1]=next.auxiliary_count[1]?malloc(next.auxiliary_count[1]*sizeof *next.auxiliary[1]):NULL;
 if((count&&(!next.records||!next.details))||(strings&&!next.strings)||
    (next.auxiliary_count[1]&&!next.auxiliary[1])){result=SSX3_BOLT_NOMEM;goto discard;}
 if(next.auxiliary_count[1])memcpy(next.auxiliary[1],catalog->auxiliary[1],next.auxiliary_count[1]*sizeof *next.auxiliary[1]);
 /* 57B90 rebuilds first/count over the retained eight-byte table. */
 for(size_t i=0;i<next.auxiliary_count[1];i++){
  int mode=next.auxiliary[1][i].mode;
  if(mode<0||mode>=SSX3_BOLT_MODES){result=SSX3_BOLT_INVALID;goto discard;}
  if(!next.auxiliary_modes[1][mode].count)next.auxiliary_modes[1][mode].first=i;
  ++next.auxiliary_modes[1][mode].count;
 }
 size_t output=0,offset=0;
 for(size_t i=0;i<catalog->record_count;i++)if(marked[i]){
  next.records[output]=catalog->records[i];next.details[output]=catalog->details[i];
  struct ssx3_bolt_detail *d=&next.details[output];d->flags&=~0x80u;
  const char *names[8];memcpy(names,d->names,sizeof names);memset(d->names,0,sizeof d->names);
  /* 58306 copies 0, 1..4, 6, then 5; texture substitution may inspect
   * bytes beyond a terminator, so preserve the original allocation order. */
  static const unsigned order[7]={0,1,2,3,4,6,5};
  for(unsigned j=0;j<7;j++){
   unsigned n=order[j];const char *source=names[n];
   if(source&&(n||(d->flags&0xf00u))){size_t length=strlen(source)+1;
    memcpy(next.strings+offset,source,length);d->names[n]=next.strings+offset;offset+=length;}
  }
  unsigned mode=(unsigned)d->mode;if(mode>=SSX3_BOLT_MODES){result=SSX3_BOLT_INVALID;goto discard;}
  if(!next.primary[mode].count)next.primary[mode].first=output;
  ++next.primary[mode].count;++output;
 }
 for(unsigned mode=0;mode<SSX3_BOLT_MODES;mode++)if(next.primary[mode].count)
  next.action_modes[mode]=(struct ssx3_particle_action_span){next.records+next.primary[mode].first,next.primary[mode].count};
 next.loaded=1;
 struct ssx3_bolt_catalog *saved=p->frontend_catalog?NULL:malloc(sizeof *saved);
 if(!saved&&!p->frontend_catalog){result=SSX3_BOLT_NOMEM;goto discard;}
 result=exchange_equipment_catalog(p,&next);
 if(result==SSX3_BOLT_OK&&saved){
  for(size_t i=0;i<next.record_count;i++)next.details[i].flags&=~0x80u;
  *saved=next;p->frontend_catalog=saved;next=(struct ssx3_bolt_catalog){0};
 }else free(saved);
discard:
 if(next.loaded)ssx3_bolt_catalog_close_decoded(&next);
 else {free(next.records);free(next.details);free(next.strings);free(next.auxiliary[1]);}
done:
 free(marked);return result;
}
