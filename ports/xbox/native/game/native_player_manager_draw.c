#include "native_player_presentation.h"
#include "native_menu_scene_pose.h"
#include "native_process_callbacks.h"
#include "native_game_loop.h"
#include "native_player_manager.h"
#include "native_player_script_lifecycle.h"
#include "native_player_lifecycle.h"
#include "native_gameplay_course_input.h"
#include "native_player_owner.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_world.h"
#include "native_grid_occlusion_volume.h"
#include "native_renderer_owner.h"
#include "native_renderer_internal.h"
#include "native_renderer_matrix.h"
#include "native_renderer_numeric.h"
#include "native_player_effect_process.h"
#include "native_player_effect_lighting.h"
#include "native_menu_scene_lifetime.h"
#include "native_menu_lighting.h"
#include "native_menu_particles.h"
#include "native_menu_scene_draw.h"
#include "native_clear_producer.h"
#include "native_texture_table.h"
#include "native_renderer_process.h"
#include "native_process_startup.h"
#include "native_view_matrix_stack.h"
#include <stdlib.h>
#include "native_game_process_context.h"
#include "native_game_view_layout.h"
#include "native_scene_light_accumulate.h"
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
static int draw_lighting(struct ssx3_player *p,struct ssx3_native_gameplay_state *g,struct ssx3_renderer *r)
{
 if(!g->effect_settings||p->selection_index<0||p->selection_index>=8||!p->scene_lifetime)return ENODATA;
 struct ssx3_player_effect_process_record *record=&g->effect_settings->records[p->selection_index];
 struct ssx3_player_effect_setting *setting=record->settings[7];if(!setting||setting->kind!=11)return ENODATA;
 struct ssx3_menu_scene_lifetime *loan=p->scene_lifetime;if(!ssx3_menu_scene_lifetime_retain(loan))return EBUSY;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(loan);int e=0;
 int32_t hips=p->load_prefix.binding.hips;
 if(!scene||hips<0||(size_t)hips>=scene->pose_count||!scene->bone_transforms){e=ENODATA;goto done;}
 p->draw_lighting=record->lighting;
 const float *point=scene->bone_transforms[hips];
 if(!ssx3_menu_lighting_add_camera_direction(r,&p->draw_lighting,point,setting->lighting.current.weight[1],&g->world->render->menu_directional_intensity)){e=EIO;goto done;}
 for(unsigned i=0;i<8;i++)if(p->load_prefix.lights[i])ssx3_scene_light_apply(&p->draw_lighting,p->load_prefix.lights[i],point);
 e=ssx3_player_effect_vectors_apply_lighting(&p->physics.effect_vectors,&p->draw_lighting);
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
static int shadow_prefix(struct ssx3_player *p,struct ssx3_native_gameplay_state *g)
{
 if(!p->effect_draw_visible)return 0;
 if(p->frame_flag_a64)return p->shadow.draw_prepared?0:ENODATA;
 if(!p->scene_lifetime)return ENODATA;
 struct ssx3_menu_scene_lifetime *loan=p->scene_lifetime;if(!ssx3_menu_scene_lifetime_retain(loan))return EBUSY;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(loan);int error=0;
 int32_t right=p->load_prefix.binding.right_foot,left=p->load_prefix.binding.left_foot;
 if(!scene||right<0||left<0||(size_t)right>=scene->pose_count||(size_t)left>=scene->pose_count||!scene->pose_current){error=ENODATA;goto done;}
 p->frame_flag_a64=1;p->shadow.draw_prepared=0;
 float center[4];__m128 l=_mm_loadu_ps(scene->pose_current[left]+12),r=_mm_loadu_ps(scene->pose_current[right]+12);
 _mm_storeu_ps(center,_mm_mul_ps(_mm_add_ps(l,r),_mm_set1_ps(0.5f)));
 struct ssx3_player_shadow *shadow=&p->shadow;
 shadow_normalize(shadow->draw_direction,p->transform+8);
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
 if(!ssx3_native_pc24_transform(transformed,origin,shadow->draw_basis)){error=EIO;goto done;}
 shadow->draw_basis[3]=ssx3_native_original_negate_f32(transformed[0]);
 shadow->draw_basis[7]=ssx3_native_original_negate_f32(transformed[1]);
 shadow->draw_basis[11]=ssx3_native_original_negate_f32(transformed[2]);
 float minimum[3]={0x1.fffffep+127f,0x1.fffffep+127f,0x1.fffffep+127f};
 float maximum[3]={-0x1.fffffep+127f,-0x1.fffffep+127f,-0x1.fffffep+127f};
 for(unsigned i=0;i<6;i++){
  int32_t index=shadow->bone_indices[i];if(index<0||(size_t)index>=scene->pose_count){error=ENODATA;goto done;}
  if(!ssx3_native_pc24_transform(transformed,scene->pose_current[index]+12,shadow->draw_basis)){error=EIO;goto done;}
  for(unsigned axis=0;axis<3;axis++){
   if(ssx3_native_original_compare_f32(transformed[axis],minimum[axis])==SSX3_NUM_LESS)minimum[axis]=transformed[axis];
   if(ssx3_native_original_compare_f32(transformed[axis],maximum[axis])==SSX3_NUM_GREATER)maximum[axis]=transformed[axis];
  }
 }
 float padding=g->process->player.shadow_padding_30a458;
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
 uint32_t z_bits=0x3a2ed229u,w_bits=0xbf8015dau;memcpy(&matrix[10],&z_bits,4);memcpy(&matrix[11],&w_bits,4);matrix[15]=1.0f;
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
done:
 ssx3_menu_scene_lifetime_release(&loan);return error;
}
void ssx3_player_shadow_reset_view(struct ssx3_renderer *r)
{
 if(!r)return;
 if(r->target_slots==r->owned_target_slots)for(size_t i=0;i<r->target_slot_count;i++)ssx3_renderer_texture_release_reader(&r->target_slots[i].target_hold);
 r->target_slot_count=0;
}
static int shadow_publish(struct ssx3_player_shadow *shadow,struct ssx3_renderer *r)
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
static int shadow_draw(struct ssx3_player *p,struct ssx3_native_gameplay_state *g,struct ssx3_renderer *r)
{
 if(!p->effect_draw_visible)return 0;
 if(!g->process||!g->process->startup||!g->process->startup->renderer_process)return ENODATA;
 struct ssx3_renderer_process *rp=g->process->startup->renderer_process;
 if(!rp->renderer||&rp->renderer->renderer!=r||!ssx3_renderer_state_scope_available(r))return ENODATA;
 if(!p->frame_flag_a64){
  int e=shadow_prefix(p,g);if(e)return e;
  struct ssx3_render_state *saved=r->current_draw_state;saved[1]=saved[0];r->current_draw_state=saved+1;
  struct ssx3_render_state *state=r->current_draw_state;
  state->sort_mode=(state->sort_mode&0x03ffffffu)|0x04000000u;
  state->raster=(state->raster&0xfff3ffffu)|0x100000u;state->raster&=0xfffe7fffu;
  state->raster=(state->raster&0xffff8a7fu)|0xa00u;state->raster|=0x20000u;
  state->raster=(state->raster&0xffffff87u)|4u;
  int pushed=ssx3_renderer_view_stack_push(r,&rp->view),target=0;
  if(!pushed){r->current_draw_state=saved;return EBUSY;}
  if(!ssx3_native_produce_texture_target(r,&rp->renderer->commands,p->shadow.selector,1)){e=r->native_error?r->native_error:EIO;goto cleanup;}
  target=1;float clear[4]={0,0,0,0};
  if(!ssx3_native_produce_clear(r,&rp->renderer->commands,clear)){e=r->native_error?r->native_error:EIO;goto cleanup;}
  if(!ssx3_renderer_view_stack_set(r,&rp->view,p->shadow.draw_capture)){e=EIO;goto cleanup;}
  float shade=ssx3_player_physics_mode(&p->physics)?0.3f:0.0f;
  float first[4]={1.0f,shade,shade,shade},second[4]={1.0f,0,0,0};
  ssx3_menu_scene_draw_secondary(p->scene_lifetime,r,&rp->renderer->commands,3,first,second);
  if(r->native_error){e=EIO;goto cleanup;}
  if(!ssx3_native_produce_default_target(r,&rp->renderer->commands)){e=r->native_error?r->native_error:EIO;goto cleanup;}
  target=0;
cleanup:
  if(target){ssx3_renderer_restore_saved_state(r,&r->previous_saved_render_state);ssx3_renderer_pop_camera(r);r->target_sort_id=-1;}
  if(!ssx3_renderer_view_stack_pop(r,&rp->view)&&!e)e=EIO;
  r->current_draw_state=saved;if(e)return e;
 }
 return shadow_publish(&p->shadow,r);
}
static float source_tangent(float value)
{
 float result;
 __asm__ volatile("flds %1; fptan; fstp %%st(0); fstps %0":"=m"(result):"m"(value):"st");
 return result;
}
static int draw_model_prefix(struct ssx3_player *p,struct ssx3_native_gameplay_state *g,struct ssx3_renderer *r)
{
 if(!p->effect_draw_visible)return 0;
 if(!r->camera||!r->current_draw_state||!r->owner||!g->process||!g->views||!p->scene_lifetime)return ENODATA;
 unsigned char first=p->physics.effect_vectors.first_enabled||p->effect_mode_360>10;
 unsigned char second=p->physics.effect_vectors.second_enabled||p->effect_mode_360>10;
 float transformed[4];ssx3_native_project_vector(transformed,p->motion.position,r->camera_matrix);
 float tangent=source_tangent(r->camera->raw_field_of_view);
 float distance=ssx3_native_original_mul_f32(transformed[2],tangent);
 distance=ssx3_native_original_mul_f32(distance,0x1.47ae14p-7f);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(distance,6.0f);
 if(order==SSX3_NUM_LESS)p->effect_distance_class=0;
 else {order=ssx3_native_original_compare_f32(distance,10.0f);p->effect_distance_class=order==SSX3_NUM_LESS?1:2;}
 ssx3_renderer_set_mesh_lighting(r,&p->draw_lighting);
 r->current_draw_state->raster=(r->current_draw_state->raster&0xffffff97u)|0x14u;
 int32_t bank=r->frame_number%2;if(bank<0)return ERANGE;
 unsigned slot=ssx3_renderer_select_state_snapshot(r);if(r->native_error||slot>=32)return EIO;
 r->player_draw_parameters[bank][slot]=g->process->player.draw_parameter_315ca0;
 ssx3_player_script_pose_trace("draw",p,NULL);
 ssx3_menu_scene_draw(p->scene_lifetime,r,&r->owner->commands,(unsigned)p->effect_distance_class,second,first);
 if(r->native_error){r->player_draw_parameters[bank][slot]=0;return EIO;}
 slot=ssx3_renderer_select_state_snapshot(r);if(r->native_error||slot>=32)return EIO;
 r->player_draw_parameters[bank][slot]=0;
 if(!g->views->current_view||p->effect_draw_suppressed)
  p->effect_draw_suppressed=p->effect_distance_class==2;
 return 0;
}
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
int ssx3_player_manager_draw(struct ssx3_player_manager *m)
{
 if(!m||!m->constructed||!m->gameplay||!m->gameplay->world||!m->gameplay->world->render||!m->gameplay->occlusion)return EINVAL;
 struct ssx3_native_gameplay_state *g=m->gameplay;struct ssx3_renderer *r=g->world->render->renderer;
 if(!r||!r->camera_matrix||!r->camera||!r->current_draw_state)return ENODATA;
 if(m->player_count<0||m->player_count>6)return ERANGE;
 for(int32_t i=0;i<m->player_count;i++){
  struct ssx3_player *p=m->players[i];if(!p)return ENODATA;
  if(!p->source_flag_84c&&p->source_frame_850==-1){uint32_t bits=(uint32_t)r->frame_number+4u;memcpy(&p->source_frame_850,&bits,4);}
 }
 struct ssx3_player *roster[6];int32_t count=0;int roster_error=draw_roster(m,roster,&count);if(roster_error)return roster_error;
 float matrix[16];memcpy(matrix,r->first_transform,sizeof matrix);ssx3_native_matrix_multiply(matrix,r->camera_matrix);
 for(int32_t i=0;i<count;i++){
  if(!roster[i])return ENODATA;int e=visibility(roster[i],g,matrix);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=visibility index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}
 }
 for(int32_t i=0;i<count;i++)if(roster[i]->effect_draw_visible){
  int e=draw_lighting(roster[i],g,r);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=lighting index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}
 }
 for(int32_t i=0;i<count;i++){int e=draw_model_prefix(roster[i],g,r);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=model index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}
 for(int32_t i=0;i<count;i++){int e=shadow_draw(roster[i],g,r);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=shadow index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}
 if(!g->process||!r->effect_assets)return ENODATA;
 if(r->effect_assets->trail_selector_index<0||r->effect_assets->trail_selector_index>=SSX3_EFFECT_ASSET_COUNT)return ERANGE;
 struct ssx3_player_board_trail_draw_inputs trail={.disabled=g->process->player.trail_disabled_378c28,
  .fade_count=g->world->render->player_effects_tuning.trail.fade_count,.history_limit=g->world->render->player_effects_tuning.trail.history_limit,
  .pass_parameter=g->world->render->player_effects_tuning.trail.draw_parameter,
  .texture_selector=(int16_t)(uint16_t)r->effect_assets->selectors[r->effect_assets->trail_selector_index]};
 for(int32_t i=0;i<count;i++){int e=ssx3_player_board_trail_draw(&roster[i]->physics.effects.board_trail,r,&r->owner->commands,&trail);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=trail index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];int e=ssx3_player_color_pulse_draw(&p->physics.effects.pulse,p,g,NULL,r,&r->owner->commands);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=pulse index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}
 if(!g->process||!r->effect_assets)return ENODATA;
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];int e=ssx3_player_board_wake_draw(&p->physics.effects.board_wake,r,&r->owner->commands,&g->process->player.wake_disabled_378c38,&r->effect_assets->selectors[56]);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=wake index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];int e=ssx3_player_air_draw(&p->physics.effects.air,p,r,&r->owner->commands,&g->world->render->player_effects_tuning.air);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=air index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];int e=ssx3_player_speed_boost_draw(&p->physics.effects.boost,p,&g->world->render->player_effects_tuning.boost,r,&r->owner->commands);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=boost index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}
 for(int32_t i=0;i<count;i++){int e=ssx3_player_air_planes_draw(&roster[i]->physics.effects.planes,r,&r->owner->commands);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=planes index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}
 static const uint32_t mode_values[7]={7,5,9,1,1,1,UINT32_MAX};const struct ssx3_menu_particle_modes modes={mode_values,7};
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];if(p->effect_draw_visible){int e=ssx3_player_spark_draw(&p->physics.effects.spark,&g->world->render->player_effects_tuning.spark,r,&r->owner->commands,&modes);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=spark index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}}
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];if(p->effect_draw_visible){int e=ssx3_player_anger_draw(&p->physics.effects.anger,p,g,r,&r->owner->commands);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=anger index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,p->effect_draw_visible,r->frame_number,r->native_error);return e;}}}
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];if(p->effect_draw_visible){int e=ssx3_player_spray_draw(&p->physics.effects.spray,p,r,&r->owner->commands,&modes);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=spray index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}}
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];if(p->effect_draw_visible){int e=ssx3_player_forearm_glow_draw(&p->physics.effects.glow,r,&r->owner->commands);if(e){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=glow index=%d error=%d view=%u visible=%u frame=%d native=%d\n",i,e,g->views->current_view,roster[i]->effect_draw_visible,r->frame_number,r->native_error);return e;}}}
 for(int32_t i=0;i<count;i++){struct ssx3_player *p=roster[i];if(!p->attached_effects.collection)return ENODATA;ssx3_menu_particles_draw(p->attached_effects.collection,r,&r->owner->commands,&modes);if(r->native_error){fprintf(stderr,"PLAYER_DRAW_FAILURE stage=attached index=%d error=%d view=%u visible=%u frame=%d\n",i,r->native_error,g->views->current_view,p->effect_draw_visible,r->frame_number);return r->native_error;}}
 return 0;
}
struct ssx3_player_presentation_entry {
 struct ssx3_menu_scene_lifetime *owner;
 struct ssx3_menu_pose_snapshot *pose;
 uint64_t cut;
};
struct ssx3_player_presentation {
 struct ssx3_native_present_time time;
 uint32_t numerator,denominator;
 struct ssx3_native_physics_stamp previous,current;
 unsigned count;
 struct ssx3_player_presentation_entry entries[6];
};
void ssx3_player_presentation_release(struct ssx3_player_presentation **slot)
{
 if(!slot||!*slot)return;
 struct ssx3_player_presentation *frame=*slot;*slot=NULL;
 while(frame->count){
  struct ssx3_player_presentation_entry *entry=&frame->entries[--frame->count];
  ssx3_menu_scene_pose_release(&entry->pose);
  ssx3_menu_scene_lifetime_release(&entry->owner);
 }
 free(frame);
}
int ssx3_player_presentation_acquire(struct ssx3_native_gameplay_state *g,uint32_t numerator,uint32_t denominator,
 const struct ssx3_player_presentation *last,struct ssx3_player_presentation **out,uint64_t *wake)
{
 if(!g||!g->constructed||!g->players||!g->process||!g->process->callbacks||!out||*out||!wake)return EINVAL;
 *wake=0;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_player_manager *m=g->players;
 const struct ssx3_gameplay_schedule *s=&g->schedule;
 const struct ssx3_player_domain_timing *domain=&m->domain_timing;
 uint64_t deadline;int armed;
 int e=ssx3_gameplay_schedule_deadline(g,&deadline,&armed);if(e)return e;
 if(armed!=SSX3_DEADLINE_PHYSICS||s->running||s->stage||s->legacy||s->releasing||
    g->scene_frame.stage||g->simulation_frame.stage||g->update_frame.stage||
    g->module_stop_active||g->module_runtime_unpublished||g->pause_restart_inflight||g->replay_restore_active||g->replay_restore_damaged||
    m->frame.active||m->state3_pose_frame.stage||m->state3_pose_frame.executing||m->contact_dispatching||
    domain->prepared||domain->closing||domain->input_terminal)return EBUSY;
 if(domain->error)return domain->error;
 if(!m->constructed||m->gameplay!=g||domain->generation!=m->physics_generation||domain->epoch!=m->physics_epoch||
    domain->clock.numerator!=90||domain->clock.denominator!=1||domain->clock.cancelled||
    domain->clock.completed!=s->committed||s->committed!=m->physics_steps)return ESTALE;
 uint64_t now;e=ssx3_native_fixed_clock_now(&now);if(e)return e;
 struct ssx3_native_present_time time;
 e=ssx3_native_fixed_clock_presentation(&domain->clock,now,numerator,denominator,&time);
 if(e){if(e==EAGAIN)*wake=deadline;return e;}
 *wake=time.next_ns<deadline?time.next_ns:deadline;
 if(time.step<2||!time.slot)return EAGAIN;
 if(last&&last->current.owner==domain->generation&&last->current.epoch==domain->epoch&&
    last->numerator==numerator&&last->denominator==denominator&&last->time.slot>=time.slot)return EAGAIN;
 struct ssx3_player *roster[6];int32_t count=0;e=draw_roster(m,roster,&count);if(e)return e;
 if(!count)return ENODATA;
 struct ssx3_player_presentation *frame=calloc(1,sizeof *frame);if(!frame)return ENOMEM;
 frame->time=time;frame->numerator=numerator;frame->denominator=denominator;
 for(int32_t i=0;i<count;i++){
  struct ssx3_player *p=roster[i];
  if(p->manager_owner!=m||p->load_state!=7||p->load_reset_pending||p->load_error||!p->scene_lifetime){e=ENODATA;goto fail;}
  if(!ssx3_menu_scene_lifetime_retain(p->scene_lifetime)){e=EBUSY;goto fail;}
  struct ssx3_player_presentation_entry *entry=&frame->entries[frame->count++];
  entry->owner=p->scene_lifetime;
  struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(entry->owner);
  if(!scene||!scene->ready||scene->pose_pending){e=EBUSY;goto fail;}
  const struct ssx3_menu_physics_history *history=&scene->physics_history;
  if(!history->previous.pose||!history->current.pose){e=EAGAIN;goto fail;}
  if(!i){
   frame->previous=history->previous.time;frame->current=history->current.time;
   if(frame->current.owner!=domain->generation||frame->current.epoch!=domain->epoch||
      frame->current.step!=time.step||frame->current.rate!=90){e=ESTALE;goto fail;}
  }
  entry->cut=history->cut;
  e=ssx3_menu_scene_physics_sample_acquire(scene,&frame->previous,&frame->current,entry->cut,time.alpha,&entry->pose);
  if(e)goto fail;
 }
 *out=frame;return 0;
fail:
 ssx3_player_presentation_release(&frame);return e;
}
unsigned ssx3_player_presentation_count(const struct ssx3_player_presentation *frame)
{return frame?frame->count:0;}
static int presentation_entry(const struct ssx3_player_presentation *frame,unsigned index,
 const struct ssx3_player_presentation_entry **out)
{
 if(!frame||index>=frame->count)return EINVAL;
 const struct ssx3_player_presentation_entry *entry=&frame->entries[index];
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(entry->owner);
 if(!scene||!scene->ready||scene->pose_pending||scene->physics_history.cut!=entry->cut||
    scene->pose_origin!=entry->pose->origin||memcmp(scene->scale,entry->pose->scale,sizeof scene->scale))return ESTALE;
 const struct ssx3_native_physics_stamp *stamp=&scene->physics_history.current.time;
 if(!scene->physics_history.current.pose||stamp->owner!=frame->current.owner||stamp->epoch!=frame->current.epoch||
    stamp->step!=frame->current.step||stamp->legacy_tick!=frame->current.legacy_tick||stamp->rate!=frame->current.rate)return ESTALE;
 *out=entry;return 0;
}
int ssx3_player_presentation_model(const struct ssx3_player_presentation *frame,unsigned index,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,unsigned pass,unsigned char type2,unsigned char other)
{
 if(!r||!banks||pass>=3)return EINVAL;
 const struct ssx3_player_presentation_entry *entry;
 int e=presentation_entry(frame,index,&entry);if(e)return e;
 ssx3_menu_scene_draw_pose(entry->owner,r,banks,pass,type2,other,entry->pose);
 return r->native_error?EIO:0;
}
int ssx3_player_presentation_shadow(const struct ssx3_player_presentation *frame,unsigned index,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const float first[4],const float second[4])
{
 if(!r||!banks||!first||!second)return EINVAL;
 const struct ssx3_player_presentation_entry *entry;
 int e=presentation_entry(frame,index,&entry);if(e)return e;
 ssx3_menu_scene_draw_secondary_pose(entry->owner,r,banks,3,first,second,entry->pose);
 return r->native_error?EIO:0;
}
