#include "gameplay/hud/notice.h"
#include "player/state/owner.h"
#include "gameplay/metrics/metrics.h"
#include "services/modes/game_mode.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services_data.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
int ssx3_hud_notice_update_uber_text(struct ssx3_hud_notice *,uint32_t);
static int has_effect(struct ssx3_rider_metrics *m,unsigned kind,int *result)
{return ssx3_rider_metrics_has_hud_kind(m,kind,result);}
int ssx3_hud_notice_frame_rider_flags(struct ssx3_hud_notice *h,unsigned index,struct ssx3_player *p,
 struct ssx3_character_process *characters,const struct ssx3_game_services_data *data,const struct ssx3_game_mode_process *mode)
{
 if(!h||index>=2||!p||!mode)return EINVAL;
 struct ssx3_hud_view_activation *v=&h->view_activation[index];
 enum ssx3_numeric_order elapsed=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
 if(mode->selection.category!=4&&elapsed!=SSX3_NUM_LESS&&elapsed!=SSX3_NUM_UNORDERED){
  v->source_80=UINT32_C(0xffefffff);v->source_88=1+(p->score_disqualified_4e0!=0);return 0;
 }
 if(!characters||!data||!p->metrics)return ENODATA;
 int32_t view=h->player_view_id[index],profile;
 if(view<0||view>=19||!ssx3_character_selected_category(characters,(unsigned)view,&profile)||profile<0||profile>=3)return ERANGE;
 unsigned selected=characters->active_selections[view];if(selected>=6)return ERANGE;
 int32_t character=data->current_selections[selected].character;if(character<0||character>=10)return ERANGE;
 const struct ssx3_character_settings *settings=&characters->profiles[profile][character];
 if(ssx3_character_progress_category(settings,1)||ssx3_character_progress_category(settings,2))v->source_80|=UINT32_C(0x1000000);
 int hit=0,e=0;
 if(h->hud_flags&UINT32_C(0x100000)){
  int found=0;
  if(h->hud_flags&4u){
   for(unsigned k=41;k<=43&&!found;k++){e=has_effect(p->metrics,k,&hit);if(e)return e;found=hit;}
  }
  if(found)v->source_80|=UINT32_C(0x100000);
  else{
   e=has_effect(p->metrics,51,&hit);if(e)return e;
   if(hit)v->source_88=4;
   else{
    if(h->hud_flags&UINT32_C(0x4000)){e=has_effect(p->metrics,50,&hit);if(e)return e;if(hit)v->source_88=5;}
    if(!hit){e=has_effect(p->metrics,44,&hit);if(e)return e;if(hit)v->source_88=6;}
   }
  }
 }
 e=has_effect(p->metrics,49,&hit);if(e)return e;
 if(hit){v->source_84|=0x80;v->source_80|=UINT32_C(0x08400031);if(v->source_88==0||v->source_88>3)v->source_88=3;}
 e=has_effect(p->metrics,11,&hit);if(e)return e;
 if(!hit){e=has_effect(p->metrics,33,&hit);if(e)return e;}
 if(hit)v->source_80|=UINT32_C(0x4000);
 return 0;
}
int ssx3_hud_notice_frame_rank(struct ssx3_hud_notice *h,unsigned index,const struct ssx3_player *p)
{
 if(!h||index>=2||!p)return EINVAL;
 struct ssx3_hud_view_activation *v=&h->view_activation[index];
 if(!(h->hud_flags&1u)){
  if(v->source_44>=0){v->source_44=-1;v->source_48=-1.0f;v->source_4c=-1.0f;}
  return 0;
 }
 int32_t rank=p->course_rank_164;
 if(v->source_44>=0){
  enum ssx3_numeric_order active=ssx3_native_original_compare_f32(v->source_48,0.0f);
  if(active==SSX3_NUM_GREATER||active==SSX3_NUM_EQUAL){
   float period=rank==0?h->process->source_2fb884:h->process->source_2fb880;
   float increment=ssx3_native_original_div_f32(0x1.111112p-6f,period);
   enum ssx3_numeric_order phase=ssx3_native_original_compare_f32(v->source_48,1.0f);
   if(phase==SSX3_NUM_LESS||phase==SSX3_NUM_UNORDERED){
    v->source_48=ssx3_native_original_add_f32(v->source_48,increment);
    if(ssx3_native_original_compare_f32(v->source_48,1.0f)==SSX3_NUM_GREATER)v->source_48=1.0f;
   }else v->source_48=-1.0f;
  }
  if(v->source_44!=rank)v->source_48=0.0f;
 }
 v->source_44=rank;
 if(rank!=0){v->source_4c=-1.0f;return 0;}
 enum ssx3_numeric_order blink=ssx3_native_original_compare_f32(v->source_4c,0.0f);
 if(blink==SSX3_NUM_LESS||blink==SSX3_NUM_UNORDERED){v->source_4c=0.0f;return 0;}
 float increment=ssx3_native_original_div_f32(0x1.111112p-5f,h->process->source_2fb888);
 v->source_4c=ssx3_native_original_add_f32(v->source_4c,increment);
 if(ssx3_native_original_compare_f32(v->source_4c,2.0f)==SSX3_NUM_GREATER){
  double x=ssx3_native_pc24_load_extended(v->source_4c);
  do{x=ssx3_native_pc24_sub_memory_extended(x,2.0f);}while(ssx3_native_pc24_compare_registers(x,2.0)==SSX3_NUM_GREATER);
  v->source_4c=ssx3_native_pc24_store_extended(x);
 }
 return 0;
}
static void wrap_phase(float *phase,float limit)
{
 if(ssx3_native_original_compare_f32(*phase,limit)==SSX3_NUM_GREATER){
  double x=ssx3_native_pc24_load_extended(*phase);
  do{x=ssx3_native_pc24_sub_memory_extended(x,limit);}while(ssx3_native_pc24_compare_registers(x,limit)==SSX3_NUM_GREATER);
  *phase=ssx3_native_pc24_store_extended(x);
 }
}
int ssx3_hud_notice_frame_effect_timers(struct ssx3_hud_notice *h,unsigned index,struct ssx3_player *p,
 struct ssx3_game_services_owner *services,const struct ssx3_game_configuration *config)
{
 if(!h||index>=2||!p||!p->metrics||!p->metrics->hud||p->metrics->hud_count<=10||!services||!config)return EINVAL;
 struct ssx3_hud_view_activation *v=&h->view_activation[index];struct ssx3_rider_hud_effect *fx=p->metrics->hud;
 if(fx[9].kind==52)v->source_64=-1.0f;
 else{
  int value=fx[9].subject;unsigned color=value<5?0:value<10?1:value==10?2:3;
  memcpy(v->source_54,h->process->effect_colors[color],sizeof v->source_54);
  float ratio=ssx3_native_original_div_f32(fx[9].elapsed,fx[9].duration);uint32_t bits;memcpy(&bits,&ratio,4);
  if(bits==UINT32_C(0x3f800000)){
   v->source_64=-1.0f;h->source_55c=(h->source_55c+1u)&1u;
   int present=0,error=ssx3_game_services_kind_access(services,4,&present);if(error)return error;
   error=ssx3_hud_notice_update_uber_text(h,config->current.flags);if(error)return error;
  }else{
   if(ssx3_native_original_compare_f32(v->source_64,0.0f)==SSX3_NUM_LESS)v->source_64=1.0f;
   else{
    double range=ssx3_native_pc24_sub_extended(h->process->source_2fb898,h->process->source_2fb89c);
    double inverse=ssx3_native_pc24_sub_extended(1.0f,ratio);
    double period=ssx3_native_pc24_mul_registers(range,inverse);
    period=ssx3_native_pc24_add_memory_extended(period,h->process->source_2fb89c);
    float step=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_reverse_memory(period,0x1.111112p-5f));
    v->source_64=ssx3_native_original_add_f32(v->source_64,step);wrap_phase(&v->source_64,2.0f);
   }
   int hit=0,error=has_effect(p->metrics,0,&hit);if(error)return error;
   if(!hit){error=has_effect(p->metrics,33,&hit);if(error)return error;}
   if(!hit){error=has_effect(p->metrics,11,&hit);if(error)return error;}
   if(!hit)v->source_84|=UINT32_C(0x02000000);
  }
 }
 if(fx[10].kind==52)v->source_68=-1.0f;
 else if(ssx3_native_original_compare_f32(v->source_68,0.0f)==SSX3_NUM_LESS)v->source_68=0.5f;
 else{
  float step=ssx3_native_original_div_f32(0x1.111112p-6f,h->process->source_2fb8c4);
  v->source_68=ssx3_native_original_add_f32(v->source_68,step);wrap_phase(&v->source_68,1.0f);
 }
 if(fx[1].kind==52){if(v->source_6c>=0){v->source_6c=-1;v->source_70=-1.0f;}}
 else{
  int32_t value=fx[1].subject;
  enum ssx3_numeric_order active=ssx3_native_original_compare_f32(v->source_70,0.0f);
  if(active==SSX3_NUM_GREATER||active==SSX3_NUM_EQUAL){
   enum ssx3_numeric_order phase=ssx3_native_original_compare_f32(v->source_70,1.0f);
   if(phase==SSX3_NUM_LESS||phase==SSX3_NUM_UNORDERED){
    float step=ssx3_native_original_div_f32(0x1.111112p-6f,h->process->source_2fb9d0);
    v->source_70=ssx3_native_original_add_f32(v->source_70,step);
    if(ssx3_native_original_compare_f32(v->source_70,1.0f)==SSX3_NUM_GREATER)v->source_70=1.0f;
   }else v->source_70=-1.0f;
  }
  if(v->source_6c>=0&&v->source_6c!=value)v->source_70=0.0f;
  v->source_6c=value;
 }
 return 0;
}
int ssx3_hud_notice_frame_score_threshold(struct ssx3_hud_notice *h,unsigned index,const struct ssx3_player *p,const struct ssx3_game_mode_process *mode)
{
 if(!h||index>=2||!p||!p->metrics||!mode)return EINVAL;
 int32_t current,round_value,elapsed;uint8_t flag_b,flag_a;
 int error=ssx3_game_mode_hud_state(mode,&current,&round_value,&flag_b,&elapsed,&flag_a);if(error)return error;
 struct ssx3_hud_view_activation *v=&h->view_activation[index];
 if(!(h->hud_flags&0x20u)){
  if(v->source_74&&!flag_b){v->source_74=0;v->source_78=-1.0f;}
  return 0;
 }
 enum ssx3_numeric_order active=ssx3_native_original_compare_f32(v->source_78,0.0f);
 if(active==SSX3_NUM_GREATER||active==SSX3_NUM_EQUAL){
  enum ssx3_numeric_order phase=ssx3_native_original_compare_f32(v->source_78,1.0f);
  if(phase==SSX3_NUM_LESS||phase==SSX3_NUM_UNORDERED){
   float step=ssx3_native_original_div_f32(0x1.111112p-6f,h->process->source_2fbae0);
   v->source_78=ssx3_native_original_add_f32(v->source_78,step);
   if(ssx3_native_original_compare_f32(v->source_78,1.0f)==SSX3_NUM_GREATER)v->source_78=1.0f;
  }else v->source_78=-1.0f;
 }else if(!v->source_74){
  if(p->metrics->statistics.total_score>=round_value){v->source_78=0.0f;v->source_74=1;}
 }else if(p->metrics->statistics.total_score<round_value){v->source_74=0;v->source_78=-1.0f;}
 return 0;
}
void ssx3_hud_notice_frame_reset_effect_latch(struct ssx3_hud_notice *h)
{h->frame_effect_latched=0;}
static int initial_effect(const struct ssx3_rider_hud_effect *fx)
{
 double ratio=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(fx->elapsed),fx->duration);
 return ssx3_native_pc24_compare_registers(0.0,ratio)==SSX3_NUM_EQUAL;
}
int ssx3_hud_notice_frame_final_effects(struct ssx3_hud_notice *h,unsigned index,const struct ssx3_player *p)
{
 if(!h||index>=2||!p||!p->metrics||!p->metrics->hud||p->metrics->hud_count<=27)return EINVAL;
 const struct ssx3_rider_hud_effect *fx=p->metrics->hud;
 if(!h->frame_effect_latched){
  if(fx[26].kind!=52&&initial_effect(&fx[26])){
   h->source_3c0=0.0f;h->source_3c4=8;h->source_3c8=0;h->frame_effect_latched=1;
  }else if(fx[27].kind!=52){
   h->hud_flags|=UINT32_C(0x400000);
   if(initial_effect(&fx[27])){
    h->source_3c0=0.0f;h->source_3c4=58;h->source_3c8=fx[27].value;h->frame_effect_latched=1;
   }
  }
 }
 if(h->frame_restricted_mode)h->view_activation[index].source_84&=UINT32_C(0xf8ef7fbf);
 return 0;
}
