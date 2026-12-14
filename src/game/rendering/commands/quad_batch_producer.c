#include "rendering/commands/quad_batch_producer.h"
#include <stdlib.h>
int ssx3_renderer_quad_batch_pools_open(struct ssx3_renderer *r)
{
 if (r->quad_batch_pools[0] || r->quad_batch_pools[1]) return 0;
 struct ssx3_quad_batch_command *p=calloc(0x400u,sizeof *p);if (!p) return 0;
 for (unsigned i=0;i<0x400u;i++) p[i].base.ops=&ssx3_quad_batch_command_ops;
 r->quad_batch_pools[0]=p;r->quad_batch_pools[1]=p+0x200u;
 return 1;
}
void ssx3_renderer_quad_batch_pools_close(struct ssx3_renderer *r)
{
 free(r->quad_batch_pools[0]);r->quad_batch_pools[0]=r->quad_batch_pools[1]=NULL;r->quad_batch_cursor=NULL;
}
void ssx3_renderer_quad_batch_pool_reset(struct ssx3_renderer *r,unsigned bank)
{ r->quad_batch_cursor=r->quad_batch_pools[bank]; }

#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
void ssx3_native_submit_sphere_effect(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 struct ssx3_native_sphere_effect *effect,struct ssx3_native_sphere_object *const *objects,int32_t count)
{
 /* The game consumes the low signed half of the owner-held mist selector. */
 uint16_t mist=(uint16_t)r->effect_assets->selectors[SSX3_EFFECT_ASSET_MIST];
 memcpy(&effect->state.texture_id[0],&mist,sizeof mist);
 for (int32_t outer=0;outer<count;outer++) {
  struct ssx3_native_sphere_object *object=objects[outer];
  float z=ssx3_native_original_add_f32(object->upper[2],object->lower[2]);
  float y=ssx3_native_original_add_f32(object->upper[1],object->lower[1]);
  float x=ssx3_native_original_add_f32(object->lower[0],object->upper[0]);
  z=ssx3_native_original_mul_f32(z,0.5f);
  y=ssx3_native_original_mul_f32(y,0.5f);
  x=ssx3_native_original_mul_f32(x,0.5f);
  float midpoint[4]={x,y,z,1.0f},projected[4];
  ssx3_native_project_vector(projected,midpoint,r->final_transform);
  int32_t depth_int=ssx3_float_to_game_int(projected[3]);
  float depth=ssx3_native_original_i32_f32(depth_int);
  enum ssx3_numeric_order high_order=ssx3_native_original_compare_f32(depth,r->owner->world->sphere_fade_high);
  if (high_order!=SSX3_NUM_LESS && high_order!=SSX3_NUM_UNORDERED) continue;
  enum ssx3_numeric_order low_order=ssx3_native_original_compare_f32(depth,r->owner->world->sphere_fade_low);
  float fade;
  if (low_order==SSX3_NUM_LESS) fade=1.0f;
  else {
   float high=r->owner->world->sphere_fade_high;
   float low=r->owner->world->sphere_fade_low;
   fade=ssx3_native_original_depth_fade(depth,high,low);
  }
  struct ssx3_native_sphere_group_collection *groups=object->groups;
  int32_t middle_count=groups->count;
  struct ssx3_native_sphere_group_ref *first=groups->first;
  if (middle_count<=0) continue;
  int32_t middle=0;
  do {
   /* Original repeatedly reads the same first group reference; it does not
    * advance that pointer as the middle-loop index changes. */
   struct ssx3_native_sphere_particle_group *group=first->group;
   int32_t inner_count=group ? group->count : 0;
   if (inner_count>0) {
    const struct ssx3_native_sphere_particle *particle=group->particles;
    int32_t inner=0;
    do {
    if (r->quad_batch_cursor>=r->quad_batch_pools[0]+0x400u) {ssx3_renderer_native_fail(r);return;}
    struct ssx3_quad_batch_command *cmd=r->quad_batch_cursor++;
    struct ssx3_command_record *record=ssx3_command_bank_submit(r,banks,&cmd->base,&effect->state);
    if (!record) {ssx3_renderer_native_fail(r);return;}
    float input[4],center[4];
    memcpy(input,particle->position,3*sizeof(float));input[3]=1.0f;
    ssx3_native_sse_add4(center,input,object->translation);
    memcpy(cmd->first_xyz,center,3*sizeof(float));cmd->first_position_w=center[3];
    cmd->second_w=fade;memcpy(cmd->second_xyz,particle->parameters,3*sizeof(float));
    memcpy(&cmd->first_w,&particle->scale,sizeof(float));
    ssx3_native_project_vector(projected,center,r->combined_transform);
    uint32_t priority=(uint32_t)ssx3_float_to_game_int(projected[3])<<5;
    struct ssx3_render_state *state=ssx3_command_record_state(record);
    state->sort_mode^=(priority^state->sort_mode)&0x00ffffe0u;
    unsigned slot=ssx3_renderer_select_state_snapshot(r);
    if (ssx3_renderer_has_error(r)) return;
    state->sort_mode=(state->sort_mode&~31u)|(slot&31u);
    ++inner;++particle;
    } while (inner<group->count);
   }
   ++middle;
  } while (middle<groups->count);
 }
}
