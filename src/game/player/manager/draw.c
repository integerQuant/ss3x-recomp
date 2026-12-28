#include "gameplay/ui/overlay.h"
#include "platform/common/frame_profile.h"
#include "player/presentation/particle_presentation.h"
#include "player/presentation/ribbon_presentation.h"
#include "scene/mesh/palette_asset.h"
#include "rendering/scene/camera.h"
#include "player/presentation/board_presentation.h"
#include "gameplay/views/snapshot.h"
#include "player/presentation/presentation.h"
#include "grid/actors/draw_history.h"
#include "frontend/scenes/scene_pose.h"
#include "services/process/process_callbacks.h"
#include "services/process/game_loop.h"
#include "player/manager/manager.h"
#include "scripts/player/lifecycle.h"
#include "player/state/lifecycle.h"
#include "gameplay/course/course_input.h"
#include "player/state/owner.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "grid/world/occlusion_volume.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include "player/effects/effect_process.h"
#include "player/effects/effect_lighting.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/lighting.h"
#include "frontend/scenes/particles.h"
#include "frontend/scenes/scene_draw.h"
#include "rendering/commands/clear_producer.h"
#include "rendering/textures/texture_table.h"
#include "rendering/startup/process.h"
#include "services/process/process_startup.h"
#include "scene/spatial/view_matrix_stack.h"
#include <stdlib.h>
#include "services/process/game_process_context.h"
#include "gameplay/views/layout.h"
#include "gameplay/views/view.h"
#include "scene/lighting/accumulate.h"
#include <errno.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>
static int visibility(struct ssx3_player *p,struct ssx3_native_gameplay_state *g,const float matrix[16])
{
 if(!p->source_flag_84c||p->load_state!=7||p->load_reset_pending||p->load_error||p->effect_flag_a87){p->effect_draw_visible=0;return 0;}
 p->effect_draw_visible=ssx3_native_box_visibility(p->motion.pose_460,p->motion.pose_470,matrix)!=1;
 if(p->pose_override&&!p->effect_draw_visible)
  p->effect_draw_visible=ssx3_native_box_visibility(p->physics.board.previous_position,p->physics.board.initial_position,matrix)!=1;
 if(!p->pose_override){
  int blocked=0;int e=ssx3_grid_occlusion_test(g->occlusion,p->bounds_center,&blocked);if(e)return e;
  if(blocked)p->effect_draw_visible=0;
 }
 return 0;
}
static int lighting_at(struct ssx3_player *p,struct ssx3_native_gameplay_state *g,struct ssx3_renderer *r,
 const float point[4],struct ssx3_quadratic_lighting *lighting)
{
 if(!g->effect_settings||p->selection_index<0||p->selection_index>=8)return ENODATA;
 struct ssx3_player_effect_process_record *record=&g->effect_settings->records[p->selection_index];
 struct ssx3_player_effect_setting *setting=record->settings[7];if(!setting||setting->kind!=11)return ENODATA;
 *lighting=record->lighting;
 if(!ssx3_menu_lighting_add_camera_direction(r,lighting,point,setting->lighting.current.weight[1],&g->world->render->menu_directional_intensity))return EIO;
 for(unsigned i=0;i<8;i++)if(p->load_prefix.lights[i])ssx3_scene_light_apply(lighting,p->load_prefix.lights[i],point);
 return ssx3_player_effect_vectors_apply_lighting(&p->physics.effect_vectors,lighting);
}
static int draw_lighting(struct ssx3_player *p,struct ssx3_native_gameplay_state *g,struct ssx3_renderer *r)
{
 if(!g->effect_settings||p->selection_index<0||p->selection_index>=8||!p->scene_lifetime)return ENODATA;
 struct ssx3_menu_scene_lifetime *loan=p->scene_lifetime;if(!ssx3_menu_scene_lifetime_retain(loan))return EBUSY;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(loan);int e=0;
 int32_t hips=p->load_prefix.binding.hips;
 if(!scene||hips<0||(size_t)hips>=scene->pose_count||!scene->bone_transforms){e=ENODATA;goto done;}
 e=lighting_at(p,g,r,scene->bone_transforms[hips],&p->draw_lighting);
done:
 ssx3_menu_scene_lifetime_release(&loan);return e;
}
static void shadow_normalize(float out[3],const float in[3])
{
 double x=ssx3_native_pc24_mul_pair_extended(in[0],in[0]);
 double y=ssx3_native_pc24_mul_pair_extended(in[1],in[1]);
 double z=ssx3_native_pc24_mul_pair_extended(in[2],in[2]);
 float square=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_add_registers(x,y),z));
 float length=ssx3_native_pc24_store_extended(ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_load_extended(square)));
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(length,0.0f);
 if(order==SSX3_NUM_EQUAL){memcpy(out,in,3*sizeof(float));return;}
 float inverse=ssx3_native_original_div_f32(1.0f,length);
 for(int i=2;i>=0;i--)out[i]=ssx3_native_original_mul_f32(inverse,in[i]);
}
static void shadow_cross(float out[3],const float a[3],const float b[3])
{
 out[2]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers(ssx3_native_pc24_mul_pair_extended(a[0],b[1]),ssx3_native_pc24_mul_pair_extended(a[1],b[0])));
 out[1]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers(ssx3_native_pc24_mul_pair_extended(a[2],b[0]),ssx3_native_pc24_mul_pair_extended(a[0],b[2])));
 out[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers(ssx3_native_pc24_mul_pair_extended(a[1],b[2]),ssx3_native_pc24_mul_pair_extended(a[2],b[1])));
}
static double shadow_negate(double value)
{uint64_t bits;memcpy(&bits,&value,sizeof bits);bits^=UINT64_C(0x8000000000000000);memcpy(&value,&bits,sizeof value);return value;}
static float shadow_sum_div(float a,float b,float divisor,int negate)
{
 double value=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(a),ssx3_native_pc24_load_extended(b));
 value=ssx3_native_pc24_divide_memory(value,divisor);if(negate)value=shadow_negate(value);
 return ssx3_native_pc24_store_extended(value);
}
int ssx3_player_shadow_prepare_pose(struct ssx3_player_shadow *shadow,const float (*matrices)[16],size_t count,int32_t left,int32_t right,const float direction[3],float padding)
{
 if(!shadow)return EINVAL;
 shadow->draw_prepared=0;
 if(!matrices||!direction||left<0||right<0||(size_t)left>=count||(size_t)right>=count)return EINVAL;
 float center[4];__m128 l=_mm_loadu_ps(matrices[left]+12),r=_mm_loadu_ps(matrices[right]+12);
 _mm_storeu_ps(center,_mm_mul_ps(_mm_add_ps(l,r),_mm_set1_ps(0.5f)));
 shadow_normalize(shadow->draw_direction,direction);
 const float down[3]={0.0f,0.0f,-1.0f};shadow_normalize(shadow->draw_normal,down);
 for(int i=2;i>=0;i--)shadow->draw_origin[i]=ssx3_native_original_sub_f32(center[i],ssx3_native_original_mul_f32(shadow->draw_normal[i],0.0f));
 float negative[3];for(int i=2;i>=0;i--)negative[i]=ssx3_native_original_negate_f32(shadow->draw_normal[i]);
 shadow->draw_plane_w=ssx3_native_original_dot3_zyx(negative,shadow->draw_origin);
 int equal=1,opposite=1;for(unsigned i=0;i<3;i++){
  if(!ssx3_native_float_equal(shadow->draw_direction[i],shadow->draw_normal[i]))equal=0;
  if(!ssx3_native_float_equal(shadow->draw_direction[i],negative[i]))opposite=0;
 }
 if(equal||opposite)shadow->draw_direction[0]=ssx3_native_original_add_f32(shadow->draw_direction[0],0x1.47ae14p-7f);
 float cross[3],right_axis[3],up_axis[3];shadow_cross(cross,shadow->draw_direction,shadow->draw_normal);shadow_normalize(right_axis,cross);
 shadow_cross(cross,shadow->draw_normal,right_axis);shadow_normalize(up_axis,cross);
 for(unsigned i=0;i<3;i++){shadow->draw_basis[i]=right_axis[i];shadow->draw_basis[4+i]=up_axis[i];shadow->draw_basis[8+i]=shadow->draw_normal[i];}
 shadow->draw_basis[3]=shadow->draw_basis[7]=shadow->draw_basis[11]=0;
 shadow->draw_basis[12]=shadow->draw_basis[13]=shadow->draw_basis[14]=0;shadow->draw_basis[15]=1.0f;
 float origin[4]={shadow->draw_origin[0],shadow->draw_origin[1],shadow->draw_origin[2],1.0f},transformed[4];
 if(!ssx3_native_pc24_transform(transformed,origin,shadow->draw_basis))return EIO;
 shadow->draw_basis[3]=ssx3_native_original_negate_f32(transformed[0]);
 shadow->draw_basis[7]=ssx3_native_original_negate_f32(transformed[1]);
 shadow->draw_basis[11]=ssx3_native_original_negate_f32(transformed[2]);
 float minimum[3]={0x1.fffffep+127f,0x1.fffffep+127f,0x1.fffffep+127f};
 float maximum[3]={-0x1.fffffep+127f,-0x1.fffffep+127f,-0x1.fffffep+127f};
 for(unsigned i=0;i<6;i++){
  int32_t index=shadow->bone_indices[i];if(index<0||(size_t)index>=count)return ENODATA;
  if(!ssx3_native_pc24_transform(transformed,matrices[index]+12,shadow->draw_basis))return EIO;
  for(unsigned axis=0;axis<3;axis++){
   if(ssx3_native_original_compare_f32(transformed[axis],minimum[axis])==SSX3_NUM_LESS)minimum[axis]=transformed[axis];
   if(ssx3_native_original_compare_f32(transformed[axis],maximum[axis])==SSX3_NUM_GREATER)maximum[axis]=transformed[axis];
  }
 }
 shadow->draw_extent[0]=ssx3_native_original_sub_f32(minimum[0],padding);
 shadow->draw_extent[1]=ssx3_native_original_add_f32(maximum[0],padding);
 shadow->draw_extent[3]=ssx3_native_original_sub_f32(minimum[1],padding);
 shadow->draw_extent[2]=ssx3_native_original_add_f32(maximum[1],padding);
 float dx=ssx3_native_original_sub_f32(shadow->draw_extent[1],shadow->draw_extent[0]);
 float dy=ssx3_native_original_sub_f32(shadow->draw_extent[2],shadow->draw_extent[3]);
 float matrix[16]={0},result[16];matrix[0]=ssx3_native_original_div_f32(2.0f,dx);
 matrix[3]=shadow_sum_div(shadow->draw_extent[1],shadow->draw_extent[0],dx,1);
 matrix[5]=ssx3_native_original_div_f32(2.0f,dy);
 matrix[7]=shadow_sum_div(shadow->draw_extent[2],shadow->draw_extent[3],dy,1);
 const float near_depth=1.0f,far_depth=9000.0f;
 matrix[10]=ssx3_native_original_div_f32(2.0f,far_depth-near_depth);
 matrix[11]=ssx3_native_original_div_f32(-far_depth-near_depth,far_depth-near_depth);
 matrix[15]=1.0f;
 ssx3_matrix_multiply(result,shadow->draw_basis,matrix);
 for(unsigned row=0;row<4;row++)for(unsigned col=0;col<4;col++)shadow->draw_projection[row*4+col]=result[col*4+row];
 memset(matrix,0,sizeof matrix);matrix[0]=ssx3_native_original_div_f32(1.0f,dx);
 matrix[3]=ssx3_native_original_negate_f32(ssx3_native_original_div_f32(shadow->draw_extent[0],dx));
 matrix[5]=ssx3_native_original_div_f32(-1.0f,dy);
 matrix[7]=ssx3_native_pc24_add_store(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(shadow->draw_extent[3]),dy),1.0f);
 matrix[11]=matrix[15]=1.0f;ssx3_matrix_multiply(shadow->draw_texture,shadow->draw_basis,matrix);
 matrix[0]=ssx3_native_original_div_f32(2.0f,dx);
 matrix[3]=shadow_sum_div(shadow->draw_extent[0],shadow->draw_extent[1],dx,1);
 matrix[5]=ssx3_native_original_div_f32(-2.0f,dy);
 matrix[7]=shadow_sum_div(shadow->draw_extent[3],shadow->draw_extent[2],dy,0);
 ssx3_matrix_multiply(result,shadow->draw_basis,matrix);
 for(unsigned row=0;row<4;row++)for(unsigned col=0;col<4;col++)shadow->draw_capture[row*4+col]=result[col*4+row];
 int32_t width,height;memcpy(&width,&shadow->width,4);memcpy(&height,&shadow->height,4);
 shadow->draw_viewport[0]=ssx3_native_original_div_f32(ssx3_native_original_i32_f32(width),2.0f);
 shadow->draw_viewport[1]=ssx3_native_original_div_f32(ssx3_native_original_i32_f32(height),2.0f);
 shadow->draw_viewport[2]=shadow->draw_viewport[3]=shadow->draw_viewport[6]=shadow->draw_viewport[7]=0.0f;
 shadow->draw_viewport[4]=shadow->draw_viewport[5]=8192.0f;
 shadow->draw_prepared=1;
 return 0;
}
static int shadow_prefix(struct ssx3_player *p,struct ssx3_native_gameplay_state *g)
{
 if(!p->effect_draw_visible)return 0;
 if(p->frame_flag_a64)return p->shadow.draw_prepared?0:ENODATA;
 if(!p->scene_lifetime)return ENODATA;
 struct ssx3_menu_scene_lifetime *loan=p->scene_lifetime;if(!ssx3_menu_scene_lifetime_retain(loan))return EBUSY;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(loan);int error=0;
 int32_t right=p->load_prefix.binding.right_foot,left=p->load_prefix.binding.left_foot;
 if(!scene||right<0||left<0||(size_t)right>=scene->pose_count||(size_t)left>=scene->pose_count||!scene->pose_current){error=ENODATA;goto done;}
 error=ssx3_player_shadow_prepare_pose(&p->shadow,(const float (*)[16])scene->pose_current,scene->pose_count,left,right,p->transform+8,g->process->player.shadow_padding_30a458);
done:
 ssx3_menu_scene_lifetime_release(&loan);return error;
}
void ssx3_player_shadow_reset_view(struct ssx3_renderer *r)
{
 if(!r)return;
 if(r->target_slots==r->owned_target_slots)for(size_t i=0;i<r->target_slot_count;i++)ssx3_renderer_texture_release_reader(&r->target_slots[i].target_hold);
 r->target_slot_count=0;
}
static int shadow_publish(const struct ssx3_player_shadow *shadow,struct ssx3_renderer *r)
{
 if(!shadow||!shadow->draw_prepared||shadow->selector<0)return ENODATA;
 if(r->target_slots&&r->target_slots!=r->owned_target_slots)return ENOTSUP;
 if(r->target_slot_count==r->target_slot_capacity){
  size_t capacity=r->target_slot_capacity?r->target_slot_capacity*2:8;
  if(capacity<r->target_slot_capacity||capacity>SIZE_MAX/sizeof *r->target_slots)return EOVERFLOW;
  void *slots=realloc(r->owned_target_slots,capacity*sizeof *r->target_slots);if(!slots)return ENOMEM;
  r->target_slots=r->owned_target_slots=slots;r->target_slot_capacity=capacity;
 }
 struct ssx3_game_texture *hold=NULL;if(!ssx3_renderer_texture_retain_reader(r,shadow->selector,&hold))return EIO;if(!hold)return ENODATA;
 struct ssx3_renderer_target_slot *slot=&r->target_slots[r->target_slot_count++];
 memcpy(slot->visibility_transform,shadow->draw_projection,sizeof slot->visibility_transform);
 memcpy(slot->draw_transform,shadow->draw_texture,sizeof slot->draw_transform);
 memcpy(slot->origin,shadow->draw_origin,3*sizeof(float));slot->origin[3]=1.0f;
 slot->source_texture_id=shadow->selector;slot->texture_id=(int16_t)(uint16_t)shadow->selector;slot->target_hold=hold;
 return 0;
}
static int shadow_capture(struct ssx3_renderer_process *rp,const struct ssx3_player_shadow *shadow,
 struct ssx3_menu_scene_lifetime *owner,struct ssx3_menu_pose_snapshot *pose,int mode)
{
  struct ssx3_renderer *r=&rp->renderer->renderer;int e=0;
  if(!ssx3_renderer_state_scope_available(r))return ENODATA;
  struct ssx3_render_state *saved=r->current_draw_state;saved[1]=saved[0];r->current_draw_state=saved+1;
  struct ssx3_render_state *state=r->current_draw_state;
  state->sort_mode=(state->sort_mode&0x03ffffffu)|0x04000000u;
  state->raster=(state->raster&0xfff3ffffu)|0x100000u;state->raster&=0xfffe7fffu;
  state->raster=(state->raster&0xffff8a7fu)|0xa00u;state->raster|=0x20000u;
  state->raster=(state->raster&0xffffff87u)|4u;
  int pushed=ssx3_renderer_view_stack_push(r,&rp->view),target=0;
  if(!pushed){r->current_draw_state=saved;return EBUSY;}
  if(!ssx3_native_produce_texture_target(r,&rp->renderer->commands,shadow->selector,1)){e=r->native_error?r->native_error:EIO;goto cleanup;}
  target=1;float clear[4]={0,0,0,0};
  if(!ssx3_native_produce_clear(r,&rp->renderer->commands,clear)){e=r->native_error?r->native_error:EIO;goto cleanup;}
  if(!ssx3_renderer_view_stack_set(r,&rp->view,shadow->draw_capture)){e=EIO;goto cleanup;}
  float board[4],rider[4];
  ssx3_player_shadow_colors(mode,board,rider);
  if(pose)ssx3_menu_scene_draw_secondary_pose(owner,r,&rp->renderer->commands,3,board,rider,pose);
  else ssx3_menu_scene_draw_secondary(owner,r,&rp->renderer->commands,3,board,rider);
  if(r->native_error){e=EIO;goto cleanup;}
  if(!ssx3_native_produce_default_target(r,&rp->renderer->commands)){e=r->native_error?r->native_error:EIO;goto cleanup;}
  target=0;
cleanup:
  if(target){ssx3_renderer_restore_saved_state(r,&r->previous_saved_render_state);ssx3_renderer_pop_camera(r);r->target_sort_id=-1;}
  if(!ssx3_renderer_view_stack_pop(r,&rp->view)&&!e)e=EIO;
  r->current_draw_state=saved;if(e)return e;
  return 0;
}
static int shadow_draw(struct ssx3_player *p,struct ssx3_native_gameplay_state *g,struct ssx3_renderer *r)
{
 if(!p->effect_draw_visible)return 0;
 if(!g->process||!g->process->startup||!g->process->startup->renderer_process)return ENODATA;
 struct ssx3_renderer_process *rp=g->process->startup->renderer_process;
 if(!rp->renderer||&rp->renderer->renderer!=r||!ssx3_renderer_state_scope_available(r))return ENODATA;
 if(!p->frame_flag_a64){
  int e=shadow_prefix(p,g);if(e)return e;
  e=shadow_capture(rp,&p->shadow,p->scene_lifetime,NULL,ssx3_player_physics_mode(&p->physics));if(e)return e;
  p->frame_flag_a64=1;
 }
 return shadow_publish(&p->shadow,r);
}
static float source_tangent(float value)
{
 float result;
 __asm__ volatile("flds %1; fptan; fstp %%st(0); fstps %0":"=m"(result):"m"(value):"st");
 return result;
}
static unsigned model_distance(struct ssx3_renderer *r,const float position[4])
{
 float transformed[4];ssx3_native_project_vector(transformed,position,r->camera_matrix);
 float tangent=source_tangent(r->camera->raw_field_of_view);
 float distance=ssx3_native_original_mul_f32(transformed[2],tangent);
 distance=ssx3_native_original_mul_f32(distance,0x1.47ae14p-7f);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(distance,6.0f);
 if(order==SSX3_NUM_LESS)return 0;
 return ssx3_native_original_compare_f32(distance,10.0f)==SSX3_NUM_LESS?1:2;
}
static int model_submit(struct ssx3_renderer *r,struct ssx3_menu_scene_lifetime *owner,struct ssx3_menu_pose_snapshot *pose,
 const struct ssx3_quadratic_lighting *lighting,uint32_t parameter,unsigned pass,unsigned char first,unsigned char second,struct ssx3_player *trace)
{
 ssx3_renderer_set_mesh_lighting(r,lighting);
 r->current_draw_state->raster=(r->current_draw_state->raster&0xffffff97u)|0x14u;
 int32_t bank=r->frame_number%2;if(bank<0)return ERANGE;
 unsigned slot=ssx3_renderer_select_state_snapshot(r);if(r->native_error||slot>=32)return EIO;
 r->player_draw_parameters[bank][slot]=parameter;
 if(trace)ssx3_player_script_pose_trace("draw",trace,NULL);
 if(pose)ssx3_menu_scene_draw_pose(owner,r,&r->owner->commands,pass,second,first,pose);
 else ssx3_menu_scene_draw(owner,r,&r->owner->commands,pass,second,first);
 if(r->native_error){r->player_draw_parameters[bank][slot]=0;return EIO;}
 slot=ssx3_renderer_select_state_snapshot(r);if(r->native_error||slot>=32)return EIO;
 r->player_draw_parameters[bank][slot]=0;
 return 0;
}
static int draw_model_prefix(struct ssx3_player *p,struct ssx3_native_gameplay_state *g,struct ssx3_renderer *r)
{
 if(!p->effect_draw_visible)return 0;
 if(!r->camera||!r->current_draw_state||!r->owner||!g->process||!g->views||!p->scene_lifetime)return ENODATA;
 unsigned char first=p->physics.effect_vectors.first_enabled||p->effect_mode_360>10;
 unsigned char second=p->physics.effect_vectors.second_enabled||p->effect_mode_360>10;
 p->effect_distance_class=model_distance(r,p->motion.position);
 int e=model_submit(r,p->scene_lifetime,NULL,&p->draw_lighting,g->process->player.draw_parameter_315ca0,
  (unsigned)p->effect_distance_class,first,second,p);if(e)return e;
 if(!g->views->current_view||p->effect_draw_suppressed)
  p->effect_draw_suppressed=p->effect_distance_class==2;
 return 0;
}
static const uint32_t mode_values[7]={7,5,9,1,1,1,UINT32_MAX};
static const struct ssx3_menu_particle_modes modes={mode_values,7};
static int draw_roster(struct ssx3_player_manager *m,struct ssx3_player *out[6],int32_t *count)
{
 if(m->human_count<0||m->human_count>2||m->computer_count<0||m->computer_count>5||
    m->computer_actor_count<0||m->computer_actor_count>5||m->mission_count<0||m->mission_count>1)return ERANGE;
 *count=0;
 if(m->mission_count&&m->human_count){
  int32_t mode=1;if(m->gameplay->course_input){int e=ssx3_native_gameplay_course_input_mode(m->gameplay,&mode);if(e)return e;}
  out[0]=mode?ssx3_player_mission_player(m->mission_riders[0]):m->humans[0];*count=1;
 }else {
  for(int32_t i=0;i<m->human_count;i++)out[(*count)++]=m->humans[i];
  if(m->state_flag_15)for(int32_t i=0;i<m->computer_count;i++){
   if(*count>=6)return ERANGE;out[(*count)++]=m->computers[i];}
  if(m->state_flag_8c)for(int32_t i=0;i<m->computer_actor_count;i++){
   if(*count>=6)return ERANGE;out[(*count)++]=m->computer_actors[i];}
 }
 for(int32_t i=0;i<*count;i++)if(!out[i])return ENODATA;
 return 0;
}
static void trail_parameters(const struct ssx3_native_gameplay_state *g,const struct ssx3_renderer *r,
 struct ssx3_player_board_trail_draw_inputs *out)
{
 *out=(struct ssx3_player_board_trail_draw_inputs){.disabled=g->process->player.trail_disabled_378c28,
  .fade_count=g->world->render->player_effects_tuning.trail.fade_count,.history_limit=g->world->render->player_effects_tuning.trail.history_limit,
  .pass_parameter=g->world->render->player_effects_tuning.trail.draw_parameter,
  .texture_selector=(int16_t)(uint16_t)r->effect_assets->selectors[r->effect_assets->trail_selector_index]};
}
static int mark_frames(struct ssx3_player_manager *m,struct ssx3_renderer *r)
{
 if(m->player_count<0||m->player_count>6)return ERANGE;
 for(int32_t i=0;i<m->player_count;i++){
  struct ssx3_player *p=m->players[i];if(!p)return ENODATA;
  if(!p->source_flag_84c&&p->source_frame_850==-1){uint32_t bits=(uint32_t)r->source_frame_number+4u;memcpy(&p->source_frame_850,&bits,4);}
 }
 return 0;
}
static void profile_intro(struct ssx3_player_manager *m,struct ssx3_renderer *r,struct ssx3_player **roster,int32_t count)
{
 struct ssx3_native_gameplay_state *g=m->gameplay;
 if(m->state==3&&ssx3_frame_profile_enabled()){
  for(int32_t i=0;i<count;i++){
   const struct ssx3_player *p=roster[i];
   const struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
   int32_t head=p->load_prefix.binding.head,board=p->load_prefix.binding.board_root;
   const struct ssx3_menu_pose_snapshot *pose=scene?scene->pose_snapshot:NULL;
   unsigned bones=pose&&pose->bones&&head>=0&&board>=0&&(size_t)head<pose->count&&(size_t)board<pose->count;
   ssx3_frame_profile_log("NATIVE_INTRO_RIDER frame=%d view=%u index=%d roster=%d loaded=%d reset=%u error=%d enabled=%u scripted=%u hidden=%u visible=%u position=%.3f,%.3f,%.3f center=%.3f,%.3f,%.3f up_z=%.5f bones=%u head_z=%.3f board_z=%.3f generation=%llu\n",
    r->source_frame_number,g->views->current_view,i,count,p->load_state,p->load_reset_pending,p->load_error,p->source_flag_84c,p->effect_owner_active,p->effect_flag_a87,p->effect_draw_visible,
    p->motion.position[0],p->motion.position[1],p->motion.position[2],p->bounds_center[0],p->bounds_center[1],p->bounds_center[2],p->transform[10],bones,
    bones?pose->bones[head][2]:0,bones?pose->bones[board][2]:0,(unsigned long long)(pose?pose->matrix_generation:0));
  }
 }
}
int ssx3_player_manager_draw(struct ssx3_player_manager *m)
{
 if(!m||!m->constructed||!m->gameplay||!m->gameplay->world||!m->gameplay->world->render||!m->gameplay->occlusion)return EINVAL;
 struct ssx3_native_gameplay_state *g=m->gameplay;struct ssx3_renderer *r=g->world->render->renderer;
 if(!r||!r->camera_matrix||!r->camera||!r->current_draw_state)return ENODATA;
 int mark=mark_frames(m,r);if(mark)return mark;
 struct ssx3_player *roster[6];int32_t count=0;int roster_error=draw_roster(m,roster,&count);if(roster_error)return roster_error;
 float matrix[16];memcpy(matrix,r->first_transform,sizeof matrix);ssx3_native_matrix_multiply(matrix,r->camera_matrix);
 for(int32_t i=0;i<count;i++){
  if(!roster[i])return ENODATA;int e=visibility(roster[i],g,matrix);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=visibility index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}
 }
 profile_intro(m,r,roster,count);
 for(int32_t i=0;i<count;i++)if(roster[i]->effect_draw_visible){
  int e=draw_lighting(roster[i],g,r);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=lighting index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}
 }
 for(int32_t i=0;i<count;i++){int e=draw_model_prefix(roster[i],g,r);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=model index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}
 for(int32_t i=0;i<count;i++){int e=shadow_draw(roster[i],g,r);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=shadow index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}
 if(!g->process||!r->effect_assets)return ENODATA;
 if(r->effect_assets->trail_selector_index<0||r->effect_assets->trail_selector_index>=SSX3_EFFECT_ASSET_COUNT)return ERANGE;
 struct ssx3_player_board_trail_draw_inputs trail;trail_parameters(g,r,&trail);
 for(int32_t i=0;i<count;i++){int e=ssx3_player_board_trail_draw(&roster[i]->physics.effects.board_trail,r,&r->owner->commands,&trail);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=trail index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];int e=ssx3_player_color_pulse_draw(&p->physics.effects.pulse,p,g,NULL,r,&r->owner->commands);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=pulse index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}
 if(!g->process||!r->effect_assets)return ENODATA;
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];int e=ssx3_player_board_wake_draw(&p->physics.effects.board_wake,r,&r->owner->commands,&g->process->player.wake_disabled_378c38,&r->effect_assets->selectors[56]);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=wake index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];int e=ssx3_player_air_draw(&p->physics.effects.air,p,r,&r->owner->commands,&g->world->render->player_effects_tuning.air);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=air index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];int e=ssx3_player_speed_boost_draw(&p->physics.effects.boost,p,&g->world->render->player_effects_tuning.boost,r,&r->owner->commands);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=boost index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}
 for(int32_t i=0;i<count;i++){int e=ssx3_player_air_planes_draw(&roster[i]->physics.effects.planes,r,&r->owner->commands);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=planes index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}

 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];if(p->effect_draw_visible){int e=ssx3_player_spark_draw(&p->physics.effects.spark,&g->world->render->player_effects_tuning.spark,r,&r->owner->commands,&modes);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=spark index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}}
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];if(p->effect_draw_visible){int e=ssx3_player_anger_draw(&p->physics.effects.anger,p,g,r,&r->owner->commands);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=anger index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,p->effect_draw_visible,r->frame_number,r->native_error);return e;}}}
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];if(p->effect_draw_visible){int e=ssx3_player_spray_draw(&p->physics.effects.spray,p,r,&r->owner->commands,&modes);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=spray index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}}
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];if(p->effect_draw_visible){int e=ssx3_player_forearm_glow_draw(&p->physics.effects.glow,r,&r->owner->commands);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=glow index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}}
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];if(!p->attached_effects.collection)return ENODATA;ssx3_menu_particles_draw(p->attached_effects.collection,r,&r->owner->commands,&modes);if(r->native_error){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=attached index=%d error=%d view=%u visible=%u frame=%d\n",i,r->native_error,g->views->current_view,p->effect_draw_visible,r->frame_number);return r->native_error;}}
 return 0;
}
struct ssx3_player_presentation_entry {
 struct ssx3_rider_pose rider;
 struct ssx3_trail_sample *trail;
 struct ssx3_wake_sample wake;
 struct ssx3_air_sample air;
 struct ssx3_boost_sample boost;
 struct ssx3_player_air_planes planes;
 struct ssx3_particle_readers particles;
 struct ssx3_game_texture *ribbons[3];
 int32_t selectors[3];
 struct ssx3_pulse_sample pulse;
 struct ssx3_menu_scene_lifetime *owner;
 struct ssx3_menu_pose_snapshot *pose,*live_pose;
 uint64_t cut;
};
struct ssx3_player_presentation {
 struct ssx3_game_view_chase_draw chase;
 struct ssx3_game_view_snapshot cameras,source_cameras;
 struct ssx3_native_physics_stamp latest;
 float grid_alpha;
 uint64_t input_row,sample_ns;
 unsigned submitted,source,interval,event_state,chase_move;
 struct ssx3_game_texture *targets[6],*effects[3];
 struct ssx3_renderer *renderer;
 struct ssx3_player_shadow captures[6];
 uint32_t cycle;
 int error;
 struct ssx3_native_present_time time;
 uint32_t numerator,denominator;
 struct ssx3_native_physics_stamp previous,current;
 unsigned count;
 struct ssx3_player_presentation_entry entries[];
};
static void release_view_targets(struct ssx3_player_presentation *frame)
{
 for(unsigned i=0;i<frame->count;i++){
  ssx3_player_particle_drop(&frame->entries[i].particles);
  ssx3_renderer_texture_release_reader(&frame->targets[i]);
  for(unsigned j=0;j<3;j++)ssx3_renderer_texture_release_reader(&frame->entries[i].ribbons[j]);
 }
 for(unsigned i=0;i<3;i++)ssx3_renderer_texture_release_reader(&frame->effects[i]);
}
void ssx3_player_presentation_release(struct ssx3_player_presentation **slot)
{
 if(!slot||!*slot)return;
 struct ssx3_player_presentation *frame=*slot;*slot=NULL;
 release_view_targets(frame);
 while(frame->count){
  struct ssx3_player_presentation_entry *entry=&frame->entries[--frame->count];
  ssx3_trail_sample_release(&entry->trail);
  ssx3_menu_scene_pose_release(&entry->pose);
  ssx3_menu_scene_lifetime_release(&entry->owner);
 }
 free(frame);
}
static int retain_effect(struct ssx3_player_presentation *frame,unsigned slot,int32_t selector)
{
 if(selector<0||selector>=2048)return ENODATA;
 struct ssx3_renderer *r=frame->renderer;
 if(frame->effects[slot])return frame->effects[slot]==r->textures.entry[selector]?0:ESTALE;
 if(!ssx3_renderer_texture_retain_reader(r,selector,&frame->effects[slot])||!frame->effects[slot])return ENODATA;
 return 0;
}
static int retain_ribbon(struct ssx3_player_presentation_entry *entry,struct ssx3_renderer *r,unsigned slot,int32_t index)
{
 if(index<0||index>=SSX3_EFFECT_ASSET_COUNT)return ERANGE;
 int32_t selector=(int16_t)(uint16_t)r->effect_assets->selectors[index];
 if(selector<0||selector>=2048||!ssx3_renderer_texture_retain_reader(r,selector,&entry->ribbons[slot])||
    !entry->ribbons[slot])return ENODATA;
 entry->selectors[slot]=selector;
 return 0;
}
struct rider_effects {
 uintptr_t player,scene;
 unsigned board_override;
 uint64_t cut;
 struct ssx3_trail_sample *trail;
 struct ssx3_pulse_sample pulse;
 struct ssx3_wake_sample wake;
 struct ssx3_ribbon_history_entry ribbons;
 struct ssx3_player_particle_sample *particles;
};
struct effect_row {
 struct rider_effects riders[6];
 uint64_t elapsed,epoch,generation;
 int32_t count;
};
struct ssx3_player_effect_history {
 struct ssx3_game_view_chase_draw chase;
 struct effect_row rows[3];
 struct ssx3_gameplay_overlay *overlay;
 uint64_t owner,epoch,slot,anchor_row,sample_ns;
 uint32_t numerator,denominator;
 unsigned latest;
};
struct ssx3_gameplay_overlay **ssx3_player_overlay_slot(struct ssx3_player_effect_history *h)
{return h?&h->overlay:NULL;}
static void clear_row(struct effect_row *row)
{
 for(unsigned i=0;i<6;i++){
  ssx3_player_particle_release(&row->riders[i].particles);
  ssx3_trail_sample_release(&row->riders[i].trail);
 }
 row->count=0;
}
void ssx3_player_effect_history_release(struct ssx3_player_effect_history **slot)
{
 if(!slot||!*slot)return;
 ssx3_gameplay_overlay_release(&(*slot)->overlay);
 for(unsigned i=0;i<3;i++)clear_row(&(*slot)->rows[i]);
 free(*slot);*slot=NULL;
}
static int record_effects(struct rider_effects *dst,const struct ssx3_player *p,const struct ssx3_native_gameplay_state *g)
{
 const struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene||p->manager_owner!=g->players||p->load_state!=7||p->load_error||p->load_reset_pending)return ENODATA;
 dst->board_override=p->pose_override!=0;
 dst->player=(uintptr_t)p;dst->scene=(uintptr_t)p->scene_lifetime;dst->cut=scene->physics_history.cut;
 const struct ssx3_player_effects *fx=&p->physics.effects;
 const struct ssx3_player_effects_process *t=&g->world->render->player_effects_tuning;
 struct ssx3_renderer *r=g->world->render->renderer;
 if(!r||!r->effect_assets)return ENODATA;
 if(r->effect_assets->trail_selector_index<0||r->effect_assets->trail_selector_index>=SSX3_EFFECT_ASSET_COUNT)return ERANGE;
 struct ssx3_player_board_trail_draw_inputs trail;trail_parameters(g,r,&trail);
 int e=ssx3_trail_sample_capture(&fx->board_trail,&trail,&dst->trail);if(e)return e;
 e=ssx3_pulse_sample_capture(p,g,r->effect_assets->selectors[43],&dst->pulse);if(e)return e;
 dst->wake=(struct ssx3_wake_sample){0};
 e=ssx3_wake_sample_capture(&fx->board_wake,g->process->player.wake_disabled_378c38,
  r->effect_assets->selectors[56],&dst->wake);if(e)return e;
 e=ssx3_player_particle_capture(p,t,r,&dst->particles);if(e)return e;
 return ssx3_ribbon_history_capture(&dst->ribbons,&fx->air,&fx->boost,&fx->planes,&t->air,&t->boost,p->air_stream_intensity);
}
int ssx3_player_effect_history_publish(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->players||!g->world||!g->world->render||!g->process)return EINVAL;
 struct ssx3_gameplay_schedule *s=&g->schedule;
 if((!s->active&&!s->presentation_active)||!s->row_active||!s->cameras.count||s->cameras.count>3)return EBUSY;
 struct ssx3_player *roster[6];int32_t count=0;
 int e=draw_roster(g->players,roster,&count);if(e||!count)return e?e:ENODATA;
 if(!s->effects){s->effects=calloc(1,sizeof *s->effects);if(!s->effects)return ENOMEM;}
 struct ssx3_player_effect_history *h=s->effects;
 h->anchor_row=0;
 uint64_t elapsed=s->cameras.elapsed[s->cameras.count-1];
 if(s->cameras.count==1){
  for(unsigned i=0;i<3;i++)clear_row(&h->rows[i]);
  h->latest=0;
 }else if(h->rows[h->latest].elapsed!=elapsed)h->latest=(h->latest+1)%3;
 struct effect_row *row=&h->rows[h->latest];clear_row(row);
 for(int32_t i=0;i<count;i++){
  e=record_effects(&row->riders[i],roster[i],g);
  if(e){clear_row(row);return e;}
 }
 row->elapsed=elapsed;row->count=count;
 row->generation=g->players->physics_generation;row->epoch=g->players->physics_epoch;
 return 0;
}
static const struct effect_row *find_effects(const struct ssx3_player_effect_history *h,uint64_t elapsed)
{
 if(h)for(unsigned i=0;i<3;i++)if(h->rows[i].count&&h->rows[i].elapsed==elapsed)return &h->rows[i];
 return NULL;
}
static int capture_ribbons(struct ssx3_player_presentation_entry *entry,const struct ssx3_player *p,
 const struct ssx3_ribbon_history_entry *fx,struct ssx3_renderer *r)
{
 const struct ssx3_menu_pose_snapshot *pose=entry->pose;
 int32_t hips=p->load_prefix.binding.hips,board=p->load_prefix.binding.board_child;
 const float *origin=hips>=0&&(size_t)hips<pose->count?pose->current[hips]+12:NULL;
 const float *side=board>=0&&(size_t)board<pose->count?pose->scaled[board]+8:NULL;
 int e=ssx3_air_sample_capture(&fx->air,&fx->air_tuning,fx->intensity,origin,side,&entry->air);if(e)return e;
 if(entry->air.count){e=retain_ribbon(entry,r,0,entry->air.textured?63:61);if(e)return e;}
 float transform[16];
 ssx3_native_mesh_local_transform(transform,entry->rider.position,entry->rider.orientation);
 e=ssx3_boost_sample_capture(&fx->boost,&fx->boost_tuning,origin,transform,&entry->boost);if(e)return e;
 if(entry->boost.count||entry->boost.edges){e=retain_ribbon(entry,r,1,fx->boost.texture);if(e)return e;}
 if(fx->planes.count<=1)return 0;
 if(fx->planes.count>3||fx->planes.cursor<0||fx->planes.cursor>=3)return ERANGE;
 entry->planes=fx->planes;
 return retain_ribbon(entry,r,2,62);
}
static int capture_board_effects(struct ssx3_player_presentation *frame,struct ssx3_player_presentation_entry *entry,
 const struct ssx3_player *p,const struct rider_effects *src)
{
 if(!frame->renderer||!frame->renderer->effect_assets)return ENODATA;
 if(src->player!=(uintptr_t)p||src->scene!=(uintptr_t)entry->owner||src->cut!=entry->cut||src->board_override!=entry->rider.override)return ESTALE;
 int e;
 if(src->trail){
  e=retain_effect(frame,0,src->trail->selector);if(e)return e;
  atomic_fetch_add_explicit(&src->trail->refs,1,memory_order_relaxed);entry->trail=src->trail;
 }
 entry->pulse=src->pulse;
 if(entry->pulse.views){
  int32_t head=p->load_prefix.binding.head;
  if(head<0||(size_t)head>=entry->pose->count||!entry->pose->current)return ENODATA;
  memcpy(entry->pulse.position,entry->pose->current[head]+12,sizeof entry->pulse.position);
  e=retain_effect(frame,1,entry->pulse.selector);if(e)return e;
 }
 entry->wake=src->wake;
 if(entry->wake.used>1){e=retain_effect(frame,2,entry->wake.selector);if(e)return e;}
 e=ssx3_player_particle_acquire(&entry->particles,src->particles,frame->renderer);if(e)return e;
 return capture_ribbons(entry,p,&src->ribbons,frame->renderer);
}
static int capture_live_effects(struct ssx3_player_presentation *frame,struct ssx3_player_presentation_entry *entry,
 const struct ssx3_player *p,const struct ssx3_native_gameplay_state *g)
{
 struct rider_effects effects={0};
 int e=record_effects(&effects,p,g);
 if(!e)e=capture_board_effects(frame,entry,p,&effects);
 ssx3_player_particle_release(&effects.particles);
 ssx3_trail_sample_release(&effects.trail);
 return e;
}
static int presentation_entry(const struct ssx3_player_presentation *frame,unsigned index,
 const struct ssx3_player *p,const struct ssx3_player_manager *m)
{
 if(!frame||index>=frame->count)return EINVAL;
 const struct ssx3_player_presentation_entry *entry=&frame->entries[index];
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(entry->owner);
 if(!p||p->manager_owner!=m||p->scene_lifetime!=entry->owner||p->load_state!=7||
    p->load_reset_pending||p->load_error||entry->rider.override!=(p->pose_override!=0))return ESTALE;
 if(!scene||!scene->ready||scene->pose_pending||scene->physics_history.cut!=entry->cut||
    scene->pose_origin!=entry->pose->origin||memcmp(scene->scale,entry->pose->scale,sizeof scene->scale))return ESTALE;
 if(frame->interval)return scene->pose_snapshot==entry->live_pose?0:ESTALE;
 const struct ssx3_native_physics_stamp *stamp=&scene->physics_history.current.time;
 if(!scene->physics_history.current.pose||stamp->owner!=frame->current.owner||stamp->epoch!=frame->current.epoch||
    stamp->step!=frame->latest.step||stamp->legacy_tick!=frame->latest.legacy_tick||stamp->rate!=frame->current.rate)return ESTALE;
 return 0;
}
struct event_pose_row {
 struct ssx3_game_view_snapshot cameras;
 struct ssx3_menu_physics_pose riders[6];
 uint64_t serial,start_ns,owner,epoch;
 uintptr_t scene[6];
 float basis[16];
 unsigned state,count;
};
struct ssx3_event_history {struct event_pose_row previous,current;};

static void release_event_row(struct event_pose_row *row)
{
 for(unsigned i=0;i<row->count;i++)ssx3_menu_scene_pose_release(&row->riders[i].pose);
 *row=(struct event_pose_row){0};
}
void ssx3_player_event_history_release(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->event_history)return;
 release_event_row(&g->event_history->previous);
 release_event_row(&g->event_history->current);
 free(g->event_history);g->event_history=NULL;
}
static int event_sample(struct ssx3_native_gameplay_state *g,struct ssx3_player_presentation *frame)
{
 uint64_t now=0;int e=ssx3_native_fixed_clock_now(&now);if(e)return e;
 if(!g->event_history){
  if(!frame->source)return ESTALE;
  g->event_history=calloc(1,sizeof *g->event_history);if(!g->event_history)return ENOMEM;
 }
 struct event_pose_row *a=&g->event_history->previous,*b=&g->event_history->current;
 if(frame->source){
  struct event_pose_row next={.cameras=frame->source_cameras,.serial=g->scene_frame.update_serial,
                              .start_ns=now,.state=frame->event_state,.owner=frame->current.owner,.epoch=frame->current.epoch};
  memcpy(next.basis,g->world->render->game_camera_basis,sizeof next.basis);
  for(unsigned i=0;i<frame->count;i++){
   struct ssx3_player_presentation_entry *entry=&frame->entries[i];
   if(!ssx3_menu_scene_pose_retain(entry->pose)){release_event_row(&next);return EOVERFLOW;}
   next.scene[i]=(uintptr_t)entry->owner;
   struct ssx3_menu_physics_pose *row=&next.riders[next.count++];
   row->pose=entry->pose;row->rider=entry->rider;row->cut=entry->cut;
   memcpy(row->scale,entry->pose->scale,sizeof row->scale);
  }
  release_event_row(a);*a=*b;*b=next;
 }
 if(b->serial!=g->scene_frame.update_serial||b->state!=frame->event_state||b->count!=frame->count||now<b->start_ns)return ESTALE;
 if(b->owner!=frame->current.owner||b->epoch!=frame->current.epoch||
    memcmp(b->basis,g->world->render->game_camera_basis,sizeof b->basis))return ESTALE;
 if(!a->count||a->count!=b->count||a->state!=b->state||a->serial+1!=b->serial||
    a->owner!=b->owner||a->epoch!=b->epoch||memcmp(a->basis,b->basis,sizeof b->basis))return 0;
 uint64_t age=now-b->start_ns;
 if(age>=16666667u)return 0;
 float alpha=(float)((double)age*60.0/1000000000.0);
 struct ssx3_game_view_snapshot sampled;
 e=ssx3_game_view_snapshot_blend(&a->cameras,&b->cameras,g->world->render->game_camera_basis,alpha,&sampled);
 if(e==ESTALE)return 0;
 if(e)return e;
 for(unsigned i=0;i<frame->count;i++){
  struct ssx3_menu_physics_pose *old=&a->riders[i],*current=&b->riders[i];
  if(current->pose!=frame->entries[i].live_pose||b->scene[i]!=(uintptr_t)frame->entries[i].owner)return ESTALE;
  if(a->scene[i]!=b->scene[i])return 0;
  if(old->cut!=current->cut||old->pose->origin!=current->pose->origin||
     old->pose->count!=current->pose->count||old->pose->weight_count!=current->pose->weight_count||
     old->rider.override!=current->rider.override||!old->rider.valid||!current->rider.valid||
     memcmp(old->scale,current->scale,sizeof current->scale))return 0;
 }
 for(unsigned i=0;i<frame->count;i++){
  struct ssx3_player_presentation_entry *entry=&frame->entries[i];
  struct ssx3_menu_pose_snapshot *pose=NULL;
  e=ssx3_rider_pose_sample(&a->riders[i].rider,&b->riders[i].rider,alpha,&entry->rider);if(e)return e;
  if(a->riders[i].pose==b->riders[i].pose)continue;
  if(alpha==0.0f){
   pose=a->riders[i].pose;
   if(!ssx3_menu_scene_pose_retain(pose))return EOVERFLOW;
  }else{
   e=ssx3_menu_pose_sample_create(&a->riders[i],&b->riders[i],alpha,&pose);if(e)return e;
  }
  ssx3_menu_scene_pose_release(&entry->pose);entry->pose=pose;
 }
 frame->cameras=sampled;return 0;
}

int ssx3_player_presentation_interval(struct ssx3_native_gameplay_state *g,int source,struct ssx3_player_presentation **out)
{
 if(!g||!out||*out||!g->players||!g->process||!g->world||!g->world->render||!g->views)return EINVAL;
 unsigned state=g->scene_frame.event_state;
 if(state){
  if((state!=3&&state!=6)||g->players->state!=(int)state||g->pause_frame.stack_owned)return EBUSY;
 }else if(source||!g->pause_frame.stack_owned||!(g->process->camera.frame_flags&1u))return EBUSY;
 if((!source&&!g->scene_frame.interval_overlay)||g->pause_restart_inflight||g->replay_restore_active||
    g->replay_restore_damaged||g->module_stop_active)return EBUSY;
 struct ssx3_player_manager *m=g->players;
 if(m->gameplay!=g||m->frame.active||m->contact_dispatching||m->state3_pose_frame.stage||m->state3_pose_frame.executing||
    m->domain_timing.prepared||m->domain_timing.closing||m->domain_timing.input_terminal||
    g->schedule.stage||g->schedule.running||g->schedule.row_active||g->schedule.releasing||g->schedule.aborting||
    g->schedule.error||g->module_runtime_unpublished||g->update_frame.stage||g->simulation_frame.stage||g->scene_frame.stage)return EBUSY;
 struct ssx3_player *roster[6]={0};int32_t count=0;
 int e=draw_roster(m,roster,&count);if(e||!count)return e?e:ENODATA;
 struct ssx3_player_presentation *frame=calloc(1,sizeof *frame+(size_t)count*sizeof *frame->entries);
 if(!frame)return ENOMEM;
 frame->interval=1;frame->source=source;frame->event_state=state;frame->input_row=g->schedule.input_row;frame->renderer=g->world->render->renderer;
 frame->current.owner=m->physics_generation;frame->current.epoch=m->physics_epoch;frame->time.step=m->physics_steps;
 e=ssx3_game_view_snapshot_capture(g->views,&frame->cameras);if(e)goto fail;
 if(!frame->cameras.count){e=ENODATA;goto fail;}
 frame->source_cameras=frame->cameras;
 for(int32_t i=0;i<count;i++){
  struct ssx3_player *p=roster[i];
  if(!p->scene_lifetime||p->manager_owner!=m||p->load_state!=7||p->load_reset_pending||p->load_error){e=ENODATA;goto fail;}
  if(!ssx3_menu_scene_lifetime_retain(p->scene_lifetime)){e=EBUSY;goto fail;}
  struct ssx3_player_presentation_entry *entry=&frame->entries[frame->count++];
  entry->owner=p->scene_lifetime;
  struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(entry->owner);
  if(!scene||!scene->ready||scene->pose_pending||!(entry->pose=ssx3_menu_scene_pose_borrow(scene))){e=EAGAIN;goto fail;}
  entry->live_pose=entry->pose;
  ssx3_player_capture_rider_pose(p,&entry->rider);entry->cut=scene->physics_history.cut;
  e=presentation_entry(frame,(unsigned)i,p,m);if(e)goto fail;
 }
 if(state){e=event_sample(g,frame);if(e)goto fail;}
 for(int32_t i=0;i<count;i++){
  struct ssx3_player *p=roster[i];struct ssx3_player_presentation_entry *entry=&frame->entries[i];
  e=capture_live_effects(frame,entry,p,g);
  if(e)goto fail;
 }
 *out=frame;return 0;
fail:
 ssx3_player_presentation_release(&frame);return e;
}
static void present_after(struct ssx3_native_gameplay_state *g,uint64_t until)
{
 struct ssx3_gameplay_schedule *s=&g->schedule;
 const struct ssx3_player_domain_timing *domain=&g->players->domain_timing;
 if(!s->active||s->presentation_active||domain->owner!=s||s->physics_hz!=90)return;
 s->present_window=(struct ssx3_native_present_window){.owner=domain->generation,.epoch=domain->epoch,
  .origin_ns=domain->clock.origin_ns,.row=s->input_row,.rate=s->frame_limit,.until_ns=until};
}
static int defer_sample(struct ssx3_native_gameplay_state *g,int source,uint64_t deadline,uint64_t *wake,
 const char *reason,int rider)
{
 if(source&&ssx3_frame_profile_enabled())
  ssx3_frame_profile_log("NATIVE_SCENE_UNAVAILABLE cause=%s step=%llu row=%llu history=%u rider=%d\n",
   reason,(unsigned long long)g->schedule.committed,(unsigned long long)g->schedule.input_row,g->schedule.cameras.count,rider);
 if(!source&&g->schedule.active&&g->schedule.physics_hz==90){
  if(deadline){*wake=deadline;present_after(g,deadline);}
  if(ssx3_frame_profile_enabled())ssx3_frame_profile_log("NATIVE_SCENE_DEFER cause=%s step=%llu row=%llu history=%u rider=%d wake_ns=%llu\n",
   reason,(unsigned long long)g->schedule.committed,(unsigned long long)g->schedule.input_row,
   g->schedule.cameras.count,rider,(unsigned long long)*wake);
 }
 return EAGAIN;
}
int ssx3_player_presentation_anchor(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->players)return 0;
 struct ssx3_gameplay_schedule *s=&g->schedule;
 struct ssx3_player_effect_history *h=s->effects;
 const struct ssx3_player_domain_timing *domain=&g->players->domain_timing;
 if(!s->active||s->physics_hz!=90||s->presentation_error||s->suspended||s->aligned||!s->input_row||
    !s->live_step||s->live_step!=s->committed||!s->cameras.count||s->cameras.count>3||
    s->cameras.elapsed[s->cameras.count-1]!=s->live_camera_ns||
    ((__uint128_t)s->live_step*1000000000u+89)/90!=s->live_camera_ns||
    domain->owner!=s||domain->clock.completed!=s->committed||!h)return 0;
 const struct effect_row *row=find_effects(h,s->live_camera_ns);
 if(!row||row->generation!=domain->generation||row->epoch!=domain->epoch)return 0;
 uint64_t now;struct ssx3_native_present_time time;
 if(ssx3_native_fixed_clock_now(&now)||ssx3_native_fixed_clock_frame(&domain->clock,now,s->frame_limit,1,1,s->uncapped,&time))return 0;
 h->owner=domain->generation;h->epoch=domain->epoch;h->slot=time.slot;h->sample_ns=0;
 h->numerator=s->frame_limit;h->denominator=1;h->anchor_row=s->input_row;
 uint64_t deadline;
 if(!ssx3_native_fixed_clock_deadline(&domain->clock,&deadline))
  present_after(g,deadline>time.next_ns?deadline:time.next_ns);
 return 1;
}
static uint64_t rider_sample_time(const struct ssx3_player_effect_history *last,
 const struct ssx3_native_present_time *time,uint64_t owner,uint64_t epoch,uint32_t physics,uint32_t rate,uint32_t denominator)
{
 uint64_t actual=time->elapsed_ns;
 if(physics==90&&rate==90&&denominator==1&&time->step==time->slot&&time->step>=3){
  __uint128_t aligned=((__uint128_t)time->step*1000000000u+89u)/90u;
  if(aligned<=actual)return (uint64_t)aligned;
 }
 if(!last||last->owner!=owner||last->epoch!=epoch||last->numerator!=rate||
    denominator!=1||last->denominator!=1)return actual;
 return ssx3_native_present_sample_ns(time,last->slot,last->sample_ns,physics,rate);
}
int ssx3_player_presentation_acquire(struct ssx3_native_gameplay_state *g,uint32_t numerator,uint32_t denominator,int source,
 struct ssx3_player_presentation **out,uint64_t *wake)
{
 if(!g||!g->constructed||!g->players||!g->views||!g->process||!g->process->callbacks||!out||*out||!wake)return EINVAL;
 *wake=0;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_player_manager *m=g->players;
 const struct ssx3_gameplay_schedule *s=&g->schedule;
 const struct ssx3_player_domain_timing *domain=&m->domain_timing;
 const int regular=s->presentation_active;
 const struct ssx3_native_fixed_clock *clock=regular?&s->presentation_clock:&domain->clock;
 uint64_t generation=regular?m->physics_generation:domain->generation;
 uint64_t epoch=regular?m->physics_epoch:domain->epoch;
 uint64_t deadline;int armed=SSX3_DEADLINE_PHYSICS;
 int e=regular?ssx3_native_fixed_clock_deadline(clock,&deadline):ssx3_gameplay_schedule_deadline(g,&deadline,&armed);if(e)return e;
 if((armed!=SSX3_DEADLINE_PHYSICS&&armed!=SSX3_DEADLINE_REPLAY_STEP&&armed!=SSX3_DEADLINE_REPLAY_ROW)||s->running||s->stage||s->legacy||s->releasing||
    g->scene_frame.stage||g->simulation_frame.stage||g->update_frame.stage||
    g->module_stop_active||g->module_runtime_unpublished||g->pause_restart_inflight||g->replay_restore_active||g->replay_restore_damaged||
    m->frame.active||m->state3_pose_frame.stage||m->state3_pose_frame.executing||m->contact_dispatching||
    domain->prepared||domain->closing||domain->input_terminal)return EBUSY;
 if(domain->error)return domain->error;
 if(s->presentation_error)return s->presentation_error;
 if(!m->constructed||m->gameplay!=g||generation!=m->physics_generation||epoch!=m->physics_epoch||
    clock->numerator!=s->physics_hz||clock->denominator!=1||clock->cancelled||
    clock->completed!=s->committed||s->committed!=m->physics_steps)return ESTALE;
 uint64_t now;e=ssx3_native_fixed_clock_now(&now);if(e)return e;
 struct ssx3_native_present_time time;
 e=ssx3_native_fixed_clock_frame(clock,now,numerator,denominator,source,s->uncapped,&time);
 if(e==EAGAIN){*wake=deadline;return defer_sample(g,source,0,wake,"physics_due",-1);}
 if(e)return e;
 const struct ssx3_player_effect_history *last=s->effects;
 if(!source&&!s->aligned){
  if(!last||!last->anchor_row||last->anchor_row!=s->input_row||last->owner!=generation||last->epoch!=epoch||
     last->numerator!=numerator||last->denominator!=denominator||!s->live_step)return EAGAIN;
  if(time.step<=s->live_step){*wake=deadline;return defer_sample(g,source,deadline,wake,"anchor",-1);}
  if(time.step-s->live_step>2)return EAGAIN;
 }
 *wake=time.next_ns&&time.next_ns<deadline?time.next_ns:deadline;
 if(time.step<2)return defer_sample(g,source,deadline,wake,"startup",-1);
 if(!time.slot)return defer_sample(g,source,0,wake,"slot",-1);
 if(!source&&last&&last->owner==generation&&last->epoch==epoch&&
    last->numerator==numerator&&last->denominator==denominator&&last->slot>=time.slot){
  if(numerator==s->frame_limit&&denominator==1)present_after(g,time.next_ns);
  return defer_sample(g,source,0,wake,"slot",-1);
 }
 struct ssx3_player *roster[6];int32_t count=0;e=draw_roster(m,roster,&count);if(e)return e;
 if(!count)return ENODATA;
 for(int32_t i=0;i<count;i++)if(roster[i]->effect_owner_active)return defer_sample(g,source,deadline,wake,"script",i);
 struct ssx3_game_view_presentation_time sample;
 int rejoining=s->physics_hz==90&&numerator>90&&s->live_step&&time.step>s->live_step&&time.step-s->live_step<=2;
 uint64_t sample_ns=s->uncapped||rejoining?time.elapsed_ns:rider_sample_time(last,&time,generation,epoch,s->physics_hz,numerator,denominator);
 uint64_t view_ns=sample_ns;
 int chase=0,follow=0;
 if(!regular&&!domain->playback&&s->physics_hz==90&&!s->live_step&&numerator>90&&denominator==1&&
    ssx3_game_view_chases_rider(g->views->owned_views[0],roster[0])){
  follow=1;
  const struct ssx3_native_draw_budget *budget=&s->draw_budget;
  uint64_t planned=0;
  if(!s->uncapped&&budget->rate==numerator&&budget->origin_ns==clock->origin_ns&&budget->deadline_ns>=now)
   planned=budget->deadline_ns-clock->origin_ns;
  view_ns=ssx3_game_view_chase_time(&s->cameras,planned?time.elapsed_ns:sample_ns,time.step,numerator,planned,s->uncapped);
  e=ssx3_game_view_history_chase(&s->cameras,view_ns,time.step,&sample);
  if(e&&e!=EAGAIN)return e;
  chase=!e;
 }
 if(!chase)e=ssx3_game_view_history_frame_rate(&s->cameras,view_ns,source,s->physics_hz,time.step,
  s->live_step,s->live_camera_ns,&sample);
 if(e==EAGAIN)return defer_sample(g,source,s->cameras.count<2?deadline:0,wake,"camera",-1);
 if(e)return e;
 const struct effect_row *effects=find_effects(s->effects,sample.source_ns);
 if(!effects||effects->count!=count||effects->generation!=generation||effects->epoch!=epoch)return defer_sample(g,source,0,wake,"effects",-1);
 struct ssx3_player_presentation *frame=calloc(1,sizeof *frame+(size_t)count*sizeof *frame->entries);if(!frame)return ENOMEM;
 frame->source_cameras=s->cameras.frames[s->cameras.count-1];
 frame->cameras=sample.views;frame->grid_alpha=sample.alpha;
 if(!frame->cameras.count){e=ENODATA;goto fail;}
 if(!g->world||!g->world->render){e=ENODATA;goto fail;}
 frame->renderer=g->world->render->renderer;
 frame->input_row=s->input_row;
 frame->source=source;frame->time=time;frame->sample_ns=sample_ns;frame->numerator=numerator;frame->denominator=denominator;
 for(int32_t i=0;i<count;i++){
  struct ssx3_player *p=roster[i];
  if(p->manager_owner!=m||p->load_state!=7||p->load_reset_pending||p->load_error||!p->scene_lifetime){e=ENODATA;goto fail;}
  if(!ssx3_menu_scene_lifetime_retain(p->scene_lifetime)){e=EBUSY;goto fail;}
  struct ssx3_player_presentation_entry *entry=&frame->entries[frame->count++];
  entry->owner=p->scene_lifetime;
  struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(entry->owner);
  if(!scene||!scene->ready||scene->pose_pending){e=EBUSY;goto fail;}
  const struct ssx3_menu_physics_history *history=&scene->physics_history;
  const struct ssx3_menu_physics_pose *a=&history->previous,*b=&history->current;
  if(time.step-sample.step==2){a=&history->older;b=&history->previous;}
  const struct rider_effects *fx=&effects->riders[i];
  int prior=i&&history->recovery_step&&time.step>=history->recovery_step&&
   (__uint128_t)effects->elapsed*s->physics_hz<(__uint128_t)history->recovery_step*1000000000u;
  int independent=i&&(prior||sample.step<history->recovery_step)&&ssx3_game_view_follows_other_rider(g->views->owned_views[0],p);
  const struct ssx3_menu_physics_pose *recovery=independent?ssx3_menu_physics_recovery_pose(history,sample.step):NULL;
  if(!recovery&&(!a->pose||!b->pose||!history->current.pose)){e=defer_sample(g,source,deadline,wake,"pose_pair",i);goto fail;}
  const struct ssx3_native_physics_stamp *latest=&history->current.time;
  if(latest->owner!=generation||latest->epoch!=epoch||latest->step!=time.step||latest->rate!=s->physics_hz||
     (i&&latest->legacy_tick!=frame->latest.legacy_tick)){e=ESTALE;goto fail;}
  entry->cut=history->cut;
  if(recovery){
   if(!ssx3_menu_scene_pose_retain(recovery->pose)){e=EOVERFLOW;goto fail;}
   entry->pose=recovery->pose;entry->rider=recovery->rider;
  }else{
   if(a->time.step!=sample.step||b->time.step!=sample.step+1){e=ESTALE;goto fail;}
   if(!i){frame->previous=a->time;frame->current=b->time;frame->latest=*latest;}
   e=ssx3_rider_pose_sample(&a->rider,&b->rider,sample.alpha,&entry->rider);
   if(e==EAGAIN)e=defer_sample(g,source,deadline,wake,"rider",i);
   if(e)goto fail;
   if(!i&&chase){
    uint64_t base_step=(uint64_t)((__uint128_t)sample.source_ns*s->physics_hz/1000000000u);
    const struct ssx3_menu_physics_pose *base=base_step==sample.step?a:&history->older;
    if(!base->pose||!base->rider.valid||base->time.step!=base_step||base->time.owner!=generation||
       base->time.epoch!=epoch||base->time.rate!=s->physics_hz||base->cut!=entry->cut||
       base->rider.override!=entry->rider.override||
       fx->player!=(uintptr_t)p||fx->scene!=(uintptr_t)entry->owner||fx->cut!=entry->cut||
       a->cut!=entry->cut||b->cut!=entry->cut||fx->board_override!=entry->rider.override){
     e=defer_sample(g,source,deadline,wake,"chase_cut",i);goto fail;
    }
    float target[4];
    ssx3_menu_physics_chase_position(base,a,b,sample.alpha,entry->rider.position,target);
    e=ssx3_game_view_chase_move(&frame->cameras.camera[0],s->cameras.basis,base->rider.position,target);
    if(!e&&ssx3_frame_profile_enabled()&&(b->anchor.rotation_exit||(base!=a&&a->anchor.rotation_exit)))
     ssx3_frame_profile_log("NATIVE_CHASE_LANDING slot=%llu step=%llu base=%llu alpha_ppm=%u pivot=%.3f,%.3f,%.3f\n",
      (unsigned long long)time.slot,(unsigned long long)sample.step,(unsigned long long)base_step,(unsigned)(sample.alpha*1000000.0f),
      entry->rider.position[0]-target[0],entry->rider.position[1]-target[1],entry->rider.position[2]-target[2]);
    if(e)goto fail;
    frame->chase_move=1;
   }
   if(!i&&follow&&last&&s->cameras.count>=2&&frame->cameras.count==1&&!entry->rider.override&&
      a->cut==entry->cut&&b->cut==entry->cut){
    const struct ssx3_game_view *view=g->views->owned_views[0];
    if(!view->flag_480&&!view->flag_449&&!view->avoidance_changed){
     struct ssx3_game_view_chase_draw *next=&frame->chase;
     const struct ssx3_game_view_chase_draw *prior=&last->chase;
     next->step=sample.step;next->alpha=sample.alpha;next->cut=entry->cut;
     next->publication=s->cameras.elapsed[s->cameras.count-1];next->carried=chase;
     next->player=(uintptr_t)p;next->scene=(uintptr_t)entry->owner;
     next->selection=view->controller->active_selection;next->camera=frame->cameras.camera[0];
     ssx3_menu_physics_chase_position(a,a,b,sample.alpha,entry->rider.position,next->position);
     if(last->owner==generation&&last->epoch==epoch&&last->numerator==numerator&&last->denominator==denominator&&
        prior->publication>=s->cameras.elapsed[s->cameras.count-2]){
      float target[4];
      ssx3_menu_physics_chase_position(prior->step==sample.step?a:&history->older,a,b,sample.alpha,entry->rider.position,target);
      e=ssx3_game_view_chase_join(prior,next,s->cameras.basis,target);if(e)goto fail;
      if(next->remaining>0&&ssx3_frame_profile_enabled()){
       const float *raw=frame->cameras.camera[0].position;
       ssx3_frame_profile_log("NATIVE_CHASE_JOIN slot=%llu step=%llu remaining=%.4f raw=%.3f,%.3f,%.3f\n",
        (unsigned long long)time.slot,(unsigned long long)sample.step,next->remaining,raw[0],raw[1],raw[2]);
      }
      frame->cameras.camera[0]=next->camera;
     }
    }
   }
   e=ssx3_menu_scene_physics_sample_acquire(scene,&frame->previous,&frame->current,entry->cut,sample.alpha,&entry->pose);
   if(e==EAGAIN)e=defer_sample(g,source,0,wake,"pose_sample",i);
   if(e)goto fail;
  }
  e=presentation_entry(frame,(unsigned)i,p,m);if(e)goto fail;
  int fresh=independent&&prior&&fx->player==(uintptr_t)p&&fx->scene==(uintptr_t)entry->owner&&
   (fx->cut<entry->cut||(fx->cut==entry->cut&&fx->board_override!=entry->rider.override));
  e=fresh?capture_live_effects(frame,entry,p,g):capture_board_effects(frame,entry,p,fx);
  if(ssx3_frame_profile_enabled()&&(fresh||recovery))
   ssx3_frame_profile_log("NATIVE_RIDER_RECOVERY index=%d step=%llu sample=%llu reset=%llu hold=%d fresh=%d error=%d\n",
    i,(unsigned long long)latest->step,(unsigned long long)sample.step,(unsigned long long)history->recovery_step,
    recovery!=NULL,fresh,e);
  if(e==EAGAIN)e=defer_sample(g,source,0,wake,"board",i);
  if(e)goto fail;
  if(ssx3_frame_profile_enabled()&&m->state==5){
   const float *camera=frame->cameras.camera[0].position,*rider=entry->rider.position;
   ssx3_frame_profile_log("NATIVE_RIDER_SAMPLE epoch=%llu physics=%u source=%u slot=%llu step=%llu alpha_ppm=%u index=%d rider=%.3f,%.3f,%.3f camera=%.3f,%.3f,%.3f\n",
    (unsigned long long)epoch,s->physics_hz,(unsigned)source,(unsigned long long)time.slot,(unsigned long long)sample.step,
    (unsigned)(sample.alpha*1000000.0f),i,rider[0],rider[1],rider[2],camera[0],camera[1],camera[2]);
  }
  if(!i&&ssx3_frame_profile_enabled()&&(a->anchor.submode==5||b->anchor.submode==5||a->settle||b->settle)){
   int32_t board=p->load_prefix.binding.board_root;
   const float *bone=board>=0&&(size_t)board<entry->pose->count&&entry->pose->bones?entry->pose->bones[board]:NULL;
   unsigned hips=b->anchor.hips_index_plus_one;
   if(hips&&hips<=entry->pose->count&&entry->pose->bones&&b->pose->bones){
    const float *raw=b->pose->bones[hips-1]+4,*shown=entry->pose->bones[hips-1]+4;
    ssx3_frame_profile_log("NATIVE_AIR_HIPS slot=%llu step=%llu raw=%.8g,%.8g,%.8g,%.8g shown=%.8g,%.8g,%.8g,%.8g\n",
     (unsigned long long)time.slot,(unsigned long long)b->time.step,raw[0],raw[1],raw[2],raw[3],shown[0],shown[1],shown[2],shown[3]);
   }
   ssx3_frame_profile_log("NATIVE_AIR_SAMPLE epoch=%llu cut=%llu physics=%u source=%u slot=%llu step=%llu alpha_ppm=%u mode=%u clip=%u settle=%u stance=%u trick=%u board=%u xyz=%.9g,%.9g,%.9g quat=%.8g,%.8g,%.8g,%.8g\n",
    (unsigned long long)latest->epoch,(unsigned long long)history->cut,s->physics_hz,(unsigned)source,
    (unsigned long long)time.slot,(unsigned long long)sample.step,(unsigned)(sample.alpha*1000000.0f),
    b->anchor.submode,b->anchor.clip,b->settle,b->anchor.stance,b->anchor.trick_phase,(unsigned)(bone!=NULL),
    bone?bone[0]:0,bone?bone[1]:0,bone?bone[2]:0,bone?bone[4]:0,bone?bone[5]:0,bone?bone[6]:0,bone?bone[7]:0);
  }
 }
 struct ssx3_game_view_snapshot checked;
 e=ssx3_player_presentation_cameras(frame,g,&checked);if(e)goto fail;
 if(!regular&&!rejoining&&!domain->playback&&s->physics_hz==90&&numerator==s->frame_limit&&denominator==1){
  frame->time.next_ns=ssx3_native_present_next_extra(clock->origin_ns,time.next_ns,sample_ns,numerator);
  *wake=frame->time.next_ns&&frame->time.next_ns<deadline?frame->time.next_ns:deadline;
 }
 *out=frame;return 0;
fail:
 ssx3_player_presentation_release(&frame);return e;
}
unsigned ssx3_player_presentation_count(const struct ssx3_player_presentation *frame)
{return frame?frame->count:0;}
void ssx3_player_start_shadows_release(struct ssx3_native_gameplay_state *g)
{
 for(unsigned i=0;i<6;i++)ssx3_renderer_texture_release_reader(&g->start_shadows[i].target);
}
int ssx3_player_start_shadow_matches(const struct ssx3_start_shadow_key *a,const struct ssx3_start_shadow_key *b)
{
 return a&&b&&(a->state==3||a->state==4)&&a->state==b->state&&a->serial==b->serial&&
  a->row==b->row&&a->generation==b->generation&&a->epoch==b->epoch&&a->controller==b->controller&&
  a->player==b->player&&a->scene==b->scene&&a->cut==b->cut&&a->mode==b->mode;
}
struct rider_draw {
 const struct ssx3_player_presentation_entry *entry;
 struct ssx3_quadratic_lighting light;
 struct ssx3_player_shadow shadow;
 struct ssx3_game_texture *hold;
 struct ssx3_start_shadow_key key;
 unsigned visible,pass,reused;
 unsigned char first,second;
 int mode;
};
static int prepare_rider_view(struct rider_draw *draw,struct ssx3_player *p,struct ssx3_native_gameplay_state *g,
 struct ssx3_renderer *r,const float matrix[16],const struct ssx3_player_presentation *frame,unsigned index,int wall)
{
 const struct ssx3_player_presentation_entry *entry=draw->entry;
 const struct ssx3_rider_pose *pose=&entry->rider;
 if(!p->source_flag_84c||p->effect_flag_a87)return 0;
 draw->visible=ssx3_native_box_visibility(pose->minimum,pose->maximum,matrix)!=1;
 if(pose->override&&!draw->visible)draw->visible=ssx3_native_box_visibility(pose->board_min,pose->board_max,matrix)!=1;
 if(!pose->override){
  int blocked=0;int e=ssx3_grid_occlusion_test(g->occlusion,pose->center,&blocked);if(e)return e;
  if(blocked)draw->visible=0;
 }
 if(!draw->visible)return 0;
 int32_t hips=p->load_prefix.binding.hips;
 if(hips<0||(size_t)hips>=entry->pose->count||!entry->pose->bones)return ENODATA;
 int e=lighting_at(p,g,r,entry->pose->bones[hips],&draw->light);if(e)return e;
 draw->pass=model_distance(r,pose->position);
 draw->first=p->physics.effect_vectors.first_enabled||p->effect_mode_360>10;
 draw->second=p->physics.effect_vectors.second_enabled||p->effect_mode_360>10;
 draw->mode=ssx3_player_physics_mode(&p->physics);
 if(p->shadow.renderer!=r||p->shadow.selector<0||p->shadow.selector>=2048||p->shadow.allocation_failure)return ENODATA;
 draw->shadow=p->shadow;
 if(!ssx3_renderer_texture_retain_reader(r,draw->shadow.selector,&draw->hold)||!draw->hold)return ENODATA;
 if(wall&&(index||wall==3)){
  const struct ssx3_start_shadow *saved=&g->start_shadows[index];
  draw->key=(struct ssx3_start_shadow_key){.player=(uintptr_t)p,.scene=(uintptr_t)entry->owner,
   .cut=entry->cut,.row=frame->input_row,.epoch=frame->current.epoch,.generation=frame->current.owner,
   .serial=g->scene_frame.update_serial,.mode=draw->mode,.state=wall,.controller=frame->cameras.controller[0]};
  if(!frame->source&&saved->target==draw->hold&&saved->capture.renderer==r&&
     saved->capture.selector==draw->shadow.selector&&ssx3_player_start_shadow_matches(&saved->key,&draw->key)){
   draw->shadow=saved->capture;draw->reused=1;return 0;
  }
 }
 return ssx3_player_shadow_prepare_pose(&draw->shadow,entry->pose->current,entry->pose->count,
  p->load_prefix.binding.left_foot,p->load_prefix.binding.right_foot,pose->up,g->process->player.shadow_padding_30a458);
}
int ssx3_player_presentation_grid_time(const struct ssx3_player_presentation *frame,struct ssx3_grid_draw_time *out)
{
 if(!frame||!out||frame->interval||!frame->latest.rate||frame->latest.step<=frame->previous.step)return 0;
 *out=(struct ssx3_grid_draw_time){.owner=frame->latest.owner,.epoch=frame->latest.epoch,
  .step=frame->latest.step,.rate=frame->latest.rate,.delay=(unsigned)(frame->latest.step-frame->previous.step),.alpha=frame->grid_alpha};
 return 1;
}
int ssx3_player_presentation_cameras(const struct ssx3_player_presentation *frame,
 struct ssx3_native_gameplay_state *g,struct ssx3_game_view_snapshot *out)
{
 if(!frame||!g||!g->views||!out||!g->world||!g->world->render)return EINVAL;
 if(frame->submitted||frame->error||frame->renderer!=g->world->render->renderer||
    frame->input_row!=g->schedule.input_row||(!frame->interval&&!g->schedule.effects))return ESTALE;
 struct ssx3_game_view_snapshot actual;
 int e=ssx3_game_view_snapshot_capture(g->views,&actual);if(e)return e;
 if(actual.count!=frame->cameras.count)return ESTALE;
 for(unsigned i=0;i<actual.count;i++){
  if(actual.controller[i]!=frame->cameras.controller[i]||
     memcmp(actual.viewport[i],frame->cameras.viewport[i],sizeof actual.viewport[i])||
     memcmp(&actual.camera[i],&frame->source_cameras.camera[i],sizeof actual.camera[i]))return ESTALE;
 }
 *out=frame->cameras;return 0;
}
static int sample_failure(const struct ssx3_player_presentation *frame,unsigned view,const char *stage,int rider,int pass,int error)
{
 fprintf(stderr,"PLAYER_SAMPLE_FAILURE stage=%s error=%d view=%u rider=%d pass=%d source=%u step=%llu pair=%llu/%llu row=%llu\n",
  stage,error,view,rider,pass,frame->source,(unsigned long long)frame->time.step,
  (unsigned long long)frame->previous.step,(unsigned long long)frame->current.step,(unsigned long long)frame->input_row);
 return error;
}
int ssx3_player_presentation_draw_view(struct ssx3_player_presentation *frame,struct ssx3_native_gameplay_state *g)
{
 if(!frame||!g||!g->constructed||!g->players||!g->views||!g->occlusion||!g->process||!g->process->callbacks||
    !g->process->startup||!g->world||!g->world->render)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(frame->error)return frame->error;
 unsigned view=g->views->current_view;
 if(g->views->game!=g||g->views->world!=g->world)return sample_failure(frame,view,"layout",-1,-1,ESTALE);
 struct ssx3_player_manager *m=g->players;
 if(g->pause_restart_inflight||m->contact_dispatching||m->state3_pose_frame.executing||m->domain_timing.prepared||m->domain_timing.closing||m->domain_timing.input_terminal)return EBUSY;
 if(frame->interval){
  if(!frame->source&&!g->scene_frame.interval_overlay)return EBUSY;
  if(frame->event_state){
   if(frame->event_state!=g->scene_frame.event_state||m->state!=(int)frame->event_state||g->pause_frame.stack_owned)return ESTALE;
  }else if(!g->pause_frame.stack_owned||!(g->process->camera.frame_flags&1u))return EBUSY;
 }
 if((!frame->interval&&((!g->schedule.active&&!g->schedule.presentation_active)||g->schedule.suspended))||
    g->schedule.stage||g->schedule.running||g->schedule.row_active||
    g->schedule.releasing||g->schedule.aborting||g->schedule.error||m->frame.active||m->state3_pose_frame.stage||
    g->module_stop_active||g->module_runtime_unpublished||g->replay_restore_active||g->replay_restore_damaged||
    g->update_frame.stage||g->simulation_frame.stage||g->scene_frame.stage)return EBUSY;
 if(g->schedule.input_row!=frame->input_row||m->gameplay!=g||m->physics_generation!=frame->current.owner||
    m->physics_epoch!=frame->current.epoch||m->physics_steps!=frame->time.step||
    (!frame->interval&&(!g->schedule.effects||!g->schedule.cameras.count||g->schedule.committed!=frame->time.step||
     (!g->schedule.presentation_active&&m->domain_timing.owner!=&g->schedule))))return sample_failure(frame,view,"schedule",-1,-1,ESTALE);
 struct ssx3_renderer_process *rp=g->process->startup->renderer_process;
 if(!rp||!rp->initialized||!rp->renderer)return ENODATA;
 struct ssx3_renderer *r=&rp->renderer->renderer;
 if(r!=frame->renderer||r!=g->world->render->renderer||!r->camera_matrix||!r->camera||!r->current_draw_state||r->owner!=rp->renderer||r->native_error)return ENODATA;
 if(view>=frame->cameras.count||view!=r->current_view||frame->submitted!=((1u<<view)-1u))return EBUSY;
 if(frame->submitted&&frame->cycle!=r->frame_sequence)return sample_failure(frame,view,"cycle",-1,-1,ESTALE);
 struct ssx3_game_view_snapshot cameras;int e=ssx3_game_view_snapshot_capture(g->views,&cameras);if(e)return e;
 if(cameras.count!=frame->cameras.count||cameras.controller[view]!=frame->cameras.controller[view]||
    memcmp(cameras.viewport[view],frame->cameras.viewport[view],sizeof cameras.viewport[view])||
    memcmp(&cameras.camera[view],&frame->source_cameras.camera[view],sizeof cameras.camera[view]))return sample_failure(frame,view,"camera",-1,-1,ESTALE);
 struct ssx3_player *roster[6]={0};int32_t count=0;e=draw_roster(m,roster,&count);if(e)return e;
 const unsigned riders=(unsigned)count;
 if(!riders||riders>6||riders!=frame->count)return sample_failure(frame,view,"roster",-1,-1,ESTALE);
 float matrix[16];memcpy(matrix,r->first_transform,sizeof matrix);ssx3_native_matrix_multiply(matrix,r->camera_matrix);
 if(frame->source){e=mark_frames(m,r);if(e)return e;}
 int wall=0;
 if(riders>1&&m->human_count==1&&frame->cameras.count==1&&!g->pause_frame.stack_owned&&
    ((m->state==3&&frame->interval&&frame->event_state==3)||(m->state==4&&!frame->interval)))wall=m->state;
 struct rider_draw draws[6]={0};const char *stage="entry";int rider=-1,particle=-1;
 for(unsigned i=0;i<riders;i++){
  stage="entry";rider=(int)i;
  e=presentation_entry(frame,i,roster[i],m);if(e)goto done;
  draws[i].entry=&frame->entries[i];
  stage="visibility";
  e=prepare_rider_view(&draws[i],roster[i],g,r,matrix,frame,i,wall);if(e)goto done;
  if(frame->source){
   roster[i]->effect_draw_visible=draws[i].visible;
   if(draws[i].visible){
    roster[i]->draw_lighting=draws[i].light;
    roster[i]->effect_distance_class=draws[i].pass;
   }
  }
  if(draws[i].visible&&frame->targets[i]&&(frame->targets[i]!=draws[i].hold||
     draws[i].shadow.selector!=frame->captures[i].selector)){stage="shadow_target";e=ESTALE;goto done;}
 }
 if(frame->source)profile_intro(m,r,roster,count);
 unsigned reused=0;
 for(unsigned i=0;i<riders;i++)if(draws[i].visible){
  struct rider_draw *d=&draws[i];
  stage="model";rider=(int)i;
  e=model_submit(r,d->entry->owner,d->entry->pose,&d->light,g->process->player.draw_parameter_315ca0,d->pass,d->first,d->second,frame->source?roster[i]:NULL);
  if(e)goto failed;
  if(frame->source&&(!view||roster[i]->effect_draw_suppressed))roster[i]->effect_draw_suppressed=d->pass==2;
 }
 for(unsigned i=0;i<riders;i++)if(draws[i].visible){
  struct rider_draw *d=&draws[i];
  stage="shadow";rider=(int)i;
  if(!frame->targets[i]){
   if(d->reused)++reused;
   else {
    ssx3_renderer_texture_release_reader(&g->start_shadows[i].target);
    e=shadow_capture(rp,&d->shadow,d->entry->owner,d->entry->pose,d->mode);if(e)goto failed;
   }
   frame->targets[i]=d->hold;d->hold=NULL;
   frame->captures[i]=d->shadow;
  }
  if(frame->source&&!roster[i]->frame_flag_a64){
   roster[i]->shadow=frame->captures[i];roster[i]->frame_flag_a64=1;
  }
  e=shadow_publish(&frame->captures[i],r);if(e)goto failed;
 }
 for(unsigned i=0;i<riders;i++){
  stage="trail";rider=(int)i;
  if(frame->source){
   if(!r->effect_assets||r->effect_assets->trail_selector_index<0||r->effect_assets->trail_selector_index>=SSX3_EFFECT_ASSET_COUNT){e=ERANGE;goto failed;}
   struct ssx3_player_board_trail_draw_inputs trail;trail_parameters(g,r,&trail);
   struct ssx3_player_board_trail_indices indices;
   e=ssx3_player_board_trail_advance(&roster[i]->physics.effects.board_trail,r,&trail,&indices);if(e)goto failed;
  }
  e=ssx3_trail_sample_draw(frame->entries[i].trail,r,&rp->renderer->commands);if(e)goto failed;
 }
 for(unsigned i=0;i<riders;i++){
  stage="pulse";rider=(int)i;
  e=ssx3_pulse_sample_draw(&frame->entries[i].pulse,view,r,&rp->renderer->commands);if(e)goto failed;
 }
 for(unsigned i=0;i<riders;i++){
  stage="wake";rider=(int)i;
  e=ssx3_wake_sample_draw(&frame->entries[i].wake,r,&rp->renderer->commands);if(e)goto failed;
 }
 for(unsigned i=0;i<riders;i++){
  const struct ssx3_player_presentation_entry *entry=&frame->entries[i];
  stage="air";rider=(int)i;
  e=ssx3_air_sample_draw(&entry->air,entry->selectors[0],r,&rp->renderer->commands);if(e)goto failed;
 }
 for(unsigned i=0;i<riders;i++){
  const struct ssx3_player_presentation_entry *entry=&frame->entries[i];
  stage="boost";rider=(int)i;
  e=ssx3_boost_sample_draw(&entry->boost,entry->selectors[1],r,&rp->renderer->commands);if(e)goto failed;
 }
 for(unsigned i=0;i<riders;i++){
  const struct ssx3_player_presentation_entry *entry=&frame->entries[i];
  stage="planes";rider=(int)i;
  if(entry->planes.count<=1)continue;
  if(!r->effect_assets||entry->selectors[2]!=(int16_t)(uint16_t)r->effect_assets->selectors[62]){e=ESTALE;goto failed;}
  e=ssx3_player_air_planes_draw(&entry->planes,r,&rp->renderer->commands);if(e)goto failed;
 }
 for(unsigned pass=0;pass<SSX3_PASS_COUNT;pass++)for(unsigned i=0;i<riders;i++){
  const struct ssx3_player_presentation_entry *entry=&frame->entries[i];
  stage="particle";rider=(int)i;particle=(int)pass;
  if(frame->source){e=ssx3_player_particle_advance(roster[i],pass,r,&modes);if(e)goto failed;}
  e=ssx3_player_particle_submit(&entry->particles,pass,view,draws[i].visible,entry->pose,r,&rp->renderer->commands,&modes);
  if(e)goto failed;
 }
 frame->cycle=r->frame_sequence;frame->submitted|=1u<<view;
 if(view+1==frame->cameras.count){
  if(wall&&frame->source){
   for(unsigned i=wall==3?0u:1u;i<riders;i++)if(frame->targets[i]){
    g->start_shadows[i]=(struct ssx3_start_shadow){
     .target=frame->targets[i],.capture=frame->captures[i],.key=draws[i].key};
    frame->targets[i]=NULL;
   }
  }else if(wall&&ssx3_frame_profile_enabled())ssx3_frame_profile_log("NATIVE_%s_SHADOWS row=%llu serial=%llu riders=%u reused=%u\n",
    wall==3?"INTRO":"COUNTDOWN",(unsigned long long)frame->input_row,(unsigned long long)g->scene_frame.update_serial,riders,reused);
  if(frame->interval){release_view_targets(frame);goto done;}
  if(ssx3_frame_profile_enabled()&&frame->current.rate==90&&!m->domain_timing.playback)
   ssx3_frame_profile_log("NATIVE_POSE_DRAW monotonic_ns=%llu renderer=%llu cycle=%u owner=%llu epoch=%llu step=%llu next_step=%llu latest=%llu alpha_ppm=%u source=%u chase_move=%u\n",
    (unsigned long long)ssx3_frame_profile_clock(CLOCK_MONOTONIC),(unsigned long long)(uintptr_t)r,frame->cycle,
    (unsigned long long)frame->current.owner,(unsigned long long)frame->current.epoch,
    (unsigned long long)frame->previous.step,(unsigned long long)frame->current.step,(unsigned long long)frame->latest.step,
    (unsigned)(frame->grid_alpha*1000000.0f),frame->source,frame->chase_move);
  struct ssx3_player_effect_history *last=g->schedule.effects;
  last->chase=frame->chase;
  last->owner=frame->current.owner;last->epoch=frame->current.epoch;
  last->numerator=frame->numerator;last->denominator=frame->denominator;last->slot=frame->time.slot;last->sample_ns=frame->sample_ns;
  if(frame->numerator==g->schedule.frame_limit&&frame->denominator==1){
   g->schedule.presented_step=frame->time.step;
   present_after(g,frame->time.next_ns);
  }
  release_view_targets(frame);
 }
 goto done;
failed:
 frame->error=e;release_view_targets(frame);
done:
 if(e)sample_failure(frame,view,stage,rider,particle,e);
 for(unsigned i=0;i<riders;i++)ssx3_renderer_texture_release_reader(&draws[i].hold);
 return e;
}
