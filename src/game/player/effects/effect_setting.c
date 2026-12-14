#include "player/effects/effect_setting.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
static const unsigned counts[13]={0,0,0,0,1,6,7,6,1,9,1,0,19};
static const uint32_t defaults[9][19]={
 {0x46ea6000},
 {0,0x453b8000,0x46ea6000,0x3edc28f6,0x3f0ccccd,0x3f35c28f},
 {0x3f800000,0x3f800000,0x3f800000,0x3f800000,0x3f800000,0,0},
 {0x3f800000,0x3f800000,0x3f800000,0,0,0},
 {0},
 {0,0,0x3f800000,0x3f800000,0x3f800000,0x3f800000,0,0x3f800000,0x3f800000},
 {0x3f800000},
 {0},
 {0,0x40c00000,0,0,0,0x41200000,0x3f800000,0x3f800000,0,0,0,0x3f800000,0x3f800000,0x3f800000,0x3f800000,0x3d75c28f,0x3f800000,0x3f800000,0x3f800000}
};
static float bits_float(uint32_t bits){float x;memcpy(&x,&bits,4);return x;}
static void reset(struct ssx3_player_effect_setting *q)
{
 for(unsigned i=0;i<counts[q->kind];i++)
  q->current[i]=bits_float(defaults[q->kind-4][i]);
 if(q->kind==9)q->integer=0;
 q->elapsed=0.0f;
}
int ssx3_player_effect_setting_construct(struct ssx3_player_effect_setting *q,
 struct ssx3_scene_setting_world *world,unsigned kind)
{
 if(!q||!world||kind<4||kind>12)return EINVAL;
 memset(q,0,sizeof *q);q->world=world;q->kind=kind;
 q->previous_x=q->previous_y=bits_float(0x4f7f8000);
 if(kind==11)ssx3_scene_setting_query_initialize(&q->lighting,&world->default_name);
 else {reset(q);memcpy(q->target,q->current,sizeof q->target);q->target_integer=q->integer;
  q->elapsed=bits_float(0xc7c34f80);}
 /* Fresh query storage and a live world are constructor admission. This
  * embedded list link allocates no further backing and cannot fail there. */
 return ssx3_scene_setting_world_bind_query(world,&q->binding,
  kind==11?&q->lighting.current.elapsed_distance:&q->elapsed);
}
void ssx3_player_effect_setting_close(struct ssx3_player_effect_setting *q)
{
 if(!q)return;
 ssx3_scene_setting_world_unbind_query(&q->binding);q->world=NULL;
}
static int matches(const struct ssx3_player_effect_setting *q,const struct ssx3_scene_setting_record *v)
{
 for(unsigned i=0;i<counts[q->kind];i++) {
  if(q->kind==9 && i==6) {if(q->integer!=v->numeric_integer)return 0;}
  else if(!ssx3_native_float_equal(q->current[i],v->numeric[i]))return 0;
 }
 return 1;
}
static void apply(struct ssx3_player_effect_setting *q,const struct ssx3_scene_setting_record *v,float t)
{
 float square=ssx3_native_original_mul_f32(t,t);
 float inverse=ssx3_native_original_sub_f32(1.0f,square);
 for(unsigned i=0;i<counts[q->kind];i++) {
  float old,incoming;
  if(q->kind==9 && i==6) {old=ssx3_native_original_i32_f32(q->integer);incoming=ssx3_native_original_i32_f32(v->numeric_integer);}
  else {old=q->current[i];incoming=v->numeric[i];}
  double a=ssx3_native_pc24_mul_pair_extended(inverse,old);
  double b=ssx3_native_pc24_mul_pair_extended(square,incoming);
  unsigned reverse=(q->kind>=5 && q->kind<=7 && i==3) ||
   (q->kind==9 && (i==1 || i==5 || i==8)) ||
   (q->kind==12 && (i==3 || i==7 || i==11 || i==15));
  double sum=reverse?ssx3_native_pc24_add_registers(b,a):ssx3_native_pc24_add_registers(a,b);
  if(q->kind==9 && i==6) {uint32_t bits=ssx3_native_pc24_integer_low_word(sum);
   memcpy(&q->integer,&bits,4);q->target_integer=v->numeric_integer;}
  else {q->current[i]=ssx3_native_pc24_store_extended(sum);q->target[i]=incoming;}
 }
}
int ssx3_player_effect_setting_update(struct ssx3_player_effect_setting *q,float x,float y,float interpolation)
{
 struct ssx3_scene_setting_world *world=q->world;
 if(!world || q->kind<4 || q->kind>12)return EINVAL;
 if(!world->layers || world->current_layer>=world->layer_count)return ENOTSUP;
 const struct ssx3_scene_setting_world_layer *selected=&world->layers[world->current_layer];
 struct ssx3_scene_setting_layer layer={0};
 if(selected->kind==3 && selected->channels && selected->entry_count>0) {
  if(selected->channel_capacity<=q->kind)return ENOTSUP;
  const struct ssx3_scene_setting_asset *asset=selected->channels[q->kind];
  layer.present=1;if(asset)layer=asset->layer;
 }
 if(q->kind==11) {
  ssx3_scene_setting_query_update(&q->lighting,&layer,&world->default_name,x,y,interpolation);
  return 0;
 }
 int first=ssx3_native_float_equal(q->elapsed,bits_float(0xc7c34f80));
 if(!first) {float before[2]={q->previous_x,q->previous_y},now[2]={x,y};
  q->elapsed=ssx3_native_original_setting_movement(before,now,q->elapsed);}
 q->previous_x=x;q->previous_y=y;
 if(!layer.present || !layer.map) {reset(q);return 0;}
 int32_t index=ssx3_scene_setting_map_lookup(layer.map,x,y);
 if(index==-1) {reset(q);return 0;}
 const struct ssx3_scene_setting_record *v=&layer.values[index];
 if(v->kind!=q->kind)return 0;
 if(!v->valid)return ENOTSUP;
 if(matches(q,v))q->elapsed=0;
 if(first) {apply(q,v,-1.0f);q->elapsed=0;return 0;}
 uint32_t interpolation_bits;memcpy(&interpolation_bits,&interpolation,4);
 if(interpolation_bits==0xc7c34f80) {
  enum ssx3_numeric_order duration=ssx3_native_original_compare_f32(v->transition,0);
  enum ssx3_numeric_order elapsed=ssx3_native_original_compare_f32(q->elapsed,v->transition);
  if(duration!=SSX3_NUM_LESS && duration!=SSX3_NUM_UNORDERED && elapsed!=SSX3_NUM_LESS && elapsed!=SSX3_NUM_UNORDERED) {
   apply(q,v,1);q->elapsed=0;return 0;
  }
  interpolation=ssx3_native_original_negate_f32(v->transition);
 }
 apply(q,v,interpolation);return 0;
}
