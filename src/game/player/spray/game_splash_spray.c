#include "player/spray/game_splash.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "rendering/geometry/rotated_quad.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "gameplay/views/layout.h"
#include "services/numeric/game_random.h"
#include <xmmintrin.h>
#include <errno.h>
#include <string.h>
/* Source 30AADC..30AB80: actual process-global .data, shared by all views. */
struct ssx3_splash_spray_tuning ssx3_splash_spray_tuning={
 .size_min=4.0f,.size_spread=10.0f,.duration_min=6.0f,.duration_max=9.0f,.angle_speed=360.0f,
 .jitter_x_min=-0.03f,.jitter_x_max=0.03f,.jitter_y_min=-0.01f,.jitter_y_max=0.04f,
 .growth_min=-0.03f,.growth_max=0.07f,.radial_min=0.02f,.radial_max=0.07f,.speed_limit=6.0f,.displacement=1.0f,.speed_threshold=50.0f,
 .spray_limit=30,.wave_limit=24,.wave_batch_low=1,.wave_batch_high=3,.wave_probability=0.6f,.spray_size=6.0f,.wave_split_probability=0.01f,.wave_generations=2,.emission_threshold=1.5f,.emission_rate=0.015f,
 .color_a={0.6f,0.8f,0.85f,1.0f},.color_b={0.8f,0.8f,0.85f,1.0f},
 .screen_center={320.0f,240.0f},.baseline_displacement=0.0f};
static float draw_random(uint32_t *state)
{
 *state=((*state*UINT32_C(0x18fcd)-UINT32_C(0x16af84))&UINT32_C(0x7fffff))|UINT32_C(0x3f800000);
 float value;memcpy(&value,state,sizeof value);return value;
}
static double fraction(float value)
{return ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(value),1.0f);}
static float random_range(float lo,float hi,float sample)
{
 double width=ssx3_native_pc24_sub_extended(hi,lo);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
  ssx3_native_pc24_mul_registers(width,fraction(sample)),lo));
}
/* 14CDA0: rng is the renderer world's real 301924 owner, not a local seed. */
void ssx3_splash_spray_construct(struct ssx3_game_splash_spray *o,float x,float y,const float size[2],
 const float default_velocity[2],uint32_t *rng)
{
 const struct ssx3_splash_spray_tuning *t=&ssx3_splash_spray_tuning;
 float first=draw_random(rng);
 double w=ssx3_native_pc24_sub_extended(size[0],t->size_min);
 float sx=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
  ssx3_native_pc24_mul_registers(w,fraction(first)),t->size_min));
 float neg=ssx3_native_original_negate_f32(t->size_spread),second=draw_random(rng);
 double sy=ssx3_native_pc24_sub_extended(t->size_spread,neg);
 sy=ssx3_native_pc24_mul_registers(sy,fraction(second));
 sy=ssx3_native_pc24_add_memory_extended(sy,neg);
 float candidate=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(sy,sx));
 float size_y=size[1];enum ssx3_numeric_order lower=ssx3_native_original_compare_f32(candidate,t->size_min);
 if(lower==SSX3_NUM_LESS)size_y=t->size_min;
 else if(ssx3_native_original_compare_f32(candidate,size[1])!=SSX3_NUM_GREATER)size_y=candidate;
 o->elapsed=0.0f;o->duration=random_range(t->duration_min,t->duration_max,draw_random(rng));
 o->size_x=sx;o->size_y=size_y;o->x=x;o->y=y;o->active=1;
 o->velocity_x=default_velocity[0];o->velocity_y=default_velocity[1];
 o->angle=random_range(0.0f,360.0f,draw_random(rng));
 neg=ssx3_native_original_negate_f32(t->angle_speed);
 o->angular_velocity=random_range(neg,t->angle_speed,draw_random(rng));
 float blend=ssx3_native_pc24_store_extended(fraction(draw_random(rng)));
 float inverse=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(1.0f,blend));
 for(unsigned i=0;i<4;i++){
  float b=ssx3_native_original_mul_f32(t->color_b[i],blend);
  float a=ssx3_native_original_mul_f32(t->color_a[i],inverse);
  o->color[i]=ssx3_native_original_add_f32(a,b);
 }
}

/* Distinct mutable 30AB24..30ABA0 and BSS 37D480 cells. */
struct ssx3_splash_wave_tuning ssx3_splash_wave_tuning={
 .duration_min=8.0f,.duration_max=12.0f,.size_min=6.0f,.size_max=10.0f,.size_spread=15.0f,
 .change_x_min=-0.01f,.change_x_max=0.01f,.change_y_max=0.025f,
 .change_time_min=1.5f,.change_time_max=4.0f,.growth_min=-0.05f,.growth_max=0.1f,
 .radial_min=0.02f,.radial_max=0.02f,.speed_limit=5.0f,.angle_speed=360.0f,
 .baseline_y=0.0f,.offset_x=18.0f,.offset_y=14.0f,.color_a={0.6f,0.8f,0.85f,1.0f},.color_b={0.8f,0.8f,0.85f,1.0f}};
/* 14D5E0: each reduction stores both intermediate sizes before the next. */
void ssx3_splash_wave_construct(struct ssx3_game_splash_wave *o,float x,float y,int32_t reductions,
 const float default_velocity[2],uint32_t *rng)
{
 const struct ssx3_splash_wave_tuning *t=&ssx3_splash_wave_tuning;
 float sx=random_range(t->size_min,t->size_max,draw_random(rng));
 float neg=ssx3_native_original_negate_f32(t->size_spread);
 double sy=ssx3_native_pc24_sub_extended(t->size_spread,neg);
 sy=ssx3_native_pc24_mul_registers(sy,fraction(draw_random(rng)));
 sy=ssx3_native_pc24_add_memory_extended(sy,neg);
 float size_y=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(sy,sx));
 if(ssx3_native_original_compare_f32(size_y,t->size_min)==SSX3_NUM_LESS)size_y=t->size_min;
 else if(ssx3_native_original_compare_f32(size_y,t->size_max)==SSX3_NUM_GREATER)size_y=t->size_max;
 for(int32_t i=0;i<reductions;i++){
  sx=ssx3_native_original_mul_f32(sx,0.7f);size_y=ssx3_native_original_mul_f32(size_y,0.7f);
 }
 o->elapsed=0.0f;o->duration=random_range(t->duration_min,t->duration_max,draw_random(rng));
 o->size_x=sx;o->size_y=size_y;o->x=x;o->y=y;o->active=1;
 o->velocity_x=default_velocity[0];o->velocity_y=default_velocity[1];
 float blend=ssx3_native_pc24_store_extended(fraction(draw_random(rng)));
 float inverse=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(1.0f,blend));
 for(unsigned i=0;i<4;i++){
  float b=ssx3_native_original_mul_f32(t->color_b[i],blend);
  float a=ssx3_native_original_mul_f32(t->color_a[i],inverse);
  o->color[i]=ssx3_native_original_add_f32(a,b);
 }
 o->angle=random_range(0.0f,360.0f,draw_random(rng));
 neg=ssx3_native_original_negate_f32(t->angle_speed);
 o->angular_velocity=random_range(neg,t->angle_speed,draw_random(rng));
 o->change_timer=0.0f;o->change_x=0.0f;o->change_y=0.0f;o->generation=0;
}

/* 14C930: normalized 2D value; ordered zero length retains input. */
static float length2(float x,float y)
{
 double a=ssx3_native_pc24_mul_pair_extended(x,x),b=ssx3_native_pc24_mul_pair_extended(y,y);
 float square=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(a,b));
 return ssx3_native_original_sqrt_f32(square);
}
static void normalize2(float x,float y,float out[2])
{
 float length=length2(x,y);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(length,0.0f);
 if(order==SSX3_NUM_EQUAL){out[0]=x;out[1]=y;}
 else {float reciprocal=ssx3_native_original_div_f32(1.0f,length);
  out[1]=ssx3_native_original_mul_f32(reciprocal,y);out[0]=ssx3_native_original_mul_f32(reciprocal,x);}
}
/* 14D090: exact seven LCG advances, including the overwritten sixth sample. */
void ssx3_splash_spray_update(struct ssx3_game_splash_spray *o,float manager_speed,uint32_t *rng)
{
 const struct ssx3_splash_spray_tuning *t=&ssx3_splash_spray_tuning;
 o->elapsed=ssx3_native_original_add_f32(o->elapsed,0x1.111112p-6f);
 double x=ssx3_native_pc24_sub_extended(t->jitter_x_max,t->jitter_x_min);
 x=ssx3_native_pc24_mul_registers(x,fraction(draw_random(rng)));
 x=ssx3_native_pc24_add_memory_extended(x,t->jitter_x_min);
 o->velocity_x=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(x,o->velocity_x));
 double y=ssx3_native_pc24_sub_extended(t->jitter_y_max,t->jitter_y_min);
 y=ssx3_native_pc24_mul_registers(y,fraction(draw_random(rng)));
 y=ssx3_native_pc24_add_memory_extended(y,o->velocity_y);
 o->velocity_y=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(y,t->jitter_y_min));
 float dx=ssx3_native_original_sub_f32(o->x,t->screen_center[0]);
 float dy=ssx3_native_original_sub_f32(o->y,t->screen_center[1]);
 float direction[2];normalize2(dx,dy,direction);
 double ratio=ssx3_native_pc24_divide_registers(ssx3_native_pc24_sub_extended(manager_speed,t->speed_threshold),
  ssx3_native_pc24_sub_extended(120.0f,t->speed_threshold));
 float factor=ssx3_native_pc24_store_extended(ratio);
 enum ssx3_numeric_order c=ssx3_native_original_compare_f32(factor,0.0f);
 if(c==SSX3_NUM_LESS)factor=0.0f;else if(ssx3_native_original_compare_f32(factor,1.0f)==SSX3_NUM_GREATER)factor=1.0f;
 float radial_x=ssx3_native_original_mul_f32(direction[0],factor);
 float radial_y=ssx3_native_original_mul_f32(direction[1],factor);
 float radial=random_range(t->radial_min,t->radial_max,draw_random(rng));
 radial_x=ssx3_native_original_mul_f32(radial_x,radial);
 radial_y=ssx3_native_original_mul_f32(radial_y,radial);
 o->velocity_x=ssx3_native_original_add_f32(radial_x,o->velocity_x);
 o->velocity_y=ssx3_native_original_add_f32(radial_y,o->velocity_y);
 double growth=ssx3_native_pc24_sub_extended(t->growth_max,t->growth_min);
 growth=ssx3_native_pc24_mul_registers(growth,fraction(draw_random(rng)));
 growth=ssx3_native_pc24_add_memory_extended(growth,t->growth_min);
 o->size_x=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(growth,o->size_x));
 growth=ssx3_native_pc24_sub_extended(t->growth_max,t->growth_min);
 growth=ssx3_native_pc24_mul_registers(growth,fraction(draw_random(rng)));
 growth=ssx3_native_pc24_add_memory_extended(growth,t->growth_min);
 o->size_y=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(growth,o->size_y));
 float speed=length2(o->velocity_x,o->velocity_y);
 if(ssx3_native_original_compare_f32(speed,t->speed_limit)==SSX3_NUM_GREATER){
  float normalized[2];normalize2(o->velocity_x,o->velocity_y,normalized);
  o->velocity_y=ssx3_native_original_mul_f32(t->speed_limit,normalized[1]);
  o->velocity_x=ssx3_native_original_mul_f32(t->speed_limit,normalized[0]);
 }
 float upper_y=ssx3_native_original_mul_f32(t->displacement,o->velocity_y);
 float lower_y=ssx3_native_original_mul_f32(t->baseline_displacement,o->velocity_y);
 float upper_x=ssx3_native_original_mul_f32(t->displacement,o->velocity_x);
 float lower_x=ssx3_native_original_mul_f32(t->baseline_displacement,o->velocity_x);
 (void)draw_random(rng);float mix=ssx3_native_pc24_store_extended(fraction(draw_random(rng)));
 double move_y=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(upper_y,lower_y),mix);
 move_y=ssx3_native_pc24_add_memory_extended(move_y,lower_y);
 float my=ssx3_native_pc24_store_extended(move_y);
 double move_x=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(upper_x,lower_x),mix);
 move_x=ssx3_native_pc24_add_memory_extended(move_x,lower_x);
 float mx=ssx3_native_pc24_store_extended(move_x);
 o->x=ssx3_native_original_add_f32(mx,o->x);o->y=ssx3_native_original_add_f32(my,o->y);
 /* Source compares retained PC24 sums before any F32 store. */
 double right=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(o->x),o->size_x);
 double left=ssx3_native_pc24_sub_extended(o->x,o->size_x);
 double bottom=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(o->y),o->size_y);
 double top=ssx3_native_pc24_sub_extended(o->y,o->size_y);
 enum ssx3_numeric_order life=ssx3_native_original_compare_f32(o->elapsed,o->duration);
 if((life!=SSX3_NUM_LESS&&life!=SSX3_NUM_UNORDERED)||right<=0.0||left>=640.0||bottom<=0.0||top>=480.0)o->active=0;
}

/* 14DA10: the timer's three draws occur only on its ordered expiry. */
void ssx3_splash_wave_update(struct ssx3_game_splash_wave *o,float manager_speed,uint32_t *rng)
{
 const struct ssx3_splash_wave_tuning *t=&ssx3_splash_wave_tuning;
 const struct ssx3_splash_spray_tuning *s=&ssx3_splash_spray_tuning;
 o->elapsed=ssx3_native_original_add_f32(o->elapsed,0x1.111112p-6f);
 o->change_timer=ssx3_native_original_sub_f32(o->change_timer,0x1.111112p-6f);
 enum ssx3_numeric_order timer=ssx3_native_original_compare_f32(o->change_timer,0.0f);
 if(timer==SSX3_NUM_LESS){
  o->change_timer=random_range(t->change_time_min,t->change_time_max,draw_random(rng));
  o->change_x=random_range(t->change_x_min,t->change_x_max,draw_random(rng));
  o->change_y=random_range(t->baseline_y,t->change_y_max,draw_random(rng));
 }
 o->velocity_x=ssx3_native_original_add_f32(o->change_x,o->velocity_x);
 o->velocity_y=ssx3_native_original_add_f32(o->change_y,o->velocity_y);
 float dx=ssx3_native_original_sub_f32(o->x,s->screen_center[0]);
 float dy=ssx3_native_original_sub_f32(o->y,s->screen_center[1]);
 float direction[2];normalize2(dx,dy,direction);
 double ratio=ssx3_native_pc24_divide_registers(ssx3_native_pc24_sub_extended(manager_speed,s->speed_threshold),
  ssx3_native_pc24_sub_extended(120.0f,s->speed_threshold));
 float factor=ssx3_native_pc24_store_extended(ratio);
 if(ssx3_native_original_compare_f32(factor,0.0f)==SSX3_NUM_LESS)factor=0.0f;
 else if(ssx3_native_original_compare_f32(factor,1.0f)==SSX3_NUM_GREATER)factor=1.0f;
 float rx=ssx3_native_original_mul_f32(direction[0],factor);
 float ry=ssx3_native_original_mul_f32(direction[1],factor);
 float radial=random_range(t->radial_min,t->radial_max,draw_random(rng));
 rx=ssx3_native_original_mul_f32(rx,radial);ry=ssx3_native_original_mul_f32(ry,radial);
 o->velocity_x=ssx3_native_original_add_f32(rx,o->velocity_x);
 o->velocity_y=ssx3_native_original_add_f32(ry,o->velocity_y);
 double growth=ssx3_native_pc24_sub_extended(t->growth_max,t->growth_min);
 growth=ssx3_native_pc24_mul_registers(growth,fraction(draw_random(rng)));
 growth=ssx3_native_pc24_add_memory_extended(growth,o->size_x);
 o->size_x=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(growth,t->growth_min));
 growth=ssx3_native_pc24_sub_extended(t->growth_max,t->growth_min);
 growth=ssx3_native_pc24_mul_registers(growth,fraction(draw_random(rng)));
 growth=ssx3_native_pc24_add_memory_extended(growth,o->size_y);
 o->size_y=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(growth,t->growth_min));
 float speed=length2(o->velocity_x,o->velocity_y);
 if(ssx3_native_original_compare_f32(speed,t->speed_limit)==SSX3_NUM_GREATER){
  float n[2];normalize2(o->velocity_x,o->velocity_y,n);
  o->velocity_y=ssx3_native_original_mul_f32(t->speed_limit,n[1]);
  o->velocity_x=ssx3_native_original_mul_f32(t->speed_limit,n[0]);
 }
 o->x=ssx3_native_original_add_f32(o->velocity_x,o->x);
 o->y=ssx3_native_original_add_f32(o->velocity_y,o->y);
 double right=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(o->x),o->size_x);
 double left=ssx3_native_pc24_sub_extended(o->x,o->size_x);
 double bottom=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(o->y),o->size_y);
 double top=ssx3_native_pc24_sub_extended(o->y,o->size_y);
 enum ssx3_numeric_order life=ssx3_native_original_compare_f32(o->elapsed,o->duration);
 if((life!=SSX3_NUM_LESS&&life!=SSX3_NUM_UNORDERED)||right<=0.0||left>=640.0||bottom<=0.0||top>=480.0)o->active=0;
}

/* 36A958..68: lazy UV cells are independent process-lifetime globals. */
static struct {float uv1[2],uv0[2];uint32_t flags;} spray_uv;
/* 14D470: draw real 0x3C record via the retained 1D1E50 producer. */
int ssx3_splash_spray_draw(const struct ssx3_game_splash_spray *o,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const float viewport[4])
{
 if(!o||!r||!banks||!viewport||!r->effect_assets||!r->current_draw_state)return EINVAL;
 if(!(spray_uv.flags&1u)){spray_uv.flags|=1u;spray_uv.uv0[0]=0.0f;spray_uv.uv0[1]=0.0f;}
 if(!(spray_uv.flags&2u)){spray_uv.flags|=2u;spray_uv.uv1[0]=1.0f;spray_uv.uv1[1]=1.0f;}
 float ratio=ssx3_native_original_div_f32(o->elapsed,o->duration);
 double square=ssx3_native_pc24_mul_pair_extended(ratio,ratio);
 float fade=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(square,1.0f));
 float color[4];memcpy(color,o->color,sizeof color);color[0]=ssx3_native_original_mul_f32(color[0],fade);
 r->current_draw_state->texture_id[0]=(int16_t)r->effect_assets->selectors[66];
 float center[4]={ssx3_native_original_add_f32(o->x,viewport[0]),
  ssx3_native_original_add_f32(o->y,viewport[1]),0.0f,1.0f};
 float extent[2]={o->size_x,o->size_y};
 double angle_now=ssx3_native_pc24_mul_pair_extended(ratio,o->angular_velocity);
 float angle_degrees=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(angle_now,o->angle));
 float angle=ssx3_native_original_mul_f32(angle_degrees,0x1.1df46ap-6f);
 struct ssx3_rotated_quad_input in={.center=center,.extent=extent,.uv0=spray_uv.uv0,.uv1=spray_uv.uv1,.color=color,.angle=angle,.count=1};
 ssx3_native_produce_rotated_quads(r,banks,&in);
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}

static struct {float uv1[2],uv0[2];uint32_t flags;} wave_uv;
/* 14DDC0: draw real 0x3C record via the retained 1D1E50 producer. */
int ssx3_splash_wave_draw(const struct ssx3_game_splash_wave *o,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const float viewport[4])
{
 if(!o||!r||!banks||!viewport||!r->effect_assets||!r->current_draw_state)return EINVAL;
 if(!(wave_uv.flags&1u)){wave_uv.flags|=1u;wave_uv.uv0[0]=0.0f;wave_uv.uv0[1]=0.0f;}
 if(!(wave_uv.flags&2u)){wave_uv.flags|=2u;wave_uv.uv1[0]=1.0f;wave_uv.uv1[1]=1.0f;}
 float ratio=ssx3_native_original_div_f32(o->elapsed,o->duration);
 double square=ssx3_native_pc24_mul_pair_extended(ratio,ratio);
 float fade=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(square,1.0f));
 float color[4];memcpy(color,o->color,sizeof color);color[0]=ssx3_native_original_mul_f32(color[0],fade);
 r->current_draw_state->texture_id[0]=(int16_t)r->effect_assets->selectors[67];
 float center[4]={ssx3_native_original_add_f32(o->x,viewport[0]),
  ssx3_native_original_add_f32(o->y,viewport[1]),0.0f,1.0f};
 float extent[2]={o->size_x,o->size_y};
 double angle_now=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(o->elapsed),o->duration);
 angle_now=ssx3_native_pc24_mul_extended(angle_now,o->angular_velocity);
 float angle_degrees=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(angle_now,o->angle));
 float angle=ssx3_native_original_mul_f32(angle_degrees,0x1.1df46ap-6f);
 struct ssx3_rotated_quad_input in={.center=center,.extent=extent,.uv0=wave_uv.uv0,.uv1=wave_uv.uv1,.color=color,.angle=angle,.count=1};
 ssx3_native_produce_rotated_quads(r,banks,&in);
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}

/* 14E0E0: the live renderer owns the shared 301924 RNG and 37E010 cells. */
int ssx3_game_splash_emit_spray(struct ssx3_game_splash_manager *o,struct ssx3_render_world *world,
 const float position[2],const float size[2])
{
 if(!o||!world||!position||!size)return EINVAL;
 int32_t count=o->first_count;
 if(count>=ssx3_splash_spray_tuning.spray_limit)return 0;
 if(count<0||count>=30)return ENOTSUP; /* original fixed backing overflow */
 ssx3_splash_spray_construct(&o->spray[count],position[0],position[1],size,
  world->contact_coordinates_default,&world->particle_inputs.lcg_state);
 ++o->first_count;return 0;
}

/* 14E800: source scalar producer, with all arithmetic retained until store. */
void ssx3_game_splash_add_emission(struct ssx3_game_splash_manager *o,float value)
{
 o->field_1028=value;
 if(ssx3_native_original_compare_f32(value,ssx3_splash_spray_tuning.emission_threshold)!=SSX3_NUM_GREATER)return;
 double v=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(o->speed),10.0f);
 v=ssx3_native_pc24_mul_extended(v,value);
 v=ssx3_native_pc24_divide_memory(v,130.0f);
 v=ssx3_native_pc24_mul_extended(v,ssx3_splash_spray_tuning.emission_rate);
 o->emission_accumulator=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(v,o->emission_accumulator));
}

/* 14DFF0: each accepted wave uses one shared fraction for both offsets. */
static int emit_waves(struct ssx3_game_splash_manager *o,struct ssx3_render_world *world,
 const float position[2],int32_t count)
{
 uint32_t *rng=&world->particle_inputs.lcg_state;
 for(int32_t i=0;i<count;i++){
  if(o->second_count>=ssx3_splash_spray_tuning.wave_limit)continue;
  if(o->second_count<0||o->second_count>=30)return ENOTSUP;
  *rng=((UINT32_C(0x3007c8)-*rng*UINT32_C(0x1f55d7))&UINT32_C(0x7fffff))|UINT32_C(0x3f800000);
  float raw;memcpy(&raw,rng,4);float f=ssx3_native_pc24_store_extended(fraction(raw));
  float ax=ssx3_splash_wave_tuning.offset_x,ay=ssx3_splash_wave_tuning.offset_y;
  float nx=ssx3_native_original_negate_f32(ax),ny=ssx3_native_original_negate_f32(ay);
  double oxv=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(ax,nx),f);
  double oyv=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(ay,ny),f);
  float ox=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(oxv,nx));
  float oy=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(oyv,ny));
  float x=ssx3_native_original_add_f32(ox,position[0]);
  float y=ssx3_native_original_add_f32(oy,position[1]);
  ssx3_splash_wave_construct(&o->wave[o->second_count],x,y,i,world->contact_coordinates_default,rng);
  ++o->second_count;
 }
 return 0;
}

/* 14E120: consume the actual accumulator through both real producers. */
static int emit_spray_frame(struct ssx3_game_splash_manager *o,struct ssx3_render_world *world)
{
 struct ssx3_splash_spray_tuning *t=&ssx3_splash_spray_tuning;
 uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(o->emission_accumulator));
 int32_t remaining;memcpy(&remaining,&bits,4);
 float rounded=ssx3_native_original_i32_f32(remaining);
 o->emission_accumulator=ssx3_native_original_sub_f32(o->emission_accumulator,rounded);
 uint32_t *rng=&world->particle_inputs.lcg_state;
 while(remaining>0){
  *rng=((UINT32_C(0x3007c8)-*rng*UINT32_C(0x1f55d7))&UINT32_C(0x7fffff))|UINT32_C(0x3f800000);
  float raw;memcpy(&raw,rng,4);float fraction1=ssx3_native_pc24_store_extended(fraction(raw));
  float position[2]={ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
    ssx3_native_pc24_mul_pair_extended(640.0f,fraction1),0.0f)),
   ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
    ssx3_native_pc24_mul_pair_extended(480.0f,fraction1),0.0f))};
  float choice=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
   ssx3_native_pc24_mul_registers(ssx3_native_pc24_sub_extended(1.0f,0.0f),fraction(draw_random(rng))),0.0f));
  enum ssx3_numeric_order cmp=ssx3_native_original_compare_f32(choice,t->wave_probability);
  if(cmp!=SSX3_NUM_LESS){float size[2]={t->spray_size,t->spray_size};
   int e=ssx3_game_splash_emit_spray(o,world,position,size);if(e)return e;--remaining;
  }else{
   uint32_t draw=ssx3_game_random_next(&world->random);
   uint32_t span=(uint32_t)t->wave_batch_high-(uint32_t)t->wave_batch_low;
   if(!span)return EDOM;uint32_t result=draw%span+(uint32_t)t->wave_batch_low;
   int32_t batch;memcpy(&batch,&result,4);if(batch<1)batch=1;
   int e=emit_waves(o,world,position,batch);if(e)return e;
   uint32_t next=(uint32_t)remaining-(uint32_t)batch;memcpy(&remaining,&next,4);
  }
 }
 return 0;
}
/* 14E2A0 uses the real view position and both process RNG owners.
 * Errors after partial publication latch until retirement. */
int ssx3_game_splash_frame_spray(struct ssx3_game_splash_manager *o,const struct ssx3_native_gameplay_state *game,
 struct ssx3_render_world *world)
{
 if(!o||!game||!world||!game->views||!game->world||game->world->render!=world)return EINVAL;
 if(o->update_failure)return o->update_failure;
 if(!ssx3_splash_draw_globals.enabled)return 0;
 if(o->view_index<0||(uint32_t)o->view_index>=game->views->active_count)return 0;
 if(o->view_index>=2||game->splash.splash[o->view_index]!=o||!game->splash.camera_positions[o->view_index])return ENODATA;
 if(o->second_count<0||o->second_count>30)return ENOTSUP;
 if(o->first_count<0||o->first_count>30)return ENOTSUP;
 const float *position=game->splash.camera_positions[o->view_index];
 if(o->active){__m128 v=_mm_sub_ps(_mm_loadu_ps(position),_mm_loadu_ps(o->position));v=_mm_mul_ps(v,v);
  v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));
  float distance=_mm_cvtss_f32(_mm_sqrt_ps(v));
  double speed=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(distance),0x1.111112p-6f);
  o->speed=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(speed,0.036f));
 }else{o->speed=0.0f;o->active=1;}
 if(ssx3_native_original_compare_f32(o->speed,1000.0f)==SSX3_NUM_GREATER){ssx3_game_splash_reset(o);o->speed=0.0f;}
 memcpy(o->position,position,sizeof o->position);
 int e=emit_spray_frame(o,world);if(e){o->update_failure=e;return e;}
 for(int32_t i=0;i<o->first_count;){ssx3_splash_spray_update(&o->spray[i],o->speed,&world->particle_inputs.lcg_state);
  if(o->spray[i].active)++i;else o->spray[i]=o->spray[--o->first_count];}
 /* 14E404 always draws even with zero waves; select only ordered below threshold. */
 uint32_t sample=(ssx3_game_random_next(&world->random)&UINT32_C(0x7fffff))|UINT32_C(0x3f800000);
 float sample_float;memcpy(&sample_float,&sample,4);
 float f=ssx3_native_pc24_store_extended(fraction(sample_float));
 float count_f=ssx3_native_original_i32_f32(o->second_count);
 float limit_f=ssx3_native_original_i32_f32(ssx3_splash_spray_tuning.wave_limit);
 double product=ssx3_native_pc24_mul_pair_extended(f,count_f);
 float ratio=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(product,limit_f));
 int32_t selected=-1;
 if(ssx3_native_original_compare_f32(ratio,ssx3_splash_spray_tuning.wave_split_probability)==SSX3_NUM_LESS
  &&o->second_count>0)selected=(int32_t)(ssx3_game_random_next(&world->random)%(uint32_t)o->second_count);
 for(int32_t i=0;i<o->second_count;){
  struct ssx3_game_splash_wave *w=&o->wave[i];
  ssx3_splash_wave_update(w,o->speed,&world->particle_inputs.lcg_state);
  if(!w->active){o->wave[i]=o->wave[--o->second_count];continue;}
  if(i==selected&&w->generation<ssx3_splash_spray_tuning.wave_generations){
   ++w->generation;
   float size[2]={ssx3_native_original_mul_f32(w->size_x,0.6f),ssx3_native_original_mul_f32(w->size_y,0.6f)};
   if(ssx3_native_original_compare_f32(size[0],ssx3_splash_spray_tuning.size_min)==SSX3_NUM_GREATER&&
      ssx3_native_original_compare_f32(size[1],ssx3_splash_spray_tuning.size_min)==SSX3_NUM_GREATER){
    float at[2]={w->x,w->y};e=ssx3_game_splash_emit_spray(o,world,at,size);if(e){o->update_failure=e;return e;}
   }
  }
  ++i;
 }
 return 0;
}
