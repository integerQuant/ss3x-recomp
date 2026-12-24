#include "gameplay/world/snowfall.h"
#include "gameplay/session/owner.h"
#include "gameplay/course/course.h"
#include "gameplay/world/world.h"
#include "gameplay/views/layout.h"
#include "player/manager/manager.h"
#include "services/process/game_process_context.h"
#include "services/process/process_callbacks.h"
#include "rendering/effects/game_effect_buckets.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/game_random.h"
#include "services/numeric/renderer_numeric.h"
#include "player/spray/game_splash.h"
#include "player/effects/effect_process.h"
#include "gameplay/views/view.h"
#include "scene/spatial/wrapped_points_producer.h"
#include "rendering/effects/effect_geometry.h"
#include "rendering/geometry/rotated_quad.h"
#include "rendering/renderer/matrix_math.h"
#include "scene/spatial/view_matrix_stack.h"
#include "services/game/game_camera.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>

/* 149DD0: these are native fields, not a guest layout. The three phases
 * are unsigned divisions of the renderer 202C60 stream, not float samples. */
int32_t ssx3_snowfall_draw_disabled,ssx3_snowfall_blend_mode;
struct ssx3_snowfall_override ssx3_snowfall_override={0,{0,0,0,0,6.0f,0,1,1,1,1,1,1,0.06f,1,1,1}};
struct snowfall_child {
 int32_t view,kind,field_08;
 float distance,field_10,extent,amount,fall;
 float origin[4],velocity[4],field_40[4],matrix[16];
 uint32_t phase[3];
 float field_90,field_94;
 float multiplier[3];
 uint8_t enabled;
};
struct ssx3_gameplay_snowfall {
 struct ssx3_game_effect_node node;
 struct ssx3_native_gameplay_state *game;
 struct snowfall_child *children[12];
 float position[2][4];
};
static struct ssx3_game_effect_result before(struct ssx3_game_effect_node *a,const struct ssx3_game_effect_node *b)
{(void)a;(void)b;return (struct ssx3_game_effect_result){.consumed=1};}
static struct ssx3_game_effect_result replace(struct ssx3_game_effect_node *a,struct ssx3_game_effect_node *b)
{return before(a,b);}
static struct ssx3_game_effect_result destroy(struct ssx3_game_effect_node *node)
{
 struct ssx3_gameplay_snowfall *s=(struct ssx3_gameplay_snowfall *)node;
 if(!s->game||s->game->snowfall!=s)return (struct ssx3_game_effect_result){.native_error=EINVAL};
 /* 14A900 frees slots in increasing order, then 1D4580 detaches. */
 for(unsigned i=0;i<12;i++)free(s->children[i]);
 ssx3_game_effect_node_remove(node);s->game->snowfall=NULL;free(s);
 return (struct ssx3_game_effect_result){.consumed=1};
}
static float snowfall_wrap(float value,float size);
static int rain_points(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_wrapped_points_input *in)
{
 if(!r||!banks||!in||!r->effect_geometry)return EINVAL;
 int32_t count;memcpy(&count,&in->point_count,sizeof count);if(count<=0)return 0;
 const void *backing=NULL;const uint16_t *sequence=NULL;
 if(!ssx3_effect_geometry_admit(r->effect_geometry,in->first_word,(uint32_t)count,12,&backing,&sequence))return ENODATA;
 const float *points=backing;const float uv0[2]={0,0},uv1[2]={1,1};
 float extent[2]={in->lower_bound_size[3],in->lower_bound_size[3]};
 float color[4];memcpy(color,in->color,sizeof color);
 float low=ssx3_native_original_mul_f32(in->upper_bound[3],0.2f);
 float high=ssx3_native_original_mul_f32(in->upper_bound[3],0.8f);
 for(int32_t i=0;i<count;i++){
  float q[4];for(unsigned j=0;j<3;j++){
   q[j]=ssx3_native_original_add_f32(points[(size_t)i*3+j],in->offset[j]);
   if(ssx3_native_original_compare_f32(q[j],in->upper_bound[j])==SSX3_NUM_GREATER)q[j]=ssx3_native_original_sub_f32(q[j],1.0f);
   if(ssx3_native_original_compare_f32(q[j],in->lower_bound_size[j])==SSX3_NUM_LESS)q[j]=ssx3_native_original_add_f32(q[j],1.0f);
  }
  q[3]=1.0f;
  __m128 v=_mm_mul_ps(_mm_loadu_ps(in->local_transform),_mm_set1_ps(q[0]));
  v=_mm_add_ps(v,_mm_mul_ps(_mm_loadu_ps(in->local_transform+4),_mm_set1_ps(q[1])));
  v=_mm_add_ps(v,_mm_mul_ps(_mm_loadu_ps(in->local_transform+8),_mm_set1_ps(q[2])));
  v=_mm_add_ps(v,_mm_loadu_ps(in->local_transform+12));
  float center[4];_mm_storeu_ps(center,v);
  if(ssx3_native_original_compare_f32(center[2],low)==SSX3_NUM_LESS){
   color[0]=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(center[2]),low);
   if(ssx3_native_original_compare_f32(color[0],0.0f)==SSX3_NUM_LESS)color[0]=0.0f;
  }else if(ssx3_native_original_compare_f32(center[2],high)==SSX3_NUM_GREATER){
   double numerator=ssx3_native_pc24_sub_extended(center[2],high);
   double denominator=ssx3_native_pc24_sub_extended(in->upper_bound[3],high);
   double ratio=ssx3_native_pc24_divide_registers(numerator,denominator);
   color[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ratio,1.0f));
   if(ssx3_native_original_compare_f32(color[0],0.0f)==SSX3_NUM_LESS)color[0]=0.0f;
  }else color[0]=1.0f;
  struct ssx3_rotated_quad_input quad={.center=center,.extent=extent,.uv0=uv0,.uv1=uv1,.color=color};
  ssx3_native_produce_quad(r,banks,&quad);
  if(ssx3_renderer_has_error(r))return EIO;
 }
 (void)sequence;return 0;
}
void ssx3_snowfall_wrap_origin(float origin[4],float distance)
{
 for(unsigned i=0;i<3;i++)origin[i]=snowfall_wrap(origin[i],distance);
 origin[3]=1.0f;
}
void ssx3_snowfall_view_origin(const float base[4],const float delta[4],float distance,float out[4])
{
 _mm_storeu_ps(out,_mm_sub_ps(_mm_loadu_ps(base),_mm_loadu_ps(delta)));
 ssx3_snowfall_wrap_origin(out,distance);
}
static int draw(struct ssx3_game_effect_node *node,const struct ssx3_game_effect_draw_context *context)
{
 struct ssx3_gameplay_snowfall *s=(void *)node;
 if(!s||!s->game||!context||context->gameplay!=s->game||!context->renderer||!context->banks||!context->view)return EINVAL;
 if(ssx3_snowfall_draw_disabled)return 0;
 struct ssx3_native_gameplay_state *g=s->game;struct ssx3_renderer *r=context->renderer;
 if(!g->views||!g->world||!g->world->render||g->world->render->renderer!=r||!r->owner||!r->globals||!r->effect_assets||!r->camera_matrix)return ENODATA;
 unsigned index=g->views->current_view;
 if(index>=g->views->camera_count||index>=2||!g->views->cameras[index]||r->current_view!=index)return ENODATA;
 if(!ssx3_renderer_state_scope_available(r)||!context->view->matrices||context->view->current>=context->view->capacity||
    context->view->capacity-context->view->current<=1||r->camera_matrix!=context->view->matrices[context->view->current])return EBUSY;
 const struct ssx3_native_game_camera *camera=context->sample_camera?context->sample_camera:g->views->cameras[index];
 float delta[4];_mm_storeu_ps(delta,_mm_sub_ps(_mm_loadu_ps(camera->position),_mm_loadu_ps(s->position[index])));
 if(!context->extra)memcpy(s->position[index],camera->position,sizeof s->position[index]);
 struct ssx3_render_state *previous=r->current_draw_state;
 if(!ssx3_renderer_view_stack_push(r,context->view))return EBUSY;
 float camera_basis[16];memcpy(camera_basis,r->camera_matrix,12*sizeof(float));
 memcpy(camera_basis+12,g->world->render->identity_matrix+12,4*sizeof(float));
 ssx3_renderer_view_stack_identity(r,context->view);
 struct ssx3_render_state *state=previous+1;*state=r->globals->default_state;r->current_draw_state=state;
 state->raster|=0x20000u;state->sort_mode=(state->sort_mode&0x03ffffffu)|0x1c000000u;
 if(ssx3_snowfall_blend_mode)state->raster=(state->raster&0xffffff9fu)|0x1cu;
 else state->raster=(state->raster&0xffffff97u)|0x14u;
 state->sort_mode=(state->sort_mode&0xfeffffffu)|0x02000000u;state->sort_mode&=0xff00001fu;
 state->texture_id[0]=(int16_t)(uint16_t)r->effect_assets->selectors[8];
 float reference[3];for(unsigned i=0;i<3;i++)reference[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_mul_pair_extended(camera->reference_vector[i],0.6f),0.5f));
 int error=0;
 for(unsigned i=0;i<12&&!error;i++){struct snowfall_child *c=s->children[i];if(!c||c->view!=(int32_t)index)continue;
  float origin[4];ssx3_snowfall_view_origin(c->origin,delta,c->distance,origin);
  if(!context->extra)memcpy(c->origin,origin,sizeof origin);
  if(!c->field_08)continue;
  struct ssx3_wrapped_points_input in={0};
  __m128 distance=_mm_set1_ps(c->distance),approx=_mm_rcp_ps(distance);
  __m128 refined=_mm_sub_ps(_mm_add_ps(approx,approx),_mm_mul_ps(_mm_mul_ps(distance,approx),approx));
  _mm_storeu_ps(in.offset,_mm_mul_ps(_mm_loadu_ps(origin),refined));
  for(unsigned j=0;j<3;j++){
   float lower_threshold=ssx3_native_original_sub_f32(reference[j],0.5f);
   float upper_threshold=ssx3_native_original_add_f32(reference[j],0.5f);
   if(ssx3_native_original_compare_f32(in.offset[j],lower_threshold)==SSX3_NUM_LESS)in.offset[j]=ssx3_native_original_add_f32(in.offset[j],1.0f);
   float upper=ssx3_native_original_add_f32(reference[j],1.0f);
   if(ssx3_native_original_compare_f32(in.offset[j],upper_threshold)==SSX3_NUM_GREATER)in.offset[j]=ssx3_native_original_sub_f32(in.offset[j],1.0f);
   in.offset[j]=ssx3_native_original_sub_f32(in.offset[j],1.5f);
   in.lower_bound_size[j]=reference[j];in.upper_bound[j]=upper;
  }
  in.color[0]=c->amount;memcpy(in.color+1,c->multiplier,sizeof c->multiplier);
  memcpy(&in.point_count,&c->field_08,4);in.first_word=c->phase[0];in.lower_bound_size[3]=c->extent;in.upper_bound[3]=c->distance;
  memcpy(in.local_transform,camera_basis,sizeof in.local_transform);ssx3_native_matrix_multiply(in.local_transform,c->matrix);
  if(c->kind==0){ssx3_native_produce_wrapped_points(r,context->banks,&in);if(ssx3_renderer_has_error(r))error=EIO;}
  else if(c->kind==1)error=rain_points(r,context->banks,&in);else error=ENOTSUP;
 }
 r->current_draw_state=previous;
 if(!ssx3_renderer_view_stack_pop(r,context->view)&&!error)error=EIO;
 return error;
}
static int update_node(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_frame_context *c)
{
 (void)c;struct ssx3_gameplay_snowfall *snow=(void *)n;struct ssx3_native_gameplay_state *g=snow->game;
 int e=ssx3_gameplay_snowfall_update(g);if(e){
  unsigned active=g&&g->views?g->views->active_count:UINT32_MAX,cameras=g&&g->views?g->views->camera_count:UINT32_MAX;
  struct ssx3_player_effect_process *effects=g?g->effect_settings:NULL;
  struct ssx3_player_effect_setting *a=effects?effects->records[6].settings[8]:NULL,*b=effects?effects->records[7].settings[8]:NULL;
  fprintf(stderr,"SNOWFALL_UPDATE_FAILURE error=%d active=%u cameras=%u children=%d/%d effects=%d setting=%d/%d world=%d/%d splash=%d/%d override=%d\n",
   e,active,cameras,snow->children[0]!=NULL,snow->children[6]!=NULL,effects&&effects->constructed,
   a?(int)a->kind:-1,b?(int)b->kind:-1,a&&a->world,b&&b->world,g&&g->splash.splash[0]!=NULL,g&&g->splash.splash[1]!=NULL,ssx3_snowfall_override.enabled);
 }
 return e;
}
static int spatial_node(struct ssx3_game_effect_node *n){(void)n;return 0;}
static const struct ssx3_game_effect_ops ops={destroy,before,replace,draw,update_node,spatial_node};
static void construct_child(struct snowfall_child *c,unsigned i,struct ssx3_game_random *random,const float identity[16])
{
 unsigned kind=i%6;memset(c,0,sizeof *c);c->view=(int32_t)(i/6);c->kind=kind>=4;
 c->distance=kind<2?1500.0f:kind==3?3000.0f:2000.0f;
 c->extent=kind<4?3.0f:600.0f;c->amount=kind<4?1.0f:0.06f;c->fall=kind<4?-200.0f:-100.0f;
 c->origin[3]=1.0f;c->multiplier[0]=c->multiplier[1]=c->multiplier[2]=1.0f;c->enabled=1;
 for(unsigned j=0;j<3;j++)c->phase[j]=ssx3_game_random_next(random)%30000u;
 /* 68F30 broadcasts x/y/z/w separately and multiplies the corresponding
  * identity row in packed single precision, including zero lanes. */
 for(unsigned j=0;j<4;j++)_mm_storeu_ps(c->matrix+4*j,
  _mm_mul_ps(_mm_loadu_ps(identity+4*j),_mm_set1_ps(j<3?c->distance:1.0f)));
}
int ssx3_gameplay_snowfall_open(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process||!g->world||!g->world->render||!g->views||!g->players)return EINVAL;
 if(!g->process->callbacks)return EINVAL;
 if(g->loading_prefix&&g->loading_prefix->worker_task){
  if(!ssx3_gameplay_prefix_is_worker(g))return EPERM;
 }else if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(g->snowfall)return EBUSY;
 if(g->views->game!=g||g->views->closing||g->views->construction_error||
    !g->world->render->renderer||!g->world->render->renderer->owner||
    g->world->render->renderer->owner->world!=g->world->render)return ENODATA;
 int32_t humans=g->players->human_count;if(humans<1||humans>2)return ENOTSUP;
 unsigned count=(unsigned)humans;if(g->views->camera_count!=count)return ENODATA;
 struct ssx3_gameplay_snowfall *s=calloc(1,sizeof *s);if(!s)return ENOMEM;
 s->node.ops=&ops;s->game=g;
 int e=ssx3_game_effect_bucket_insert(&g->process->effect_buckets,2,&s->node);
 if(e){free(s);return e;}
 g->snowfall=s;s->position[0][3]=s->position[1][3]=1.0f;
 for(unsigned i=0;i<count*6;i++){
  s->children[i]=malloc(sizeof *s->children[i]);if(!s->children[i])return ENOMEM;
  construct_child(s->children[i],i,&g->world->render->random,g->world->render->identity_matrix);
 }
 return 0;
}
int ssx3_gameplay_snowfall_close(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process)return EINVAL;if(!g->snowfall)return 0;
 if(!g->process->callbacks||!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if((g->replay_restore_active||g->state_service.module_snapshot_active))return EBUSY;
 if(g->post_menu&&!g->post_menu->closing)return EBUSY;
 struct ssx3_game_effect_buckets *b=&g->process->effect_buckets;
 if(b->merge_active||b->retiring==&g->snowfall->node||b->merging==&g->snowfall->node)return EBUSY;
 struct ssx3_game_effect_result r=destroy(&g->snowfall->node);
 return r.native_error?r.native_error:r.consumed?0:EBUSY;
}
int ssx3_gameplay_snowfall_snapshot_restore(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->snowfall)return EINVAL;
 for(unsigned i=0;i<12;i++)if(g->snowfall->children[i]){
  struct snowfall_child *c=g->snowfall->children[i];
  c->field_90=c->field_94=0.0f;c->enabled=1;
 }
 return 0;
}
static float snowfall_random(struct ssx3_render_world *world)
{
 uint32_t *state=&world->particle_inputs.lcg_state;
 *state=((*state*UINT32_C(0x18fcd)-UINT32_C(0x16af84))&UINT32_C(0x7fffff))|UINT32_C(0x3f800000);
 float value;memcpy(&value,state,4);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(value,1.0f));
}
static float snowfall_wrap(float value,float size)
{
 float half=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(size),2.0f);
 enum ssx3_numeric_order high=ssx3_native_original_compare_f32(value,half);
 enum ssx3_numeric_order low=ssx3_native_original_compare_f32(ssx3_native_original_negate_f32(half),value);
 if(high==SSX3_NUM_GREATER||low==SSX3_NUM_GREATER){
  float ratio=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(value),size);
  uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(ratio));int32_t integer;memcpy(&integer,&bits,4);
  float base=ssx3_native_original_i32_f32(integer);
  float fraction=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(ratio),base));
  if(high==SSX3_NUM_GREATER)return ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_mul_pair_extended(fraction,size),size));
  return ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(fraction),1.0f),size));
 }
 return value;
}
static int snowfall_child_frame(struct snowfall_child *c,const float w[16],struct ssx3_native_gameplay_state *g)
{
 struct ssx3_render_world *world=g->world->render;
 if(c->kind==1){
  memcpy(c->multiplier,w+13,sizeof c->multiplier);c->amount=w[12];
  uint32_t count=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(w[2],3.0f));memcpy(&c->field_08,&count,4);
  c->field_10=ssx3_native_original_mul_f32(w[3],250.0f);
 }else if(c->kind==0){
  memcpy(c->multiplier,w+9,sizeof c->multiplier);c->amount=w[8];
  uint32_t count=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(w[0],500.0f));memcpy(&c->field_08,&count,4);
  c->field_10=ssx3_native_original_mul_f32(w[1],500.0f);c->extent=w[4];
 }
 int32_t frequency;int e=ssx3_native_game_process_frequency(g->process,&frequency);if(e)return e;
 float rate=ssx3_native_original_i32_f32(frequency);
 float step=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(1.0f),rate);
 c->field_90=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(c->field_90),step));
 if(ssx3_native_original_compare_f32(c->field_90,0.0f)==SSX3_NUM_LESS){
  memcpy(c->field_40,c->velocity,sizeof c->velocity);
  float angle=ssx3_native_original_mul_f32(w[5],0x1.1df46ap-6f);
  double scaled=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(angle),256.0f);
  uint32_t index=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_divide_memory(scaled,0x1.921fb6p+1f))&511u;
  float sinv=g->process->player.sine_table[index],cosv=g->process->player.sine_table[index+128];
  float speed=c->field_10,negative=ssx3_native_original_negate_f32(speed);
  snowfall_random(world);snowfall_random(world);float random=snowfall_random(world);
  double jitter=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(speed,negative),random);
  float x=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_memory_extended(jitter,negative),w[6]));
  float inverse=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_load_extended(w[6]),1.0f));
  float fixed_y=ssx3_native_original_mul_f32(sinv,speed),fixed_z=ssx3_native_original_mul_f32(cosv,speed);
  float y=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_memory_extended(jitter,negative),w[6]),ssx3_native_pc24_mul_pair_extended(inverse,fixed_y)));
  float z=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_memory_extended(jitter,negative),w[6]),ssx3_native_pc24_mul_pair_extended(inverse,fixed_z)));
  c->velocity[0]=z;c->velocity[1]=y;c->velocity[2]=x;c->velocity[3]=0.0f;
  c->field_90=c->field_94=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(snowfall_random(world)),4.0f),1.0f));
  if(c->enabled){memcpy(c->field_40,c->velocity,sizeof c->velocity);c->enabled=0;}
 }
 float ratio=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(c->field_90),c->field_94);
 float inverse=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_load_extended(ratio),1.0f));
 __m128 v=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(c->velocity),_mm_set1_ps(inverse)),_mm_mul_ps(_mm_loadu_ps(c->field_40),_mm_set1_ps(ratio)));
 v=_mm_add_ps(_mm_loadu_ps(c->origin),_mm_mul_ps(v,_mm_set1_ps(step)));
 float gravity=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_mul_pair_extended(w[7],c->fall),step));
 v=_mm_add_ps(v,_mm_mul_ps(_mm_loadu_ps(world->unit_axes[2]),_mm_set1_ps(gravity)));
 _mm_storeu_ps(c->origin,v);
 ssx3_snowfall_wrap_origin(c->origin,c->distance);return 0;
}
int ssx3_gameplay_snowfall_update(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->snowfall||!g->process||!g->world||!g->world->render||!g->views||!g->effect_settings)return EINVAL;
 if(!g->effect_settings->constructed||g->views->active_count>2)return ENODATA;
 float values[2][16];static const unsigned map[16]={0,2,8,9,1,3,6,7,11,12,13,14,15,16,17,18};
 unsigned rows=g->views->active_count;
 for(unsigned i=0;i<12;i++){struct snowfall_child *child=g->snowfall->children[i];
  if(child){if(child->view<0||child->view>=2||(unsigned)child->view>=g->views->camera_count)return ENODATA;
   if(rows<=(unsigned)child->view)rows=(unsigned)child->view+1;}}
 for(unsigned i=0;i<rows;i++){
  if(i<g->views->active_count&&!g->splash.splash[i])return ENODATA;
  if(!ssx3_snowfall_override.enabled){struct ssx3_player_effect_setting *setting=g->effect_settings->records[i+6].settings[8];
   if(!setting||setting->kind!=12||!setting->world)return ENODATA;}
 }
 for(unsigned i=0;i<rows;i++){
  struct ssx3_player_effect_process_record *record=&g->effect_settings->records[i+6];
  if(ssx3_snowfall_override.enabled)memcpy(values[i],ssx3_snowfall_override.parameters,sizeof values[i]);
  else {struct ssx3_player_effect_setting *setting=record->settings[8];
  for(unsigned j=0;j<16;j++)values[i][j]=setting->current[map[j]];
  if(ssx3_splash_draw_globals.script_reset)values[i][0]=values[i][2]=0.0f;
  else values[i][0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_load_extended(record->blend),1.0f),values[i][0]));
  values[i][1]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_load_extended(record->blend),1.0f),values[i][1]));}
  if(i<g->views->active_count)ssx3_game_splash_add_emission(g->splash.splash[i],values[i][0]);
 }
 for(unsigned i=0;i<12;i++){struct snowfall_child *child=g->snowfall->children[i];if(child){
  int e=snowfall_child_frame(child,values[child->view],g);if(e)return e;
  if(g->players&&g->players->trace_race&&child->kind==1&&child->field_08>0&&g->players->tick%120<4)
   fprintf(stderr,"RACE_WIND tick=%u layer=%u count=%d size=%.2f origin=%.3f,%.3f,%.3f\n",
    g->players->tick,i,child->field_08,child->distance,child->origin[0],child->origin[1],child->origin[2]);
 }}
 return 0;
}
