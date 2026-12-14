#include "player/effects/speed_boost.h"
#include "player/state/owner.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/owner.h"
#include "player/state/process.h"
#include "frontend/animation/owner.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float dot(__m128 a,__m128 b)
{
 __m128 x=_mm_mul_ps(a,b);x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0xb1));
 return _mm_cvtss_f32(_mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e)));
}
static float length(__m128 v){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(dot(v,v))));}
/* 14B1D0, called after the ribbon and parameter phase. */
static int update_edges(struct ssx3_player_speed_boost *,struct ssx3_player *,const struct ssx3_player_speed_boost_tuning *,const struct ssx3_render_world *,const struct ssx3_player_process *);
int ssx3_player_speed_boost_update(struct ssx3_player_speed_boost *b,struct ssx3_player *p,
 const struct ssx3_player_speed_boost_tuning *t,const struct ssx3_render_world *world,const struct ssx3_player_process *process)
{
 if(!b||!p||!t||!world||!process||!b->ribbon)return EINVAL;
 int mode_one=p->physics.mode==1;
 int active=mode_one&&(ssx3_native_original_compare_f32(p->camera_scalar_368,0.0f)==SSX3_NUM_GREATER||
  ssx3_native_original_compare_f32(p->effect_intensity_354,0.0f)==SSX3_NUM_GREATER);
 if(b->previous_mode_one&&!mode_one){b->ribbon_count=0;b->total_distance=0.0f;b->edge_count=0;}
 b->previous_mode_one=(uint8_t)mode_one;
 int32_t mode=p->effect_mode_360;float rate;
 if(mode==11){b->texture=61;rate=t->phase_rate[2];}
 else if(ssx3_native_original_compare_f32(p->effect_intensity_354,0.01f)==SSX3_NUM_GREATER||t->force_high){b->texture=60;rate=t->phase_rate[3];}
 else if(mode>=10||t->force_middle){b->texture=59;rate=t->phase_rate[2];}
 else if(mode>=5||t->force_low){b->texture=58;rate=t->phase_rate[1];}
 else{b->texture=57;rate=t->phase_rate[0];}
 float speed=length(_mm_loadu_ps(p->velocity));
 if(active){
  float amount=ssx3_native_original_compare_f32(p->camera_scalar_368,p->effect_intensity_354)==SSX3_NUM_GREATER?p->camera_scalar_368:p->effect_intensity_354;
  if(ssx3_native_original_compare_f32(amount,0.0f)==SSX3_NUM_LESS)amount=0.0f;
  else if(ssx3_native_original_compare_f32(amount,1.0f)==SSX3_NUM_GREATER)amount=1.0f;
  double span=ssx3_native_pc24_sub_extended(t->length_high,t->length_low);
  span=ssx3_native_pc24_mul_extended(span,amount);span=ssx3_native_pc24_add_memory_extended(span,t->length_low);
  double speed_scale=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(speed),0x1.a0aaacp+11f);
  b->length=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_registers(speed_scale,span));
  b->opacity=1.0f;
  if(mode==11)b->width=50.0f;
  else{span=ssx3_native_pc24_sub_extended(t->width_high,t->width_low);
   b->width=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_extended(span,amount),t->width_low);}
 }else{
  b->length=ssx3_native_original_mul_f32(b->length,0.95f);
  b->opacity=ssx3_native_original_mul_f32(b->opacity,0.95f);
  b->width=ssx3_native_original_mul_f32(b->width,0.95f);
 }
 if(t->ribbon_update){
  __m128 axis=_mm_loadu_ps(p->transform);
  if(active){
   if(b->ribbon_cursor<0||b->ribbon_cursor>=20)return ERANGE;
   int old=b->ribbon_cursor;b->ribbon_cursor=(old+1)%20;
   if(b->ribbon_count<b->ribbon_limit)++b->ribbon_count;
   b->ribbon_written[b->ribbon_cursor]=b->ribbon_written[old];
   if(b->ribbon_written[old])memcpy(&b->ribbon[b->ribbon_cursor],&b->ribbon[old],sizeof *b->ribbon);
   __m128 spread=_mm_mul_ps(axis,_mm_set1_ps(1.4f));
   /* Slots without a pose writer remain unpublished. Their spread results
    * cannot enter the Source live draw range before that slot is overwritten
    * by a real pose below; do not turn allocator contents into game vectors. */
   for(unsigned i=0;i<20;i++)if(b->ribbon_written[i]){
    _mm_storeu_ps(b->ribbon[i].first,_mm_sub_ps(_mm_loadu_ps(b->ribbon[i].first),spread));
    _mm_storeu_ps(b->ribbon[i].second,_mm_add_ps(_mm_loadu_ps(b->ribbon[i].second),spread));
   }
  }else if(b->ribbon_count>1)--b->ribbon_count;
  else if(b->ribbon_count< -1)++b->ribbon_count;else b->ribbon_count=0;
  if(b->ribbon_count>0){
   if(!p->scene_lifetime||b->ribbon_cursor<0||b->ribbon_cursor>=20)return ENODATA;
   struct ssx3_menu_mesh_scene *s=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
   int hips=p->load_prefix.binding.hips,left=p->load_prefix.binding.left_hand,right=p->load_prefix.binding.right_hand;
   if(!s||!s->pose_current||hips<0||left<0||right<0||(size_t)hips>=s->pose_count||(size_t)left>=s->pose_count||(size_t)right>=s->pose_count)return ENODATA;
   __m128 h=_mm_mul_ps(_mm_loadu_ps(s->pose_current[hips]+12),_mm_set1_ps(0x1.666666p-1f));
   __m128 l=_mm_loadu_ps(s->pose_current[left]+12),r=_mm_loadu_ps(s->pose_current[right]+12);
   int swap=ssx3_native_original_compare_f32(dot(l,axis),dot(r,axis))!=SSX3_NUM_LESS;
   _mm_storeu_ps(b->ribbon[b->ribbon_cursor].first,_mm_sub_ps(swap?r:l,h));
   _mm_storeu_ps(b->ribbon[b->ribbon_cursor].second,_mm_sub_ps(swap?l:r,h));
   b->ribbon_written[b->ribbon_cursor]=1;
   double step=ssx3_native_pc24_mul_pair_extended(speed,rate);step=ssx3_native_pc24_mul_extended(step,0x1.111112p-6f);
   b->phase=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(step,b->phase));
   if(ssx3_native_original_compare_f32(b->phase,0.0f)==SSX3_NUM_LESS)b->phase=ssx3_native_original_add_f32(b->phase,1.0f);
   if(ssx3_native_original_compare_f32(b->phase,1.0f)==SSX3_NUM_GREATER)b->phase=ssx3_native_original_sub_f32(b->phase,1.0f);
  }
 }
 return update_edges(b,p,t,world,process);
}
static int less(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_LESS;}
static int greater(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_GREATER;}
static int at_least(float a,float b){enum ssx3_numeric_order o=ssx3_native_original_compare_f32(a,b);return o==SSX3_NUM_GREATER||o==SSX3_NUM_EQUAL;}
static int plus_greater(float a,float amount,float b)
{return ssx3_native_pc24_compare_registers(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(a),amount),ssx3_native_pc24_load_extended(b))==SSX3_NUM_GREATER;}
static int minus_at_most(float a,float amount,float b)
{enum ssx3_numeric_order o=ssx3_native_pc24_compare_registers(ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(a),amount),ssx3_native_pc24_load_extended(b));return o==SSX3_NUM_LESS||o==SSX3_NUM_EQUAL;}
static float absolute(float x){uint32_t v;memcpy(&v,&x,4);v&=UINT32_C(0x7fffffff);memcpy(&x,&v,4);return x;}
static __m128 project_corner(__m128 corner,__m128 difference,__m128 normal)
{
 float projection=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(dot(normal,difference)),10.0f));
 return _mm_sub_ps(corner,_mm_mul_ps(normal,_mm_set1_ps(projection)));
}
/* 14B1D0: board corners, crossing direction, projected edge pair and the
 * distance-limited 30-entry ring. */
static int update_edges(struct ssx3_player_speed_boost *b,struct ssx3_player *p,
 const struct ssx3_player_speed_boost_tuning *t,const struct ssx3_render_world *world,const struct ssx3_player_process *process)
{
 (void)world;
 if(greater(b->length,0.0f)||greater(b->total_distance,0.0f)){
  __m128 velocity=_mm_loadu_ps(p->velocity);
  if(greater(length(velocity),0.0f)){
   if(b->edge_count<0||b->edge_count>30||b->edge_cursor<0||b->edge_cursor>=30)return ERANGE;
   if(!p->scene_lifetime)return ENODATA;
   struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
   int32_t bone=p->load_prefix.binding.board_child;
   if(!scene||!scene->pose_current||bone<0||(size_t)bone>=scene->pose_count)return ENODATA;
   if(b->edge_count==30)b->total_distance=ssx3_native_original_sub_f32(b->total_distance,b->edges[(b->edge_cursor+29)%30].distance);
   else ++b->edge_count;
   b->edge_cursor=(b->edge_cursor+29)%30;
   __m128 position=_mm_loadu_ps(p->motion.position);
   float distance=b->edge_count<2?0.0f:length(_mm_sub_ps(position,_mm_loadu_ps(b->previous_position)));
   _mm_storeu_ps(b->previous_position,position);
   b->edges[b->edge_cursor].distance=0;
   b->edges[(b->edge_cursor+1)%30].distance=distance;
   b->total_distance=ssx3_native_original_add_f32(distance,b->total_distance);
   const float *mat=scene->pose_current[bone];
   __m128 center=_mm_loadu_ps(mat+12),axis=_mm_loadu_ps(mat),side=_mm_loadu_ps(mat+8);
   if(p->current_stance)axis=_mm_sub_ps(_mm_loadu_ps(process->impact_zero_direction),axis);
   __m128 width=_mm_mul_ps(side,_mm_set1_ps(t->board_width));
   __m128 longaxis=_mm_mul_ps(axis,_mm_set1_ps(t->board_length));
   __m128 corners[4];
   corners[0]=_mm_sub_ps(_mm_add_ps(center,longaxis),width);corners[1]=_mm_add_ps(_mm_add_ps(center,longaxis),width);
   corners[2]=_mm_sub_ps(_mm_sub_ps(center,longaxis),width);corners[3]=_mm_add_ps(_mm_sub_ps(center,longaxis),width);
   if(p->animation_state_398){
    const struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;if(!a)return ENODATA;
    uint32_t id=a->current[2];int reversed=(id>=0x17u&&id<=0x1cu)||id==0x25u||id==0x26u;
    __m128 offset=_mm_mul_ps(_mm_mul_ps(axis,_mm_set1_ps(150.0f)),_mm_set1_ps(reversed?1.0f:-1.0f));
    unsigned first=reversed?2u:0u;corners[first]=_mm_add_ps(corners[first],offset);corners[first+1]=_mm_add_ps(corners[first+1],offset);
   }
   __m128 normal=_mm_loadu_ps(p->surface_normal),nperm=_mm_shuffle_ps(normal,normal,0xc9);
   __m128 tmp=_mm_mul_ps(velocity,nperm);
   __m128 cross=_mm_sub_ps(_mm_shuffle_ps(tmp,tmp,0xc9),_mm_mul_ps(nperm,_mm_shuffle_ps(velocity,velocity,0xd2)));
   if(less(dot(cross,_mm_loadu_ps(b->previous_cross)),0.0f))cross=_mm_sub_ps(_mm_loadu_ps(process->impact_zero_direction),cross);
   _mm_storeu_ps(b->previous_cross,cross);
   __m128 contact=_mm_loadu_ps(p->surface_contact_position),difference[4];float projection[4];
   for(unsigned i=0;i<4;i++){difference[i]=_mm_sub_ps(corners[i],contact);projection[i]=dot(difference[i],cross);}
   float maximum=greater(absolute(projection[2]),absolute(projection[3]))?absolute(projection[2]):absolute(projection[3]);
   if(greater(absolute(projection[1]),maximum))maximum=absolute(projection[1]);
   if(greater(absolute(projection[0]),maximum))maximum=absolute(projection[0]);
   float inverse=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(1.0f),maximum),q[4];
   for(unsigned i=0;i<4;i++)q[i]=ssx3_native_original_mul_f32(projection[i],inverse);
   unsigned lo;
   if(less(q[0],q[1])&&plus_greater(q[2],0.5f,q[0])&&plus_greater(q[3],0.5f,q[0]))lo=0;
   else if(less(q[1],q[0])&&plus_greater(q[2],0.5f,q[1])&&plus_greater(q[3],0.5f,q[1]))lo=1;
   else if(less(q[2],q[0])&&less(q[2],q[1])&&less(q[2],q[3]))lo=2;else lo=3;
   unsigned hi;
   if(at_least(q[0],q[1])&&minus_at_most(q[2],0.5f,q[0])&&minus_at_most(q[3],0.5f,q[0]))hi=0;
   else if(at_least(q[1],q[0])&&minus_at_most(q[2],0.5f,q[1])&&minus_at_most(q[3],0.5f,q[1]))hi=1;
   else if(at_least(q[2],q[0])&&at_least(q[2],q[1])&&at_least(q[2],q[3]))hi=2;else hi=3;
   float lanes[4];_mm_storeu_ps(lanes,project_corner(corners[lo],difference[lo],normal));
   memcpy(b->edges[b->edge_cursor].first,lanes,3*sizeof(float));
   _mm_storeu_ps(lanes,project_corner(corners[hi],difference[hi],normal));
   memcpy(b->edges[b->edge_cursor].second,lanes,3*sizeof(float));
  }
 }
 int minimum=greater(b->length,1.0f)?3:0;
 while(b->edge_count>minimum&&less(b->length,b->total_distance)){
  int index=(b->edge_cursor-1+b->edge_count)%30;--b->edge_count;
  b->total_distance=ssx3_native_original_sub_f32(b->total_distance,b->edges[index].distance);
 }
 return 0;
}

/* 14BE55..14C04E starts at cursor, then walks backward for count entries.
 * A later native draw must call this before reading those elements. */
int ssx3_player_speed_boost_ribbon_admit(const struct ssx3_player_speed_boost *b)
{
 if(!b||!b->ribbon)return EINVAL;
 if(b->ribbon_count<0||b->ribbon_count>20||b->ribbon_cursor<0||b->ribbon_cursor>=20)return ERANGE;
 for(int i=0;i<b->ribbon_count;i++){
  int index=(b->ribbon_cursor+20-i)%20;
  if(!b->ribbon_written[index])return ENODATA;
 }
 return 0;
}
