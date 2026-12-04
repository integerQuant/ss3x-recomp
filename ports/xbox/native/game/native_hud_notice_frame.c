#include "native_hud_notice.h"
#include "native_hud_ready_phase.h"
#include "native_gameplay_owner.h"
#include "native_game_process_context.h"
#include "native_first_state_owner.h"
#include "native_game_services.h"
#include "native_game_mode.h"
#include "native_player_manager.h"
#include "native_script_runtime.h"
#include "native_renderer_numeric.h"
#include "native_wscript_process.h"
#include "native_wscript_missions.h"
#include "native_gameplay_actor_registry.h"
#include "native_game_configuration.h"
#include "native_game_view_layout.h"
#include "native_gameplay_ordering.h"
#include "native_player_owner.h"
#include "native_character_process.h"
#include "native_game_services_data.h"
#include "native_course_progress.h"
#include "native_game_music.h"
#include "native_music_context.h"
#include "native_font_resource.h"
#include "native_font_measure.h"
#include "native_rider_metrics.h"
#include <stdio.h>
#include <errno.h>
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>

/* A7A34..A7AC6: bounded HUD operation over the live actor-registry
 * Script loan; its caller supplies A7170's already-selected timer mode. */
unsigned ssx3_hud_notice_challenge_flags(struct ssx3_hud_notice *h,const struct ssx3_wscript_process *scripts,unsigned timer_mode)
{
 if(scripts->mission_selector!=-1&&ssx3_wscript_mission_has_active_challenge(scripts)){
  h->hud_flags=(h->hud_flags&UINT32_C(0xffffff7f))|UINT32_C(0x400000);h->source_18c=scripts->mission_selector;
  if(scripts->frame_flags[0])h->hud_flags=(h->hud_flags&UINT32_C(0xfffffcfd))|UINT32_C(0x400);
  if(scripts->frame_flags[1])h->hud_flags|=UINT32_C(0x800);
  if(scripts->frame_flags[3])h->hud_flags|=UINT32_C(0x1000);
  if(scripts->frame_flags[4])h->hud_flags|=UINT32_C(0x6000);
  if(scripts->frame_flags[2])timer_mode=2;
 }
 return timer_mode;
}

/* 1B1700, including its last-space fallback and capacity return. */
static const char *banner_wrap(struct ssx3_native_font_instance *font,float scale,
 const char *text,float limit,char out[96])
{
 uint32_t shadow_bits;float shadow;
 memcpy(&shadow_bits,&font->shadow_x,4);shadow_bits&=UINT32_C(0x7fffffff);memcpy(&shadow,&shadow_bits,4);
 limit=ssx3_native_original_sub_f32(limit,shadow);
 if(ssx3_native_original_compare_f32(limit,0.0f)==SSX3_NUM_LESS)limit=0.0f;
 float width=0.0f,carry=0.0f;size_t i=0;int last=-1;
 while(text[i]&&i<95){
  unsigned char ch=(unsigned char)text[i];
  if(ch==' '){
   enum ssx3_numeric_order order=ssx3_native_original_compare_f32(width,limit);
   if(order==SSX3_NUM_GREATER||order==SSX3_NUM_EQUAL)goto split;
   if(i&&text[i-1]!=' ')last=(int)i-1;
  }
  const struct ssx3_native_glyph *g=ssx3_native_font_find_glyph(&font->asset->lookup,ch);
  if(g){
   float edge=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32((int)g->width+g->offset_x),scale);
   width=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
    ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(edge),carry),width));
   carry=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(
    ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(g->advance),scale),edge));
  }
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(width,limit);
  if((order==SSX3_NUM_GREATER||order==SSX3_NUM_EQUAL)&&last<0){out[i]=0;return text+i;}
  out[i]=(char)ch;++i;
 }
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(width,limit);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED){out[i]=0;return NULL;}
split:
 if(last<0){out[i]=0;return text+i;}
 out[last+1]=0;const char *next=text+last+1;while(*next==' ')++next;return next;
}
static float banner_measure(struct ssx3_native_font_instance *font,const char *text)
{
 uint16_t wide[96];size_t i=0;while(text[i]&&i<95){wide[i]=(uint8_t)text[i];++i;}wide[i]=0;
 return ssx3_native_font_measure16(font,font->scale_x,font->scale_y,wide,NULL,0);
}
/* A7319..A78CB: HUD-owned title lines and Source frame timeline. */
static int banner_update(struct ssx3_hud_notice *h)
{
 struct ssx3_hud_notice_process *p=h->process;
 if(ssx3_native_original_compare_f32(h->source_190,0.0f)==SSX3_NUM_LESS){
  h->source_190=h->source_194=h->source_198=0;h->source_3a4=h->source_3a8=0;
  if(!h->fe_font||!h->hud_font||!h->fe_font->constructed||!h->hud_font->constructed||
     !h->audio||!*h->audio||!(*h->audio)->music)return ENODATA;
  struct ssx3_native_music_context *m=(*h->audio)->music;
  if(m->current_song<0||m->current_song>=64)return ERANGE;
  const struct ssx3_native_music_entry *song=&m->entries[m->current_song];
  struct ssx3_native_font_instance *body=&h->fe_font->style,*heading=&h->hud_font->style;
  const float scale=0x1.ccccccp-1f;
  heading->scale_x=ssx3_native_original_mul_f32(scale,heading->base_scale_x);
  heading->scale_y=ssx3_native_original_mul_f32(scale,heading->base_scale_y);
  float body_scale=ssx3_native_original_mul_f32(scale,p->source_2fbadc);
  body->scale_x=ssx3_native_original_mul_f32(body_scale,body->base_scale_x);
  body->scale_y=ssx3_native_original_mul_f32(body_scale,body->base_scale_y);
  body->shadow_x=body->shadow_y=heading->shadow_x=heading->shadow_y=0;
  float line_height=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
   ssx3_native_pc24_mul_extended(ssx3_native_pc24_mul_pair_extended(
    ssx3_native_original_i32_f32(h->fe_font->data.line_height),scale),body->base_scale_y),p->source_2fbadc));
  float maximum=0,total=0;int error=0;
  const char *parts[3]={p->station_name,song->artist,song->album};
  for(unsigned pass=0;pass<4;pass++){
   const char *src=pass==0?parts[0]:pass==1?song->title:parts[pass-1];
   do{
    if(h->source_3a4>=5){error=EOVERFLOW;goto restore;}
    struct ssx3_hud_music_line *line=&h->music_lines[h->source_3a4];
    struct ssx3_native_font_instance *font=pass?body:heading;
    if(pass==1)src=banner_wrap(font,font->scale_x,src,p->source_2fba98,line->text);
    else{size_t n=strnlen(src,96);if(n==96){error=EOVERFLOW;goto restore;}memcpy(line->text,src,n+1);src=NULL;}
    line->width=banner_measure(font,line->text);line->height=pass?line_height:p->source_2fbaa8;
    if(ssx3_native_original_compare_f32(maximum,line->width)!=SSX3_NUM_GREATER)maximum=line->width;
    /* A7661 stores the artist-height sum over the maximum-width local;
     * A76F0 reloads the unchanged total. Preserve that Source bug. */
    if(pass==2)maximum=ssx3_native_original_add_f32(total,line->height);
    else total=ssx3_native_original_add_f32(total,line->height);
    ++h->source_3a4;
   }while(src);
   if(pass==1){h->source_3a8=h->source_3a4-1;
    struct ssx3_hud_music_line *line=&h->music_lines[h->source_3a8];
    line->height=ssx3_native_original_add_f32(line->height,p->source_2fba9c);
    total=ssx3_native_original_add_f32(total,p->source_2fba9c);}
  }
  h->source_3ac=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
   ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(p->source_2fbaa0),p->source_2fbaa0),maximum));
  h->source_3b0=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
   ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(p->source_2fbaa4),p->source_2fbaa4),total));
restore:
  heading->scale_x=heading->base_scale_x;heading->scale_y=heading->base_scale_y;
  body->scale_x=body->base_scale_x;body->scale_y=body->base_scale_y;
  body->shadow_x=body->shadow_y=heading->shadow_x=heading->shadow_y=2.0f;
  return error;
 }
 float a=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_mul_pair_extended(p->source_2fba8c,p->source_2fba88),0.5f));
 float half=ssx3_native_original_mul_f32(a,0.5f),other=ssx3_native_original_sub_f32(a,half);
 float c=ssx3_native_original_sub_f32(p->source_2fba88,a),d=ssx3_native_original_sub_f32(p->source_2fba88,half);
 float t=h->source_190=ssx3_native_original_add_f32(h->source_190,0x1.111112p-6f);
 if(ssx3_native_original_compare_f32(t,half)==SSX3_NUM_LESS){h->source_194=ssx3_native_original_div_f32(t,half);h->source_198=0;}
 else if(ssx3_native_original_compare_f32(t,a)==SSX3_NUM_LESS){h->source_194=1;h->source_198=ssx3_native_original_div_f32(ssx3_native_original_sub_f32(t,half),other);}
 else if(ssx3_native_original_compare_f32(t,c)==SSX3_NUM_LESS)h->source_194=h->source_198=1;
 else if(ssx3_native_original_compare_f32(t,d)==SSX3_NUM_LESS){h->source_194=1;h->source_198=ssx3_native_original_sub_f32(1,ssx3_native_original_div_f32(ssx3_native_original_sub_f32(t,c),other));}
 else if(ssx3_native_original_compare_f32(t,p->source_2fba88)==SSX3_NUM_LESS){h->source_194=ssx3_native_original_sub_f32(1,ssx3_native_original_div_f32(ssx3_native_original_sub_f32(t,d),half));h->source_198=0;}
 else{h->hud_flags&=~UINT32_C(0x10000);h->source_3b4=(int32_t)UINT32_C(0xf0000000);h->source_190=-1;h->source_194=h->source_198=0;h->source_3a4=h->source_3a8=0;}
 return 0;
}

int ssx3_hud_notice_frame_score_list(struct ssx3_hud_notice *h,
 const struct ssx3_game_mode_process *mode,const struct ssx3_player_manager *players)
{
 if(!h||!mode||!players)return EINVAL;
 if(!(h->hud_flags&UINT32_C(0x10)))return 0;
 const struct ssx3_player *human=players->humans[0];
 if(!human||!human->metrics||!h->hud_font||!h->hud_font->constructed)return ENODATA;
 int32_t id=human->selection_index;if(id<0||id>=10)return ERANGE;
 uint32_t human_bits;memcpy(&human_bits,&human->metrics->statistics.total_score,4);
 if(h->frame_mode_gate){
  uint32_t previous;int e=ssx3_game_mode_round_score(mode,id,0,&previous);if(e)return e;
  human_bits+=previous;
 }
 int32_t human_score;memcpy(&human_score,&human_bits,4);
 struct ssx3_native_font_instance *font=&h->hud_font->style;
 font->scale_x=ssx3_native_original_mul_f32(1.0f,font->base_scale_x);
 font->scale_y=ssx3_native_original_mul_f32(1.0f,font->base_scale_y);
 h->score_max_width=0.0f;unsigned slot=0;
 for(unsigned i=0;i<3;i++){
  int8_t index=(int8_t)(uint8_t)mode->slots[slot];if(index<0||index>=10)return ERANGE;
  int32_t value=mode->results[(unsigned)index];struct ssx3_hud_score_line *line=&h->score_lines[i];
  if(human_score>=value){value=human_score;line->player=id;human_score=-1;}
  else{line->player=-1;++slot;}
  int n=snprintf(line->text,sizeof line->text,"%d",value);
  if(n<0||(size_t)n>=sizeof line->text)return EOVERFLOW;
  uint16_t wide[16];for(int k=0;k<=n;k++)wide[k]=(uint8_t)line->text[k];
  float width=ssx3_native_font_measure16(font,font->scale_x,font->scale_y,wide,NULL,0);
  line->right_offset=width;
  if(ssx3_native_original_compare_f32(width,h->score_max_width)==SSX3_NUM_GREATER)
   h->score_max_width=width;
 }
 for(unsigned i=0;i<3;i++)h->score_lines[i].right_offset=
  ssx3_native_original_sub_f32(h->score_max_width,h->score_lines[i].right_offset);
 return 0;
}

int ssx3_hud_notice_frame(struct ssx3_hud_notice *h)
{
 if(!h||!h->game||!h->game->constructed||!h->game->process||!h->game->players)return EINVAL;
 h->frame_native_completed=0;
 struct ssx3_native_gameplay_state *g=h->game;
 struct ssx3_native_game_process_context *p=g->process;
 if(!p->frontend||!p->frontend->services)return ENODATA;
 struct ssx3_game_services_owner *services=p->frontend->services;
 struct ssx3_game_mode_process *mode=&p->game_mode;
 struct ssx3_player_manager *players=g->players;
 int present=0,e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 static const uint32_t presets[14]={0x1530c047,0x1530c056,0x1530c016,0x1530c016,0x1530c047,0x1530c047,
  0x1530c006,0x1530c006,0x1530c006,0x1530c006,0x1530c006,0x1530c006,0x1530c380,0x1530c380};
 int32_t event=mode->selection.event;if(event<0||event>=14)return ERANGE;
 h->hud_flags=(h->hud_flags&UINT32_C(0x70000))|presets[event];
 int32_t current,round,elapsed;uint8_t flag_b,flag_a;
 e=ssx3_game_mode_hud_state(mode,&current,&round,&flag_b,&elapsed,&flag_a);if(e)return e;
 (void)round;
 h->frame_mode_gate=(current==2&&(mode->selection.category==1||mode->selection.category==2||mode->selection.category==3));
 int32_t category=mode->selection.category;
 if(flag_b)h->hud_flags=(h->hud_flags&UINT32_C(0xfffffeff))|UINT32_C(0x22);
 /* Source ADD wraps in 32 bits, then compares signed against one. */
 uint32_t sum=(uint32_t)players->human_count+(uint32_t)players->computer_count;
 int32_t signed_sum;memcpy(&signed_sum,&sum,sizeof signed_sum);
 if(signed_sum>1){
  h->hud_flags=(h->hud_flags&UINT32_C(0xffffffcf))|1u;
  e=ssx3_game_services_kind_access(services,7,&present);if(e)return e;
  if((mode->selection.session!=2||mode->replay_active)&&category!=0&&category!=5)
   h->hud_flags|=UINT32_C(0x08000000);
 }
 if(category!=4){
  if(players->state==6)h->hud_flags&=UINT32_C(0xffffffcf);
  else if(players->state!=5)h->hud_flags&=UINT32_C(0xfffffffe);
 }
 int script_ready=0;
 if(!(p->camera.frame_flags&8u)){
  if(!g->script_channels)return ENODATA;
  if(atomic_load(&g->script_channels->execution_phase)!=2){
   e=ssx3_script_course_input_ready(g->script_channels,&script_ready);if(e)return e;
  }
 }
 if(script_ready)ssx3_hud_ready_phase_advance(&h->source_c94,h->process->source_2fbc14);
 else h->source_c94=-1.0f;
 if(p->camera.frame_flags&1u)return 0;
 /* A7319: update the live music banner before the score-list branch. */
 if(h->hud_flags&UINT32_C(0x10000)){e=banner_update(h);if(e)return e;}
 if(h->hud_flags&UINT32_C(0x10)){e=ssx3_hud_notice_frame_score_list(h,mode,players);if(e)return e;}
 if(!g->actor_registry||!g->actor_registry->script_loan)return ENODATA;
 const struct ssx3_wscript_process *scripts=g->actor_registry->script_loan;
 unsigned timer_mode=category!=4&&players->state!=6;
 timer_mode=ssx3_hud_notice_challenge_flags(h,scripts,timer_mode);
 /* A7AC6/A7B18 text fade timelines. */
 if(h->source_3c4!=80){
  float step=ssx3_native_original_div_f32(0x1.111112p-6f,h->process->source_2fb9f8);
  enum ssx3_numeric_order o=ssx3_native_original_compare_f32(h->source_3c0,1.0f);
  if(o==SSX3_NUM_LESS||o==SSX3_NUM_UNORDERED){
   h->source_3c0=ssx3_native_original_add_f32(h->source_3c0,step);
   if(ssx3_native_original_compare_f32(h->source_3c0,1.0f)==SSX3_NUM_GREATER)h->source_3c0=1.0f;
  }else{h->source_3c0=-1.0f;h->source_3c4=80;h->source_3c0=0.0f;}
 }
 if(h->hud_flags&UINT32_C(0x20000)){
  float step=ssx3_native_original_div_f32(0x1.111112p-6f,h->process->source_2fbb7c);
  enum ssx3_numeric_order o=ssx3_native_original_compare_f32(h->source_a44,1.0f);
  if(o==SSX3_NUM_LESS||o==SSX3_NUM_UNORDERED){
   h->source_a44=ssx3_native_original_add_f32(h->source_a44,step);
   if(ssx3_native_original_compare_f32(h->source_a44,1.0f)==SSX3_NUM_GREATER)h->source_a44=1.0f;
  }else{h->source_a44=-1.0f;h->hud_flags&=UINT32_C(0xfffdffff);h->source_944[0]=0;h->text_ready[0]=1;}
 }
 h->frame_effect_latched=0;
 /* A7B95: selected timer mode1, with the real 339254 rule word. */
 if(timer_mode){
  h->hud_flags|=4u;int32_t ticks=players->state_ticks;int blink=0;
  if(timer_mode==2){ticks=scripts->frame_flag_arguments[2][0];blink=scripts->frame_flag_arguments[2][1]<0;h->hud_flags|=8u;}
  else if(flag_a&&!(p->frontend->frontend_rules.flags&0x200u)){
   float duration=ssx3_native_original_u32_f32((uint32_t)elapsed);
   uint32_t scaled=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(duration,-0x1.111112p-6f));
   uint32_t bits=0u-(uint32_t)ticks-scaled*60u;memcpy(&ticks,&bits,4);blink=1;
  }
  if(ticks<=0)h->source_17c=h->source_180=h->source_184=h->source_188=0;
  else{
   float seconds=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32(ticks),0x1.111112p-6f);
   uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(seconds));int32_t total;memcpy(&total,&bits,4);
   if(h->hud_flags&8u){float whole=ssx3_native_original_i32_f32(total);
    bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(seconds,whole),100.0f));memcpy(&h->source_188,&bits,4);
   }else{h->source_188=0;if(blink&&ticks-(int64_t)total*60>0)++total;}
   h->source_17c=total/3600;int remain=total%3600;h->source_180=remain/60;h->source_184=remain%60;
  }
  if(blink&&ticks<=600){
   if(ticks<=0)h->source_3d0=0.5f;
   else if(ssx3_native_original_compare_f32(h->source_3d0,0.0f)==SSX3_NUM_LESS)h->source_3d0=0.0f;
   else{float step=ssx3_native_original_div_f32(0x1.111112p-6f,h->process->source_2fba74);
    h->source_3d0=ssx3_native_original_add_f32(step,h->source_3d0);
    if(ssx3_native_original_compare_f32(h->source_3d0,1.0f)==SSX3_NUM_GREATER){
     double value=ssx3_native_pc24_load_extended(h->source_3d0);
     do{value=ssx3_native_pc24_sub_memory_extended(value,1.0f);}
     while(ssx3_native_pc24_compare_registers(value,1.0)==SSX3_NUM_GREATER);
     h->source_3d0=ssx3_native_pc24_store_extended(value);
    }}
  }else h->source_3d0=-1.0f;
 }
 /* A7D92: real notice animation, then split-view and options masks. */
 if(h->notice_active&&!h->inhibited&&!h->inhibit_depth){
  h->hud_flags|=UINT32_C(0x80000);
  float step=ssx3_native_original_div_f32(0x1.111112p-6f,h->process->phase_period);
  h->phase=ssx3_native_original_add_f32(h->phase,step);
  if(ssx3_native_original_compare_f32(h->phase,1.0f)==SSX3_NUM_GREATER){
   double v=ssx3_native_pc24_load_extended(h->phase);
   do{v=ssx3_native_pc24_sub_memory_extended(v,1.0f);}while(ssx3_native_pc24_compare_registers(v,1.0)==SSX3_NUM_GREATER);
   h->phase=ssx3_native_pc24_store_extended(v);
  }
  enum ssx3_numeric_order o=ssx3_native_original_compare_f32(h->elapsed,h->process->duration);
  if(o==SSX3_NUM_LESS||o==SSX3_NUM_UNORDERED){h->elapsed=ssx3_native_original_add_f32(h->elapsed,0x1.111112p-6f);
   if(ssx3_native_original_compare_f32(h->elapsed,h->process->duration)==SSX3_NUM_GREATER)h->elapsed=h->process->duration;
  }else{h->elapsed=-1.0f;h->hud_flags&=~UINT32_C(0x80000);h->notice_active=0;h->phase=0.0f;h->elapsed=0.0f;}
 }
 if(!g->views)return ENODATA;
 if(g->views->active_count>1)h->hud_flags&=UINT32_C(0xfeffffff);
 e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
 e=ssx3_game_services_kind_access(services,4,&present);if(e)return e;
 struct ssx3_game_configuration *config=NULL;int native=0;
 if(!ssx3_game_services_configuration(services,&config,&native))return native?native:EIO;
 if(!config)return ENODATA;
 h->frame_restricted_mode=(config->current.values&3u)==1u;
 if(h->frame_restricted_mode){
  h->hud_flags&=UINT32_C(0xf8ef7fbf);
  if(!(h->hud_flags&UINT32_C(0x2000)))h->hud_flags&=UINT32_C(0xffffbfff);
 }
 int ready=0;e=ssx3_gameplay_ordering_competitors_ready(players,&ready);if(e)return e;
 if(ready)h->hud_flags&=UINT32_C(0x170000);
 /* A7F06..A8798: the two actual HUD Player slots, including Source's
  * early contact branch and live metrics/profile-dependent continuation. */
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 for(unsigned i=0;i<2;i++){
  struct ssx3_hud_view_activation *v=&h->view_activation[i];
  int32_t id=h->player_view_id[i];
  v->source_80=v->source_84=0;v->source_7c=v->source_88=0;
  if(id<0)break;
  if(id>=players->player_count||id>=6||!players->players[id])return ENODATA;
  struct ssx3_player *player=players->players[id];
  if(h->frame_mode_gate){uint32_t score=0;
   e=ssx3_game_mode_round_score(mode,player->selection_index,0,&score);if(e)return e;
   memcpy(&v->source_7c,&score,sizeof score);
  }
  enum ssx3_numeric_order contact=ssx3_native_original_compare_f32(player->contact_elapsed_4d0,0.0f);
  if(category!=4&&(contact==SSX3_NUM_EQUAL||contact==SSX3_NUM_GREATER)){
   v->source_80=UINT32_C(0xffefffff);v->source_88=1+(player->score_disqualified_4e0!=0);
   continue; /* A7FE3 jumps directly to the next view. */
  }
  if(!characters||!data){e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;}
  e=ssx3_hud_notice_frame_rider_flags(h,i,player,characters,data,mode);if(e)return e;
  e=ssx3_hud_notice_frame_rank(h,i,player);if(e)return e;
  e=ssx3_hud_notice_frame_effect_timers(h,i,player,services,config);if(e)return e;
  e=ssx3_hud_notice_frame_score_threshold(h,i,player,mode);if(e)return e;
  e=ssx3_hud_notice_frame_final_effects(h,i,player);if(e)return e;
 }
 if(h->source_3c4!=80)h->hud_flags&=UINT32_C(0xffefffff);
 ssx3_course_progress_set_enabled(&p->course_progress,(uint8_t)((h->hud_flags>>6)&1u));
 if(players->player_count<0||players->player_count>6)return ERANGE;
 e=ssx3_course_progress_update(&p->course_progress,players->players,(size_t)players->player_count);if(e)return e;
 h->frame_native_completed=1;return 0;
}
