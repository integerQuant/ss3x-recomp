#include "player/presentation/board_presentation.h"
#include "physics/board/board_wake.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
#include "scene/particles/noise.h"
_Static_assert(sizeof(struct ssx3_player_wake_line)==80,"wake line width");
_Static_assert(sizeof(struct ssx3_native_strip_grid_vertex)==24,"wake vertex width");
int ssx3_player_board_wake_reset(struct ssx3_player_board_wake *o,int32_t player_index,float velocity_scale,const float zero[4])
{
 if(!o||!o->lines||!o->strips||!zero)return EINVAL;
 int32_t prior=o->tracks;
 if(player_index<0){o->tracks=4;o->capacity=20;o->lifetime=0.8f;}
 else{o->tracks=5;o->capacity=30;o->lifetime=1.25f;}
 for(unsigned i=0;i<4;i++)o->color[i]=1.0f;
 o->used=o->cursor=o->state=0;o->phase=o->gain=o->alpha=0.0f;o->active=0;
 for(unsigned i=0;i<3;i++)memcpy(o->previous[i],zero,4*sizeof(float));
 if(prior!=o->tracks){
  float denominator=ssx3_native_original_i32_f32(o->tracks-1);
  for(unsigned i=0;i<5;i++){
   float index=ssx3_native_original_i32_f32((int32_t)i);
   double t=ssx3_native_pc24_divide_memory((double)0.98f,denominator);
   t=ssx3_native_pc24_mul_extended(t,index);
   float v=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(t,0.99f));
   for(unsigned j=0;j<30;j++){o->strips[i][j].u=0.0f;o->strips[i][j].v=v;}
   float ratio=ssx3_native_original_div_f32(index,denominator);
   t=ssx3_native_pc24_mul_pair_extended(velocity_scale,ratio);
   t=ssx3_native_pc24_mul_extended(t,0x1.111112p-6f);
   o->track_velocity[i]=ssx3_native_pc24_store_extended(t);
  }
 }
 return 0;
}
int ssx3_player_board_wake_open(struct ssx3_player_board_wake *o,int32_t player_index,float velocity_scale,const float zero[4])
{
 /* 13EA20 constructs into fresh embedded storage; its allocation slots are
  * not initialized before the constructor. The enclosing owner admits this
  * operation only for a fresh or already closed subobject. */
 if(!o||!zero)return EINVAL;
 o->lines=NULL;o->strips=NULL;
 o->lines=malloc(30*sizeof *o->lines);if(!o->lines)return ENOMEM;
 o->strips=malloc(5*sizeof *o->strips);if(!o->strips){free(o->lines);o->lines=NULL;return ENOMEM;}
 o->tracks=-1;return ssx3_player_board_wake_reset(o,player_index,velocity_scale,zero);
}
int ssx3_player_board_wake_advance(struct ssx3_player_board_wake *o,float phase_rate,
 float scroll_rate,const float effect_color[4])
{
 if(!o||!o->lines||!o->strips||!effect_color||o->capacity<=0||o->capacity>30||o->used<0||o->used>o->capacity||o->cursor<0||o->cursor>=o->capacity)return EINVAL;
 double t=ssx3_native_pc24_mul_pair_extended(phase_rate,0x1.111112p-6f);
 o->phase=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(t,o->phase));
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(o->phase,4.0f);
 if(order==SSX3_NUM_GREATER||order==SSX3_NUM_EQUAL)o->phase=ssx3_native_original_sub_f32(o->phase,4.0f);
 if(o->used<o->capacity)++o->used;o->cursor=(o->cursor+o->capacity-1)%o->capacity;
 float doubled[4];
 for(unsigned i=0;i<4;i++)doubled[i]=ssx3_native_original_add_f32(effect_color[i],effect_color[i]);
 static const unsigned clamp_order[4]={1,2,3,0};
 for(unsigned j=0;j<4;j++){
  unsigned i=clamp_order[j];float color=doubled[i];
  enum ssx3_numeric_order lo=ssx3_native_original_compare_f32(color,0.0f);
  if(lo==SSX3_NUM_LESS)color=0.0f;
  else if(ssx3_native_original_compare_f32(color,1.0f)==SSX3_NUM_GREATER)color=1.0f;
  o->color[i]=color;
 }
 float frame=ssx3_native_original_i32_f32(o->state);
 t=ssx3_native_pc24_mul_pair_extended(scroll_rate,50.0f);
 float u=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(t,frame));
 uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(u,0x1p-6f));
 int32_t integral;memcpy(&integral,&bits,sizeof integral);
 float quotient=ssx3_native_original_i32_f32(integral);
 t=ssx3_native_pc24_mul_pair_extended(quotient,64.0f);
 t=ssx3_native_pc24_add_memory_extended(t,32.0f);
 u=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(t,u));
 struct ssx3_native_strip_grid_vertex *first=&o->strips[0][o->cursor];first->u=u;
 float channels[3]={o->color[1],o->color[2],o->color[3]};uint8_t *outputs[3]={&first->red,&first->green,&first->blue};
 for(unsigned i=0;i<3;i++)*outputs[i]=(uint8_t)ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(channels[i],255.0f));
 for(unsigned i=1;i<5;i++){
  struct ssx3_native_strip_grid_vertex *v=&o->strips[i][o->cursor];
  v->u=first->u;v->red=first->red;v->green=first->green;v->blue=first->blue;
 }
 uint32_t next=(uint32_t)o->state+1u;memcpy(&o->state,&next,sizeof next);return 0;
}
/* 13EB20's actual per-line aging is entered before the Player-dependent
 * emission branch. The caller holds the real Player actor throughout. */
static int age_lines(struct ssx3_player_board_wake *o,float age_scale)
{
 if(!o||!o->lines||!o->strips||(o->tracks!=4&&o->tracks!=5)||
    o->capacity<1||o->capacity>30||o->used<0||o->used>o->capacity||o->cursor<0||o->cursor>=o->capacity)return EINVAL;
 for(int32_t i=0;i<o->used;i++){
  int32_t slot=(o->cursor+i)%o->capacity;struct ssx3_player_wake_line *line=&o->lines[slot];
  line->age=ssx3_native_original_add_f32(line->age,0x1.111112p-6f);
  if(ssx3_native_original_compare_f32(line->age,o->lifetime)==SSX3_NUM_GREATER){o->used=i;break;}
  float ratio=ssx3_native_original_div_f32(line->age,age_scale);
  if(ssx3_native_original_compare_f32(ratio,1.0f)!=SSX3_NUM_LESS)ratio=1.0f;
  double t=ssx3_native_pc24_sub_extended(1.0f,ratio);
  t=ssx3_native_pc24_mul_extended(t,line->rate);
  t=ssx3_native_pc24_add_memory_extended(t,1.0f);
  float drift=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(t,0x1.111112p-6f));
  t=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(line->age),0.3f);
  float damp=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(t,1.0f));
  if(ssx3_native_original_compare_f32(0.0f,damp)==SSX3_NUM_GREATER)damp=0.0f;
  float move[3],product[3];
  for(int j=2;j>=0;j--)product[j]=ssx3_native_original_mul_f32(damp,line->velocity[j]);
  for(int j=2;j>=0;j--)move[j]=ssx3_native_original_mul_f32(product[j],0x1.111112p-6f);
  for(unsigned j=0;j<3;j++){
   o->strips[0][slot].position[j]=ssx3_native_original_add_f32(move[j],o->strips[0][slot].position[j]);
  }
  for(int32_t track=1;track<o->tracks;track++){
   float offset[3],total[3];
   for(int j=2;j>=0;j--)offset[j]=ssx3_native_original_mul_f32(drift,line->offsets[track][j]);
   for(int j=2;j>=0;j--)total[j]=ssx3_native_original_add_f32(offset[j],move[j]);
   for(unsigned j=0;j<3;j++){
    o->strips[track][slot].position[j]=ssx3_native_original_add_f32(total[j],o->strips[track][slot].position[j]);
   }
   line->offsets[track][2]=ssx3_native_original_add_f32(line->offsets[track][2],o->track_velocity[track]);
  }
 }
 return 0;
}
int ssx3_player_board_wake_emit(struct ssx3_player_board_wake *o,const struct ssx3_particle_noise *noise,
 float noise_gain,const float origin[4],const float initial[4],const float velocity[4],
 const float direction[4],const float position[4],float rate)
{
 if(!o||!o->lines||!o->strips||!noise||!origin||!initial||!velocity||!direction||!position||
    (o->tracks!=4&&o->tracks!=5)||(o->capacity!=20&&o->capacity!=30)||o->cursor<0||o->cursor>=o->capacity)return EINVAL;
 float noise_value;if(!ssx3_particle_noise_three(noise,o->phase,&noise_value))return ERANGE;
 float variation=ssx3_native_original_mul_f32(noise_value,noise_gain);
 double t=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(variation),1.0f);
 float amplitude=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(t,o->gain));
 struct ssx3_player_wake_line *line=&o->lines[o->cursor];line->age=0.0f;
 memcpy(line->offsets[0],initial,3*sizeof(float));
 __m128 vel=_mm_loadu_ps(velocity),squared=_mm_mul_ps(vel,vel);
 __m128 paired=_mm_add_ps(squared,_mm_shuffle_ps(squared,squared,0xb1));
 __m128 length=_mm_sqrt_ps(_mm_add_ps(paired,_mm_shuffle_ps(paired,paired,0x4e)));
 __m128 base=_mm_loadu_ps(origin),previous=_mm_loadu_ps(o->previous[2]);
 __m128 delta=_mm_sub_ps(_mm_mul_ps(_mm_sub_ps(base,previous),length),_mm_sub_ps(base,vel));
 delta=_mm_mul_ps(delta,_mm_set1_ps(0.85f));float vector[4];_mm_storeu_ps(vector,delta);
 memcpy(line->velocity,vector,3*sizeof(float));
 float denominator=ssx3_native_original_i32_f32(o->tracks-1);
 __m128 first=_mm_loadu_ps(o->previous[0]),second=_mm_loadu_ps(o->previous[1]);
 for(int32_t i=0;i<o->tracks;i++){
  float fraction=ssx3_native_original_div_f32(ssx3_native_original_i32_f32(i),denominator);
  float squared_fraction=ssx3_native_original_mul_f32(fraction,fraction);
  if(i==o->tracks-1)fraction=ssx3_native_original_mul_f32(fraction,0.9f);
  __m128 a=_mm_mul_ps(first,_mm_set1_ps(fraction));
  __m128 b=_mm_mul_ps(_mm_mul_ps(second,_mm_set1_ps(squared_fraction)),_mm_set1_ps(0.75f));
  _mm_storeu_ps(vector,_mm_mul_ps(_mm_add_ps(b,a),_mm_set1_ps(amplitude)));
  memcpy(line->offsets[i],vector,3*sizeof(float));
 }
 __m128 p=_mm_loadu_ps(position),dir=_mm_loadu_ps(direction);
 _mm_storeu_ps(vector,_mm_sub_ps(p,_mm_mul_ps(dir,_mm_set1_ps(5.0f))));
 struct ssx3_native_strip_grid_vertex *first_vertex=&o->strips[0][o->cursor];
 memcpy(first_vertex->position,vector,3*sizeof(float));
 first_vertex->alpha=(uint8_t)ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(o->alpha,255.0f));
 for(int32_t i=1;i<o->tracks;i++){
  struct ssx3_native_strip_grid_vertex *v=&o->strips[i][o->cursor];
  memcpy(v->position,first_vertex->position,3*sizeof(float));v->alpha=first_vertex->alpha;
 }
 line->rate=rate;return 0;
}
void ssx3_player_board_wake_close(struct ssx3_player_board_wake *o)
{if(o){free(o->lines);free(o->strips);memset(o,0,sizeof *o);}}

#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "rendering/commands/command_banks.h"
static int wake_valid(int32_t capacity,int32_t tracks,int32_t used,int32_t cursor)
{return capacity>0&&capacity<=30&&tracks>=2&&tracks<=5&&used>0&&used<=capacity&&cursor>=0&&cursor<capacity;}
int ssx3_wake_sample_capture(const struct ssx3_player_board_wake *o,uint32_t disabled,int32_t selector,struct ssx3_wake_sample *out)
{
 if(!o||!out||!o->lines||!o->strips)return EINVAL;
 out->used=0;if(disabled||!o->used)return 0;
 if(!wake_valid(o->capacity,o->tracks,o->used,o->cursor))return EINVAL;
 out->tracks=o->tracks;out->cursor=o->cursor;out->capacity=o->capacity;
 out->selector=selector;out->lifetime=o->lifetime;
 out->age=o->lines[(o->cursor+o->used-1)%o->capacity].age;
 int32_t first=o->capacity-o->cursor;if(first>o->used)first=o->used;
 for(int32_t i=0;i<o->tracks;i++){
  memcpy(out->strips[i]+o->cursor,o->strips[i]+o->cursor,(size_t)first*sizeof o->strips[i][0]);
  if(first<o->used)memcpy(out->strips[i],o->strips[i],(size_t)(o->used-first)*sizeof o->strips[i][0]);
 }
 out->used=o->used;return 0;
}
int ssx3_wake_sample_draw(const struct ssx3_wake_sample *o,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!o||!r||!banks)return EINVAL;
 if(!o->used)return 0;
 if(!wake_valid(o->capacity,o->tracks,o->used,o->cursor)||!r->owner||!ssx3_renderer_state_scope_available(r))return EINVAL;
 struct ssx3_render_state *saved=r->current_draw_state; saved[1]=saved[0];r->current_draw_state=saved+1;
 struct ssx3_render_state *state=r->current_draw_state;*state=r->globals->default_state;
 state->texture_id[0]=(int16_t)(uint16_t)o->selector;
 state->flags&=~3u;state->raster|=0x20000u;
 state->raster=(state->raster&~(0x1c0000u|0x18000u|0x7f80u))|(20u<<7);
 state->sort_mode=(state->sort_mode&0xfeffffffu)|0x02000000u;
 state->sort_mode&=0xff00001fu;state->sort_mode=(state->sort_mode&0x03ffffffu)|0x1c000000u;
 state->raster=(state->raster&0xffffff97u)|0x14u;
 double difference=ssx3_native_pc24_sub_extended(o->lifetime,o->age);
 float fade=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(difference,o->lifetime));
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(fade,0.8f);
 if(order==SSX3_NUM_GREATER)fade=1.0f;else fade=ssx3_native_original_div_f32(fade,0.8f);
 float count=ssx3_native_original_i32_f32(o->used);
 double delta=ssx3_native_pc24_sub_extended(fade,1.25f);
 float step=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(delta,count));
 if(o->used>1){
  const struct ssx3_native_strip_grid_vertex *rows[5];
  for(int32_t i=0;i<o->tracks;i++)rows[i]=o->strips[i];
  struct ssx3_native_strip_grid grid={.rows=rows,.row_count=o->tracks,.start_column=o->cursor,
   .end_column=o->capacity,.column_count=o->used,.alpha_multiplier=1.25f,.alpha_step=step};
  ssx3_native_produce_strip_grid(r,banks,&grid);
 }
 r->current_draw_state=saved;return r->native_error?EIO:0;
}

int ssx3_player_board_wake_draw(struct ssx3_player_board_wake *o,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const uint32_t *disabled,const int32_t *texture_selector)
{
 if(!r||!banks||!disabled||!texture_selector)return EINVAL;
 struct ssx3_wake_sample sample;
 int e=ssx3_wake_sample_capture(o,*disabled,*texture_selector,&sample);
 return e?e:ssx3_wake_sample_draw(&sample,r,banks);
}

/* Scalar load/rounding stages in 13EB20 are expressed using the same PC24
 * arithmetic policy as the rest of the native numeric implementation. */
static float wake_abs(float value)
{
 uint32_t bits;memcpy(&bits,&value,sizeof bits);bits&=0x7fffffffU;memcpy(&value,&bits,sizeof value);return value;
}
static float wake_length4(__m128 value)
{
 __m128 squared=_mm_mul_ps(value,value);
 __m128 pair=_mm_add_ps(squared,_mm_shuffle_ps(squared,squared,0xb1));
 return _mm_cvtss_f32(_mm_sqrt_ps(_mm_add_ps(pair,_mm_shuffle_ps(pair,pair,0x4e))));
}
static int wake_emit_current(struct ssx3_player_board_wake *o,
 const struct ssx3_player_wake_inputs *p,const struct ssx3_player_wake_tuning *t,
 const float position[4],float rate)
{
 return ssx3_player_board_wake_emit(o,t->noise,t->noise_scale_181c,t->zero_vector,
  t->initial_offset,p->velocity_250,p->direction_3d0,position,rate);
}
static int wake_add_current(struct ssx3_player_board_wake *o,
 const struct ssx3_player_wake_tuning *t)
{
 return ssx3_player_board_wake_advance(o,t->phase_rate_1820,t->scroll_e4,t->effect_color);
}
int ssx3_player_board_wake_update(struct ssx3_player_board_wake *o,
 const struct ssx3_player_wake_inputs *p,const struct ssx3_player_wake_tuning *t)
{
 if(!o||!p||!t||!p->velocity_250||!p->direction_3d0||!p->velocity_axis_410||
    !p->bone_matrix_30||!p->bone_matrix_34||!p->motion_260||!p->motion_278||
    !p->motion_284||!p->motion_2e4||!p->flip_38c||!p->physics_state_e60||
    !p->surface||!t->zero_vector)return EINVAL;
 int error=age_lines(o,t->age_scale_1818);if(error)return error;
 const struct ssx3_surface_wake_parameters *surface=p->surface;
 float direction_speed=ssx3_native_original_negate_f32(*p->motion_260);
 double x=ssx3_native_pc24_sub_extended(1.0f,wake_abs(*p->motion_284));
 float inclination=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(x,wake_abs(direction_speed)));
 __m128 zero=_mm_loadu_ps(t->zero_vector);
 __m128 forward=_mm_loadu_ps(p->direction_3d0);
 __m128 bone=_mm_loadu_ps(p->bone_matrix_34);
 if(*p->flip_38c)bone=_mm_sub_ps(zero,bone);
 float bone_vector[4];_mm_storeu_ps(bone_vector,bone);
 __m128 v0=_mm_shuffle_ps(forward,forward,0xc9);
 __m128 v1=_mm_mul_ps(bone,v0);
 __m128 lateral=_mm_sub_ps(_mm_shuffle_ps(v1,v1,0xc9),
   _mm_mul_ps(v0,_mm_shuffle_ps(bone,bone,0xd2)));
 enum ssx3_numeric_order sign=ssx3_native_original_compare_f32(direction_speed,0.0f);
 if(sign==SSX3_NUM_LESS)lateral=_mm_sub_ps(zero,lateral);
 float lateral_vector[4];_mm_storeu_ps(lateral_vector,lateral);
 __m128 velocity=_mm_loadu_ps(p->velocity_250);
 float speed=wake_length4(velocity);
 enum ssx3_numeric_order ord=ssx3_native_original_compare_f32(1666.6667f,speed);
 int zero_speed=0;
 if(ord!=SSX3_NUM_LESS){
  speed=wake_length4(_mm_loadu_ps(p->velocity_250));
  zero_speed=ssx3_native_original_compare_f32(0.0f,speed)==SSX3_NUM_GREATER;
 }
 if(zero_speed)speed=0.0f;
 else {
  speed=wake_length4(_mm_loadu_ps(p->velocity_250));
  if(ssx3_native_original_compare_f32(1666.6667f,speed)==SSX3_NUM_LESS)speed=1666.6667f;
  else speed=wake_length4(_mm_loadu_ps(p->velocity_250));
 }
 float flip=*p->flip_38c?-1.0f:1.0f;
 sign=ssx3_native_original_compare_f32(direction_speed,0.0f);
 float side=sign==SSX3_NUM_LESS?-1.0f:1.0f;
 x=ssx3_native_pc24_mul_pair_extended(wake_abs(*p->motion_278),118.0f);
 float reach=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(x,40.0f));
 __m128 row0=_mm_loadu_ps(p->bone_matrix_30),row2=_mm_loadu_ps(p->bone_matrix_30+8);
 __m128 row3=_mm_loadu_ps(p->bone_matrix_30+12);
 __m128 position=_mm_add_ps(_mm_add_ps(row3,_mm_mul_ps(_mm_mul_ps(row0,_mm_set1_ps(reach)),_mm_set1_ps(flip))),
   _mm_mul_ps(_mm_mul_ps(_mm_mul_ps(row2,_mm_set1_ps(15.0f)),_mm_set1_ps(side)),_mm_set1_ps(flip)));
 float pos[4];_mm_storeu_ps(pos,position);
 __m128 sq=_mm_mul_ps(velocity,velocity);
 __m128 pair=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0xb1));
 __m128 sum=_mm_add_ps(pair,_mm_shuffle_ps(pair,pair,0x4e));
 __m128 reciprocal=_mm_rsqrt_ps(sum);
 __m128 refine=_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_set1_ps(3.0f),
  _mm_mul_ps(_mm_mul_ps(sum,reciprocal),reciprocal)),reciprocal),_mm_set1_ps(0.5f));
 __m128 product=_mm_mul_ps(_mm_loadu_ps(p->velocity_axis_410),_mm_mul_ps(refine,velocity));
 pair=_mm_add_ps(product,_mm_shuffle_ps(product,product,0xb1));
 float dot=_mm_cvtss_f32(_mm_add_ps(pair,_mm_shuffle_ps(pair,pair,0x4e)));
 x=ssx3_native_pc24_mul_pair_extended(wake_abs(dot),t->intensity_e8);
 x=ssx3_native_pc24_add_registers(x,ssx3_native_pc24_mul_pair_extended(t->intensity_ec,inclination));
 float intensity=ssx3_native_pc24_store_extended(x);
 if(ssx3_native_original_compare_f32(1.0f,intensity)==SSX3_NUM_LESS)intensity=1.0f;
 float baseline=ssx3_native_original_mul_f32(intensity,t->intensity_scale_f4);
 if(ssx3_native_original_compare_f32(baseline,0.0f)==SSX3_NUM_LESS)baseline=0.0f;
 else if(ssx3_native_original_compare_f32(baseline,t->intensity_limit_f0)==SSX3_NUM_GREATER)baseline=t->intensity_limit_f0;
 float carve=0.0f;
 if(ssx3_native_pc24_compare_registers(ssx3_native_pc24_mul_pair_extended(t->carve_speed_1800,27.777779f),
    ssx3_native_pc24_load_extended(speed))==SSX3_NUM_LESS){
  x=ssx3_native_pc24_sub_extended(intensity,t->carve_threshold_f8);
  carve=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(x,t->carve_scale_fc));
  if(ssx3_native_original_compare_f32(carve,0.0f)==SSX3_NUM_LESS)carve=0.0f;
  else if(ssx3_native_original_compare_f32(carve,t->carve_limit_1804)==SSX3_NUM_GREATER)carve=t->carve_limit_1804;
 }
 float spray=0.0f;
 if(surface->word84&&ssx3_native_pc24_compare_registers(ssx3_native_pc24_mul_pair_extended(t->spray_speed_1810,27.777779f),
    ssx3_native_pc24_load_extended(speed))==SSX3_NUM_LESS){
  x=ssx3_native_pc24_sub_extended(intensity,t->spray_threshold_1808);
  spray=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(x,t->spray_scale_180c));
  if(ssx3_native_original_compare_f32(spray,0.0f)==SSX3_NUM_LESS)spray=0.0f;
  else if(ssx3_native_original_compare_f32(spray,t->spray_limit_1814)==SSX3_NUM_GREATER)spray=t->spray_limit_1814;
 }
 x=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(carve),baseline);
 x=ssx3_native_pc24_load_extended(ssx3_native_pc24_store_extended(x));
 x=ssx3_native_pc24_mul_extended(x,surface->parameter4c);
 float target=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(x,speed));
 int enabled=*p->physics_state_e60==0 &&
  ssx3_native_original_compare_f32(wake_abs(*p->motion_2e4),0.15f)!=SSX3_NUM_GREATER &&
  ssx3_native_original_compare_f32(target,416.6667f)!=SSX3_NUM_LESS &&
  ssx3_native_original_compare_f32(inclination,0.15f)!=SSX3_NUM_LESS &&
  ssx3_native_original_compare_f32(surface->parameter48,0.05f)!=SSX3_NUM_LESS;
 if(!enabled)target=0.0f;
 if(!o->active){
  if(!enabled)return 0;
  memcpy(o->previous[0],p->direction_3d0,16);memcpy(o->previous[1],lateral_vector,16);
  memcpy(o->previous[2],bone_vector,16);memcpy(o->last_position,pos,16);
  o->state=0;o->gain=o->alpha=0.0f;
  o->positive_direction=ssx3_native_original_compare_f32(direction_speed,0.0f)==SSX3_NUM_GREATER;
  error=wake_add_current(o,t);if(error)return error;
  error=wake_emit_current(o,p,t,pos,0.0f);if(error)return error;
  o->alpha=surface->parameter48;
  error=wake_add_current(o,t);if(error)return error;
  error=wake_emit_current(o,p,t,pos,0.0f);if(error)return error;
  o->active=1;return 0;
 }
 sign=ssx3_native_original_compare_f32(direction_speed,0.0f);
 if((o->positive_direction&&sign==SSX3_NUM_LESS)||(!o->positive_direction&&sign==SSX3_NUM_GREATER)){
  target=0.0f;o->gain=0.0f;
 }
 if(*p->physics_state_e60){o->alpha=0.0f;o->active=0;return wake_emit_current(o,p,t,pos,0.0f);}
 x=ssx3_native_pc24_mul_pair_extended(surface->parameter48,0.3f);
 o->alpha=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(x,
  ssx3_native_pc24_mul_pair_extended(o->alpha,0.7f)));
 __m128 oldweight=_mm_set1_ps(0.8f),newweight=_mm_set1_ps(0.19999999f);
 const float *vectors[3]={p->direction_3d0,lateral_vector,bone_vector};
 for(unsigned i=0;i<3;i++)_mm_storeu_ps(o->previous[i],_mm_add_ps(
  _mm_mul_ps(_mm_loadu_ps(o->previous[i]),oldweight),_mm_mul_ps(_mm_loadu_ps(vectors[i]),newweight)));
 x=ssx3_native_pc24_mul_pair_extended(o->gain,0.8f);
 o->gain=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(x,
  ssx3_native_pc24_mul_pair_extended(target,0.19999999f)));
 if(ssx3_native_original_compare_f32(o->alpha,0.05f)==SSX3_NUM_GREATER&&
    ssx3_native_original_compare_f32(o->gain,55.555557f)==SSX3_NUM_GREATER){
  float distance=wake_length4(_mm_sub_ps(position,_mm_loadu_ps(o->last_position)));
  if(ssx3_native_original_compare_f32(distance,50.0f)==SSX3_NUM_GREATER){
   error=wake_add_current(o,t);if(error)return error;memcpy(o->last_position,pos,16);
  }
  return wake_emit_current(o,p,t,pos,spray);
 }
 o->alpha=0.0f;o->active=0;return wake_emit_current(o,p,t,pos,0.0f);
}
