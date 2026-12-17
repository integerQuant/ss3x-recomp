#include "frontend/options/audio_menus.h"
#include "audio/process/sound_cancel_outcome.h"
#include "gameplay/session/owner.h"
#include "audio/gameplay/sound_gameplay_mode.h"
#include "audio/music/countdown_music.h"
#include "gameplay/views/viewport_effect.h"
#include "frontend/ui/context_lookup.h"
#include "frontend/equipment/buy.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/menus/context_factory.h"
#include "frontend/ui/delegate.h"
#include "services/process/process_callbacks.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "services/game/game_music.h"
#include "audio/process/sound_process.h"
#include "audio/music/context.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/text.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/input.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/controller_overlay.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_fe_audio_menu {
 struct ssx3_fe_ui_context context;struct ssx3_fe_audio_menu **slot;
 struct ssx3_native_first_state *frontend;struct ssx3_native_first_state_process *process;
 struct ssx3_native_gameplay_state *game;struct ssx3_ui_context_owner allocation;struct ssx3_ui_screen *screen;
 unsigned hud_inhibited,viewport_resume,sound_child_owned;struct ssx3_sound_gameplay_mode_op gameplay_mode;
 struct ssx3_ui_menu *pending_menu;struct ssx3_ui_object *pending_item,*pending_selected;
 unsigned pending_action,pending_index,pending_window;
 struct ssx3_ui_context *next_context;struct ssx3_fe_buy *buy;unsigned purchase_phase,pending_song,pending_debit;struct ssx3_game_song_profile profile;
 struct ssx3_ui_object *boxes[8],*rows[8],*menu;
 uint64_t unlocked,enabled;uint8_t order[64];uint8_t player,request,purchase,has_enabled;
 int32_t character,mode,displayed_song;size_t count,offset;
 unsigned activate_phase,return_phase,mode_phase,retiring,retire_stage;int activate_error;int32_t pending_mode;
 struct ssx3_sound_cancel_outcome retirement;
};
static const struct ssx3_ui_context_ops audio_ops,request_ops;
static int close_buy(struct ssx3_fe_audio_menu *,int *);
static int close_screens(struct ssx3_ui_context *,int *);
static int resume_menu(struct ssx3_ui_context *,int *,int *);
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_audio_menu *o=(void *)base;if(!o||(!o->frontend&&!o->game)||owner!=(o->game?&o->allocation:&o->frontend->context_owner))return 0;
 struct ssx3_ui_engine *engine=base->engine;struct ssx3_fe_audio_menu *v=o;struct ssx3_sound_cancel_outcome result={0};
 int error=ssx3_fe_audio_menu_close_continue(&v,&result);
 if(result.completed&&engine){int diagnostic=result.operation_error?result.operation_error:result.cleanup_error;if(diagnostic&&!engine->native_error)engine->native_error=diagnostic;}
 (void)error;return result.completed;}
int ssx3_fe_audio_menu_construct(struct ssx3_fe_audio_menu **slot,struct ssx3_native_first_state *f,uint8_t player,uint8_t request,uint8_t purchase,int *error)
{
 if(!error)return 0;*error=0;if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->ui_engine||!f->process||!f->process->audio||!f->process->services||!f->fe_delegate||!f->process->selected_cursor||player>=2||request>1){*error=EINVAL;return 0;}
 struct ssx3_native_game_process_context *process=f->process->process_context;
 if(!process||process->gameplay){*error=ENOTSUP;return 0;}
 if(!process->callbacks||!ssx3_process_callbacks_is_actor(process->callbacks)){*error=EPERM;return 0;}
 struct ssx3_fe_audio_menu *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);o->frontend=f;o->process=f->process;o->slot=slot;o->player=player;o->request=request;o->purchase=purchase;
 o->context.base.identity=request?17:16;o->context.base.equipment_category=(int8_t)player;
 o->context.base.ops=request?&request_ops:&audio_ops;o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;*slot=o;
 *f->process->selected_cursor=-1;
 if(!ssx3_fe_ui_delegate_player_controller(f->fe_delegate,player,&o->context.base.controller_mask,error))return 0;
 if(!ssx3_game_services_current_character(f->process->services,player,&o->character,error))return 0;
 if(o->character<0||o->character>=10){*error=EINVAL;return 0;}
 if(!ssx3_game_services_song_profile(f->process->services,player,(unsigned)o->character,&o->profile,error))return 0;
 struct ssx3_native_game_audio *audio=f->process->audio;
 if(!audio->music||audio->music->frontend_count>audio->music->count||audio->music->frontend_count>64){*error=EINVAL;return 0;}
 o->mode=o->profile.mode;o->unlocked=o->profile.unlocked;o->enabled=o->profile.enabled;o->has_enabled=o->profile.enabled!=0;
 o->count=audio->music->frontend_count;size_t n=0;
 if(request){for(size_t i=0;i<o->count;i++)if(o->unlocked&(UINT64_C(1)<<i))o->order[n++]=(uint8_t)i;
  for(size_t i=0;i<o->count;i++)if(!(o->unlocked&(UINT64_C(1)<<i)))o->order[n++]=(uint8_t)i;}
 return 1;
}
int ssx3_gameplay_audio_menu_construct(struct ssx3_native_gameplay_state *g,uint8_t request,struct ssx3_ui_context **out,int *error)
{
 if(!error)return 0;*error=0;if(!g||!g->constructed||!g->process||!g->process->frontend||!g->ui||!out||request>1){*error=EINVAL;return 0;}
 *out=NULL;struct ssx3_native_first_state_process *p=g->process->frontend;
 if(!p->services||!p->audio||!p->audio->owner||!p->selected_cursor||!g->process->callbacks||!ssx3_process_callbacks_is_actor(g->process->callbacks)){*error=EINVAL;return 0;}
 if(g->pause_frame.sound!=p->audio->owner||!g->pause_frame.sound_paused){*error=EBUSY;return 0;}
 struct ssx3_fe_audio_menu **slot=request?&g->pause_request_menu:&g->pause_audio_menu;
 if(*slot&&!(*slot)->context.base.registered){*error=EBUSY;return 0;}
 int e=ssx3_native_gameplay_viewport_retain_child(g);if(e){*error=e;return 0;}
 struct ssx3_fe_audio_menu *o=calloc(1,sizeof *o);if(!o){ssx3_native_gameplay_viewport_release_child(g);*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,g->ui);o->game=g;o->process=p;o->slot=slot;o->request=request;
 o->context.base.identity=request?17:16;o->context.base.equipment_category=0;
 o->context.base.ops=request?&request_ops:&audio_ops;o->context.base.allocation_owner=&o->allocation;o->context.base.destroy_allocation=destroy;
 o->context.base.state_flags=(uint16_t)((o->context.base.state_flags&0xc1ffu)|0x100u);*slot=o;*out=&o->context.base;
 *p->selected_cursor=-1;
 if(!ssx3_game_services_current_character(p->services,0,&o->character,error))goto failed;
 if(o->character<0||o->character>=10){*error=EINVAL;goto failed;}
 if(!ssx3_game_services_song_profile(p->services,0,(unsigned)o->character,&o->profile,error))goto failed;
 struct ssx3_native_game_audio *audio=p->audio;
 if(!audio->music||audio->music->frontend_count>audio->music->count||audio->music->frontend_count>64){*error=EINVAL;goto failed;}
 o->mode=o->profile.mode;o->unlocked=o->profile.unlocked;o->enabled=o->profile.enabled;o->has_enabled=o->enabled!=0;
 o->count=audio->music->frontend_count;size_t n=0;
 if(request){for(size_t i=0;i<o->count;i++)if(o->unlocked&(UINT64_C(1)<<i))o->order[n++]=(uint8_t)i;
  for(size_t i=0;i<o->count;i++)if(!(o->unlocked&(UINT64_C(1)<<i)))o->order[n++]=(uint8_t)i;}
 return 1;
failed:{int original=*error?*error:EIO,close_error=0;struct ssx3_fe_audio_menu *v=o;
 if(!ssx3_fe_audio_menu_close(&v,&close_error)){*error=close_error?close_error:EBUSY;return 0;}*out=NULL;*error=original;return 0;}
}
int ssx3_gameplay_audio_menu_is_context(struct ssx3_ui_context *base)
{return base&&(base->ops==&audio_ops||base->ops==&request_ops)&&((struct ssx3_fe_audio_menu *)base)->game!=NULL;}
static int audio_retire_wait(struct ssx3_fe_audio_menu *o,struct ssx3_sound_cancel_outcome *out,int error,int cleanup)
{
 if(cleanup&&error!=EBUSY&&error!=EAGAIN&&error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=error;
 *out=o->retirement;return error?error:EBUSY;
}
int ssx3_gameplay_audio_menu_retire_continue(struct ssx3_ui_context *base,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!ssx3_gameplay_audio_menu_is_context(base))return EINVAL;
 struct ssx3_fe_audio_menu *o=(void *)base;
 if(!o->game->process||!o->game->process->callbacks||!ssx3_process_callbacks_is_actor(o->game->process->callbacks))return EPERM;
 if(base->activation_pending||base->retirement_deactivate_pending||base->retirement_notify_pending)return EBUSY;
 o->retiring=1;
 if(!o->retirement.operation_error)o->retirement.operation_error=o->gameplay_mode.error?o->gameplay_mode.error:o->activate_error;
 if(!o->retirement.cleanup_error)o->retirement.cleanup_error=o->gameplay_mode.cleanup_error;
 if(!o->retire_stage){
  if(o->sound_child_owned){struct ssx3_native_sound_context *sound=o->process->audio?o->process->audio->owner:NULL;
   if(!sound||o->game->pause_frame.sound!=sound)return audio_retire_wait(o,out,ENODATA,1);
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_countdown_music_one_owned_abort_continue(sound,&o->gameplay_mode,&child);
   if(child.operation_error&&!o->retirement.operation_error)o->retirement.operation_error=child.operation_error;
   if(child.cleanup_error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=child.cleanup_error;
   if(!child.completed){int r=audio_retire_wait(o,out,e,0);out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return r;}o->sound_child_owned=0;
  }
  memset(&o->gameplay_mode,0,sizeof o->gameplay_mode);o->mode_phase=0;o->retire_stage=1;
 }
 if(base->input_pending){if(base->engine->pending_primary!=base)return audio_retire_wait(o,out,EINVAL,0);
  o->pending_menu=NULL;o->pending_item=o->pending_selected=NULL;base->input_pending=0;base->engine->pending_primary=NULL;}
 if(o->process->audio->ui_mode_phase)return audio_retire_wait(o,out,EBUSY,0);
 if(o->retire_stage==1){int error=0;
  if(!close_screens(base,&error))return audio_retire_wait(o,out,error,1);
  if(error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=error;o->retire_stage=2;
 }
 struct ssx3_sound_cancel_outcome result=o->retirement;
 if(!ssx3_ui_context_retire(base)){*out=o->retirement;return out->cleanup_error?out->cleanup_error:EBUSY;}
 *out=result;out->completed=1;return out->cleanup_error;
}
struct ssx3_ui_context *ssx3_fe_audio_menu_ui(struct ssx3_fe_audio_menu *o){return o?&o->context.base:NULL;}
int ssx3_fe_audio_menu_close_continue(struct ssx3_fe_audio_menu **slot,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!slot)return EINVAL;
 struct ssx3_fe_audio_menu *o=*slot;if(!o){out->completed=1;return 0;}
 if(!o->process||!o->process->process_context||!o->process->process_context->callbacks||!ssx3_process_callbacks_is_actor(o->process->process_context->callbacks))return EPERM;
 if(o->context.base.registered)return EBUSY;o->retiring=1;
 if(!o->retirement.operation_error)o->retirement.operation_error=o->gameplay_mode.error?o->gameplay_mode.error:o->activate_error;
 if(!o->retirement.cleanup_error)o->retirement.cleanup_error=o->gameplay_mode.cleanup_error;
 if(o->sound_child_owned||o->gameplay_mode.phase)return audio_retire_wait(o,out,EBUSY,0);
 int error=0;if(!close_buy(o,&error))return audio_retire_wait(o,out,error,1);
 if(error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=error;
 ssx3_ui_context_close(&o->context.base);
 if(o->game){int e=ssx3_native_gameplay_viewport_release_child(o->game);if(e)return audio_retire_wait(o,out,e,1);}
 *out=o->retirement;out->completed=1;if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return out->cleanup_error;
}
int ssx3_fe_audio_menu_close(struct ssx3_fe_audio_menu **slot,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_sound_cancel_outcome result={0};
 int e=ssx3_fe_audio_menu_close_continue(slot,&result);
 *error=result.completed?(result.operation_error?result.operation_error:result.cleanup_error):e;return result.completed;
}
static struct ssx3_ui_object *find(struct ssx3_fe_audio_menu *o,const char *name)
{return o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(name)):NULL;}
static void visible(struct ssx3_ui_object *o,int value){if(o)ssx3_ui_object_set_visible(o,value);}
static int key(struct ssx3_ui_object *o,const char *name,int *error)
{if(!o)return 1;if(!o->definition||o->definition->node_kind!=7){*error=EINVAL;return 0;}((struct ssx3_ui_text *)o)->text_key=ssx3_ui_name_id(name);o->flags&=~UINT32_C(4);return 1;}
static int ascii(struct ssx3_fe_audio_menu *o,struct ssx3_ui_object *v,const char *s,int *error)
{if(!v)return 1;if(!v->definition||v->definition->node_kind!=7||!s||!o->process->text_globals){*error=EINVAL;return 0;}size_t n=strlen(s);if(n>1023){*error=EOVERFLOW;return 0;}uint16_t wide[1024];for(size_t i=0;i<=n;i++)wide[i]=(unsigned char)s[i];((struct ssx3_ui_text *)v)->text_key=0;return ssx3_ui_text_set_wide((void *)v,wide,n,&o->process->text_globals->separator,error);}
static int sprite(struct ssx3_fe_audio_menu *o,struct ssx3_ui_object *v,const char *name,int *error)
{if(!v)return 1;if(!v->definition||v->definition->node_kind!=1||!o->context.base.engine->textures){*error=EINVAL;return 0;}struct ssx3_ui_sprite *p=(void *)v;p->fallback_texture_selector=-1;ssx3_ui_sprite_set_texture(p,o->context.base.engine->textures,ssx3_ui_name_id(name));return 1;}
static unsigned bits(uint64_t);
static int money(struct ssx3_fe_audio_menu *,struct ssx3_ui_object *,int32_t,int *);
static int format_text(struct ssx3_fe_audio_menu *,struct ssx3_ui_object *,const char *,int,const char *,int *);
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{
 struct ssx3_fe_audio_menu *o=(void *)base;char name[16];
 if(!o->request){
  for(unsigned i=0;i<4;i++){snprintf(name,sizeof name,"%ubox",i);if(v->identifier==ssx3_ui_name_id(name)){o->boxes[i]=v;return sprite(o,v,(int32_t)i==o->mode?"checkbox":"empty box",error);}}
  static const char *const items[]={"radio big","request line","big mountain","playlist","edit req"};
  for(unsigned i=0;i<5;i++)if(v->identifier==ssx3_ui_name_id(items[i])){v->command=i;break;}
 }else{
  for(unsigned i=0;i<8;i++){
   snprintf(name,sizeof name,"songs%u",i);if(v->identifier==ssx3_ui_name_id(name)){o->rows[i]=v;v->command=i;visible(v,0);return 1;}
   snprintf(name,sizeof name,"%ubox",i);if(v->identifier==ssx3_ui_name_id(name)){o->boxes[i]=v;v->command=i;visible(v,0);return 1;}}
  if(v->identifier==ssx3_ui_name_id("Menu0000"))o->menu=v;
  if(v->identifier==ssx3_ui_name_id("song list"))return format_text(o,v,"kT_OVRCMNSongsInList",(int)bits(o->enabled),NULL,error);
  if(v->identifier==ssx3_ui_name_id("CurrentSong")||v->identifier==ssx3_ui_name_id("CurrentArtist")||v->identifier==ssx3_ui_name_id("cost_answer"))return ascii(o,v,"",error);
  if(v->identifier==ssx3_ui_name_id("you have_answer")){if(!o->purchase)visible(v,0);return money(o,v,o->profile.credit,error);}
  for(unsigned i=0;i<6;i++){snprintf(name,sizeof name,"%ufree",i);if(v->identifier==ssx3_ui_name_id(name)){visible(v,o->purchase&&bits(o->unlocked)<6u-i);return 1;}}
  if(v->identifier==ssx3_ui_name_id("singer")||v->identifier==ssx3_ui_name_id("song by")||(!o->purchase&&v->identifier==ssx3_ui_name_id("cost"))||(!o->purchase&&v->identifier==ssx3_ui_name_id("you have"))||((!o->purchase||bits(o->unlocked)>=6)&&v->identifier==ssx3_ui_name_id("free songs"))||v->identifier==ssx3_ui_name_id("num_songs")||v->identifier==ssx3_ui_name_id("btext_select"))visible(v,0);
  if(v->identifier==ssx3_ui_name_id("btext_preview")||v->identifier==ssx3_ui_name_id("xby"))visible(v,1);
 }
 return 1;
}
/* 1F090's two actual Request Line formats: retain the locale-owned wide
 * template and create the text node's independent native result. */
static int format_text(struct ssx3_fe_audio_menu *o,struct ssx3_ui_object *v,const char *key_name,int number,const char *argument,int *error)
{
 if(!v)return 1;if(!o->context.base.engine->locale||!o->process->text_globals||!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}
 const uint16_t *format=NULL;if(!ssx3_ui_locale_lookup(o->context.base.engine->locale,ssx3_ui_name_id(key_name),&format,error)||!format){if(!*error)*error=ENODATA;return 0;}
 uint16_t out[1024];size_t n=0;char digits[32];snprintf(digits,sizeof digits,"%d",number);
 for(size_t i=0;format[i];i++){
  if(format[i]!='%'){if(n==1023){*error=EOVERFLOW;return 0;}out[n++]=format[i];continue;}
  uint16_t c=format[++i];if(c=='%'){if(n==1023){*error=EOVERFLOW;return 0;}out[n++]='%';continue;}
  const char *value=(c=='d'||c=='i'||c=='u')?digits:(c=='s'||c=='S')?argument:NULL;if(!value){*error=ENOTSUP;return 0;}
  while(*value){if(n==1023){*error=EOVERFLOW;return 0;}out[n++]=(unsigned char)*value++;}
 }
 out[n]=0;((struct ssx3_ui_text *)v)->text_key=0;return ssx3_ui_text_set_wide((void *)v,out,n,&o->process->text_globals->separator,error);
}
static unsigned bits(uint64_t value){unsigned n=0;while(value){value&=value-1;n++;}return n;}
enum {ROW_TEXT=1,ROW_BOX=2,ARROWS=4,COUNT_TEXT=8,SONG_DETAIL=16,NOW_PLAYING=32,HELP_TEXT=64,BUTTON_TEXT=128};
static int money(struct ssx3_fe_audio_menu *o,struct ssx3_ui_object *v,int32_t value,int *error)
{
 struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(o->process->services,&config,error))return 0;
 unsigned language=(config->current.flags>>22)&7u;char separator=language==0?',':language==2?'.':' ';int prefix=language!=1&&language!=3;
 uint32_t magnitude=value<0?0u-(uint32_t)value:(uint32_t)value;int32_t signed_magnitude;memcpy(&signed_magnitude,&magnitude,4);char raw[16],formatted[32];snprintf(raw,sizeof raw,"%d",signed_magnitude);
 size_t n=0,len=strlen(raw);if(prefix){formatted[n++]='$';formatted[n++]=' ';}if(value<0)formatted[n++]='-';
 for(size_t i=0;i<len;i++){if(i&&(len-i)%3==0)formatted[n++]=separator;formatted[n++]=raw[i];}
 if(!prefix){formatted[n++]=' ';formatted[n++]='$';}formatted[n]=0;return ascii(o,v,formatted,error);
}
static int request_refresh(struct ssx3_fe_audio_menu *o,size_t song,unsigned effects,int *error)
{
 if(song>=64||((effects&SONG_DETAIL)&&song>=o->count)){*error=EINVAL;return 0;}struct ssx3_native_music_context *music=o->process->audio->music;
 if(effects&ROW_TEXT)for(unsigned i=0;i<8;i++){
  size_t position=o->offset+i;int shown=position<o->count;visible(o->rows[i],shown);
  if(shown&&!ascii(o,o->rows[i],music->entries[o->order[position]].title,error))return 0;}
 if(effects&ROW_BOX)for(unsigned i=0;i<8;i++){
  size_t position=o->offset+i;int shown=position<o->count;visible(o->boxes[i],0);if(!shown)continue;visible(o->boxes[i],1);
  unsigned id=o->order[position];const char *texture=(o->enabled&(UINT64_C(1)<<id))?"checkbox":(o->unlocked&(UINT64_C(1)<<id))?"empty box":"yell_dollar sign";
  if(!sprite(o,o->boxes[i],texture,error))return 0;}

 if(effects&ARROWS){visible(find(o,"arr_up"),o->offset!=0);visible(find(o,"arr_down"),o->offset+8<o->count);}
 if((effects&COUNT_TEXT)&&!format_text(o,find(o,"song list"),"kT_OVRCMNSongsInList",(int)bits(o->enabled),NULL,error))return 0;
 if(effects&NOW_PLAYING){o->displayed_song=music->current_song;if(music->current_song<0||(size_t)music->current_song>=music->count){visible(find(o,"CurrentSong"),0);visible(find(o,"CurrentArtist"),0);}
  else {struct ssx3_native_music_entry *now=&music->entries[music->current_song];visible(find(o,"CurrentSong"),now->title[0]!=0);visible(find(o,"CurrentArtist"),now->artist[0]!=0);
   if(now->title[0]&&!format_text(o,find(o,"CurrentSong"),"kT_16NowPlaying",0,now->title,error))return 0;
   if(now->artist[0]&&!format_text(o,find(o,"CurrentArtist"),"kT_16Artist",0,now->artist,error))return 0;}}
 if(effects&SONG_DETAIL){if(!format_text(o,find(o,"song by"),"kT_OVRCMNSongBy",0,music->entries[song].artist,error))return 0;visible(find(o,"song by"),1);
  struct ssx3_ui_object *cost=find(o,"cost_answer");if(!o->purchase||(o->unlocked&(UINT64_C(1)<<song))){if(!ascii(o,cost,"",error))return 0;visible(find(o,"cost"),0);}
  else if(bits(o->unlocked)<6){if(!key(cost,"kT_OVRCMNFree",error))return 0;visible(find(o,"cost"),o->purchase);}
  else {if(!money(o,cost,5000,error))return 0;visible(find(o,"cost"),o->purchase);}}
 if(effects&HELP_TEXT){struct ssx3_native_game_process_context *process=o->process->process_context;
  const char *help=(o->unlocked&(UINT64_C(1)<<song))?((o->enabled&~(UINT64_C(1)<<song))?"kT_HELPAUDIOAddRem":"kT_HELPAudio1SongMin"):
   o->purchase?(o->profile.credit<5000&&bits(o->unlocked)>=6?"kT_16SaveMoreCarsh":"kT_HELPAUDIOAvailBuy"):(process->game_mode.selection.session?"kT_CMNHELPBuySongCTM":"kT_FAQRADIOBA");if(!key(find(o,"helptext"),help,error))return 0;}
 if(effects&BUTTON_TEXT){struct ssx3_ui_object *select=find(o,"btext_select"),*button=find(o,"xba");
  int selected=(o->enabled&(UINT64_C(1)<<song))!=0,other=(o->enabled&~(UINT64_C(1)<<song))!=0;
  int is_unlocked=(o->unlocked&(UINT64_C(1)<<song))!=0;int show=is_unlocked?(!selected||other):(o->purchase&&(o->profile.credit>=5000||bits(o->unlocked)<6));
  if(show&&!key(select,is_unlocked?(selected?"kT_BTNRemSong":"kT_BTNAddSong"):"kT_16BuyMusicTracks",error))return 0;visible(select,show);visible(button,show);
  visible(find(o,"btext_preview"),1);visible(find(o,"xby"),1);}
 return 1;
}
static int refresh_selected(struct ssx3_fe_audio_menu *o,unsigned effects,int *error)
{
 if(!o->menu||!o->menu->definition||o->menu->definition->node_kind!=3){*error=EINVAL;return 0;}
 struct ssx3_ui_menu *menu=(void *)o->menu;
 if(menu->selected_index>=o->count){*error=ERANGE;return 0;}
 o->offset=menu->window_start;
 return request_refresh(o,o->order[menu->selected_index],effects|SONG_DETAIL|BUTTON_TEXT|HELP_TEXT,error);
}
static int transition(struct ssx3_ui_context *base,int request,int *complete,int *error)
{
 if(!complete||!error)return 0;*complete=0;*error=0;struct ssx3_fe_audio_menu *o=(void *)base;
 if(request&&o->request)return refresh_selected(o,ARROWS,error);
 if(request&&!o->request&&!o->has_enabled){visible(find(o,"request line"),0);visible(find(o,"playlist"),0);visible(o->boxes[1],0);visible(o->boxes[3],0);if(!o->purchase)visible(find(o,"edit req"),0);}
 return 1;
}
static int base_apply(struct ssx3_fe_audio_menu *o,int *error)
{
 struct ssx3_ui_context *base=&o->context.base;struct ssx3_ui_object *menu=find(o,"Menu");if(menu){uint8_t *pref=NULL;
  if(!menu->definition||menu->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->process->menu_preferences,(int8_t)base->identity,&pref)){*error=EINVAL;return 0;}
  if(!ssx3_ui_menu_select_index((void *)menu,*pref,error))return 0;}
 return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);
}
static int apply(struct ssx3_ui_context *base,int active,int *error)
{
 (void)active;struct ssx3_fe_audio_menu *o=(void *)base;
 if(o->request)return base_apply(o,error)&&refresh_selected(o,ROW_TEXT|ROW_BOX|ARROWS|COUNT_TEXT|NOW_PLAYING,error);
 if(!o->has_enabled){visible(find(o,"request line"),1);visible(o->boxes[1],1);visible(find(o,"edit req"),1);visible(find(o,"playlist"),1);visible(o->boxes[3],1);
  struct ssx3_ui_object *a=find(o,"request line"),*b=find(o,"playlist"),*c=find(o,"edit req");
  if(a&&a->definition&&a->definition->node_kind==7){((struct ssx3_ui_text *)a)->text_flags|=0x20;a->flags&=~8u;}
  if(b&&b->definition&&b->definition->node_kind==7){((struct ssx3_ui_text *)b)->text_flags|=0x20;b->flags&=~8u;}
  if(!o->purchase&&c&&c->definition&&c->definition->node_kind==7){((struct ssx3_ui_text *)c)->text_flags|=0x20;c->flags&=~8u;}
  const float tint[4]={1.0f,0.6f,0.6f,0.6f};if(o->boxes[1])ssx3_ui_node_set_color(o->boxes[1],tint);if(o->boxes[3])ssx3_ui_node_set_color(o->boxes[3],tint);}
 return base_apply(o,error);
}
static int poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *base,int arg)
{
 (void)arg;struct ssx3_fe_audio_menu *o=(void *)base;struct ssx3_ui_object *menu=find(o,"Menu");
 if(menu){uint8_t *pref=NULL;if(!menu->definition||menu->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->process->menu_preferences,(int8_t)base->identity,&pref)){if(!base->engine->native_error)base->engine->native_error=EINVAL;return;}*pref=((struct ssx3_ui_menu *)menu)->selected_index;}
}
static int update_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_audio_menu *o=(void *)base;if(o->retiring){base->engine->native_error=EBUSY;return 0;}struct ssx3_native_first_state_process *p=o->process;int error=0;int32_t controller=-1;*p->selected_cursor=-1;
 if(!ssx3_game_services_active_controller(p->services,o->player,&controller,&error))goto fail;
 if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto fail;}
  if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(o->request&&o->displayed_song!=p->audio->music->current_song&&!request_refresh(o,0,NOW_PLAYING,&error))goto fail;
 if(!ssx3_native_ui_input_fe_update(input,base)){error=base->engine->native_error?base->engine->native_error:EIO;goto fail;}return 1;
fail:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 struct ssx3_fe_audio_menu *o=(void *)base;ssx3_fe_ui_context_draw_screens(base,renderer,banks);int32_t controller=*o->process->selected_cursor;
 if(controller!=-1){int error=0;if(controller<0||controller>=32||!(o->game?ssx3_native_ui_controller_overlay_draw_engine(o->game->process,base->engine,renderer,banks,1u<<(unsigned)controller,&error):ssx3_native_ui_controller_overlay_draw(o->frontend,renderer,banks,1u<<(unsigned)controller,&error)))if(!base->engine->native_error)base->engine->native_error=error?error:EIO;}
}
static int close_screens(struct ssx3_ui_context *base,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_audio_menu *o=(void *)base;
 if(!close_buy(o,error))return 0;
 if(o->viewport_resume){
  int e=ssx3_native_gameplay_viewport_enable(o->game);if(e){*error=e;return 0;}
  o->viewport_resume=0;
 }
 if(o->hud_inhibited){
  struct ssx3_ui_context *hud=ssx3_ui_context_find_identity(base->engine,(int32_t)ssx3_ui_name_id("hud"));
  if(hud){
   int32_t result=0;if(!hud->ops||!hud->ops->context_event){*error=ENOTSUP;return 0;}
   if(!hud->ops->context_event(hud,4,0,&result,error))return 0;
  }
  o->hud_inhibited=0;
 }
 ssx3_ui_context_close_screens(base);o->screen=NULL;
 memset(o->boxes,0,sizeof o->boxes);memset(o->rows,0,sizeof o->rows);
 o->menu=NULL;o->activate_phase=0;o->activate_error=0;return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_audio_menu *o=(void *)base;struct ssx3_native_first_state_process *p=o->process;
 if(o->retiring){*error=EBUSY;return 0;}
 if(o->activate_error){*error=o->activate_error;return 0;}
 if(!o->activate_phase){
  if(o->game){
   int32_t state=0;int e=ssx3_native_gameplay_viewport_state(o->game,&state);
   if(e){*error=e;return 0;}
   if(state){
    e=ssx3_native_gameplay_viewport_reset(o->game);if(e){*error=e;return 0;}
    o->viewport_resume=state==1||state==3;
   }
   struct ssx3_ui_context *hud=ssx3_ui_context_find_identity(base->engine,(int32_t)ssx3_ui_name_id("hud"));
   if(hud){
    int32_t result=0;if(!hud->ops||!hud->ops->context_event){*error=ENOTSUP;return 0;}
    if(!hud->ops->context_event(hud,3,0,&result,error))return 0;
    o->hud_inhibited=1;
   }
  }else if(!o->request&&!ssx3_native_game_audio_set_mode(p->audio,4,error))return 0;
  o->activate_phase=1;
 }
 if(o->activate_phase==1){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id(o->request?(o->game?"143radio_pda":"16radio"):o->game?"142audio_pda":"140audio"),p->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;o->activate_error=*error;return 0;}o->activate_phase=2;}
 if(o->activate_phase==2){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->activate_phase=3;}
 if(o->request&&o->activate_phase==3){if(!o->menu||!o->menu->definition||o->menu->definition->node_kind!=3){*error=EINVAL;return 0;}
  struct ssx3_ui_menu *menu=(void *)o->menu;unsigned children=0;for(struct ssx3_ui_object *n=menu->group.first;n;n=n->next)++children;
  if(children>255||o->count>255){*error=ERANGE;return 0;}menu->menu_flags|=4u;menu->selected_index=0;menu->selection_limit=(uint8_t)o->count;menu->item_count=(uint8_t)children;menu->window_start=0;o->activate_phase=4;}
 return 1;
}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t v){(void)b;(void)s;(void)v;return 0;}
static int selector_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t *answer,int *error)
{(void)b;(void)v;(void)code;if(!answer||!error)return 0;*error=0;*answer=0x101;return 1;}
static int close_buy(struct ssx3_fe_audio_menu *o,int *error)
{return ssx3_fe_buy_close(&o->buy,error);}
static int open_buy(struct ssx3_fe_audio_menu *o,unsigned song,int *error)
{
 unsigned owned=bits(o->unlocked);unsigned remaining=owned<6?6-owned:0;
 const struct ssx3_fe_buy_content content={o->process->audio->music->entries[song].title,"kT_OVRSong",remaining?"kT_OVRCMNBuySongCredit":"kT_16BuyMusicTrack",5000,o->profile.credit,remaining};
 o->pending_song=song;o->pending_debit=!remaining;o->purchase_phase=0;return ssx3_fe_buy_open(&o->buy,o->frontend,&o->context.base,o->player,&content,error);
}
static int current_song(struct ssx3_fe_audio_menu *o,uint32_t row,unsigned *song,int *error)
{size_t at=o->offset+(size_t)row;if(at>=o->count){*error=ERANGE;return 0;}*song=o->order[at];return 1;}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{
 (void)object;if(!answer||!error)return 0;*error=0;*answer=0x101;struct ssx3_fe_audio_menu *o=(void *)base;
 if(!o->request){if(code==6&&!o->has_enabled&&(index==2||index==3||(index==4&&!o->purchase)))*answer=0x10;
  else if(code==8||code==9)*answer=0;return 1;}
 if(code==4){if(index>o->count){*error=ERANGE;return 0;}o->offset=index;return request_refresh(o,0,ROW_TEXT|ROW_BOX|ARROWS|COUNT_TEXT,error);}
 if(code==9){*answer=0;return 1;}
 if(code==6||code==8){if(code==8&&o->offset+(size_t)index>=o->count)return 1;unsigned song;if(!current_song(o,index,&song,error))return 0;uint64_t bit=UINT64_C(1)<<song;
  if(code==6){if(!(o->enabled&~bit)){if(!o->purchase||(o->unlocked&bit))*answer=0x10;}else if(!(o->unlocked&bit)&&(!o->purchase||(o->profile.credit<5000&&bits(o->unlocked)>=6)))*answer=0x10;return 1;}
  int completed=0;if(!ssx3_native_game_audio_preview(o->process->audio,song,&completed,error))return 0;
  if(!completed){*error=EBUSY;return 0;}return 1;}
 return 1;
}
static int publish_mode(struct ssx3_fe_audio_menu *o,int32_t mode,int *error)
{
 struct ssx3_game_configuration *config=NULL;
 if(!ssx3_game_services_configuration(o->process->services,&config,error))return 0;
 if(!o->mode_phase){o->pending_mode=mode;if(!ssx3_game_services_song_profile_mode(o->process->services,o->player,(unsigned)o->character,mode,error))return 0;o->mode_phase=1;}
 if(o->pending_mode!=mode){*error=EBUSY;return 0;}
 int completed=0,ok;
 if(o->game){struct ssx3_native_sound_context *sound=o->process->audio->owner;
  if(!sound||o->game->pause_frame.sound!=sound){*error=ENODATA;return 0;}
  int e=ssx3_sound_gameplay_set_output_mode(sound,&o->gameplay_mode,mode,&completed);
  o->sound_child_owned=o->gameplay_mode.music_owned;*error=e;ok=!e;}
 else ok=ssx3_native_game_audio_ui_mode(o->process->audio,mode,(uint8_t)((config->current.flags>>17)&1u),&completed,error);
 if(completed)o->mode_phase=0;if(!ok)return 0;if(!completed){*error=EBUSY;return 0;}return 1;
}
static int start_request(struct ssx3_fe_audio_menu *o,int *error)
{
 if(!o->next_context){int okay;if(o->game)okay=ssx3_gameplay_audio_menu_construct(o->game,1,&o->next_context,error);else {okay=ssx3_fe_audio_menu_construct(&o->frontend->request_line_context,o->frontend,o->player,1,o->purchase,error);o->next_context=ssx3_fe_audio_menu_ui(o->frontend->request_line_context);}if(!okay)return 0;}
 if(!o->next_context->registered){enum ssx3_ui_engine_status st=(o->game?ssx3_ui_engine_register_ordinary(o->context.base.engine,o->next_context,0,0):ssx3_ui_engine_register_primary(o->context.base.engine,o->next_context));
  if(st!=SSX3_UI_ENGINE_OK){*error=o->context.base.engine->native_error?o->context.base.engine->native_error:EINVAL;return 0;}}
 if(o->game)o->next_context=NULL;
 return 1;
}
static int return_audio(struct ssx3_fe_audio_menu *o,int *error)
{
 struct ssx3_native_first_state *f=o->frontend;struct ssx3_native_first_state_process *p=o->process;
 if(!o->return_phase){if(!ssx3_game_services_song_profile_enabled(p->services,o->player,(unsigned)o->character,o->enabled,error))return 0;o->return_phase=1;}
 if(o->return_phase==1){if(!ssx3_game_services_song_profile_unlocked(p->services,o->player,(unsigned)o->character,o->unlocked,error))return 0;o->return_phase=2;}
 if(o->return_phase==2){if(o->game){int completed=0;struct ssx3_native_sound_context *sound=p->audio->owner;if(!sound||o->game->pause_frame.sound!=sound){*error=ENODATA;return 0;}int e=ssx3_sound_gameplay_set_request_list(sound,&o->gameplay_mode,o->enabled,&completed);o->sound_child_owned=o->gameplay_mode.music_owned;if(e){*error=e;return 0;}if(!completed){*error=EBUSY;return 0;}}else if(!ssx3_native_game_audio_request_list(p->audio,o->enabled,error))return 0;o->return_phase=3;}
 if(o->return_phase==3){if(o->purchase){int completed=0;int okay=ssx3_native_game_audio_selection(p->audio,10,&completed,error);if(completed)o->return_phase=4;if(!okay)return 0;if(!completed){*error=EBUSY;return 0;}}else o->return_phase=4;}
 if(o->return_phase==4){
  if(o->game){
   if(ssx3_ui_engine_request_close_primary(o->context.base.engine,1)!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}
   o->return_phase=6;return 1;
  }
  if(!ssx3_fe_audio_menu_construct(&f->audio_menu_context,f,o->player,0,o->purchase,error))return 0;
  o->next_context=ssx3_fe_audio_menu_ui(f->audio_menu_context);o->return_phase=5;
 }
 if(o->return_phase==5&&o->next_context){enum ssx3_ui_engine_status st=ssx3_ui_engine_register_primary(o->context.base.engine,o->next_context);
  if(st!=SSX3_UI_ENGINE_OK){*error=o->context.base.engine->native_error?o->context.base.engine->native_error:EINVAL;return 0;}o->return_phase=6;}return 1;
}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!object)return 1;struct ssx3_fe_audio_menu *o=(void *)base;if(o->retiring){*error=EBUSY;return 0;}
 if(o->request){if(code==6)return return_audio(o,error);
  if(code==1||code==5){if(code==5&&o->offset+(size_t)object->command>=o->count)return 1;unsigned song;if(!current_song(o,object->command,&song,error))return 0;uint64_t bit=UINT64_C(1)<<song;
   if(code==1)return request_refresh(o,song,SONG_DETAIL|HELP_TEXT,error)&&request_refresh(o,song,BUTTON_TEXT,error);
   int changed=0;if(o->unlocked&bit){if(o->enabled&bit){if(o->enabled&~bit){o->enabled&=~bit;changed=1;}}else{o->enabled|=bit;changed=1;}}
   else if(o->purchase&&(o->profile.credit>=5000||bits(o->unlocked)<6)){if(!open_buy(o,song,error))return 0;}
   return request_refresh(o,song,changed?ROW_BOX|COUNT_TEXT|BUTTON_TEXT|HELP_TEXT:BUTTON_TEXT,error);}return 1;}
 if(code==1){const char *help=NULL;switch(object->command){case 0:help="kT_HELPAUDIORadioBig";break;case 1:help=o->has_enabled?"kT_FEHELPCustPlayDJ":"kT_HELPAUDIOCreateInCTM";break;
  case 2:help="kT_HELPAUDIOBMA";break;case 3:help=o->has_enabled?"kT_FEHELPCustPlayNoDJ":"kT_HELPAUDIOCreateInCTM";break;case 4:help=o->has_enabled?"kT_HELPAUDIOEditReq":"kT_HELPAUDIOCreateInCTM";break;}
  return !help||key(find(o,"helptext"),help,error);}
 if(code==5){uint32_t mode=object->command;if(mode==4){if(!o->purchase&&!o->has_enabled)return 1;return start_request(o,error);}
  if(mode>3||(mode==1||mode==3)&&!o->has_enabled)return 1;
  if(o->mode<0||o->mode>3){*error=EINVAL;return 0;}
  if(!sprite(o,o->boxes[o->mode],"empty box",error))return 0;o->mode=(int32_t)mode;
  if(!sprite(o,o->boxes[mode],"checkbox",error))return 0;return publish_mode(o,o->mode,error);}
 if(code==6){if(!o->return_phase){if(!publish_mode(o,o->mode,error))return 0;o->return_phase=1;}
  if(o->return_phase==1){if(o->game){if(ssx3_ui_engine_request_close_primary(base->engine,1)!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}o->return_phase=3;return 1;}if(!ssx3_fe_delegate_create_back(o->frontend,base,object->command,&o->next_context,error))return 0;o->return_phase=2;}
  if(o->return_phase==2&&o->next_context){enum ssx3_ui_engine_status st=ssx3_ui_engine_register_primary(base->engine,o->next_context);
   if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}o->return_phase=3;}return 1;}
 return 1;
}
static int defer_menu(struct ssx3_ui_context *base,struct ssx3_ui_menu *menu,struct ssx3_ui_object *item,unsigned action,int *error)
{
 struct ssx3_fe_audio_menu *o=(void *)base;
 if(o->retiring||!o->game||action>4||base->input_pending||o->pending_menu||o->gameplay_mode.error||!menu||!menu->selected||!item)return 0;
 o->pending_menu=menu;o->pending_item=item;o->pending_selected=menu->selected;o->pending_action=action;
 o->pending_index=menu->selected_index;o->pending_window=menu->window_start;base->input_pending=1;*error=0;return 1;
}
static int resume_menu(struct ssx3_ui_context *base,int *completed,int *error)
{
 struct ssx3_fe_audio_menu *o=(void *)base;*completed=0;*error=0;if(o->retiring){*error=EBUSY;return 0;}
 if(!o->pending_menu||o->pending_menu->selected!=o->pending_selected||o->pending_menu->selected_index!=o->pending_index||
    o->pending_menu->window_start!=o->pending_window||o->pending_index<o->pending_window){*error=EINVAL;return 0;}
 struct ssx3_ui_object *item=o->pending_menu->group.first;
 for(unsigned i=o->pending_index-o->pending_window;i&&item;i--)item=item->next;
 if(item!=o->pending_item){*error=EINVAL;return 0;}
 if(!ssx3_ui_menu_action(o->pending_menu,o->pending_action,error)){if((*error==EBUSY||*error==EAGAIN)&&!o->gameplay_mode.error){*error=0;return 1;}return 0;}
 o->pending_menu=NULL;o->pending_item=o->pending_selected=NULL;*completed=1;return 1;
}
static int parent_notify(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{
 if(!error)return 0;*error=0;if(event==21&&child&&child->identity!=7)base->state_flags&=(uint16_t)~8u;return 1;
}
static int parent_operation(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *complete,int *error)
{
 if(!complete||!error)return 0;*complete=0;*error=0;struct ssx3_fe_audio_menu *o=(void *)base;
 if(event!=22){*complete=1;return 1;}base->state_flags|=8u;
 if(!child||child->identity!=7){*complete=1;return 1;}
 if(!o->buy||child!=ssx3_fe_buy_ui(o->buy)){*error=EINVAL;return 0;}
 if(!ssx3_fe_buy_accepted(o->buy)){*complete=1;return 1;}
 unsigned song=o->pending_song;
 if(song>=o->count){*error=ERANGE;return 0;}
 if(!o->purchase_phase){int32_t credit;
  if(!ssx3_game_services_song_purchase(o->process->services,o->player,(unsigned)o->character,song,o->pending_debit,&credit,error))return 0;
  o->profile.credit=credit;o->unlocked|=UINT64_C(1)<<song;o->enabled|=UINT64_C(1)<<song;o->purchase_phase=1;}
 if(o->purchase_phase==1){
  if(!refresh_selected(o,ROW_BOX|COUNT_TEXT,error)||!money(o,find(o,"you have_answer"),o->profile.credit,error))return 0;
  unsigned owned=bits(o->unlocked);
  visible(find(o,"free songs"),o->purchase&&owned<6);
  for(unsigned i=0;i<6;i++){char name[12];snprintf(name,sizeof name,"%ufree",i);visible(find(o,name),o->purchase&&owned<6u-i);}
  o->purchase_phase=2;
 }
 *complete=1;return 1;
}
static const struct ssx3_ui_context_ops audio_ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,
 .update_input=update_input,.defer_menu_action=defer_menu,.resume_menu_action=resume_menu,.draw=draw,.handle_command=command,.configure_node=configure,.menu_query=query,.menu_notify=notice,.pair_query=selector_query,.selector_query=selector_query};
static const struct ssx3_ui_context_ops request_ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent_notify,.parent_notify_operation=parent_operation,
 .update_input=update_input,.defer_menu_action=defer_menu,.resume_menu_action=resume_menu,.draw=draw,.handle_command=command,.configure_node=configure,.menu_query=query,.menu_notify=notice,.pair_query=selector_query,.selector_query=selector_query};
