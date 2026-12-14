#include "class37_probe.inc"
#include "player/physics/bounds.h"
#include "grid/effects/uv_attachment.h"
#include "grid/effects/texture_attachment.h"
#include "grid/actors/actor_draw.h"
#include "grid/objects/child2.h"
#include "grid/world/occlusion_volume.h"
#include "rendering/effects/effect_assets.h"
#include "physics/world/object_transform.h"
#include "rendering/startup/graphics_owner.h"
#include "player/speech/speech_listener.h"
#include "grid/objects/basic_variant.h"
#include "grid/objects/class15_owner.h"
#include "grid/objects/class14_owner.h"
#include "grid/objects/class0_owner.h"
#include "grid/actors/disabled_actor.h"
#include "grid/objects/class5_owner.h"
#include "grid/effects/surface_effect_manager.h"
#include "grid/objects/dynamic_object_pool.h"
#include "physics/triggers/placement_shape.h"
#include "physics/contacts/contact_query.h"
#include "scripts/world/vm.h"
#include "audio/world/sound_object_records.h"
int ssx3_grid_class4_controller_transform(struct ssx3_grid_class4_controller *,const float **);
int ssx3_grid_class4_controller_update(struct ssx3_grid_class4_controller *,int *);
int ssx3_grid_class4_controller_contact_velocity(struct ssx3_grid_class4_controller *,struct ssx3_player_ground_contact *);
/* Actual BAM8 object/part/spline component caller executes the authored
 * lane-1 program; full Focus scheduling remains separate. */
static int player_dynamic_finite(const float *v,size_t count)
{for(size_t i=0;i<count;i++)if(!isfinite(v[i]))return 0;return 1;}
/* A physical component input directed from the live hips toward the actual
 * queried point. The 2B780 caller still performs its own approach test. */
static int player_dynamic_incoming(struct ssx3_player *p,const float hips[4],const struct ssx3_player_ground_contact *contact)
{
 float v[3],square=0.0f;
 for(unsigned i=0;i<3;i++){v[i]=contact->point[i]-hips[i];square+=v[i]*v[i];}
 float length=sqrtf(square);if(!isfinite(length)||!(length>0.001f))return ENODATA;
 for(unsigned i=0;i<3;i++)p->velocity[i]=v[i]*(1000.0f/length);p->velocity[3]=0.0f;return 0;
}

/* Explicit native11 component input; real model geometry and World traversal
 * supply the contact and its triangle. No VM event or contact is fabricated. */
static int player_class5_component(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *object)
{
 (void)p;const char *stage="native11";struct ssx3_world_map_value out={0};
 struct ssx3_wscript_vm_argument args[2]={0};args[0].slot=7;args[0].value.type=1;args[0].value.value.bits=4;
 args[1].slot=8;args[1].value.type=1;args[1].value.value.bits=object->draw.lighting_subject.handle;
 int e=ssx3_wscript_invoke_native(&f->world_scripts,11,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 struct ssx3_grid_class5_actor *a=object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS5?object->actor->class5:NULL;
 if(!e&&(!a||a->segments.count!=4||a->geometry.triangles!=6))e=EIO;
 if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 struct ssx3_player_nearby_query nearby={0};int nearby_open=0;
 if(!e){stage="nearby owner";e=ssx3_player_nearby_open(&nearby,owners->scene);if(!e)nearby_open=1;}
 struct ssx3_world_contact hit={0};int found=0;
 if(!e){stage="middle triangle query";
  for(size_t face=2;face<4&&!found&&!e;face++){
   struct ssx3_world_generated_triangle *t=&a->geometry.indices[face];float local[4]={0,0,0,1},center[4],normal[4],start[4],end[4];
   for(unsigned j=0;j<3;j++)for(unsigned k=0;k<3;k++)local[k]+=a->geometry.vertices[t->vertex[j]][k]*(1.0f/3.0f);
   for(unsigned k=0;k<3;k++)local[k]*=object->draw.scale;
   ssx3_native_project_vector(center,local,object->draw.lighting_subject.transform);
   ssx3_native_project_vector(normal,a->geometry.planes[face],object->draw.lighting_subject.transform);
   if(!player_dynamic_finite(center,4)||!player_dynamic_finite(normal,4)){e=EIO;break;}
   for(unsigned k=0;k<3;k++){start[k]=center[k]+normal[k]*200.0f;end[k]=center[k]-normal[k]*200.0f;}
   start[3]=end[3]=1.0f;struct ssx3_player_placement_shape shape;
   e=ssx3_player_placement_shape_init(&shape,start,end,5.0f,2);if(e)break;
   struct ssx3_scene_spatial_box box;memcpy(box.minimum,shape.minimum,16);memcpy(box.maximum,shape.maximum,16);
   e=ssx3_player_nearby_refresh(&nearby,&box);if(e)break;
   e=ssx3_player_nearby_begin(&nearby,owners->object_pool,&box,&(int){0});if(e)break;
   int selected=0;e=ssx3_player_nearby_select_placement(&nearby,&shape,f->reset.world,NULL,&hit,&selected);
   if(!e&&selected&&hit.object==object&&hit.triangle>=2&&hit.triangle<4)found=1;
  }
  if(!e&&!found)e=ENODATA;
 }
 if(!e){stage="contact force and frame";struct ssx3_player_ground_contact c={.object=object,.material_part=hit.part,.segment=hit.triangle};
  memcpy(c.point,hit.point,16);memcpy(c.normal,hit.normal,16);memcpy(c.auxiliary0,hit.auxiliary0,16);memcpy(c.auxiliary1,hit.auxiliary1,16);
  size_t index=(size_t)hit.triangle/2;float before[4],before_force[4],impulse[4];memcpy(before,a->segments.nodes[index].velocity,16);
  memcpy(before_force,a->segments.nodes[index].force,16);float before_torque=a->segments.nodes[index].value_40;
  for(unsigned k=0;k<3;k++)impulse[k]=hit.normal[k]*-1000.0f;impulse[3]=0;
  e=ssx3_grid_actor_contact(&a->actor,&c,impulse);
  if(!e&&(!player_dynamic_finite(a->segments.nodes[index].force,4)||!isfinite(a->segments.nodes[index].value_40)||
   (!memcmp(before_force,a->segments.nodes[index].force,16)&&before_torque==a->segments.nodes[index].value_40)))e=EIO;
  if(!e)e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e&&(!player_dynamic_finite(a->segments.nodes[index].velocity,4)||!memcmp(before,a->segments.nodes[index].velocity,16)||
   memcmp(a->segments.nodes[index].force,owners->render->zero_vector,16)||a->segments.nodes[index].value_40!=0.0f))e=EIO;
  if(!e)e=ssx3_grid_actor_surface_velocity(&a->actor,&c);
  if(!e&&(!player_dynamic_finite(c.auxiliary0,4)||!memcmp(c.auxiliary0,hit.auxiliary0,16)))e=EIO;
 }
 if(nearby_open)ssx3_player_nearby_close(&nearby);
 if(a){int x=ssx3_grid_class5_close(&a);if(!e)e=x;}
 if(e)fprintf(stderr,"PLAYER_DYNAMIC_CLASS5 stage=%s error=%d found=%d triangle=%d\n",stage,e,found,hit.triangle);
 else fprintf(stderr,"PLAYER_DYNAMIC_CLASS5 explicit_native11 middle_triangle_A8_frame_A4=1\n");
 return e;
}

/* Search explicit physical placements against unchanged Rider spheres and the
 * full retained collector; no contact or priority result is supplied. */
static int player_controller_contact_capture(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_object *object,int sound_case,struct ssx3_world_contact *captured_contact,struct ssx3_player_impact *captured_impact)
{
 unsigned nearby_active=p->nearby.functional_active;
 const struct ssx3_grid_record12_output *mesh=object->material?ssx3_grid_record12_output(object->material->definition):NULL;
 if(!mesh||mesh->subtype!=1||!p->motion.rider||p->motion.rider->count<1||p->motion.rider->count>20){
  if(sound_case==2)fprintf(stderr,"PLAYER_OBJECT_SOUND_PLACEMENT initial mesh=%d subtype=%d rider=%d count=%d\n",mesh!=NULL,mesh?mesh->subtype:-1,p->motion.rider!=NULL,p->motion.rider?p->motion.rider->count:-1);
  return ENODATA;
 }
 const char *contact_stage="change mode";
 float original[4];memcpy(original,p->motion.position_990,16);int e=0,chosen=0;size_t entry=0;
 e=ssx3_player_physics_change_mode(p,&f->reset,0);if(e){if(sound_case==2)fprintf(stderr,"PLAYER_OBJECT_SOUND_PLACEMENT stage=%s error=%d\n",contact_stage,e);return e;}
 contact_stage="initial pose";e=ssx3_player_frame_pose(p,&f->reset);if(e){if(sound_case==2)fprintf(stderr,"PLAYER_OBJECT_SOUND_PLACEMENT stage=%s error=%d\n",contact_stage,e);return e;}
 contact_stage="search";
 for(int32_t part=0;part<object->model->model.part_count&&!chosen;part++){
  if(!object->model->model.groups[part])continue;if(entry>=mesh->count){e=ENODATA;break;}
  const struct ssx3_grid_record12_entry *record=&mesh->value.entries[entry++];
  const struct ssx3_grid_collision_mesh *triangles=&record->mesh;float matrix[16];
  e=ssx3_grid_actor_object_part_transform(object,part,matrix);if(e)break;
  for(size_t face=0;face<record->count&&face<256&&!chosen;face++){
   const struct ssx3_grid_collision_triangle *tri=&triangles->triangles[face];
   if(tri->vertex[0]>=triangles->vertex_count||tri->vertex[1]>=triangles->vertex_count||tri->vertex[2]>=triangles->vertex_count){e=ERANGE;break;}
   float local[4],target[4],normal[4],normal_local[4];
   for(unsigned i=0;i<3;i++)local[i]=(triangles->vertices[tri->vertex[0]][i]+triangles->vertices[tri->vertex[1]][i]+triangles->vertices[tri->vertex[2]][i])*(object->draw.scale/3.0f);
   local[3]=1;ssx3_native_project_vector(target,local,matrix);memcpy(normal_local,triangles->planes[face],12);normal_local[3]=0;
   ssx3_native_project_vector(normal,normal_local,matrix);float length=sqrtf(normal[0]*normal[0]+normal[1]*normal[1]+normal[2]*normal[2]);if(!(length>0.001f))continue;
   for(int32_t sphere=0;sphere<p->motion.rider->count&&!chosen&&!e;sphere++)for(unsigned side=0;side<2&&!chosen&&!e;side++){
    const struct ssx3_grid_collision_sphere *body=&p->motion.rider->parts[sphere];if(!(body->radius>0)||!isfinite(body->radius))continue;
    float delta[4];for(unsigned i=0;i<3;i++)delta[i]=target[i]+normal[i]*(body->radius*(side?-0.25f:0.25f)/length)-body->center[i];delta[3]=0;
    e=ssx3_player_motion_displace(&p->motion,delta);if(e)break;e=ssx3_player_frame_pose(p,&f->reset);if(e)break;
    ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
    struct ssx3_scene_spatial_box box;memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
    e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)break;
    e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)break;
    struct ssx3_player_world_query query={0};struct ssx3_world_contact selected={0};float depth=0;int found=0;
    e=ssx3_player_nearby_collect_impacts(&p->nearby,p->motion.rider,f->reset.world,f->game.process->player.impact_zero_direction,&query);
    if(!e)e=ssx3_player_nearby_select_impact(p,&query,&selected,&depth,&found);if(e)break;
    if(found&&selected.object==object&&selected.part==part&&player_dynamic_finite(selected.normal,4)&&isfinite(depth)){
     if(object->actor&&object->actor->source_class==2&&part!=1)continue;
     if(object->actor&&object->actor->source_class==2&&
       !memcmp(selected.auxiliary0,f->world.render->zero_vector,16)&&
       !memcmp(selected.auxiliary1,f->world.render->zero_vector,16)){e=EIO;break;}
     if(object->actor&&object->actor->source_class==15&&
       (!player_dynamic_finite(selected.auxiliary1,4)||
        (!memcmp(selected.auxiliary0,f->world.render->zero_vector,16)&&
         !memcmp(selected.auxiliary1,f->world.render->zero_vector,16)))){e=EIO;break;}
     if(object->actor&&object->actor->source_class==14&&
       (!player_dynamic_finite(selected.auxiliary1,4)||
        (!memcmp(selected.auxiliary0,f->world.render->zero_vector,16)&&
         !memcmp(selected.auxiliary1,f->world.render->zero_vector,16)))){e=EIO;break;}
     if(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS4&&object->actor->class4&&
        object->actor->class4->attachments&&object->actor->class4->attachments->controller&&
        object->actor->class4->attachments->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_FOLLOW){
      struct ssx3_grid_class4_controller *follow=object->actor->class4->attachments->controller;
      struct ssx3_player_ground_contact c={.object=selected.object,.material_part=selected.part,.segment=selected.triangle};
      memcpy(c.point,selected.point,16);memcpy(c.normal,selected.normal,16);memcpy(c.auxiliary0,selected.auxiliary0,16);memcpy(c.auxiliary1,selected.auxiliary1,16);
      e=ssx3_grid_class4_controller_contact_velocity(follow,&c);if(e)break;
      if(!player_dynamic_finite(c.auxiliary0,4)||!player_dynamic_finite(c.auxiliary1,4)||c.material_part!=selected.part){e=EIO;break;}
      int same=!memcmp(c.auxiliary0,selected.auxiliary0,16)&&!memcmp(c.auxiliary1,selected.auxiliary1,16);
      if(follow->follow_object->actor&&((follow->follow_object->actor->source_class==2&&same)||
         (follow->follow_object->actor->kind==SSX3_GRID_ACTOR_DISABLED&&!same))){e=EIO;break;}
     }
     if(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS4&&object->actor->class4&&
        object->actor->class4->attachments&&object->actor->class4->attachments->controller&&
        object->actor->class4->attachments->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_PATH1){
      struct ssx3_player_ground_contact c={.object=selected.object,.material_part=selected.part,.segment=selected.triangle};
      memcpy(c.point,selected.point,16);memcpy(c.normal,selected.normal,16);memcpy(c.auxiliary0,selected.auxiliary0,16);memcpy(c.auxiliary1,selected.auxiliary1,16);
      e=ssx3_grid_class4_controller_contact_velocity(object->actor->class4->attachments->controller,&c);if(e)break;
      if(!player_dynamic_finite(c.auxiliary0,4)||!player_dynamic_finite(c.auxiliary1,4)||
         (!memcmp(c.auxiliary0,selected.auxiliary0,16)&&!memcmp(c.auxiliary1,selected.auxiliary1,16))){e=EIO;break;}
     }
     if(!player_dynamic_finite(selected.auxiliary0,4)||((object->spatial.kind&0x2000u)&&!memcmp(selected.auxiliary0,f->world.render->zero_vector,16))){e=EIO;break;}
     if(object->actor&&object->actor->source_class==3&&
       (memcmp(selected.auxiliary0,f->world.render->zero_vector,16)||memcmp(selected.auxiliary1,f->world.render->zero_vector,16))){e=EIO;break;}
     for(unsigned i=0;i<4;i++)p->velocity[i]=selected.normal[i]*-500.0f;
     float before[4];memcpy(before,p->velocity,16);
     if(sound_case==2){e=player_collision_response_positive_sound(f,p,object,part);}
     else if(sound_case==1){
      uint32_t read=f->sound->sound_handle_ring.read,write=f->sound->sound_handle_ring.write;
      e=ssx3_game_view_controller_reset(f->game.views->controllers[0],ssx3_player_manager_tick(f->game.players));
      if(!e)e=ssx3_game_view_update(f->game.views->owned_views[0]);
      int32_t listener=-1;
      if(!e)e=ssx3_player_speech_listener(f->game.views,p->motion.position,f->game.process->player.crash_sound_listener_range,&listener);
      if(!e&&listener<0){fprintf(stderr,"PLAYER_OBJECT_SOUND_DETAIL actual listener unavailable\n");e=ENODATA;}
      if(!e)e=ssx3_player_collision_frame(p,ssx3_menu_scene_lifetime_scene(p->scene_lifetime),&f->reset,f->game.process->player.impact_zero_direction);
      if(e)fprintf(stderr,"PLAYER_OBJECT_SOUND_DETAIL reset_or_collision error=%d part=%d flags=%x\n",e,part,object->material->parts[part].flags);
      if(!e&&(!f->sound->process->world_audio||!f->sound->process->world_audio->published||
       f->sound->process->world_audio->published->current!=object||
       f->sound->sound_handle_ring.read!=read||f->sound->sound_handle_ring.write!=write)){fprintf(stderr,"PLAYER_OBJECT_SOUND_DETAIL current=%p expected=%p queue=%u/%u before=%u/%u part=%d flags=%x\n",(void *)(f->sound->process->world_audio&&f->sound->process->world_audio->published?f->sound->process->world_audio->published->current:NULL),(void *)object,f->sound->sound_handle_ring.read,f->sound->sound_handle_ring.write,read,write,part,object->material->parts[part].flags);e=EIO;}
     }else{
      struct ssx3_player_impact impact;e=ssx3_player_impact_construct(p,f->world.render,f->game.process->player.impact_zero_direction,&selected,&impact);
      if(!e&&captured_contact)*captured_contact=selected;if(!e&&captured_impact)*captured_impact=impact;
      if(!e&&object->actor&&object->actor->source_class==17){struct ssx3_grid_class0_actor *a=object->actor->class0;
       int32_t count=f->world_scripts.event_count;e=ssx3_grid_actor_collision_notify(&a->actor,p,&selected,&impact);
       if(!e&&(a->countdown<=0||f->world_scripts.event_count!=count+1))e=EIO;
       if(!e)e=ssx3_grid_actor_collision_notify(&a->actor,p,&selected,&impact);
       if(!e&&f->world_scripts.event_count!=count+1)e=EIO;}
      if(!e)e=ssx3_player_impact_object_response(p,&f->reset,&selected,&impact,depth);
     }
     if(!e&&(!player_dynamic_finite(p->velocity,4)||!memcmp(before,p->velocity,16))){if(sound_case)fprintf(stderr,"PLAYER_OBJECT_SOUND_DETAIL velocity finite=%d changed=%d part=%d flags=%x\n",player_dynamic_finite(p->velocity,4),memcmp(before,p->velocity,16)!=0,part,object->material->parts[part].flags);e=EIO;}if(!e)chosen=1;
    }
   }
   if(e)break;
  }
  if(e)break;
 }
 float delta[4];for(unsigned i=0;i<3;i++)delta[i]=original[i]-p->motion.position_990[i];delta[3]=0;
 int restore=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=restore;
 if(!e&&!chosen)e=ENODATA;
 if(e&&sound_case==2)fprintf(stderr,"PLAYER_OBJECT_SOUND_PLACEMENT stage=%s error=%d chosen=%d mode=%d submode=%d entry=%zu\n",contact_stage,e,chosen,p->physics.mode,p->physics.submode,entry);
 if(!nearby_active&&p->nearby.functional_active){int x=ssx3_player_nearby_complete(&p->nearby,f->game.dynamic_objects);if(!e)e=x;}
 return e;
}
static int player_controller_contact(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_grid_object *object,int sound_case)
{return player_controller_contact_capture(f,p,object,sound_case,NULL,NULL);}

/* Native 8 receives explicit component arguments; no authored LUN is claimed. */
static int player_class15_component(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *object)
{
 struct ssx3_wscript_vm_argument args[10]={0};struct ssx3_world_map_value out={0};
 args[0].slot=0;args[0].value.type=1;args[0].value.value.bits=object->draw.lighting_subject.handle;
 float step=0.125f;args[1].slot=2;args[1].value.type=2;memcpy(&args[1].value.value.bits,&step,4);
 for(unsigned i=0;i<8;i++){args[i+2].slot=i+4;args[i+2].value.type=1;args[i+2].value.value.bits=1;}
 int e=ssx3_wscript_invoke_native(&f->world_scripts,8,args,10,&out);
 ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 struct ssx3_grid_class15_actor *a=object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS15?object->actor->class15:NULL;
 if(!e&&!a)e=EIO;if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 if(!e)e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
 if(!e&&(!isfinite(a->angle[0])||a->angle[0]!=step))e=EIO;
 int nearby=0;if(!e){e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 if(!e)e=player_controller_contact(f,p,object,0);
 if(nearby)ssx3_player_nearby_close(&p->nearby);
 if(a){int close=ssx3_grid_class15_close(&a);if(!e)e=close;}
 if(!e)fprintf(stderr,"PLAYER_DYNAMIC_CLASS15 explicit_native8 frame_contact=1\n");
 return e;
}

/* Native 8 then native 1 are explicit component commands on a real BAM8
 * object. The first actor's +60 is the actual object-root storage. */
/* Native9 Counter on a real object, native28 commands, collision and lane4. */
/* Actual 1D4400 traversal over a live RET-only actor bucket. */
static int player_actor_draw_ret(struct player_speech_fixture *f,struct ssx3_grid_script_actor_services *owners,unsigned bucket)
{
 struct ssx3_renderer *r=f->reset.renderer;if(!r||!r->current_draw_state)return ENODATA;
 struct ssx3_patch_source_world patch={.light_cache=&f->world.light_cache,.light_regions=&f->world.light_regions,
  .setting_world=f->world.light_settings,.setting_query=&f->world.light_query,.frame=r->frame_number};
 struct ssx3_render_state before=*r->current_draw_state;struct ssx3_patch_command *cursor=r->patch_cursor;
 int e=ssx3_grid_actor_process_draw(owners->actors,bucket,r,&patch);
 if(!e&&(memcmp(&before,r->current_draw_state,sizeof before)||cursor!=r->patch_cursor))e=EIO;
 return e;
}
static int player_counter_component(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *object)
{
 const char *stage="native9";struct ssx3_world_map_value out={0};struct ssx3_wscript_vm_argument args[3]={0};
 args[0].slot=0;args[0].value.type=1;args[0].value.value.bits=object->draw.lighting_subject.handle;
 uint32_t flags=object->draw.lighting_subject.flags;
 int e=ssx3_wscript_invoke_native(&f->world_scripts,9,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 struct ssx3_grid_disabled_actor *a=object->actor&&object->actor->source_class==7?object->actor->disabled:NULL;
 if(!e&&(!a||a->counter!=3||a->counter_mask||((flags^object->draw.lighting_subject.flags)&~0x100u)))e=EIO;
 if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 if(!e){stage="Counter base draw";e=player_actor_draw_ret(f,owners,1);}
 if(!e){stage="real +3C controller declines";struct ssx3_grid_actor *same=object->actor;
  e=ssx3_wscript_invoke_native(&f->world_scripts,90,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=0x8008;
  if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,19,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,20,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&object->actor!=same)e=EIO;}
 int nearby=0;if(!e){stage="real collision";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 if(!e)e=player_controller_contact(f,p,object,0);
 if(nearby){ssx3_player_nearby_close(&p->nearby);nearby=0;}
 if(!e){stage="native28 ordered and duplicate commands";args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=501;
  args[2].slot=2;args[2].value.type=2;float value=2;memcpy(&args[2].value.value.bits,&value,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,28,args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(a->counter!=3||a->counter_mask))e=EIO;
  value=1;memcpy(&args[2].value.value.bits,&value,4);
  if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,28,args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(a->counter!=2||a->counter_mask!=1))e=EIO;
  args[1].value.value.bits=500;if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,28,args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(a->counter!=2||a->counter_mask!=1))e=EIO;
  value=2;memcpy(&args[2].value.value.bits,&value,4);if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,28,args,3,&out);
  ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});if(!e&&(a->counter!=1||a->counter_mask!=3))e=EIO;
  args[1].value.value.bits=502;if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,28,args,3,&out);
  ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});if(!e&&a->counter!=0)e=EIO;}
 if(!e){stage="natural lane4 frame";e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!object->actor)a=NULL;if(!e&&object->actor)e=EIO;}
 if(a){int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
 if(!e){stage="signed low16 native9";args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=0x00010002u;
  e=ssx3_wscript_invoke_native(&f->world_scripts,9,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&object->actor&&object->actor->source_class==7)a=object->actor->disabled;if(!e&&(!a||a->counter!=2))e=EIO;}
 if(!e){stage="unknown value Source decrement";float value=11.0f;args[1].value.value.bits=500;
  args[2].slot=2;args[2].value.type=2;memcpy(&args[2].value.value.bits,&value,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,28,args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(a->counter!=1||a->counter_mask))e=EIO;}
 struct ssx3_grid_class0_actor *replacement=NULL;
 if(!e){stage="Counter to class0 replacement";e=ssx3_wscript_invoke_native(&f->world_scripts,1,args,1,&out);
  ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS0){a=NULL;replacement=object->actor->class0;}
  if(!e&&!replacement)e=EIO;}
 if(replacement){int x=ssx3_grid_class0_close(&replacement);if(!e)e=x;}
 if(a){int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
 if(!e){stage="signed negative low16";args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=0x00018002u;
  e=ssx3_wscript_invoke_native(&f->world_scripts,9,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&object->actor&&object->actor->source_class==7)a=object->actor->disabled;if(!e&&(!a||a->counter!=-32766))e=EIO;
  if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
  if(!e)e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e&&(!object->actor||a->counter!=-32766))e=EIO;}
 if(a){int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
 if(!e){stage="Player reset nearby";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;
  if(!e)e=ssx3_player_reset(p,&f->reset);if(!e)e=ssx3_player_frame_pose(p,&f->reset);
  if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
  if(nearby)ssx3_player_nearby_close(&p->nearby);}
 if(e)fprintf(stderr,"PLAYER_COUNTER stage=%s error=%d\n",stage,e);
 else fprintf(stderr,"PLAYER_COUNTER explicit_native9 contact_commands_lane4_narrowing=1\n");return e;
}
/* Native13 component inputs use real loaded models, actor snapshots, process
 * RNG and clock; no impact context or VM program is manufactured. */
/* Both entries use real model/configuration inputs. The original update
 * advances phases on every call but writes the mesh only for the parity
 * selected by the actual PlayerMan tick. */
static int player_surface_effect_check_pair(struct ssx3_surface_effect_manager *m,int rows)
{
 struct ssx3_native_stream *stream[2];unsigned char before[2][40*24];float phase[2][4];
 uint32_t bits=ssx3_player_manager_tick(m->process->gameplay->players);int32_t tick;memcpy(&tick,&bits,4);
 int eligible=0;
 for(unsigned i=0;i<2;i++){
  struct ssx3_surface_effect_entry *entry=&m->entries[i];
  if(entry->object_count!=1||entry->rows!=rows||!entry->strip.drawable)return ENODATA;
  struct ssx3_mesh_strip_drawable *strip=entry->strip.drawable;
  unsigned target=strip->selection==0?1u:0u;
  stream[i]=strip->renderer->buffer_groups[strip->group_id].slots[target].backing;
  size_t size=(size_t)rows*8u*24u;
  if(!stream[i]||!stream[i]->bytes||stream[i]->size<size)return ENODATA;
  memcpy(before[i],stream[i]->bytes,size);memcpy(phase[i],entry->phase,sizeof phase[i]);
  if(tick%2==entry->frame_parity)++eligible;
 }
 if(eligible!=1)return EIO;
 int e=ssx3_surface_effect_manager_update(m);if(e)return e;
 for(unsigned i=0;i<2;i++){
  struct ssx3_surface_effect_entry *entry=&m->entries[i];
  if(!isfinite(entry->phase[0])||entry->phase[0]==phase[i][0])return EIO;
  if(rows==5&&(!isfinite(entry->phase[2])||!isfinite(entry->phase[3])||
     entry->phase[2]==phase[i][2]||entry->phase[3]==phase[i][3]))return EIO;
  int changed=memcmp(before[i],stream[i]->bytes,(size_t)rows*8u*24u)!=0;
  if(changed!=(tick%2==entry->frame_parity))return EIO;
 }
 return 0;
}
/* Native12 on a real object and a real category-80 clone of that same model;
 * the clone call is an explicit component input, not authored LUN delivery. */
static int player_surface_effect_component(struct player_speech_fixture *f,
 struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *object)
{
 const char *stage="manager open";int e=0,opened=0;struct ssx3_grid_object *clone=NULL;
 struct ssx3_grid_disabled_actor *first=NULL,*second=NULL;struct ssx3_world_map_value out={0};
 struct ssx3_surface_effect_parameters input={-1,1,0,0,1.0f,25.0f,1.0f,1.0f,0,1.0f,1.0f,0,1.0f,1.0f,0,1.0f,{0,0,0},{0,0,0},0,0,0,0,0};
 if(object->actor||!owners->object_pool||f->game.surface_effects)return EBUSY;
 e=ssx3_native_gameplay_open_surface_effects(&f->game,owners->render);if(!e)opened=1;
 if(!e){stage="real source clone";e=ssx3_grid_dynamic_object_clone(owners->object_pool,object,&clone);}
 if(!e){stage="native12 actual caller";struct ssx3_wscript_vm_argument arg={.slot=0};arg.value.type=1;arg.value.value.bits=object->draw.lighting_subject.handle;
  e=ssx3_wscript_invoke_native(&f->world_scripts,12,&arg,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(object->actor&&object->actor->source_class==10)first=object->actor->disabled;else if(!e)e=EIO;}
 if(!e){stage="clone source component";e=ssx3_grid_surface_actor_open(&second,owners,clone,&input);}
 struct ssx3_surface_effect_manager *m=f->game.surface_effects;struct ssx3_surface_effect_entry *entry=m?&m->entries[0]:NULL;
 if(!e){stage="real grouped model";if(!entry||entry->object_count!=2||entry->objects[0]!=object||entry->objects[1]!=clone||
  !entry->strip.drawable)e=EIO;}
 if(!e){stage="real inactive section draw gate";struct ssx3_patch_source_world patch={.light_cache=&f->world.light_cache,.light_regions=&f->world.light_regions,
  .setting_world=f->world.light_settings,.setting_query=&f->world.light_query,.frame=owners->render->renderer->frame_number};
  e=ssx3_surface_effect_manager_draw(m,owners->render->renderer,&patch);}
 if(!e){stage="manager real borrow";if(ssx3_native_gameplay_close_surface_effects(&f->game)!=EBUSY||!f->game.surface_effects||m->retiring)e=EIO;}
 if(!e){stage="opposite parity real clone";e=ssx3_grid_disabled_actor_close(&second);
  if(!e){input.scalar=0.5f;e=ssx3_grid_surface_actor_open(&second,owners,clone,&input);}
  if(!e&&(!second||entry->object_count!=1||entry->objects[0]!=object||
     m->entries[1].object_count!=1||m->entries[1].objects[0]!=clone||
     entry->frame_parity==m->entries[1].frame_parity))e=EIO;}
 if(!e){stage="actual manager phase and mesh";e=player_surface_effect_check_pair(m,2);}
 if(second){int x=ssx3_grid_disabled_actor_close(&second);if(!e)e=x;}
 if(first){int x=ssx3_grid_disabled_actor_close(&first);if(!e)e=x;}
 if(!e){stage="native12 five-row waves";struct ssx3_wscript_vm_argument args[4]={0};float amplitude=0.1f,scalar=1.0f;
  args[0].slot=0;args[0].value.type=1;args[0].value.value.bits=object->draw.lighting_subject.handle;
  args[1].slot=11;args[1].value.type=2;memcpy(&args[1].value.value.bits,&amplitude,4);
  args[2].slot=14;args[2].value.type=2;memcpy(&args[2].value.value.bits,&amplitude,4);
  args[3].slot=22;args[3].value.type=2;memcpy(&args[3].value.value.bits,&scalar,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,12,args,4,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(object->actor&&object->actor->source_class==10)first=object->actor->disabled;else if(!e)e=EIO;
  entry=&m->entries[0];if(!e&&(!entry->strip.drawable||entry->rows!=5||entry->object_count!=1))e=EIO;
  if(!e){stage="five-row opposite parity clone";input.low2=amplitude;input.low3=amplitude;input.scalar=0.5f;
   e=ssx3_grid_surface_actor_open(&second,owners,clone,&input);
   if(!e&&(!second||m->entries[1].object_count!=1||m->entries[1].objects[0]!=clone||
      m->entries[1].rows!=5||entry->frame_parity==m->entries[1].frame_parity))e=EIO;}
  if(!e){stage="five-row actual phase and mesh";e=player_surface_effect_check_pair(m,5);}
 }
 if(second){int x=ssx3_grid_disabled_actor_close(&second);if(!e)e=x;}
 if(first){int x=ssx3_grid_disabled_actor_close(&first);if(!e)e=x;}
 if(clone){int x=ssx3_grid_dynamic_object_release(owners->object_pool,&clone,owners->scene);if(!e)e=x;}
 if(opened&&f->game.surface_effects){int x=ssx3_native_gameplay_close_surface_effects(&f->game);if(!e)e=x;}
 if(e)fprintf(stderr,"PLAYER_SURFACE_EFFECT stage=%s error=%d\n",stage,e);
 else fprintf(stderr,"PLAYER_SURFACE_EFFECT native12 grouped_clone animated_retired=1\n");return e;
}

static int player_debris_component(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *object,struct ssx3_grid_object *other,const char *dir)
{
 const char *stage="old native6";int e=0,nearby=0;struct ssx3_world_map_value out={0};
 struct ssx3_wscript_vm_argument args[5]={0};args[0].slot=0;args[0].value.type=1;args[0].value.value.bits=object->draw.lighting_subject.handle;
 if(f->world_scripts.current_impact)return EBUSY;
 e=ssx3_wscript_invoke_native(&f->world_scripts,6,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 if(!e&&(!object->actor||object->actor->kind!=SSX3_GRID_ACTOR_CLASS4))e=EIO;
 if(!e){stage="real old controller";const struct ssx3_grid_script_controller_parameters ctl={-1,0x8008,3,35,90,0,{1,0,0,0},1,3,0};e=ssx3_grid_script_attach_controller(owners,object,&ctl);}
 if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 for(unsigned i=0;i<2&&!e;i++){stage="old real motion";e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e)e=ssx3_grid_actor_process_update_spatial(owners->actors,1);}
 float snapshot[16]={0};if(!e){stage="old real part";e=ssx3_grid_actor_object_part_transform(object,1,snapshot);}
 struct ssx3_game_random random_before=owners->render->random;
 if(!e){stage="native13 mode2";float duration=0.08f;args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=2;
  args[2].slot=4;args[2].value.type=2;memcpy(&args[2].value.value.bits,&duration,4);
  float alpha_limit=1.0f;args[3].slot=12;args[3].value.type=2;memcpy(&args[3].value.value.bits,&alpha_limit,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,13,args,4,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 struct ssx3_grid_disabled_actor *a=object->actor&&object->actor->source_class==11?object->actor->disabled:NULL;
 if(!e&&(!a||a->debris_count<2||memcmp(a->debris_parts[1].position,snapshot+12,16)||
   !memcmp(&random_before,&owners->render->random,sizeof random_before)||(object->spatial.kind&0x60u)))e=EIO;
 if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 struct ssx3_renderer *draw_renderer=f->world.render->renderer;
 struct ssx3_patch_source_world draw_world={.light_cache=&f->world.light_cache,.light_regions=&f->world.light_regions,
  .setting_world=f->world.light_settings,.setting_query=&f->world.light_query,.frame=draw_renderer?draw_renderer->frame_number:0};
 struct ssx3_grid_world *draw_grid=owners->world;struct ssx3_grid_world_load textures={0};int texture_group=0;
 if(!e){stage="draw missing texture";struct ssx3_patch_command *before=draw_renderer->patch_cursor;
  e=ssx3_grid_actor_process_draw(owners->actors,1,draw_renderer,&draw_world);if(!e&&draw_renderer->patch_cursor!=before)e=EIO;}
 if(!e){stage="group25 texture owner";const struct ssx3_grid_descriptor *d=&f->world.parent.grid.descriptor;
  if(d->group_count<=25||draw_grid->groups[25].entries)e=EBUSY;
  else if(!ssx3_grid_world_open_group(draw_grid,25,d->groups[25].records))e=ENOMEM;else texture_group=1;}
 const unsigned selectors[]={0x19ff,0x45ff,0x36ff};
 for(unsigned i=0;i<3&&!e;i++){stage="real kind9 texture";e=player_bam40_load_file(draw_grid,&textures,25,9,selectors[i],dir,1);}
 if(!e){stage="actor bucket draw";struct ssx3_patch_command *before=draw_renderer->patch_cursor;
  e=ssx3_grid_actor_process_draw(owners->actors,1,draw_renderer,&draw_world);
  if(!e&&(draw_renderer->patch_cursor==before||!draw_renderer->previous_patch_command||
    draw_renderer->previous_patch_command->model_owner!=object->model||
    draw_renderer->previous_patch_command->blend!=a->debris_remaining))e=EIO;
  if(!e){struct ssx3_command_banks *banks=&draw_renderer->owner->commands;ssx3_command_bank_sort(draw_renderer,banks);
   ssx3_command_bank_execute_before(banks,draw_renderer,64);
   if(ssx3_renderer_has_error(draw_renderer)||!ssx3_graphics_flush(draw_renderer->graphics)||
      !ssx3_command_bank_reset(banks,(unsigned)draw_renderer->frame_number%2))e=EIO;}}
 if(!ssx3_grid_world_load_close(draw_grid,&textures)&&!e){stage="texture load close";e=EBUSY;}
 if(texture_group&&!ssx3_grid_world_retire_group(draw_grid,25)&&!e){stage="texture group retirement";e=EBUSY;}
 if(!e){stage="draw retired texture";struct ssx3_patch_command *before=draw_renderer->patch_cursor;
  e=ssx3_grid_actor_process_draw(owners->actors,1,draw_renderer,&draw_world);if(!e&&draw_renderer->patch_cursor!=before)e=EIO;}
 if(!e){stage="real part frame";float before[4];memcpy(before,a->debris_parts[1].position,16);
  e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e&&(!player_dynamic_finite(a->debris_parts[1].position,4)||!player_dynamic_finite(a->debris_parts[1].orientation,4)||
    !player_dynamic_finite(a->debris_parts[1].velocity,4)||!memcmp(before,a->debris_parts[1].position,16)))e=EIO;}
 if(!e){stage="mode2 natural Script finish";unsigned frames=0;
  while(object->actor&&object->actor->source_class==11&&frames++<120){e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);if(e)break;}
  if(!object->actor)a=NULL;if(!e&&object->actor)e=EIO;}
 if(a){int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
 if(!e){stage="mode1 retained finish";float duration=0.05f;args[1].value.value.bits=1;memcpy(&args[2].value.value.bits,&duration,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,13,args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  a=object->actor&&object->actor->source_class==11?object->actor->disabled:NULL;if(!e&&!a)e=EIO;
  if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
  for(unsigned i=0;i<8&&!e;i++)e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e&&(!object->actor||a->debris_remaining>0))e=EIO;
  if(!e){stage="draw expired actor";struct ssx3_patch_command *before=draw_renderer->patch_cursor;
   e=ssx3_grid_actor_process_draw(owners->actors,1,draw_renderer,&draw_world);if(!e&&draw_renderer->patch_cursor!=before)e=EIO;}}
 if(!e){stage="native71 replacement and protected decline";e=ssx3_wscript_invoke_native(&f->world_scripts,71,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(object->actor&&object->actor->source_class==22)a=object->actor->disabled;else if(!e)e=EIO;
  struct ssx3_grid_actor *same=object->actor;if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,13,args,1,&out);
  ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});if(!e&&same!=object->actor)e=EIO;}
 if(a){int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
 if(!e){stage="mode0 natural finish";args[1].value.value.bits=0;
  e=ssx3_wscript_invoke_native(&f->world_scripts,13,args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  a=object->actor&&object->actor->source_class==11?object->actor->disabled:NULL;if(!e&&!a)e=EIO;
  if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);unsigned frames=0;
  while(!e&&object->actor&&object->actor->source_class==11&&frames++<120)e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(object->actor&&object->actor->source_class==6)a=NULL;else if(!e)e=EIO;}
 if(a){int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
 if(!e&&object->actor&&object->actor->source_class==6)e=player_actor_draw_ret(f,owners,8);
 if(object->actor&&object->actor->source_class==6){int x=ssx3_grid_actor_process_retire_all(owners->actors,8);if(!e)e=x;}
 struct ssx3_world_contact actual_contact={0};struct ssx3_player_impact actual_impact={0};
 if(!e){stage="real collision-enabled native0";args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=1;
  args[2].slot=2;args[2].value.type=1;args[2].value.value.bits=1;
  e=ssx3_wscript_invoke_native(&f->world_scripts,0,args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(!object->actor||object->actor->source_class!=17||(object->spatial.kind&0x20u)==0))e=EIO;}
 if(!e){stage="real constructor impact";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;
  if(!e)e=player_controller_contact_capture(f,p,object,0,&actual_contact,&actual_impact);
  if(nearby){ssx3_player_nearby_close(&p->nearby);nearby=0;}
  if(!e&&(actual_contact.object!=object||!player_dynamic_finite(actual_impact.origin,4)||!isfinite(actual_impact.strength)))e=EIO;}
 if(!e){stage="actual impact constructor and frame";struct ssx3_grid_debris_parameters input={-1,2,0.1f,1.0f,0.08f,{600,600,300},{0,0,0},360,-1,-1,-1,0};
  e=ssx3_grid_debris_actor_open(&a,owners,object,&input,&actual_impact);
  if(!e){float expected_base[4];uint32_t bits;memcpy(&bits,&actual_impact.strength,4);bits&=0x7fffffffu;float strength;memcpy(&strength,&bits,4);
   strength=ssx3_native_original_load_store_f32(strength);float gain=ssx3_native_original_load_store_f32(input.impact_gain);
   _mm_storeu_ps(expected_base,_mm_add_ps(_mm_setzero_ps(),_mm_mul_ps(_mm_mul_ps(_mm_loadu_ps(actual_impact.origin),_mm_set1_ps(strength)),_mm_set1_ps(gain))));
   if(!player_dynamic_finite(expected_base,4)||!memcmp(expected_base,owners->render->zero_vector,16)||memcmp(expected_base,a->debris_base_velocity,16))e=EIO;}
  if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
  if(!e)e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e&&(!a->debris_count||!player_dynamic_finite(a->debris_parts[0].position,4)||!player_dynamic_finite(a->debris_parts[0].velocity,4)))e=EIO;}
 if(a){int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
 if(!e){stage="real alternate source actor";if(!other)e=ENODATA;args[0].value.value.bits=other?other->draw.lighting_subject.handle:0;
  if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,6,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 float root[16]={0},expected[16]={0};if(!e){stage="alternate source part";e=ssx3_grid_actor_object_part_transform(other,1,root);
  if(!e)e=ssx3_player_object_part_transform_root(object,1,root,expected);}
 if(!e){stage="native13 alternate part";args[0].value.value.bits=object->draw.lighting_subject.handle;
  args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=2;
  args[2].slot=13;args[2].value.type=1;args[2].value.value.bits=other->draw.lighting_subject.handle;
  args[3].slot=14;args[3].value.type=1;args[3].value.value.bits=1;
  e=ssx3_wscript_invoke_native(&f->world_scripts,13,args,4,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  a=object->actor&&object->actor->source_class==11?object->actor->disabled:NULL;
  if(!e&&(!a||a->debris_count<2||memcmp(a->debris_parts[1].position,expected+12,16)))e=EIO;}
 if(a){int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
 if(other&&other->actor&&other->actor->kind==SSX3_GRID_ACTOR_CLASS4){struct ssx3_grid_class4_actor *v=other->actor->class4;int x=ssx3_grid_class4_close(&v);if(!e)e=x;}
 if(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS4){struct ssx3_grid_class4_actor *v=object->actor->class4;int x=ssx3_grid_class4_close(&v);if(!e)e=x;}
 if(!e){stage="Player reset";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;
  if(!e)e=ssx3_player_reset(p,&f->reset);if(!e)e=ssx3_player_frame_pose(p,&f->reset);
  if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
  if(nearby)ssx3_player_nearby_close(&p->nearby);}
 if(e)fprintf(stderr,"PLAYER_DEBRIS stage=%s error=%d\n",stage,e);
 else fprintf(stderr,"PLAYER_DEBRIS explicit_native13 snapshot_motion_modes_impact_alternate=1\n");return e;
}

/* Explicit native71 inputs; the real old actor, model and renderer own the
 * snapshot and submission. No section/group state is assigned by the probe. */
static int player_fade_component(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *object)
{
 const char *stage="old native6";int e=0,nearby=0;struct ssx3_world_map_value out={0};
 struct ssx3_wscript_vm_argument args[4]={0};args[0].slot=0;args[0].value.type=1;
 args[0].value.value.bits=object->draw.lighting_subject.handle;
 e=ssx3_wscript_invoke_native(&f->world_scripts,6,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 if(!e&&(!object->actor||object->actor->kind!=SSX3_GRID_ACTOR_CLASS4))e=EIO;
 if(!e){stage="old real controller";const struct ssx3_grid_script_controller_parameters ctl={-1,0x8008,3,35,90,0,{1,0,0,0},1,3,0};
  e=ssx3_grid_script_attach_controller(owners,object,&ctl);}
 if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 for(unsigned i=0;i<2&&!e;i++){stage="old motion";e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e)e=ssx3_grid_actor_process_update_spatial(owners->actors,1);}
 float snapshot[16]={0};if(!e){stage="live old part snapshot";e=ssx3_grid_actor_object_part_transform(object,1,snapshot);}
 if(!e){stage="native71 replacement";float duration=0.04f;
  args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=1;
  args[2].slot=2;args[2].value.type=2;memcpy(&args[2].value.value.bits,&duration,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,71,args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 struct ssx3_grid_disabled_actor *a=object->actor&&object->actor->source_class==22?object->actor->disabled:NULL;
 if(!e&&(!a||a->fade_part_count<2||memcmp(snapshot,a->fade_parts[1],sizeof snapshot)||(object->spatial.kind&0x60u)))e=EIO;
 if(!e){stage="direct unknown terminal and native2 protection";struct ssx3_grid_actor *same=object->actor;
  e=ssx3_grid_object_terminal(owners->actors,object,7);if(!e&&object->actor!=same)e=EIO;
  args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=7;
  if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,2,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&object->actor!=same)e=EIO;}
 if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 for(unsigned i=0;i<3&&!e;i++){stage="real fade frames";e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);}
 if(!e&&(!isfinite(a->fade_alpha)||!(a->fade_alpha<0.0f)||!isfinite(a->fade_phase)))e=EIO;
 struct ssx3_renderer *r=f->world.render->renderer;
 struct ssx3_patch_source_world patch_world={.light_cache=&f->world.light_cache,.light_regions=&f->world.light_regions,
  .setting_world=f->world.light_settings,.setting_query=&f->world.light_query,.frame=r?r->frame_number:0};
 if(!e){stage="actual section gate";struct ssx3_native_grid_actor *grid=&f->world.parent.grid;unsigned section=(object->key>>8)&255u;
  int16_t group=(int16_t)(object->key>>16);
  if(section==255||!grid->sections.sections||!grid->scheduler.descriptor||section>=grid->scheduler.descriptor->section_count)e=ENODATA;
  else if(grid->sections.sections[section].state==6&&(group<0||!grid->scheduler.groups||(size_t)group>=grid->scheduler.descriptor->group_count||grid->scheduler.groups[group].state==3))e=EIO;
  if(!e){struct ssx3_patch_command *before=r->patch_cursor;e=ssx3_grid_fade_actor_draw(a,r,&patch_world);if(!e&&r->patch_cursor!=before)e=EIO;}}
 if(!e){stage="explicit real model submission";struct ssx3_patch_command *before=r->patch_cursor;
  if(object->draw.transform_flags&1u)e=ENOTSUP;
  float root[16];memcpy(root,r->owner->world->identity_matrix,sizeof root);root[14]=ssx3_native_original_negate_f32(a->fade_phase);
  struct ssx3_patch_model_request request={.object=&object->draw,.bindings=object->model->bindings,.binding_count=object->model->binding_count,
   .transform=root,.blend=a->fade_alpha,.part_transforms=(const float (*)[16])a->fade_parts,.part_transform_count=a->fade_part_count,.uv_offset=NULL,.flags=0};
  if(!e&&!ssx3_renderer_submit_patch_model(r,&patch_world,&request))e=EIO;if(!e&&r->patch_cursor==before)e=EIO;
  if(!e){struct ssx3_command_banks *banks=&r->owner->commands;ssx3_command_bank_sort(r,banks);ssx3_command_bank_execute_before(banks,r,64);
   if(ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,(unsigned)r->frame_number%2))e=EIO;}}
 if(!e){stage="natural mode1 terminal";e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!object->actor)a=NULL;if(!e&&object->actor)e=EIO;}
 if(!e){stage="native2 mode3";args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=3;
  e=ssx3_wscript_invoke_native(&f->world_scripts,2,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(!object->actor||object->actor->source_class!=19))e=EIO;}
 if(a){int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
 if(object->actor&&object->actor->source_class==19){int x=ssx3_grid_actor_process_flush(owners->actors,1);if(!x)x=ssx3_grid_actor_process_retire_all(owners->actors,1);if(!e)e=x;}
 if(!e){stage="native2 unknown pre-retirement";e=ssx3_wscript_invoke_native(&f->world_scripts,8,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(!object->actor||object->actor->source_class!=15))e=EIO;
  args[1].value.value.bits=7;if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,2,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&object->actor)e=EIO;}
 if(!e){stage="native2 class6 protected";args[1].value.value.bits=0;
  e=ssx3_wscript_invoke_native(&f->world_scripts,2,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(!object->actor||object->actor->source_class!=6))e=EIO;
  struct ssx3_grid_actor *same=object->actor;args[1].value.value.bits=3;
  if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,2,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});if(!e&&object->actor!=same)e=EIO;}
 if(object->actor&&object->actor->source_class==6){int x=ssx3_grid_actor_process_retire_all(owners->actors,8);if(!e)e=x;}
 if(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS15){int x=ssx3_grid_actor_retire(object->actor);if(!e)e=x;}
 if(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS4){struct ssx3_grid_class4_actor *v=object->actor->class4;int x=ssx3_grid_class4_close(&v);if(!e)e=x;}
 if(!e){stage="Player reset";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;
  if(!e)e=ssx3_player_reset(p,&f->reset);if(!e)e=ssx3_player_frame_pose(p,&f->reset);
  if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
  if(nearby)ssx3_player_nearby_close(&p->nearby);}
 if(e)fprintf(stderr,"PLAYER_FADE stage=%s error=%d\n",stage,e);
 else fprintf(stderr,"PLAYER_FADE explicit_native71 snapshot_negative_alpha_submit_native2=1\n");return e;
}

/* Native0 class17 uses the real common attachment/controller owner. */
static int player_class17_component(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *object)
{
 const char *stage="native0";int e=0,nearby=0;struct ssx3_world_map_value out={0};struct ssx3_wscript_vm_argument args[4]={0};
 args[0].slot=0;args[0].value.type=1;args[0].value.value.bits=object->draw.lighting_subject.handle;
 for(unsigned i=1;i<3;i++){args[i].slot=i;args[i].value.type=1;args[i].value.value.bits=1;}
 e=ssx3_wscript_invoke_native(&f->world_scripts,0,args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 struct ssx3_grid_class0_actor *a=object->actor&&object->actor->source_class==17?object->actor->class0:NULL;
 if(!e&&(!a||(object->spatial.kind&0x62u)!=0x20u||(object->spatial.kind&4u)==0))e=EIO;
 if(!e){stage="same class decline";struct ssx3_grid_actor *same=object->actor;
  e=ssx3_wscript_invoke_native(&f->world_scripts,0,args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});if(!e&&same!=object->actor)e=EIO;}
 if(!e){stage="real spline attachment";const struct ssx3_grid_script_spline_parameters spline={(int32_t)object->draw.lighting_subject.handle,0x8008,1,0};
  e=ssx3_grid_script_attach_spline(owners,object,&spline);}
 if(!e){stage="real controller attachment";const struct ssx3_grid_script_controller_parameters ctl={-1,0x8008,3,35,90,0,{1,0,0,0},1,3,0};
  e=ssx3_grid_script_attach_controller(owners,object,&ctl);}
 if(!e&&(!a->attachments||!a->attachments->controller||!a->attachments->splines))e=EIO;
 if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 for(unsigned i=0;i<2&&!e;i++){stage="real frame and spatial";e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e)e=ssx3_grid_actor_process_update_spatial(owners->actors,1);}
 if(!e){stage="real collision and Script notify";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 if(!e)e=player_controller_contact(f,p,object,0);
 if(nearby){ssx3_player_nearby_close(&p->nearby);nearby=0;}
 if(!e){stage="native19 terminal path";float total=a->attachments->controller->path.total;
  if(!isfinite(total)||total<=1.0f)e=EIO;
  float initial=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(total,0.05f));
  args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=0x8008;
  args[2].slot=2;args[2].value.type=1;args[2].value.value.bits=0;
  args[3].slot=6;args[3].value.type=2;memcpy(&args[3].value.value.bits,&initial,4);
  if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,19,args,4,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 if(!e){stage="natural base finish";e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!object->actor)a=NULL;if(!e&&object->actor)e=EIO;}
 if(a){stage="actual retirement";int x=ssx3_grid_class0_close(&a);if(!e)e=x;}
 if(!e){stage="Player reset";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;
  if(!e)e=ssx3_player_reset(p,&f->reset);if(!e)e=ssx3_player_frame_pose(p,&f->reset);
  if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
  if(nearby)ssx3_player_nearby_close(&p->nearby);}
 if(e)fprintf(stderr,"PLAYER_CLASS17 stage=%s error=%d\n",stage,e);
 else fprintf(stderr,"PLAYER_CLASS17 explicit_native0 controller_spline_collision_notify_terminal=1\n");return e;
}

/* Explicit native7 parameters and collision keys from the real World query. */
static int player_boost_component(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *object,struct ssx3_grid_object *other)
{
 const char *stage="native7";int e=0,nearby=0;struct ssx3_world_map_value out={0};
 struct ssx3_wscript_vm_argument args[8]={0};
 args[0].slot=0;args[0].value.type=1;args[0].value.value.bits=object->draw.lighting_subject.handle;
 float strength=1.0f,speed=100000.0f,direction=1.0f,zero=0.0f;
 args[1].slot=3;args[1].value.type=2;memcpy(&args[1].value.value.bits,&strength,4);
 args[2].slot=4;args[2].value.type=2;memcpy(&args[2].value.value.bits,&speed,4);
 args[3].slot=5;args[3].value.type=2;memcpy(&args[3].value.value.bits,&direction,4);
 args[4].slot=6;args[4].value.type=2;memcpy(&args[4].value.value.bits,&zero,4);
 e=ssx3_wscript_invoke_native(&f->world_scripts,7,args,5,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 struct ssx3_grid_disabled_actor *a=object->actor&&object->actor->source_class==8?object->actor->disabled:NULL;
 if(!e&&!a)e=EIO;if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 if(!e){stage="Boost base draw";e=player_actor_draw_ret(f,owners,1);}
 if(!e){stage="real contact key";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 if(!e)e=player_controller_contact(f,p,object,0);
 if(nearby){ssx3_player_nearby_close(&p->nearby);nearby=0;}
 if(!e){stage="actual frame impulse";float before[4];memcpy(before,p->velocity,16);
  e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e&&(!player_dynamic_finite(p->velocity,4)||!memcmp(before,p->velocity,16)))e=EIO;}
 if(!e){stage="native28 reset";args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=1;
  e=ssx3_wscript_invoke_native(&f->world_scripts,28,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&a->boost_remaining!=a->boost_duration)e=EIO;}
 if(a){int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
 if(!e){stage="negative strength native7";float gain=-0.5f;args[1].slot=3;args[1].value.type=2;memcpy(&args[1].value.value.bits,&gain,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,7,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  a=object->actor&&object->actor->source_class==8?object->actor->disabled:NULL;if(!e&&!a)e=EIO;
  if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
  float before[4];memcpy(before,p->velocity,16);if(!e)e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e&&(!player_dynamic_finite(p->velocity,4)||!memcmp(before,p->velocity,16)))e=EIO;}
 if(!e){stage="real class0 replacement";e=ssx3_wscript_invoke_native(&f->world_scripts,1,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS0){a=NULL;struct ssx3_grid_class0_actor *replacement=object->actor->class0;int x=ssx3_grid_class0_close(&replacement);if(!e)e=x;}
  else if(!e)e=EIO;}
 if(a){int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
 if(!e){stage="mode2 actual transformed direction";float inverse[16],world_direction[4],local_direction[4],duration=0.05f,mode_speed=-100000.0f;
  float length=sqrtf(p->velocity[0]*p->velocity[0]+p->velocity[1]*p->velocity[1]+p->velocity[2]*p->velocity[2]);
  if(!(length>0.001f)||!isfinite(length))e=EIO;
  for(unsigned i=0;i<3;i++)world_direction[i]=-p->velocity[i]/length;world_direction[3]=0;
  memcpy(inverse,object->draw.lighting_subject.transform,sizeof inverse);ssx3_native_matrix_rigid_inverse(inverse,f->world.render->zero_vector);
  ssx3_native_project_vector(local_direction,world_direction,inverse);
  args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=2;
  args[2].slot=2;args[2].value.type=2;memcpy(&args[2].value.value.bits,&duration,4);
  args[3].slot=3;args[3].value.type=2;memcpy(&args[3].value.value.bits,&strength,4);
  args[4].slot=4;args[4].value.type=2;memcpy(&args[4].value.value.bits,&mode_speed,4);
  for(unsigned i=0;i<3;i++){args[5+i].slot=5+i;args[5+i].value.type=2;memcpy(&args[5+i].value.value.bits,&local_direction[i],4);}
  if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,7,args,8,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  a=object->actor&&object->actor->source_class==8?object->actor->disabled:NULL;if(!e&&(!a||a->boost_mode!=2||a->boost_remaining<=0||a->boost_remaining>240))e=EIO;
  if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
  float before[4];memcpy(before,p->velocity,16);int32_t frames=a?a->boost_remaining:0;
  for(int32_t i=0;i<frames&&!e;i++)e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e&&(!player_dynamic_finite(p->velocity,4)||!memcmp(before,p->velocity,16)))e=EIO;}
 if(a){int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
 if(!e){stage="different real contact key";if(!other)e=ENODATA;
  if(!e)e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;
  if(!e)e=player_controller_contact(f,p,other,0);if(nearby){ssx3_player_nearby_close(&p->nearby);nearby=0;}}
 if(!e){stage="native7 timed mode1";float duration=0.05f;args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=1;
  args[2].slot=2;args[2].value.type=2;memcpy(&args[2].value.value.bits,&duration,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,7,args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  a=object->actor&&object->actor->source_class==8?object->actor->disabled:NULL;
  if(!e&&(!a||a->boost_mode!=1||a->boost_remaining<=0||a->boost_remaining>240))e=EIO;
  if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);}
 if(!e){stage="natural mode1 expiry";struct ssx3_player_manager *m=f->game.players;
  for(int i=0;i<m->player_count&&!e;i++)for(unsigned j=0;j<64&&m->players[i]->collision_object_keys[j]!=-1;j++)
   if((uint32_t)m->players[i]->collision_object_keys[j]==object->draw.lighting_subject.handle)e=EIO;
  int32_t frames=a->boost_remaining;for(int32_t i=0;i<frames&&!e;i++)e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!object->actor)a=NULL;if(!e&&object->actor)e=EIO;}
 if(a){int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
 if(!e){stage="Player reset";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;
  if(!e)e=ssx3_player_reset(p,&f->reset);if(!e)e=ssx3_player_frame_pose(p,&f->reset);
  if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
  if(nearby)ssx3_player_nearby_close(&p->nearby);}
 if(e)fprintf(stderr,"PLAYER_BOOST stage=%s error=%d\n",stage,e);
 else fprintf(stderr,"PLAYER_BOOST explicit_native7 real_contact_key_impulse_command=1\n");return e;
}

/* Explicit native24 on a real class17 and a real Player contact key. */
static int player_impulse_attachment_component(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *object,struct ssx3_grid_object *other)
{
 const char *stage="native0";int e=0,nearby=0;struct ssx3_world_map_value out={0};struct ssx3_wscript_vm_argument args[8]={0};
 args[0].slot=0;args[0].value.type=1;args[0].value.value.bits=object->draw.lighting_subject.handle;
 for(unsigned i=1;i<3;i++){args[i].slot=i;args[i].value.type=1;args[i].value.value.bits=1;}
 e=ssx3_wscript_invoke_native(&f->world_scripts,0,args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 struct ssx3_grid_class0_actor *a=object->actor&&object->actor->source_class==17?object->actor->class0:NULL;if(!e&&!a)e=EIO;
 if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 if(!e){stage="real contact";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 if(!e)e=player_controller_contact(f,p,object,0);if(nearby){ssx3_player_nearby_close(&p->nearby);nearby=0;}
 if(!e){stage="native24 corrective";float gain=1.0f,speed=100000.0f,one=1.0f,zero=0.0f;
  args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=0;
  args[2].slot=3;args[2].value.type=2;memcpy(&args[2].value.value.bits,&gain,4);
  args[3].slot=4;args[3].value.type=2;memcpy(&args[3].value.value.bits,&speed,4);
  args[4].slot=5;args[4].value.type=2;memcpy(&args[4].value.value.bits,&one,4);
  args[5].slot=7;args[5].value.type=2;memcpy(&args[5].value.value.bits,&zero,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,24,args,6,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(!a->attachments||!a->attachments->impulse))e=EIO;}
 if(!e){stage="corrective actual frame";float before[4];memcpy(before,p->velocity,16);
  e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e&&(!player_dynamic_finite(p->velocity,4)||!memcmp(before,p->velocity,16)))e=EIO;}
 if(!e){stage="replacement additive";float gain=-0.5f;memcpy(&args[2].value.value.bits,&gain,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,24,args,6,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  float before[4];memcpy(before,p->velocity,16);if(!e)e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e&&(!player_dynamic_finite(p->velocity,4)||!memcmp(before,p->velocity,16)))e=EIO;}
 if(!e){stage="different real contact";if(!other)e=ENODATA;
  if(!e)e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;
  if(!e)e=player_controller_contact(f,p,other,0);if(nearby){ssx3_player_nearby_close(&p->nearby);nearby=0;}
  for(int i=0;!e&&i<f->game.players->player_count;i++){struct ssx3_player *q=f->game.players->players[i];if(!q){e=ENODATA;break;}
   for(unsigned j=0;!e&&j<64&&q->collision_object_keys[j]!=-1;j++)if((uint32_t)q->collision_object_keys[j]==object->draw.lighting_subject.handle)e=EIO;}}
 if(!e){stage="timed native24";float duration=0.2f;args[1].value.value.bits=1;args[2].slot=2;args[2].value.type=2;memcpy(&args[2].value.value.bits,&duration,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,24,args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(!a->attachments||!a->attachments->impulse))e=EIO;}
 if(!e){stage="timed frame and event600";e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e&&(!a->attachments||!a->attachments->impulse))e=EIO;
  args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=600;
  if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,28,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 if(!e){stage="real countdown retirement";int32_t frequency=0;e=ssx3_native_game_process_frequency(owners->process,&frequency);
  uint32_t frames=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(frequency),0.2f));
  if(!e&&(frames<2||frames>240))e=ERANGE;
  for(uint32_t i=0;i<frames&&!e;i++){e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
   if(!e&&i+1<frames&&!a->attachments->impulse)e=EIO;}
  if(!e&&a->attachments->impulse)e=EIO;}
 if(a){int x=ssx3_grid_class0_close(&a);if(!e)e=x;}
 if(!e){stage="Player reset";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;
  if(!e)e=ssx3_player_reset(p,&f->reset);if(!e)e=ssx3_player_frame_pose(p,&f->reset);
  if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
  if(nearby)ssx3_player_nearby_close(&p->nearby);}
 if(e)fprintf(stderr,"PLAYER_IMPULSE_ATTACHMENT stage=%s error=%d\n",stage,e);
 else fprintf(stderr,"PLAYER_IMPULSE_ATTACHMENT native24_real_contact_corrective_additive=1\n");return e;
}

/* Explicit native90 on a real object, retained World contact and live Human. */
static int player_custom_controller_component(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *object)
{
 const char *stage="native6";int e;struct ssx3_world_map_value out={0};struct ssx3_wscript_vm_argument arg={0};
 arg.slot=0;arg.value.type=1;arg.value.value.bits=object->draw.lighting_subject.handle;
 e=ssx3_wscript_invoke_native(&f->world_scripts,6,&arg,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 struct ssx3_grid_class4_actor *a=object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS4?object->actor->class4:NULL;
 if(!e&&!a)e=EIO;if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 if(!e){stage="native90";e=ssx3_wscript_invoke_native(&f->world_scripts,90,&arg,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 struct ssx3_grid_class4_controller *c=a&&a->attachments?a->attachments->controller:NULL;
 if(!e&&(!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM||c->extent!=400.0f||c->custom_player!=-1))e=EIO;
 struct ssx3_world_contact hit={0};int found=0;float fraction=-1;
 if(!e){stage="World placement contact";const struct ssx3_scene_spatial_box *box=&c->records[0].box;
  for(unsigned axis=0;axis<3&&!found&&!e;axis++)for(unsigned side=0;side<2&&!found&&!e;side++){
   float start[4],end[4];for(unsigned j=0;j<3;j++)start[j]=end[j]=(box->minimum[j]+box->maximum[j])*0.5f;
   start[3]=end[3]=1;start[axis]=side?box->maximum[axis]+500.0f:box->minimum[axis]-500.0f;
   end[axis]=side?box->minimum[axis]-500.0f:box->maximum[axis]+500.0f;
   struct ssx3_player_placement_shape shape;e=ssx3_player_placement_shape_init(&shape,start,end,5.0f,2);if(e)break;
   e=ssx3_player_world_contact_nearest(f->reset.world,&shape,&hit,&fraction);
   if(!e&&fraction>=0&&hit.object==object&&hit.part==0&&hit.kind==1){
    for(unsigned selector=0;selector<=2&&!e;selector+=2){struct ssx3_player_world_query decline={0};
     decline.placement=&shape;decline.capacity=64;decline.object_filter=selector;
     decline.zero=owners->render->zero_vector;decline.zero_direction=decline.zero;
     memcpy(decline.bounds.minimum,shape.minimum,16);memcpy(decline.bounds.maximum,shape.maximum,16);
     e=ssx3_world_object_collect(&decline,object);if(!e&&decline.count)e=EIO;}
    if(!e)found=1;
   }
  }
  if(!e&&!found)e=ENODATA;}
 struct ssx3_player_impact impact={0};
 if(!e){stage="actual impact construction";for(unsigned i=0;i<4;i++)p->velocity[i]=hit.normal[i]*-500.0f;
  e=ssx3_player_impact_construct(p,owners->render,owners->process->player.impact_zero_direction,&hit,&impact);
  if(!e&&(!player_dynamic_finite(impact.point,4)||!player_dynamic_finite(impact.origin,4)||!isfinite(impact.strength)))e=EIO;}
 float saved[4],delta[4]={0};memcpy(saved,p->motion.position_990,16);int moved=0;
 if(!e){stage="physical Human placement";for(unsigned i=0;i<3;i++)delta[i]=c->fixed_position[i]-p->motion.position[i];delta[0]+=2000.0f;
  e=ssx3_player_motion_displace(&p->motion,delta);if(!e)moved=1;}
 if(!e){stage="first collision binding";int32_t old_count=f->world_scripts.event_count;
  e=ssx3_grid_actor_collision_notify(&a->actor,p,&hit,&impact);
  if(!e&&(c->custom_player!=p->selection_index||c->custom_arrived||f->world_scripts.event_count!=old_count))e=EIO;}
 float before[4];if(c)memcpy(before,c->fixed_position,16);
 for(unsigned i=0;i<120&&!e&&!c->custom_arrived;i++){stage="natural pursuit frames";
  e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e)e=ssx3_grid_actor_process_update_spatial(owners->actors,1);}
 if(!e&&(!c->custom_arrived||!player_dynamic_finite(c->fixed_position,4)||!memcmp(before,c->fixed_position,16)))e=EIO;
 if(!e){stage="arrived collision Script";int32_t old_count=f->world_scripts.event_count;
  e=ssx3_grid_actor_collision_notify(&a->actor,p,&hit,&impact);
  if(!e&&(f->world_scripts.event_count!=old_count+1||a->countdown_1c<=0))e=EIO;}
 struct ssx3_grid_class0_actor *replacement=NULL;
 if(!e){stage="custom to class0 replacement";const float *root=NULL;float snapshot[16];
  e=ssx3_grid_class4_controller_transform(c,&root);if(!e)memcpy(snapshot,root,sizeof snapshot);
  if(!e){e=ssx3_wscript_invoke_native(&f->world_scripts,1,&arg,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
   if(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS0){a=NULL;replacement=object->actor->class0;}}
  if(!e&&(!replacement||!replacement->attachments||!replacement->attachments->controller||replacement->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED))e=EIO;
  if(!e)e=ssx3_grid_class0_root(replacement,&root);if(!e&&memcmp(root,snapshot,sizeof snapshot))e=EIO;}
 if(moved){for(unsigned i=0;i<3;i++)delta[i]=saved[i]-p->motion.position_990[i];delta[3]=0;
  int x=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=x;}
 if(replacement){int x=ssx3_grid_class0_close(&replacement);if(!e)e=x;}
 if(a){int x=ssx3_grid_class4_close(&a);if(!e)e=x;}
 if(!e){stage="Player reset nearby";e=ssx3_player_nearby_open(&p->nearby,owners->scene);
  if(!e){e=ssx3_player_reset(p,&f->reset);if(!e)e=ssx3_player_frame_pose(p,&f->reset);
   if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
   ssx3_player_nearby_close(&p->nearby);}}
 if(e)fprintf(stderr,"PLAYER_CUSTOM_CONTROLLER stage=%s error=%d found=%d fraction=%g\n",stage,e,found,fraction);
 else fprintf(stderr,"PLAYER_CUSTOM_CONTROLLER explicit_native90 contact_bind_pursuit_script=1\n");return e;
}
/* Explicit native19 path controller input on real BAM8 object/path backing. */
static int player_path1_component(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *object)
{
 const char *stage="native6";int e;struct ssx3_world_map_value out={0};struct ssx3_wscript_vm_argument args[4]={0};
 args[0].slot=0;args[0].value.type=1;args[0].value.value.bits=object->draw.lighting_subject.handle;
 e=ssx3_wscript_invoke_native(&f->world_scripts,6,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 struct ssx3_grid_class4_actor *a=object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS4?object->actor->class4:NULL;
 if(!e&&!a)e=EIO;if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 if(!e){stage="native19";args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=0x8008;
  e=ssx3_wscript_invoke_native(&f->world_scripts,19,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 struct ssx3_grid_class4_controller *c=a&&a->attachments?a->attachments->controller:NULL;
 if(!e&&(!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1||!c->enabled||!isfinite(c->path.total)||c->path.total<=1))e=EIO;
 float total=c?c->path.total:0,before=c?c->distance:0;
 for(unsigned i=0;i<4&&!e;i++){stage="path frames";e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e)e=ssx3_grid_actor_process_update_spatial(owners->actors,1);}
 if(!e&&(!isfinite(c->distance)||c->distance==before))e=EIO;
 int nearby=0;if(!e){e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 if(!e){stage="path contact A4";e=player_controller_contact(f,p,object,0);}
 if(nearby){ssx3_player_nearby_close(&p->nearby);nearby=0;}
 if(!e){stage="native28 reverse";float old=c->speed;
  args[1].slot=1;args[1].value.value.bits=402;e=ssx3_wscript_invoke_native(&f->world_scripts,28,args,2,&out);
  ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});if(!e&&c->speed!=-old)e=EIO;}
 if(!e){stage="terminal native19 replacement";float initial=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(total,0.05f));
  args[1].slot=1;args[1].value.value.bits=0x8008;args[2].slot=2;args[2].value.type=1;args[2].value.value.bits=0;
  args[3].slot=6;args[3].value.type=2;memcpy(&args[3].value.value.bits,&initial,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,19,args,4,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 if(!e){stage="natural end and lane4";e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e&&object->actor)e=EIO;if(!object->actor)a=NULL;}
 if(a){int x=ssx3_grid_class4_close(&a);if(!e)e=x;}
 if(!e){stage="Player reset nearby";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 if(!e){stage="Player reset";e=ssx3_player_reset(p,&f->reset);}
 if(!e){stage="Player pose after reset";e=ssx3_player_frame_pose(p,&f->reset);}
 if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 if(nearby)ssx3_player_nearby_close(&p->nearby);
 if(e)fprintf(stderr,"PLAYER_PATH1 stage=%s error=%d total=%g\n",stage,e,total);
 else fprintf(stderr,"PLAYER_PATH1 explicit_native19 motion_A4_reverse_terminal=1\n");return e;
}
/* Explicit native 17/18/23 component inputs; both objects and Player are live. */
static int player_follower_component(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *dst,struct ssx3_grid_object *src)
{
 if(!f||!p||!owners||!dst||!src||dst==src)return EINVAL;
 const char *stage="source native4";struct ssx3_world_map_value out={0};
 struct ssx3_wscript_vm_argument args[4]={0};args[0].slot=0;args[0].value.type=1;
 args[0].value.value.bits=src->draw.lighting_subject.handle;
 int e=ssx3_wscript_invoke_native(&f->world_scripts,4,args,1,&out);
 ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 if(!e){stage="destination native6";args[0].value.value.bits=dst->draw.lighting_subject.handle;
  e=ssx3_wscript_invoke_native(&f->world_scripts,6,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 struct ssx3_grid_class4_actor *a=dst->actor&&dst->actor->kind==SSX3_GRID_ACTOR_CLASS4?dst->actor->class4:NULL;
 struct ssx3_grid_basic_actor *b=src->actor&&src->actor->kind==SSX3_GRID_ACTOR_BASIC?src->actor->basic:NULL;
 if(!e&&(!a||!b||b->base.actor.source_class!=2))e=EIO;
 if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 if(!e){stage="real source command";args[0].value.value.bits=src->draw.lighting_subject.handle;
  args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=0x8c;
  args[2].slot=2;args[2].value.type=2;float amount=30.0f;memcpy(&args[2].value.value.bits,&amount,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,28,args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 if(!e){stage="native17 follower";args[0].value.value.bits=dst->draw.lighting_subject.handle;
  args[1].value.value.bits=src->draw.lighting_subject.handle;args[2].value.type=1;args[2].value.value.bits=1;
  float offset=500.0f;args[3].slot=3;args[3].value.type=2;memcpy(&args[3].value.value.bits,&offset,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,17,args,4,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 if(!e&&(!a->attachments||!a->attachments->controller||a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW))e=EIO;
 for(unsigned i=0;i<4&&!e;i++){stage="follower frames";e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e)e=ssx3_grid_actor_process_update_spatial(owners->actors,1);}
 if(!e){stage="live part transform";float part[16],offset[4]={500,0,0,0},projected[4];const float *root=NULL;
  e=ssx3_grid_class4_part_transform(&b->base,1,part);if(!e)e=ssx3_grid_class4_controller_transform(a->attachments->controller,&root);
  ssx3_native_project_vector(projected,offset,part);for(unsigned i=0;i<4;i++)part[12+i]+=projected[i];
  if(!e&&(!root||!player_dynamic_finite(root,16)||memcmp(root,part,sizeof part)))e=EIO;}
 int nearby=0;if(!e){e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 if(!e){stage="follower collision A4";e=player_controller_contact(f,p,dst,0);}
 if(nearby)ssx3_player_nearby_close(&p->nearby);
 if(!e){stage="native18 replacement";args[0].value.value.bits=src->draw.lighting_subject.handle;
  args[1].value.value.bits=dst->draw.lighting_subject.handle;
  e=ssx3_wscript_invoke_native(&f->world_scripts,18,args,4,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(!a->attachments->controller||a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW))e=EIO;}
 if(!e){stage="target actor retirement";const float *root=NULL;float saved[16];
  e=ssx3_grid_class4_controller_transform(a->attachments->controller,&root);if(!e)memcpy(saved,root,sizeof saved);
  if(!e){struct ssx3_grid_class4_actor *base=&b->base;e=ssx3_grid_class4_close(&base);if(!e)b=NULL;}
  if(!e&&src->actor)e=EIO;
  if(!e){int changed=0;e=ssx3_grid_class4_controller_update(a->attachments->controller,&changed);
   if(!e&&!changed)e=EIO;if(!e)e=ssx3_grid_class4_controller_transform(a->attachments->controller,&root);
   if(!e&&memcmp(root,saved,sizeof saved))e=EIO;}}
 struct ssx3_grid_disabled_actor *disabled=NULL;
 if(!e){stage="target native29";args[0].value.value.bits=src->draw.lighting_subject.handle;
  e=ssx3_wscript_invoke_native(&f->world_scripts,29,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&src->actor&&src->actor->kind==SSX3_GRID_ACTOR_DISABLED)disabled=src->actor->disabled;
  if(!e&&!disabled)e=EIO;}
 if(!e){stage="disabled target frame";e=ssx3_grid_actor_process_flush(owners->actors,1);
  if(!e)e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e)e=ssx3_grid_actor_process_update_spatial(owners->actors,1);}
 if(!e){stage="disabled target collision";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;
  if(!e)e=player_controller_contact(f,p,dst,0);if(nearby){ssx3_player_nearby_close(&p->nearby);nearby=0;}}
 struct ssx3_grid_class0_actor *replacement=NULL;
 if(!e){stage="follower to class0 replacement";const float *root=NULL;float saved[16];
  e=ssx3_grid_class4_controller_transform(a->attachments->controller,&root);if(!e)memcpy(saved,root,sizeof saved);
  if(!e){args[0].value.value.bits=dst->draw.lighting_subject.handle;
   e=ssx3_wscript_invoke_native(&f->world_scripts,1,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
   if(dst->actor&&dst->actor->kind==SSX3_GRID_ACTOR_CLASS0){a=NULL;replacement=dst->actor->class0;}}
  if(!e&&(!replacement||!replacement->attachments||!replacement->attachments->controller||replacement->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED))e=EIO;
  if(!e)e=ssx3_grid_class0_root(replacement,&root);if(!e&&memcmp(root,saved,sizeof saved))e=EIO;
  if(replacement){int x=ssx3_grid_class0_close(&replacement);if(!e)e=x;}}
 if(!e){stage="destination native6 recreate";args[0].value.value.bits=dst->draw.lighting_subject.handle;
  e=ssx3_wscript_invoke_native(&f->world_scripts,6,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&dst->actor&&dst->actor->kind==SSX3_GRID_ACTOR_CLASS4)a=dst->actor->class4;if(!e&&!a)e=EIO;}
 if(!e){stage="native23 Player position";int player_index=-1;for(int i=0;i<6;i++)if(f->game.players->players[i]==p){player_index=i;break;}
  if(player_index<0)e=ENODATA;else {args[0].value.value.bits=dst->draw.lighting_subject.handle;args[1].value.value.bits=(uint32_t)player_index;
   e=ssx3_wscript_invoke_native(&f->world_scripts,23,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
   if(!e){const float *root=NULL;e=ssx3_grid_class4_controller_transform(a->attachments->controller,&root);
    if(!e&&(!root||!player_dynamic_finite(root,16)||memcmp(root+12,p->motion.position,16)))e=EIO;}}
 }
 if(!e){stage="fixed to class0 replacement";const float *root=NULL;float saved[16];
  e=ssx3_grid_class4_controller_transform(a->attachments->controller,&root);if(!e)memcpy(saved,root,sizeof saved);
  if(!e){args[0].value.value.bits=dst->draw.lighting_subject.handle;e=ssx3_wscript_invoke_native(&f->world_scripts,1,args,1,&out);
   ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
   if(dst->actor&&dst->actor->kind==SSX3_GRID_ACTOR_CLASS0){a=NULL;replacement=dst->actor->class0;}}
  if(!e&&(!replacement||!replacement->attachments||!replacement->attachments->controller||replacement->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED))e=EIO;
  if(!e)e=ssx3_grid_class0_root(replacement,&root);if(!e&&memcmp(root,saved,sizeof saved))e=EIO;}
 if(replacement){int x=ssx3_grid_class0_close(&replacement);if(!e)e=x;}
 if(a){int x=ssx3_grid_class4_close(&a);if(!e)e=x;}
 if(disabled){int x=ssx3_grid_disabled_actor_close(&disabled);if(!e)e=x;}
 if(b){struct ssx3_grid_class4_actor *base=&b->base;int x=ssx3_grid_class4_close(&base);if(!e)e=x;}
 if(e)fprintf(stderr,"PLAYER_FOLLOW_CONTROLLER stage=%s error=%d\n",stage,e);
 else fprintf(stderr,"PLAYER_FOLLOW_CONTROLLER explicit_native17_18_23 part_A4=1\n");return e;
}
static int player_class0_component(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *object)
{
 const char *stage="previous native8";struct ssx3_world_map_value out={0};
 struct ssx3_wscript_vm_argument args[4]={0};args[0].slot=0;args[0].value.type=1;
 args[0].value.value.bits=object->draw.lighting_subject.handle;
 int e=ssx3_wscript_invoke_native(&f->world_scripts,8,args,1,&out);
 ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 if(!e&&(!object->actor||object->actor->source_class!=15))e=EIO;
 if(!e){stage="native1 replacement";float duration=0.2f;
  args[1].slot=1;args[1].value.type=2;memcpy(&args[1].value.value.bits,&duration,4);
  args[2].slot=2;args[2].value.type=1;args[2].value.value.bits=0;
  args[3].slot=3;args[3].value.type=1;args[3].value.value.bits=1;
  e=ssx3_wscript_invoke_native(&f->world_scripts,1,args,4,&out);
  ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 struct ssx3_grid_class0_actor *a=object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS0?object->actor->class0:NULL;
 if(!e&&(!a||a->timer<=2))e=EIO;
 if(!e){stage="spline attach";const struct ssx3_grid_script_spline_parameters spline={(int32_t)object->draw.lighting_subject.handle,0x8008,1,0};
  e=ssx3_grid_script_attach_spline(owners,object,&spline);}
 if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 struct ssx3_grid_spline_instance *s=a&&a->attachments?a->attachments->splines:NULL;
 if(!e&&!s)e=EIO;
 float saved[4],matrix[16]={0},part[16]={0},sample[4]={0},delta[4]={0};memcpy(saved,p->motion.position_990,16);
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);int32_t hips=p->load_prefix.binding.hips;
 if(!e&&(!scene||hips<0||(size_t)hips>=scene->pose_count))e=ENODATA;
 if(!e)e=ssx3_grid_actor_object_part_transform(object,1,part);
 if(!e){ssx3_grid_spline_instance_transform(s,part,matrix);ssx3_native_matrix_multiply(matrix,s->path->nodes[0].coefficients);ssx3_player_curve_sample(matrix,0.5f,sample);}
 int nearby=0,held_open=0,moved=0;struct ssx3_player_nearby_query held={0};
 if(!e){e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 if(!e){for(unsigned i=0;i<3;i++)delta[i]=sample[i]-scene->bone_transforms[hips][i];e=ssx3_player_motion_displace(&p->motion,delta);if(!e)moved=1;}
 if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 struct ssx3_scene_spatial_box box={0};struct ssx3_player_ground_contact contact={0};int found=0;
 if(!e){ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
  memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);e=ssx3_player_nearby_refresh(&p->nearby,&box);
  if(!e)e=ssx3_player_nearby_begin(&p->nearby,owners->object_pool,&box,&(int){0});}
 if(!e){stage="spline query";e=ssx3_player_nearby_nearest_ground(&p->nearby,owners->render,scene->bone_transforms[hips],300,1,&contact,&found);}
 if(!e&&(!found||contact.object!=object||contact.kind!=2))e=EIO;
 if(!e){stage="retain spline query";e=ssx3_player_nearby_open(&held,owners->scene);if(!e)held_open=1;
  if(!e)e=ssx3_player_nearby_refresh(&held,&box);if(!e)e=ssx3_player_nearby_complete(&held,owners->object_pool);if(!e){int has=0;for(int32_t i=0;i<held.other_count;i++)if(held.other[i]==&s->spatial)has=1;if(!has)e=EIO;}}
 if(!e){stage="controller attach";const struct ssx3_grid_script_controller_parameters ctl={-1,0x8008,3,35,90,0,{1,0,0,0},1,3,0};
  e=ssx3_grid_script_attach_controller(owners,object,&ctl);}
 if(!e&&(!a->attachments->controller||!a->attachments->controller->activation_count))e=EIO;
 for(unsigned i=0;i<2&&!e;i++){stage="controller frame";e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e){stage="controller spatial";e=ssx3_grid_actor_process_update_spatial(owners->actors,1);}}
 if(!e){stage="root response";e=player_controller_contact(f,p,object,0);}
 if(!e){stage="clone response";e=player_controller_contact(f,p,a->attachments->controller->objects[1],0);}
 if(nearby){ssx3_player_nearby_close(&p->nearby);nearby=0;}
 if(!e){stage="natural expiry";unsigned n=0;
  while(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS0&&n++<120){
   e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);if(e)break;
   e=ssx3_grid_actor_process_update_spatial(owners->actors,1);if(e)break;}
  if(!e&&(!object->actor||object->actor->source_class!=6||object->actor->kind!=SSX3_GRID_ACTOR_DISABLED||
    (object->spatial.kind&0x60u)||!s->retiring))e=EIO;}
 if(e)fprintf(stderr,"PLAYER_DYNAMIC_CLASS0 stage=%s error=%d found=%d kind=%d\n",stage,e,found,object->actor?(int)object->actor->kind:-1);
 if(moved){for(unsigned i=0;i<3;i++)delta[i]=saved[i]-p->motion.position_990[i];delta[3]=0;int x=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=x;}
 if(held_open)ssx3_player_nearby_close(&held);
 if(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS0){struct ssx3_grid_class0_actor *v=object->actor->class0;int x=ssx3_grid_class0_close(&v);if(x)fprintf(stderr,"PLAYER_DYNAMIC_CLASS0 stage=actor cleanup error=%d\n",x);if(!e)e=x;}
 if(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS15){int x=ssx3_grid_actor_retire(object->actor);if(x)fprintf(stderr,"PLAYER_DYNAMIC_CLASS0 stage=previous cleanup error=%d\n",x);if(!e)e=x;}
 if(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_DISABLED){int x=ssx3_grid_actor_process_retire_all(owners->actors,object->actor->source_class==6?8:1);if(x)fprintf(stderr,"PLAYER_DYNAMIC_CLASS0 stage=terminal cleanup error=%d\n",x);if(!e)e=x;}
 if(!e){stage="mode3 native1";float duration=0.05f;memcpy(&args[1].value.value.bits,&duration,4);args[2].value.value.bits=3;
  e=ssx3_wscript_invoke_native(&f->world_scripts,1,args,4,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 if(!e){stage="natural expiry to class19";unsigned n=0;
  while(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS0&&n++<120){
   e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);if(e)break;}
  if(!e&&(!object->actor||object->actor->source_class!=19||object->actor->kind!=SSX3_GRID_ACTOR_DISABLED||(object->spatial.kind&0x60u)))e=EIO;}
 if(e)fprintf(stderr,"PLAYER_DYNAMIC_CLASS0 stage=%s error=%d\n",stage,e);
 if(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS0){struct ssx3_grid_class0_actor *v=object->actor->class0;int x=ssx3_grid_class0_close(&v);if(!e)e=x;}
 if(!e&&object->actor&&object->actor->source_class==19){e=ssx3_grid_actor_process_flush(owners->actors,1);if(!e)e=player_actor_draw_ret(f,owners,1);}
 if(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_DISABLED){int x=ssx3_grid_actor_process_flush(owners->actors,1);if(!x)x=ssx3_grid_actor_process_retire_all(owners->actors,1);if(!e)e=x;}
 /* A second real owner lifetime exercises 1DC870's non-root +60 branch. */
 if(!e){stage="fixed previous native6";e=ssx3_wscript_invoke_native(&f->world_scripts,6,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 if(!e){stage="fixed previous controller";const struct ssx3_grid_script_controller_parameters ctl={-1,0x8008,3,35,90,0,{1,0,0,0},1,3,0};
  e=ssx3_grid_script_attach_controller(owners,object,&ctl);}
 if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 if(!e)e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
 if(!e)e=ssx3_grid_actor_process_update_spatial(owners->actors,1);
 float previous_root[16]={0};
 if(!e){stage="fixed capture real root";const float *root=NULL;
  if(!object->actor||object->actor->kind!=SSX3_GRID_ACTOR_CLASS4||!object->actor->class4->attachments||!object->actor->class4->attachments->controller)e=EIO;
  else e=ssx3_grid_class4_controller_transform(object->actor->class4->attachments->controller,&root);
  if(!e){if(root==object->draw.lighting_subject.transform)e=EIO;else memcpy(previous_root,root,sizeof previous_root);}}
 if(!e){stage="fixed native1 replacement";float duration=0.2f;memcpy(&args[1].value.value.bits,&duration,4);args[2].value.value.bits=1;
  e=ssx3_wscript_invoke_native(&f->world_scripts,1,args,4,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 if(!e){stage="fixed root publication";struct ssx3_grid_class0_actor *v=object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS0?object->actor->class0:NULL;
  const float *root=NULL;if(!v||!v->source_suppress_draw||!v->attachments||!v->attachments->controller||v->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED)e=EIO;
  else e=ssx3_grid_class0_root(v,&root);if(!e&&(!player_dynamic_finite(root,16)||memcmp(root,previous_root,sizeof previous_root)))e=EIO;}
 if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 if(!e){stage="fixed frames";e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e)e=ssx3_grid_actor_process_update_spatial(owners->actors,1);}
 int fixed_nearby=0;if(!e){stage="fixed query owner";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)fixed_nearby=1;}
 if(!e){stage="fixed real contact";e=player_controller_contact(f,p,object,0);}
 if(fixed_nearby)ssx3_player_nearby_close(&p->nearby);
 if(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS0){struct ssx3_grid_class0_actor *v=object->actor->class0;int x=ssx3_grid_class0_close(&v);if(!e)e=x;}
 if(e)fprintf(stderr,"PLAYER_DYNAMIC_FIXED stage=%s error=%d\n",stage,e);
 if(!e){stage="native29 class16";e=ssx3_wscript_invoke_native(&f->world_scripts,29,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(!object->actor||object->actor->source_class!=16||object->actor->kind!=SSX3_GRID_ACTOR_DISABLED||(object->spatial.kind&0x60u)))e=EIO;}
 if(!e){stage="native29 same-class decline";struct ssx3_grid_actor *v=object->actor;
  e=ssx3_wscript_invoke_native(&f->world_scripts,29,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});if(!e&&object->actor!=v)e=EIO;}
 if(!e){stage="class16 native28";e=ssx3_wscript_invoke_native(&f->world_scripts,28,args,1,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 if(!e){stage="class16 base draw";e=player_actor_draw_ret(f,owners,1);}
 if(!e){stage="class16 real frame";e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e)e=ssx3_grid_actor_process_update_spatial(owners->actors,1);}
 if(object->actor&&object->actor->source_class==16){int x=ssx3_grid_actor_process_retire_all(owners->actors,1);if(!e)e=x;}
 if(e)fprintf(stderr,"PLAYER_DYNAMIC_CLASS16 stage=%s error=%d\n",stage,e);
 int reset_nearby=0;if(!e){e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)reset_nearby=1;else fprintf(stderr,"PLAYER_DYNAMIC_CLASS0 stage=reset nearby open error=%d\n",e);}
 if(!e){e=ssx3_player_reset(p,&f->reset);if(e)fprintf(stderr,"PLAYER_DYNAMIC_CLASS0 stage=Player reset error=%d\n",e);}
 if(!e){e=ssx3_player_frame_pose(p,&f->reset);if(e)fprintf(stderr,"PLAYER_DYNAMIC_CLASS0 stage=reset pose error=%d\n",e);}
 if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 if(reset_nearby)ssx3_player_nearby_close(&p->nearby);
 if(!e)fprintf(stderr,"PLAYER_DYNAMIC_CLASS0 native1 replacement controller_spline expiry6_19=1\n");return e;
}

/* Real native-14 actor and native-20/48 component operations on loaded BAM8. */
/* Explicit native25/69 commands use the real object and Script runtime. */
static int player_animated_particle_component(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_grid_object *object,const struct ssx3_grid_script_actor_services *owners)
{
 struct ssx3_native_game_process_context *process=f->game.process;const char *stage="actor service binding";int temporary=0,bound_here=0,e=0;
 if(f->world_scripts.actor_services&&f->world_scripts.actor_services!=owners)return EBUSY;
 if(!f->world_scripts.actor_services){e=ssx3_wscript_bind_actor_services(&f->world_scripts,owners);if(!e)bound_here=1;}
 if(e)return e;stage="Script runtime publication";
 if(process->script_runtime&&process->script_runtime!=f->script_owner)e=EBUSY;
 if(!e&&!process->script_runtime){e=ssx3_native_game_process_script_publish(process,f->script_owner);if(!e)temporary=1;}
 float original[4],root[16],delta[4]={0};memcpy(original,p->motion.position_990,16);
 if(!e)stage="actual root and placement";if(!e)e=ssx3_grid_actor_object_part_transform(object,-1,root);
 if(!e){for(unsigned i=0;i<3;i++)delta[i]=root[12+i]-p->motion.position[i];e=ssx3_player_motion_displace(&p->motion,delta);}
 if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 struct ssx3_grid_actor *actor=object->actor;unsigned actor_class=actor?actor->source_class:0;struct ssx3_grid_class4_attachments *attachments=NULL;
 if(actor&&actor->kind==SSX3_GRID_ACTOR_CLASS14)attachments=actor->class14->attachments;
 else if(actor&&actor->kind==SSX3_GRID_ACTOR_CLASS4)attachments=actor->class4->attachments;
 else if(actor&&actor->kind==SSX3_GRID_ACTOR_BASIC)attachments=actor->basic->base.attachments;
 if(!e){stage="native84 and real section draw gate";struct ssx3_wscript_vm_argument blend[2]={0};struct ssx3_world_map_value result={0};float value=.625f;
  blend[0].slot=0;blend[0].value.type=1;blend[0].value.value.bits=object->draw.lighting_subject.handle;
  blend[1].slot=1;blend[1].value.type=2;memcpy(&blend[1].value.value.bits,&value,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,84,blend,2,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
  if(!e&&(!actor||actor->draw_blend!=value))e=EIO;
  struct ssx3_native_grid_actor *grid=&f->world.parent.grid;unsigned section=(object->key>>8)&255u;int16_t group=(int16_t)(object->key>>16);
  struct ssx3_renderer *r=owners->render?owners->render->renderer:NULL;
  if(!e&&(!r||section==255||!grid->sections.sections||!grid->scheduler.descriptor||section>=grid->scheduler.descriptor->section_count))e=ENODATA;
  if(!e&&grid->sections.sections[section].state==6&&(group<0||!grid->scheduler.groups||(size_t)group>=grid->scheduler.descriptor->group_count||grid->scheduler.groups[group].state==3))e=EIO;
  if(!e){struct ssx3_patch_source_world patch={.light_cache=&f->world.light_cache,.light_regions=&f->world.light_regions,.setting_world=f->world.light_settings,.setting_query=&f->world.light_query,.frame=r->frame_number};
   struct ssx3_patch_command *before=r->patch_cursor;e=ssx3_grid_actor_draw_common(actor,r,&patch);if(!e&&r->patch_cursor!=before)e=EIO;
   if(!e)e=ssx3_grid_actor_process_draw(owners->actors,1,r,&patch);if(!e&&r->patch_cursor!=before)e=EIO;}
  value=1.0f;memcpy(&blend[1].value.value.bits,&value,4);if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,84,blend,2,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
  if(!e&&actor->draw_blend!=1.0f)e=EIO;
  if(!e)fprintf(stderr,"PLAYER_ACTOR_DRAW class=%u native84_inactive_bucket=1\n",actor_class);
 }
 uint32_t before=process->emitter_count_37de34,icons_before=process->icon_count_37de3c;struct ssx3_wscript_vm_argument args[2]={0};struct ssx3_world_map_value out={0};
 args[0].slot=54;args[0].value.type=1;args[0].value.value.bits=object->draw.lighting_subject.handle;
 float duration=1.0f;args[1].slot=2;args[1].value.type=2;memcpy(&args[1].value.value.bits,&duration,4);
 if(!e)stage="native25";if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,25,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 if(actor&&actor->kind==SSX3_GRID_ACTOR_CLASS14)attachments=actor->class14->attachments;
 else if(actor&&actor->kind==SSX3_GRID_ACTOR_CLASS4)attachments=actor->class4->attachments;
 else if(actor&&actor->kind==SSX3_GRID_ACTOR_BASIC)attachments=actor->basic->base.attachments;
 struct ssx3_grid_particle_child *child=attachments?attachments->particles:NULL;
 if(!e&&(!child||process->emitter_count_37de34!=before+1))e=EIO;
 if(!e)stage="native97 type3";args[0].slot=0;args[1].slot=8;args[1].value.type=1;args[1].value.value.bits=20;
 if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,97,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 struct ssx3_grid_particle_child *icon=attachments?attachments->particles:NULL;
 if(!e&&(!icon||icon->source_kind!=3||icon->next!=child||process->icon_count_37de3c!=icons_before+1))e=EIO;
 args[1].slot=1;args[1].value.value.bits=0;
 if(!e)stage="native69 stop";if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,69,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 if(!e&&attachments->particles!=icon)e=EIO;
 if(!e)stage="actor frame";if(!e){float before_time=child->emitter.remaining;
  if(actor->kind==SSX3_GRID_ACTOR_CLASS14)e=ssx3_grid_class14_frame(actor->class14);
  else if(actor->kind==SSX3_GRID_ACTOR_CLASS4)e=ssx3_grid_class4_frame(actor->class4);
  else e=ssx3_grid_basic_frame(actor->basic);
  if(!e&&(object->actor!=actor||icon->angle!=20.0f||!child->emitter.enabled||child->emitter.remaining>=before_time))e=EIO;}
 if(!e)stage="native69 delete type3";args[1].value.value.bits=1;
 if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,69,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 if(!e&&(attachments->particles!=child||process->icon_count_37de3c!=icons_before))e=EIO;
 if(!e){stage="native26 real track child";uint32_t before_tracks=process->track_child_count_37de38;
  struct ssx3_wscript_vm_argument track_args[3]={0};float phase=.25f;
  track_args[0].slot=54;track_args[0].value.type=1;track_args[0].value.value.bits=object->draw.lighting_subject.handle;
  track_args[1].slot=5;track_args[1].value.type=2;memcpy(&track_args[1].value.value.bits,&phase,4);
  track_args[2].slot=55;track_args[2].value.type=1;track_args[2].value.value.bits=0;
  track_args[2].value.value.bits=UINT32_MAX;
  e=ssx3_wscript_invoke_native(&f->world_scripts,26,track_args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(attachments->particles!=child||process->track_child_count_37de38!=before_tracks))e=EIO;
  track_args[2].value.value.bits=(uint32_t)object->model->model.part_count;
  if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,26,track_args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(attachments->particles!=child||process->track_child_count_37de38!=before_tracks))e=EIO;
  track_args[2].value.value.bits=0;
  if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,26,track_args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  struct ssx3_grid_particle_child *track=attachments?attachments->particles:NULL;uint32_t active=0;int stopped=0,finished=0;
  if(!e&&(!track||track->source_kind!=2||track->next!=child||process->track_child_count_37de38!=before_tracks+1))e=EIO;
  if(!e){if(actor->kind==SSX3_GRID_ACTOR_CLASS14)e=ssx3_grid_class14_frame(actor->class14);else if(actor->kind==SSX3_GRID_ACTOR_CLASS4)e=ssx3_grid_class4_frame(actor->class4);else e=ssx3_grid_basic_frame(actor->basic);}
  if(!e)e=ssx3_grid_child2_status(track,&active,&stopped,&finished);
  if(!e&&(active!=1||stopped||finished))e=EIO;
  args[1].value.value.bits=0;if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,69,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e)e=ssx3_grid_child2_status(track,&active,&stopped,&finished);
  if(!e&&(!stopped||attachments->particles!=track))e=EIO;
  args[1].value.value.bits=1;if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,69,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&attachments->particles!=track)e=EIO;
  if(!e){stage="native26 real stop drain";unsigned frames=0;
   while(!e&&!finished&&frames++<32){e=ssx3_grid_child2_frame(track);if(!e)e=ssx3_grid_child2_status(track,&active,&stopped,&finished);}
   if(!e&&(!finished||active||attachments->particles!=track))e=EIO;}
  if(!e){stage="native26 finite completion";struct ssx3_wscript_vm_argument finite[5]={0};float duration=1.5f,negative=-1.0f;
   finite[0]=track_args[0];finite[1].slot=2;finite[1].value.type=2;memcpy(&finite[1].value.value.bits,&duration,4);
   finite[2].slot=5;finite[2].value.type=2;memcpy(&finite[2].value.value.bits,&negative,4);
   finite[3].slot=7;finite[3].value.type=2;memcpy(&finite[3].value.value.bits,&negative,4);
   finite[4]=track_args[2];e=ssx3_wscript_invoke_native(&f->world_scripts,26,finite,5,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
   struct ssx3_grid_particle_child *finite_track=attachments->particles;
   if(!e&&(!finite_track||finite_track->source_kind!=2||finite_track->next!=track))e=EIO;
   if(!e)e=ssx3_grid_child2_frame(finite_track);
   if(!e)e=ssx3_grid_child2_status(finite_track,&active,&stopped,&finished);
   if(!e&&(!finished||stopped||active!=1||attachments->particles!=finite_track))e=EIO;
  }
  if(!e)fprintf(stderr,"PLAYER_TRACK_CHILD class=%u finite_and_stop_drain=1\n",actor_class);
 }
 for(unsigned i=0;i<3;i++)delta[i]=original[i]-p->motion.position_990[i];delta[3]=0;
 {int x=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=x;if(!e)e=ssx3_player_frame_pose(p,&f->reset);}
 if(temporary){int x=ssx3_native_game_process_script_begin_retire(process,f->script_owner);
  if(!x)x=ssx3_native_game_process_script_unpublish(process,f->script_owner);if(!e)e=x;}
 if(bound_here){int x=ssx3_wscript_unbind_actor_services(&f->world_scripts);if(!e)e=x;}
 if(e)fprintf(stderr,"PLAYER_ANIMATED_PARTICLE class=%u stage=%s error=%d\n",actor_class,stage,e);
 else fprintf(stderr,"PLAYER_ANIMATED_PARTICLE class=%u native25_97_69_frame=1\n",actor_class);
 return e;
}

static int player_class14_component(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *object)
{
 struct ssx3_wscript_vm_argument arg={0};struct ssx3_world_map_value out={0};
 const char *stage="native14";
 arg.slot=0;arg.value.type=1;arg.value.value.bits=object->draw.lighting_subject.handle;
 int e=ssx3_wscript_invoke_native(&f->world_scripts,14,&arg,1,&out);
 ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 struct ssx3_grid_class14_actor *a=object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS14?object->actor->class14:NULL;
 if(!e&&!a)e=EIO;
 if(!e){stage="spline attach";const struct ssx3_grid_script_spline_parameters spline={(int32_t)object->draw.lighting_subject.handle,0x8008,1,0};
  e=ssx3_grid_script_attach_spline(owners,object,&spline);}
 if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 struct ssx3_grid_spline_instance *s=a&&a->attachments?a->attachments->splines:NULL;
 if(!e&&(!s||a->attachments->controller))e=EIO;
 float before[16]={0},current[16]={0},matrix[16]={0},sample[4]={0},saved[4];memcpy(saved,p->motion.position_990,16);
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!e)e=ssx3_grid_class14_part_transform(a,1,before);
 if(!e){ssx3_grid_spline_instance_transform(s,before,matrix);ssx3_native_matrix_multiply(matrix,s->path->nodes[0].coefficients);ssx3_player_curve_sample(matrix,0.5f,sample);}
 struct ssx3_player_nearby_query held_query={0};int held_open=0;
 int nearby=0,moved=0;if(!e){e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 int32_t hips=p->load_prefix.binding.hips;
 if(!e&&(!scene||hips<0||(size_t)hips>=scene->pose_count))e=ENODATA;
 if(!e)e=ssx3_player_physics_change_mode(p,&f->reset,0);
 if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 float delta[4]={0};if(!e){for(unsigned i=0;i<3;i++)delta[i]=sample[i]-scene->bone_transforms[hips][i];
  e=ssx3_player_motion_displace(&p->motion,delta);if(!e)moved=1;}
 if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 struct ssx3_scene_spatial_box box={0};struct ssx3_player_ground_contact contact={0};int found=0;
 if(!e){ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
  memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);e=ssx3_player_nearby_refresh(&p->nearby,&box);
  if(!e)e=ssx3_player_nearby_begin(&p->nearby,owners->object_pool,&box,&(int){0});}
 if(!e){stage="initial spline query";e=ssx3_player_nearby_nearest_ground(&p->nearby,f->world.render,scene->bone_transforms[hips],300,1,&contact,&found);}
 if(!e&&(!found||contact.object!=object||contact.kind!=2))e=EIO;
 if(!e){struct ssx3_player_bailout_contact entry={0};memcpy(entry.point,contact.point,16);memcpy(entry.normal,contact.normal,16);entry.strength=1000;
  e=ssx3_player_bailout(p,&f->reset,0x148u,0,0,&entry);}
 if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 if(!e){for(unsigned i=0;i<3;i++)delta[i]=sample[i]+20.0f*contact.normal[i]-scene->bone_transforms[hips][i];delta[3]=0;
  e=ssx3_player_motion_displace(&p->motion,delta);}
 if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 if(!e){ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
  memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);e=ssx3_player_nearby_refresh(&p->nearby,&box);
  if(!e)e=ssx3_player_nearby_begin(&p->nearby,owners->object_pool,&box,&(int){0});}
 found=0;if(!e){stage="post bailout spline query";e=ssx3_player_nearby_nearest_ground(&p->nearby,f->world.render,scene->bone_transforms[hips],300,1,&contact,&found);}
 if(!e&&(!found||contact.object!=object))e=EIO;
 if(!e)e=player_dynamic_incoming(p,scene->bone_transforms[hips],&contact);
 if(!e){stage="actual ground response";e=ssx3_player_collision_ground_prefix(p,scene,&f->reset);}
 if(!e&&(!isfinite(a->motion.force_40)||!isfinite(a->motion.torque_5c)||!isfinite(a->motion.torque_6c)||
  (a->motion.force_40==0&&a->motion.torque_5c==0&&a->motion.torque_6c==0)))e=EIO;
 stage=e?stage:"driven frames";for(unsigned i=0;i<3&&!e;i++){e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e)e=ssx3_grid_actor_process_update_spatial(owners->actors,1);}
 if(!e)e=ssx3_grid_class14_part_transform(a,1,current);
 if(!e&&(!player_dynamic_finite(current,16)||!memcmp(before,current,sizeof before)))e=EIO;
 if(!e){stage="actor A4";float root[16];struct ssx3_player_ground_contact contribution=contact;
  e=ssx3_grid_class14_part_transform(a,-1,root);
  if(!e)e=ssx3_grid_class14_surface_velocity(a,root,&contribution);
  if(!e&&(!player_dynamic_finite(contribution.auxiliary0,4)||!player_dynamic_finite(contribution.auxiliary1,4)||
   (!memcmp(contribution.auxiliary0,contact.auxiliary0,16)&&!memcmp(contribution.auxiliary1,contact.auxiliary1,16))))e=EIO;}
 if(!e){stage="retain spline query";e=ssx3_player_nearby_open(&held_query,owners->scene);if(!e)held_open=1;
  if(!e)e=ssx3_player_nearby_refresh(&held_query,&box);
  if(!e)e=ssx3_player_nearby_complete(&held_query,owners->object_pool);
  if(!e){int held=0;for(int32_t i=0;i<held_query.other_count;i++)if(held_query.other[i]==&s->spatial)held=1;if(!held)e=EIO;}}
 /* 0x8008 is the genuine nearby loaded path: unlike 0x0608, its authored
  * coordinates lie within this object's original spatial bounds. */
 if(!e){stage="controller attach";const struct ssx3_grid_script_controller_parameters ctl={-1,0x8008,3,35,90,0,{1,0,0,0},1,3,0};
  e=ssx3_grid_script_attach_controller(owners,object,&ctl);}
 if(!e&&(!a->attachments->controller||!a->attachments->controller->activation_count))e=EIO;
 for(unsigned i=0;i<2&&!e;i++){stage="controller frames";
  e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e)e=ssx3_grid_actor_process_update_spatial(owners->actors,1);}
 if(!e){stage="root collision";e=player_controller_contact(f,p,object,0);}
 if(!e){stage="clone collision";e=player_controller_contact(f,p,a->attachments->controller->objects[1],0);}
 if(!e){stage="native25 animated child";e=player_animated_particle_component(f,p,object,owners);}
 if(e){const float *hip=scene&&hips>=0&&(size_t)hips<scene->pose_count?scene->bone_transforms[hips]:sample;
  int held=0;if(s&&nearby)for(int32_t i=0;i<p->nearby.other_count;i++)if(p->nearby.other[i]==&s->spatial)held=1;
  fprintf(stderr,"PLAYER_DYNAMIC_CLASS14 stage=%s error=%d found=%d spline_held=%d other=%d sample=(%g,%g,%g) hip=(%g,%g,%g) spline_box=(%g,%g,%g)-(%g,%g,%g) force=(%g,%g,%g)\n",
   stage,e,found,held,nearby?p->nearby.other_count:-1,sample[0],sample[1],sample[2],hip[0],hip[1],hip[2],
   s?s->box.minimum[0]:0.0f,s?s->box.minimum[1]:0.0f,s?s->box.minimum[2]:0.0f,
   s?s->box.maximum[0]:0.0f,s?s->box.maximum[1]:0.0f,s?s->box.maximum[2]:0.0f,
   a?a->motion.force_40:0.0f,a?a->motion.torque_5c:0.0f,a?a->motion.torque_6c:0.0f);}
 if(moved){for(unsigned i=0;i<3;i++)delta[i]=saved[i]-p->motion.position_990[i];delta[3]=0;int x=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=x;}
 int close_error=0;if(a)close_error=ssx3_grid_class14_close(&a);
 if(close_error&&close_error!=EBUSY){fprintf(stderr,"PLAYER_DYNAMIC_CLASS14 stage=actor retirement error=%d\n",close_error);if(!e)e=close_error;}
 if(nearby)ssx3_player_nearby_close(&p->nearby);
 if(held_open)ssx3_player_nearby_close(&held_query);
 if(a){int x=ssx3_grid_class14_close(&a);if(x)fprintf(stderr,"PLAYER_DYNAMIC_CLASS14 stage=actor retirement retry error=%d initial=%d\n",x,close_error);if(!e)e=x;}
 int reset_nearby=0;
 if(!e){int x=ssx3_player_nearby_open(&p->nearby,owners->scene);if(x){fprintf(stderr,"PLAYER_DYNAMIC_CLASS14 stage=reset nearby open error=%d\n",x);e=x;}else reset_nearby=1;}
 if(!e){int x=ssx3_player_reset(p,&f->reset);if(x){fprintf(stderr,"PLAYER_DYNAMIC_CLASS14 stage=Player reset error=%d\n",x);e=x;}}
 if(!e){int x=ssx3_player_frame_pose(p,&f->reset);if(x){fprintf(stderr,"PLAYER_DYNAMIC_CLASS14 stage=reset pose error=%d\n",x);e=x;}}
 if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 if(reset_nearby)ssx3_player_nearby_close(&p->nearby);
 if(!e)fprintf(stderr,"PLAYER_DYNAMIC_CLASS14 explicit_native14 controller_spline_A4_A8=1\n");
 return e;
}

/* Explicit Source native-operation inputs to the real 15A/15EE dispatch.
 * These are component commands against the loaded object, not a LUN run or
 * a fabricated queued event. Actor frames and contact are real owners. */
/* Authored BAM8 lane 2 program 0x0F08: real box contact, synchronous
 * impact context, native2 on that object and native13 on its authored peer. */
static int player_authored_collision_program(struct player_speech_fixture *f,struct ssx3_player *p,
 const struct ssx3_grid_script_actor_services *owners)
{
 const char *stage="real resources";int e=0,nearby=0,found=0;float original[4];memcpy(original,p->motion.position_990,16);
 struct ssx3_world_resource_collection *category=owners->world->category_count>8?owners->world->categories[8]:NULL;
 struct ssx3_grid_object *object=category&&category->slots[3]&&category->count[3]>0x57a?category->slots[3][0x57a].object:NULL;
 struct ssx3_grid_object *target=category&&category->slots[3]&&category->count[3]>0x826?category->slots[3][0x826].object:NULL;
 struct ssx3_world_contact contact={0};struct ssx3_player_impact impact={0};
 if(!object||!target||object==target||object->actor||target->actor||!object->material||object->material->kind!=2||
    !object->model||!p->motion.rider||p->motion.rider->count<1||p->motion.rider->count>20||p->impact_publication.contact.object)return ENODATA;
 uint32_t lane=UINT32_MAX;e=ssx3_grid_metadata_parent_select(&f->world.parent.metadata,object,2,&lane);
 if(!e&&lane!=0x0f08u)e=EIO;
 if(!e){stage="nearby open";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 if(!e)e=ssx3_player_physics_change_mode(p,&f->reset,0);
 if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 for(int32_t part=0;part<object->model->model.part_count&&!found&&!e;part++){
  const struct ssx3_patch_source_group *group=object->model->model.groups[part];if(!group)continue;
  float matrix[16];e=ssx3_grid_actor_object_part_transform(object,part,matrix);if(e)break;
  for(unsigned axis=0;axis<3&&!found&&!e;axis++)for(unsigned side=0;side<2&&!found&&!e;side++){
   float local[4],local_normal[4]={0,0,0,0},point[4],normal[4];
   for(unsigned k=0;k<3;k++)local[k]=(group->minimum[k]+group->maximum[k])*0.5f*object->draw.scale;
   local[axis]=(side?group->maximum[axis]:group->minimum[axis])*object->draw.scale;local[3]=1;
   local_normal[axis]=side?1.0f:-1.0f;ssx3_native_project_vector(point,local,matrix);ssx3_native_project_vector(normal,local_normal,matrix);
   float length=sqrtf(normal[0]*normal[0]+normal[1]*normal[1]+normal[2]*normal[2]);
   if(!player_dynamic_finite(point,4)||!player_dynamic_finite(normal,4)||!(length>0.001f))continue;
   for(int32_t sphere=0;sphere<p->motion.rider->count&&!found&&!e;sphere++){
    const struct ssx3_grid_collision_sphere *body=&p->motion.rider->parts[sphere];if(!(body->radius>0)||!isfinite(body->radius))continue;
    float delta[4];for(unsigned k=0;k<3;k++)delta[k]=point[k]+normal[k]*(body->radius*0.25f/length)-body->center[k];delta[3]=0;
    e=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=ssx3_player_frame_pose(p,&f->reset);if(e)break;
    ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
    struct ssx3_scene_spatial_box box;memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
    e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)break;
    e=ssx3_player_nearby_begin(&p->nearby,owners->object_pool,&box,&(int){0});if(e)break;
    struct ssx3_player_world_query query={0};struct ssx3_world_contact selected={0};float depth=0;int selected_hit=0;
    e=ssx3_player_nearby_collect_impacts(&p->nearby,p->motion.rider,f->reset.world,f->game.process->player.impact_zero_direction,&query);
    if(!e)e=ssx3_player_nearby_select_impact(p,&query,&selected,&depth,&selected_hit);if(e)break;
    if(selected_hit&&selected.object==object&&selected.part==part&&player_dynamic_finite(selected.normal,4)&&isfinite(depth)){
     contact=selected;found=1;
    }
   }
  }
 }
 if(!e&&!found){stage="real box collision selection";e=ENODATA;}
 if(!e){stage="real impact publication";for(unsigned k=0;k<4;k++)p->velocity[k]=contact.normal[k]*-500.0f;
  e=ssx3_player_impact_construct(p,owners->render,f->game.process->player.impact_zero_direction,&contact,&impact);
  if(!e)e=ssx3_player_impact_publish(&p->impact_publication,&contact,&impact);}
 int32_t old_selector=f->world_scripts.selected_player,old_count=f->world_scripts.event_count;
 if(!e)e=ssx3_player_nearby_complete(&p->nearby,owners->object_pool);
 if(!e){stage="authored lane2 via Player";e=ssx3_player_contact_script(p,&f->reset);
  if(!e&&(f->world_scripts.selected_player!=old_selector||f->world_scripts.current_object||f->world_scripts.current_impact||
    f->world_scripts.current_contact||f->world_scripts.event_count!=old_count+1||
    f->world_scripts.events[old_count].kind!=SSX3_WSCRIPT_OBJECT||
    f->world_scripts.events[old_count].value.object_handle!=object->draw.lighting_subject.handle||
    !object->actor||object->actor->source_class!=19||!target->actor||target->actor->source_class!=11))e=EIO;
 }
 if(!e){stage="authored native13 impact";struct ssx3_grid_disabled_actor *a=target->actor->disabled;float expected[4],base[4]={0,0,700,0};
  uint32_t bits;memcpy(&bits,&impact.strength,4);bits&=0x7fffffffu;float strength;memcpy(&strength,&bits,4);
  strength=ssx3_native_original_load_store_f32(strength);float gain=ssx3_native_original_load_store_f32(1.0f);
  _mm_storeu_ps(expected,_mm_add_ps(_mm_loadu_ps(base),_mm_mul_ps(_mm_mul_ps(_mm_loadu_ps(impact.origin),_mm_set1_ps(strength)),_mm_set1_ps(gain))));
  if(!a||a->debris_count!=17||!player_dynamic_finite(expected,4)||memcmp(expected,a->debris_base_velocity,16))e=EIO;}
 ssx3_player_impact_clear(&p->impact_publication);
 if(!e&&getenv("SSX3_NATIVE_TEST_CLASS37")){
  stage="Class37 writer/restore caller package";
  if(object->actor){e=ssx3_grid_actor_retire(object->actor);}
  if(!e)e=player_class37_stream_probe(f,owners,target);
 }
 if(target&&target->actor&&target->actor->kind==SSX3_GRID_ACTOR_DISABLED){struct ssx3_grid_disabled_actor *a=target->actor->disabled;int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
 if(object&&object->actor&&object->actor->kind==SSX3_GRID_ACTOR_DISABLED){struct ssx3_grid_disabled_actor *a=object->actor->disabled;int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
 if(!e&&nearby){stage="Player reset";e=ssx3_player_reset(p,&f->reset);if(!e)e=ssx3_player_frame_pose(p,&f->reset);
  if(!e){float delta[4];for(unsigned k=0;k<3;k++)delta[k]=original[k]-p->motion.position_990[k];delta[3]=0;
   e=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=ssx3_player_frame_pose(p,&f->reset);}
  if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);}
 if(nearby)ssx3_player_nearby_close(&p->nearby);
 if(e)fprintf(stderr,"PLAYER_AUTHORED_COLLISION stage=%s error=%d found=%d lane=%08x\n",stage,e,found,lane);
 else fprintf(stderr,"PLAYER_AUTHORED_COLLISION lane2_0f08 native2_native13_realimpact=1\n");
 return e;
}


/* Complete original lane2 program and its real attached emitter. */
static int player_authored_particle_program(struct player_speech_fixture *f,struct ssx3_player *p,
 const struct ssx3_grid_script_actor_services *owners,unsigned index,uint32_t expected_lane)
{
 const char *stage="real resources";int e=0,nearby=0,found=0,temporary_script=0;float original[4];memcpy(original,p->motion.position_990,16);
 struct ssx3_world_resource_collection *category=owners->world->category_count>8?owners->world->categories[8]:NULL;
 struct ssx3_grid_object *object=category&&category->slots[3]&&category->count[3]>index?category->slots[3][index].object:NULL;
 struct ssx3_world_contact contact={0};struct ssx3_player_impact impact={0};
 if(!object||object->actor||!object->material||object->material->kind!=2||
    !object->model||!p->motion.rider||p->motion.rider->count<1||p->motion.rider->count>20||p->impact_publication.contact.object)return ENODATA;
 uint32_t lane=UINT32_MAX;e=ssx3_grid_metadata_parent_select(&f->world.parent.metadata,object,2,&lane);
 if(!e&&lane!=expected_lane)e=EIO;
 if(!e){stage="real Script runtime publication";
  struct ssx3_native_game_process_context *process=f->game.process;
  if(process->script_runtime&&process->script_runtime!=f->script_owner)e=EBUSY;
  else if(!process->script_runtime){e=ssx3_native_game_process_script_publish(process,f->script_owner);if(!e)temporary_script=1;}
 }
 if(!e){stage="nearby open";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 if(!e)e=ssx3_player_physics_change_mode(p,&f->reset,0);
 if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 for(int32_t part=0;part<object->model->model.part_count&&!found&&!e;part++){
  const struct ssx3_patch_source_group *group=object->model->model.groups[part];if(!group)continue;
  float matrix[16];e=ssx3_grid_actor_object_part_transform(object,part,matrix);if(e)break;
  for(unsigned axis=0;axis<3&&!found&&!e;axis++)for(unsigned side=0;side<2&&!found&&!e;side++){
   float local[4],local_normal[4]={0,0,0,0},point[4],normal[4];
   for(unsigned k=0;k<3;k++)local[k]=(group->minimum[k]+group->maximum[k])*0.5f*object->draw.scale;
   local[axis]=(side?group->maximum[axis]:group->minimum[axis])*object->draw.scale;local[3]=1;
   local_normal[axis]=side?1.0f:-1.0f;ssx3_native_project_vector(point,local,matrix);ssx3_native_project_vector(normal,local_normal,matrix);
   float length=sqrtf(normal[0]*normal[0]+normal[1]*normal[1]+normal[2]*normal[2]);
   if(!player_dynamic_finite(point,4)||!player_dynamic_finite(normal,4)||!(length>0.001f))continue;
   for(int32_t sphere=0;sphere<p->motion.rider->count&&!found&&!e;sphere++){
    const struct ssx3_grid_collision_sphere *body=&p->motion.rider->parts[sphere];if(!(body->radius>0)||!isfinite(body->radius))continue;
    float delta[4];for(unsigned k=0;k<3;k++)delta[k]=point[k]+normal[k]*(body->radius*0.25f/length)-body->center[k];delta[3]=0;
    e=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=ssx3_player_frame_pose(p,&f->reset);if(e)break;
    ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
    struct ssx3_scene_spatial_box box;memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
    e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)break;
    e=ssx3_player_nearby_begin(&p->nearby,owners->object_pool,&box,&(int){0});if(e)break;
    struct ssx3_player_world_query query={0};struct ssx3_world_contact selected={0};float depth=0;int selected_hit=0;
    e=ssx3_player_nearby_collect_impacts(&p->nearby,p->motion.rider,f->reset.world,f->game.process->player.impact_zero_direction,&query);
    if(!e)e=ssx3_player_nearby_select_impact(p,&query,&selected,&depth,&selected_hit);if(e)break;
    if(selected_hit&&selected.object==object&&selected.part==part&&player_dynamic_finite(selected.normal,4)&&isfinite(depth)){
     contact=selected;found=1;
    }
   }
  }
 }
 if(!e&&!found){stage="real box collision selection";e=ENODATA;}
 if(!e){stage="real impact publication";for(unsigned k=0;k<4;k++)p->velocity[k]=contact.normal[k]*-500.0f;
  e=ssx3_player_impact_construct(p,owners->render,f->game.process->player.impact_zero_direction,&contact,&impact);
  if(!e)e=ssx3_player_impact_publish(&p->impact_publication,&contact,&impact);}
 int32_t old_selector=f->world_scripts.selected_player,old_count=f->world_scripts.event_count;
 uint32_t children_before=f->game.process->emitter_count_37de34;
 uint32_t attachments_before=f->game.process->attachment_count_37de30;
 float intensity_before=expected_lane==0x1c08u?p->effect_intensity_354:p->air_stream_intensity;
 if(!e)e=ssx3_player_nearby_complete(&p->nearby,owners->object_pool);
 if(!e){stage="authored lane2 native27/69/1/25";e=ssx3_player_contact_script(p,&f->reset);
  if(!e&&(f->world_scripts.selected_player!=old_selector||f->world_scripts.current_object||f->world_scripts.current_impact||
    f->world_scripts.current_contact||f->world_scripts.event_count!=old_count+1||
    f->world_scripts.events[old_count].kind!=SSX3_WSCRIPT_OBJECT||
    f->world_scripts.events[old_count].value.object_handle!=object->draw.lighting_subject.handle||
    !object->actor||object->actor->source_class!=0||!object->actor->class0||
    !object->actor->class0->attachments||!object->actor->class0->attachments->particles||
    f->game.process->emitter_count_37de34!=children_before+1u||
    f->game.process->attachment_count_37de30!=attachments_before+1u))e=EIO;
  float actual=expected_lane==0x1c08u?p->effect_intensity_354:p->air_stream_intensity;
  if(!e&&actual!=ssx3_native_original_add_f32(5.0f,intensity_before))e=EIO;
 }
 ssx3_player_impact_clear(&p->impact_publication);
 struct ssx3_grid_class0_actor *actor=object&&object->actor&&object->actor->source_class==0?object->actor->class0:NULL;
 struct ssx3_grid_particle_child *child=actor&&actor->attachments?actor->attachments->particles:NULL;
 if(!e){stage="native69 real child controls";struct ssx3_wscript_vm_argument args[2]={0};struct ssx3_world_map_value out={0};
  args[0].slot=0;args[0].value.type=1;args[0].value.value.bits=object->draw.lighting_subject.handle;
  args[1].slot=1;args[1].value.type=1;
  for(unsigned action=0;action<2&&!e;action++){args[1].value.value.bits=action;
   e=ssx3_wscript_invoke_native(&f->world_scripts,69,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
   if(!e&&(actor->attachments->particles!=child||child->emitter.enabled||child->emitter.finished))e=EIO;}
 }
 if(!e){stage="native97 draw child";struct ssx3_wscript_vm_argument icon_args[3]={0};struct ssx3_world_map_value out={0};
  icon_args[0].slot=0;icon_args[0].value.type=1;icon_args[0].value.value.bits=object->draw.lighting_subject.handle;
  icon_args[1].slot=1;icon_args[1].value.type=1;icon_args[1].value.value.bits=1;
  icon_args[2].slot=8;icon_args[2].value.type=1;icon_args[2].value.value.bits=20;
  e=ssx3_wscript_invoke_native(&f->world_scripts,97,icon_args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(!actor->attachments->particles||actor->attachments->particles->source_kind!=3||actor->attachments->particles->next!=child))e=EIO;
 }
 struct ssx3_grid_particle_child *track=NULL;uint32_t track_before=f->game.process->track_child_count_37de38;
 if(!e){stage="native26 drawn track";struct ssx3_wscript_vm_argument a[4]={0};struct ssx3_world_map_value result={0};float phase=.25f;
  a[0].slot=54;a[0].value.type=1;a[0].value.value.bits=object->draw.lighting_subject.handle;
  a[1].slot=5;a[1].value.type=2;memcpy(&a[1].value.value.bits,&phase,4);
  a[2].slot=55;a[2].value.type=1;a[2].value.value.bits=0;
  a[3].slot=49;a[3].value.type=1;a[3].value.value.bits=22;
  e=ssx3_wscript_invoke_native(&f->world_scripts,26,a,4,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
  track=actor->attachments->particles;
  if(!e&&(!track||track->source_kind!=2||!track->next||track->next->source_kind!=3||track->next->next!=child||f->game.process->track_child_count_37de38!=track_before+1))e=EIO;
 }
 if(!e){stage="real child frame";float before=child->emitter.remaining;
  e=ssx3_grid_class0_frame(actor);if(!e&&(!child->emitter.enabled||child->emitter.finished||
   ssx3_native_original_compare_f32(child->emitter.remaining,before)!=SSX3_NUM_LESS))e=EIO;
 }
 if(!e){stage="actual view and particle draw";struct ssx3_renderer_process *renderer=f->game.process->startup->renderer_process;
  struct ssx3_renderer *r=owners->render->renderer;
  if(!renderer||!renderer->renderer||&renderer->renderer->renderer!=r||!f->game.views||!f->game.views->owned_views[0])e=ENODATA;
  else {struct ssx3_camera_state *camera=r->camera;int pushed=0;
   if(!camera||camera<r->owner->cameras||camera>=r->owner->cameras+3)e=EBUSY;
   else {memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
    if(!ssx3_renderer_view_stack_push(r,&renderer->view))e=EBUSY;else pushed=1;
    if(!e)e=ssx3_game_view_controller_reset(f->game.views->controllers[0],ssx3_player_manager_tick(f->game.players));
    if(!e)e=ssx3_game_view_update(f->game.views->owned_views[0]);
    if(!e)e=ssx3_game_view_apply(f->game.views->owned_views[0],&renderer->view);
    struct ssx3_animated_points_command *before=r->animated_points_cursor;struct ssx3_animated_points_variant_command *track_commands=r->animated_points_variant_cursor;uint32_t before_quads=r->quad_vertices_used;
    if(!e&&(!r->effect_assets||r->effect_assets->selectors[22]<0||r->effect_assets->selectors[38]<0))e=ENODATA;
    if(!e)e=ssx3_grid_class0_draw_particles(actor,r);
    if(!e&&r->animated_points_cursor==before)e=EIO;
    if(!e&&r->animated_points_variant_cursor==track_commands)e=EIO;
    if(!e)fprintf(stderr,"PLAYER_CHILD3_DRAW source_point_gate quad_vertices=%u\n",r->quad_vertices_used-before_quads);
    if(!e){struct ssx3_command_banks *banks=&r->owner->commands;ssx3_command_bank_sort(r,banks);
     ssx3_command_bank_execute_before(banks,r,64);
     if(ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||
        !ssx3_command_bank_reset(banks,(unsigned)r->frame_number%2))e=EIO;}
    if(pushed&&!ssx3_renderer_view_stack_pop(r,&renderer->view)&&!e)e=EIO;
    ssx3_renderer_pop_camera(r);
   }
  }
 }
 if(!e){stage="native69 child3 retirement";struct ssx3_wscript_vm_argument ctl[2]={0};struct ssx3_world_map_value result={0};
  ctl[0].slot=0;ctl[0].value.type=1;ctl[0].value.value.bits=object->draw.lighting_subject.handle;
  ctl[1].slot=1;ctl[1].value.type=1;ctl[1].value.value.bits=1;
  e=ssx3_wscript_invoke_native(&f->world_scripts,69,ctl,2,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
  if(!e&&(actor->attachments->particles!=track||track->next!=child))e=EIO;
 }
 if(nearby){ssx3_player_nearby_close(&p->nearby);nearby=0;}
 if(!e){stage="actual actor lifetime";unsigned frames=0;
  while(object->actor&&object->actor->source_class==0&&frames++<120){e=ssx3_grid_class0_frame(object->actor->class0);if(e)break;}
  if(!e&&(object->actor&&object->actor->source_class==0))e=EIO;
  if(!e&&(f->game.process->emitter_count_37de34!=children_before||
    f->game.process->attachment_count_37de30!=attachments_before||f->game.process->track_child_count_37de38!=track_before))e=EIO;
 }
 if(object&&object->actor&&object->actor->source_class==0){struct ssx3_grid_class0_actor *old=object->actor->class0;int x=ssx3_grid_class0_close(&old);if(!e)e=x;}
 if(object&&object->actor&&object->actor->kind==SSX3_GRID_ACTOR_DISABLED){struct ssx3_grid_disabled_actor *old=object->actor->disabled;int x=ssx3_grid_disabled_actor_close(&old);if(!e)e=x;}
 if(!e&&expected_lane==0x1c08u){stage="native25 standalone class13";
  struct ssx3_wscript_vm_argument args[2]={0};struct ssx3_world_map_value out={0};
  args[0].slot=54;args[0].value.type=1;args[0].value.value.bits=object->draw.lighting_subject.handle;
  args[1].slot=2;args[1].value.type=2;float duration=0.05f;memcpy(&args[1].value.value.bits,&duration,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,25,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  struct ssx3_grid_class0_actor *standalone=object->actor&&object->actor->source_class==13?object->actor->class0:NULL;
  if(!e&&(!standalone||!standalone->attachments||!standalone->attachments->particles))e=EIO;
  if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
  if(!e){struct ssx3_grid_particle_child *particle=standalone->attachments->particles;
   for(unsigned frame=0;frame<30&&!e&&!particle->emitter.finished;frame++)
    e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
   if(!e&&(!particle->emitter.finished||object->actor!=&standalone->actor||standalone->attachments->particles!=particle))e=EIO;
  }
  if(standalone){int x=ssx3_grid_actor_retire(&standalone->actor);if(!e)e=x;}
  if(!e&&(object->actor||f->game.process->emitter_count_37de34!=children_before||f->game.process->attachment_count_37de30!=attachments_before))e=EIO;
  if(!e){stage="native25 negative duration";struct ssx3_wscript_vm_argument inf[5]={0};struct ssx3_world_map_value result={0};
   const unsigned slots[5]={54,0,2,3,5};float duration=-1.0f,scale=1.5f,phase=0.25f;
   for(unsigned i=0;i<5;i++)inf[i].slot=slots[i];inf[0].value.type=1;inf[0].value.value.bits=object->draw.lighting_subject.handle;
   inf[1].value.type=1;inf[1].value.value.bits=35;inf[2].value.type=inf[3].value.type=inf[4].value.type=2;
   memcpy(&inf[2].value.value.bits,&duration,4);memcpy(&inf[3].value.value.bits,&scale,4);memcpy(&inf[4].value.value.bits,&phase,4);
   e=ssx3_wscript_invoke_native(&f->world_scripts,25,inf,5,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
   struct ssx3_grid_class0_actor *live=object->actor&&object->actor->source_class==13?object->actor->class0:NULL;
   struct ssx3_grid_particle_child *child=live&&live->attachments?live->attachments->particles:NULL;
   if(!e&&(!child||!(child->emitter.curve.time_step>0.0f)))e=EIO;
   uint32_t cursor=child?child->emitter.curve.random_cursor:0;if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
   for(unsigned i=0;i<30&&!e;i++)e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
   if(!e&&(object->actor!=&live->actor||child->emitter.finished||!(child->emitter.remaining<0.0f)||child->emitter.curve.random_cursor==cursor))e=EIO;
   if(live){int x=ssx3_grid_actor_retire(&live->actor);if(!e)e=x;}
   if(!e&&(object->actor||f->game.process->emitter_count_37de34!=children_before||f->game.process->attachment_count_37de30!=attachments_before))e=EIO;
  }
  if(!e)fprintf(stderr,"PLAYER_STANDALONE_PARTICLE native25_finished_infinite_retired=1\n");
 }
 if(!e){stage="reopen nearby";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 if(!e&&nearby){stage="Player reset";e=ssx3_player_reset(p,&f->reset);if(!e)e=ssx3_player_frame_pose(p,&f->reset);
  if(!e){float delta[4];for(unsigned k=0;k<3;k++)delta[k]=original[k]-p->motion.position_990[k];delta[3]=0;
   e=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=ssx3_player_frame_pose(p,&f->reset);}
  if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);}
 if(nearby)ssx3_player_nearby_close(&p->nearby);
 if(temporary_script){int x=ssx3_native_game_process_script_begin_retire(f->game.process,f->script_owner);
  if(!x)x=ssx3_native_game_process_script_unpublish(f->game.process,f->script_owner);if(!e)e=x;}
 if(e)fprintf(stderr,"PLAYER_AUTHORED_PARTICLE stage=%s error=%d found=%d lane=%08x\n",stage,e,found,lane);
 else fprintf(stderr,"PLAYER_AUTHORED_PARTICLE lane=%08x native27_69_1_25_frame_draw_retire=1\n",lane);
 return e;
}



/* Actual nearby-selected contact drives the common non-air response. */
static int player_other_mode_impact(struct player_speech_fixture *f,struct ssx3_player *p,
 const struct ssx3_grid_script_actor_services *owners,int mode)
{
 const char *stage="real resources";int e=0,nearby=0,found=0;float original[4];memcpy(original,p->motion.position_990,16);
 struct ssx3_world_resource_collection *category=owners->world->category_count>8?owners->world->categories[8]:NULL;
 struct ssx3_grid_object *object=category&&category->slots[3]&&category->count[3]>0x03c?category->slots[3][0x03c].object:NULL;
 struct ssx3_world_contact contact={0};struct ssx3_player_impact impact={0};float hit_depth=0;
 if(!object||object->actor||!object->material||object->material->kind!=2||
    !object->model||!p->motion.rider||p->motion.rider->count<1||p->motion.rider->count>20||p->impact_publication.contact.object)return ENODATA;
 uint32_t lane=UINT32_MAX;e=ssx3_grid_metadata_parent_select(&f->world.parent.metadata,object,2,&lane);
 if(!e){stage="nearby open";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 if(!e)e=ssx3_player_physics_change_mode(p,&f->reset,0);
 if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 for(int32_t part=0;part<object->model->model.part_count&&!found&&!e;part++){
  const struct ssx3_patch_source_group *group=object->model->model.groups[part];
  if(!group||(size_t)part>=object->material->part_count||!object->material->parts||
     !object->material->parts[part].factor||!(object->material->parts[part].flags&1u))continue;
  float matrix[16];e=ssx3_grid_actor_object_part_transform(object,part,matrix);if(e)break;
  for(unsigned axis=0;axis<3&&!found&&!e;axis++)for(unsigned side=0;side<2&&!found&&!e;side++){
   float local[4],local_normal[4]={0,0,0,0},point[4],normal[4];
   for(unsigned k=0;k<3;k++)local[k]=(group->minimum[k]+group->maximum[k])*0.5f*object->draw.scale;
   local[axis]=(side?group->maximum[axis]:group->minimum[axis])*object->draw.scale;local[3]=1;
   local_normal[axis]=side?1.0f:-1.0f;ssx3_native_project_vector(point,local,matrix);ssx3_native_project_vector(normal,local_normal,matrix);
   float length=sqrtf(normal[0]*normal[0]+normal[1]*normal[1]+normal[2]*normal[2]);
   if(!player_dynamic_finite(point,4)||!player_dynamic_finite(normal,4)||!(length>0.001f))continue;
   for(int32_t sphere=0;sphere<p->motion.rider->count&&!found&&!e;sphere++){
    const struct ssx3_grid_collision_sphere *body=&p->motion.rider->parts[sphere];if(!(body->radius>0)||!isfinite(body->radius))continue;
    float delta[4];for(unsigned k=0;k<3;k++)delta[k]=point[k]+normal[k]*(body->radius*0.25f/length)-body->center[k];delta[3]=0;
    e=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=ssx3_player_frame_pose(p,&f->reset);if(e)break;
    ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
    struct ssx3_scene_spatial_box box;memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
    e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)break;
    e=ssx3_player_nearby_begin(&p->nearby,owners->object_pool,&box,&(int){0});if(e)break;
    struct ssx3_player_world_query query={0};struct ssx3_world_contact selected={0};float depth=0;int selected_hit=0;
    e=ssx3_player_nearby_collect_impacts(&p->nearby,p->motion.rider,f->reset.world,f->game.process->player.impact_zero_direction,&query);
    if(!e)e=ssx3_player_nearby_select_impact(p,&query,&selected,&depth,&selected_hit);if(e)break;
    if(selected_hit&&selected.object==object&&selected.part==part&&player_dynamic_finite(selected.normal,4)&&isfinite(depth)){
     contact=selected;hit_depth=depth;found=1;
    }
   }
  }
 }
 if(!e&&!found){stage="real box collision selection";e=ENODATA;}
 if(!e){stage="real mode and physical impact";
  stage="change submode";e=ssx3_player_physics_change_submode(p,&f->reset,0);
  if(!e){stage="change mode";e=ssx3_player_physics_change_mode(p,&f->reset,mode);}
  for(unsigned k=0;k<4;k++)p->velocity[k]=contact.normal[k]*-5.0f;
  float before[4];memcpy(before,p->velocity,16);
  if(!e){stage="construct impact";e=ssx3_player_impact_construct(p,owners->render,f->game.process->player.impact_zero_direction,&contact,&impact);}
  if(!e){stage="object response";e=ssx3_player_impact_object_response(p,&f->reset,&contact,&impact,hit_depth);}
  if(!e){stage="response velocity";if(!player_dynamic_finite(p->velocity,4)||!memcmp(before,p->velocity,16))e=EIO;}
 }
 if(!e&&nearby){stage="Player reset";e=ssx3_player_reset(p,&f->reset);if(!e)e=ssx3_player_frame_pose(p,&f->reset);
  if(!e){float delta[4];for(unsigned k=0;k<3;k++)delta[k]=original[k]-p->motion.position_990[k];delta[3]=0;
   e=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=ssx3_player_frame_pose(p,&f->reset);}
  if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);}
 if(nearby)ssx3_player_nearby_close(&p->nearby);
 if(e)fprintf(stderr,"PLAYER_OTHER_MODE_IMPACT mode=%d stage=%s error=%d found=%d lane=%08x\n",mode,stage,e,found,lane);
 else fprintf(stderr,"PLAYER_OTHER_MODE_IMPACT mode=%d real_object_response=1\n",mode);
 return e;
}



/* Explicit native27 component arguments use the real Human score owner. */
static int player_native27_score(struct player_speech_fixture *f,struct ssx3_player *p)
{
 struct ssx3_wscript_vm_argument args[4]={0};struct ssx3_world_map_value result={0};
 if(!f||!p||p->effect_value_370==3||!isfinite(p->effect_scalar_364))return ENODATA;
 float before=p->effect_scalar_364;
 args[0].slot=0;args[0].value.type=1;args[0].value.value.bits=(uint32_t)p->selection_index;
 args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=3;
 args[2].slot=2;args[2].value.type=1;args[2].value.value.bits=before>0?UINT32_MAX:1;
 args[3].slot=1;args[3].value.type=1;args[3].value.value.bits=4;
 int e=ssx3_wscript_invoke_native(&f->world_scripts,27,args,4,&result);
 ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
 if(!e&&(!isfinite(p->effect_scalar_364)||p->effect_scalar_364==before))e=EIO;
 if(!e){args[1].value.value.bits=7;e=ssx3_wscript_invoke_native(&f->world_scripts,27,args,2,&result);
  ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});}
 if(!e){args[1].value.value.bits=6;args[2].value.value.bits=2;
  uint32_t before_total;memcpy(&before_total,&p->metrics->statistics.total_score,4);int32_t live=p->metrics->live_score;
  double work=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(2),p->metrics->score_scale);
  uint32_t points=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_add_memory_extended(work,0.5f));
  e=ssx3_wscript_invoke_native(&f->world_scripts,27,args,3,&result);
  ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
  uint32_t actual;memcpy(&actual,&p->metrics->statistics.total_score,4);
  if(!e&&(actual!=before_total+points||p->metrics->live_score!=live))e=EIO;}
 if(e)fprintf(stderr,"PLAYER_NATIVE27_SCORE error=%d before=%a after=%a\n",e,before,p->effect_scalar_364);
 else fprintf(stderr,"PLAYER_NATIVE27_SCORE explicit_selector_coercion_order_score_and_total=1\n");
 return e;
}

/* Explicit native27 inputs exercise the real Human virtuals and owners. */
static int player_native27_tricks(struct player_speech_fixture *f,struct ssx3_player *p)
{
 if(!f||!p||!p->metrics)return EINVAL;
 struct ssx3_wscript_vm_argument args[3]={0};struct ssx3_world_map_value result={0};
 args[0].slot=0;args[0].value.type=1;args[0].value.value.bits=(uint32_t)p->selection_index;
 args[1].slot=1;args[1].value.type=1;args[2].slot=2;args[2].value.type=1;args[2].value.value.bits=1;
 float previous[2]={p->effect_intensity_354,p->air_stream_intensity};
 int e=0;const char *stage="intensity 1";
 for(unsigned i=0;i<2&&!e;i++){
  args[1].value.value.bits=i+1;e=ssx3_wscript_invoke_native(&f->world_scripts,27,args,3,&result);
  ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
  float actual=i?p->air_stream_intensity:p->effect_intensity_354;
  if(!e&&actual!=ssx3_native_original_add_f32(1.0f,previous[i]))e=EIO;
  stage="intensity 2";
 }
 if(!e){stage="ground trick decline";uint32_t count=p->metrics->statistics.statistic_34;
  args[1].value.value.bits=3;args[2].value.value.bits=2;
  e=ssx3_wscript_invoke_native(&f->world_scripts,27,args,3,&result);
  ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
  if(!e&&p->metrics->statistics.statistic_34!=count)e=EIO;}
 if(!e){stage="mode 1";e=ssx3_player_physics_change_mode(p,&f->reset,1);}
 uint32_t count=p->metrics->statistics.statistic_34;float maximum=p->metrics->trick.multiplier;
 if(!e){stage="trick metric";args[1].value.value.bits=3;args[2].value.value.bits=2;
  e=ssx3_wscript_invoke_native(&f->world_scripts,27,args,3,&result);
  ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
  if(!e&&(p->metrics->statistics.statistic_34!=count+1u||
    (maximum<2.0f&&p->metrics->hud&&p->metrics->trick.multiplier!=2.0f)))e=EIO;}
 if(!e){stage="restore mode";e=ssx3_player_physics_change_mode(p,&f->reset,0);}
 if(e)fprintf(stderr,"PLAYER_NATIVE27_TRICKS stage=%s error=%d mode=%d\n",stage,e,p->physics.mode);
 else fprintf(stderr,"PLAYER_NATIVE27_TRICKS real_intensity_cues_speech_and_metric=1\n");
 return e;
}

/* Authored lane 2: real selected collision calls 157A20 command 5. */
static int player_authored_recovery_program(struct player_speech_fixture *f,struct ssx3_player *p,
 const struct ssx3_grid_script_actor_services *owners)
{
 const char *stage="real resources";int e=0,nearby=0,found=0;float original[4];memcpy(original,p->motion.position_990,16);
 struct ssx3_world_resource_collection *category=owners->world->category_count>8?owners->world->categories[8]:NULL;
 struct ssx3_grid_object *object=category&&category->slots[3]&&category->count[3]>0x25c?category->slots[3][0x25c].object:NULL;
 struct ssx3_world_contact contact={0};struct ssx3_player_impact impact={0};
 if(!object||object->actor||!object->material||object->material->kind!=2||
    !object->model||!p->motion.rider||p->motion.rider->count<1||p->motion.rider->count>20||p->impact_publication.contact.object)return ENODATA;
 uint32_t lane=UINT32_MAX;e=ssx3_grid_metadata_parent_select(&f->world.parent.metadata,object,2,&lane);
 if(!e&&lane!=0x2e08u)e=EIO;
 if(!e){stage="nearby open";e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 if(!e)e=ssx3_player_physics_change_mode(p,&f->reset,0);
 if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 for(int32_t part=0;part<object->model->model.part_count&&!found&&!e;part++){
  const struct ssx3_patch_source_group *group=object->model->model.groups[part];if(!group)continue;
  float matrix[16];e=ssx3_grid_actor_object_part_transform(object,part,matrix);if(e)break;
  for(unsigned axis=0;axis<3&&!found&&!e;axis++)for(unsigned side=0;side<2&&!found&&!e;side++){
   float local[4],local_normal[4]={0,0,0,0},point[4],normal[4];
   for(unsigned k=0;k<3;k++)local[k]=(group->minimum[k]+group->maximum[k])*0.5f*object->draw.scale;
   local[axis]=(side?group->maximum[axis]:group->minimum[axis])*object->draw.scale;local[3]=1;
   local_normal[axis]=side?1.0f:-1.0f;ssx3_native_project_vector(point,local,matrix);ssx3_native_project_vector(normal,local_normal,matrix);
   float length=sqrtf(normal[0]*normal[0]+normal[1]*normal[1]+normal[2]*normal[2]);
   if(!player_dynamic_finite(point,4)||!player_dynamic_finite(normal,4)||!(length>0.001f))continue;
   for(int32_t sphere=0;sphere<p->motion.rider->count&&!found&&!e;sphere++){
    const struct ssx3_grid_collision_sphere *body=&p->motion.rider->parts[sphere];if(!(body->radius>0)||!isfinite(body->radius))continue;
    float delta[4];for(unsigned k=0;k<3;k++)delta[k]=point[k]+normal[k]*(body->radius*0.25f/length)-body->center[k];delta[3]=0;
    e=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=ssx3_player_frame_pose(p,&f->reset);if(e)break;
    ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
    struct ssx3_scene_spatial_box box;memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
    e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)break;
    e=ssx3_player_nearby_begin(&p->nearby,owners->object_pool,&box,&(int){0});if(e)break;
    struct ssx3_player_world_query query={0};struct ssx3_world_contact selected={0};float depth=0;int selected_hit=0;
    e=ssx3_player_nearby_collect_impacts(&p->nearby,p->motion.rider,f->reset.world,f->game.process->player.impact_zero_direction,&query);
    if(!e)e=ssx3_player_nearby_select_impact(p,&query,&selected,&depth,&selected_hit);if(e)break;
    if(selected_hit&&selected.object==object&&selected.part==part&&player_dynamic_finite(selected.normal,4)&&isfinite(depth)){
     contact=selected;found=1;
    }
   }
  }
 }
 if(!e&&!found){stage="real box collision selection";e=ENODATA;}
 if(!e){stage="real impact publication";for(unsigned k=0;k<4;k++)p->velocity[k]=contact.normal[k]*-500.0f;
  e=ssx3_player_impact_construct(p,owners->render,f->game.process->player.impact_zero_direction,&contact,&impact);
  if(!e)e=ssx3_player_impact_publish(&p->impact_publication,&contact,&impact);}
 int32_t old_selector=f->world_scripts.selected_player,old_count=f->world_scripts.event_count;
 if(!e)e=ssx3_player_nearby_complete(&p->nearby,owners->object_pool);
 if(!e){stage="authored native27 recovery";e=ssx3_player_contact_script(p,&f->reset);
  if(!e&&(f->world_scripts.selected_player!=old_selector||f->world_scripts.current_object||f->world_scripts.current_impact||
    f->world_scripts.current_contact||f->world_scripts.event_count!=old_count+1||
    f->world_scripts.events[old_count].kind!=SSX3_WSCRIPT_OBJECT||
    f->world_scripts.events[old_count].value.object_handle!=object->draw.lighting_subject.handle||
    p->physics.mode!=3||p->physics.submode!=9||!p->physics.recovery.triggered))e=EIO;
 }
 ssx3_player_impact_clear(&p->impact_publication);
 if(!e){stage="real recovery and transition retirement";
  struct ssx3_transition_manager *transition=f->game.transition[p->local_human_index];
  if(!transition||!transition->active)e=EIO;
  unsigned frames=0;
  while(!e&&p->physics.submode==9&&frames++<120){
   e=ssx3_player_recovery_frame(p,&f->reset);
   if(!e)e=ssx3_transition_manager_update_plain(transition,f->game.process);
  }
  if(!e&&(frames>=120||p->physics.submode==9||transition->active))e=EIO;
 }
 if(!e&&nearby){stage="Player reset";e=ssx3_player_reset(p,&f->reset);if(!e)e=ssx3_player_frame_pose(p,&f->reset);
  if(!e){float delta[4];for(unsigned k=0;k<3;k++)delta[k]=original[k]-p->motion.position_990[k];delta[3]=0;
   e=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=ssx3_player_frame_pose(p,&f->reset);}
  if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);}
 if(nearby)ssx3_player_nearby_close(&p->nearby);
 if(e)fprintf(stderr,"PLAYER_AUTHORED_RECOVERY stage=%s error=%d found=%d lane=%08x\n",stage,e,found,lane);
 else fprintf(stderr,"PLAYER_AUTHORED_RECOVERY lane2_2e08 native27_realcontact=1\n");
 return e;
}


/* Exercise 1E3540 -> 1DCF70 with the real empty, spline-only and path1
 * attachment states. Native19/28 inputs are explicit component commands. */
static int player_basic_controller_command(struct player_speech_fixture *f,const struct ssx3_grid_script_actor_services *owners,
 struct ssx3_grid_object *object)
{
 if(!f||!owners||!object||!object->actor||object->actor->kind!=SSX3_GRID_ACTOR_BASIC)return EINVAL;
 const char *stage="empty";struct ssx3_grid_actor *identity=object->actor;unsigned source_class=identity->source_class;struct ssx3_grid_basic_actor *basic=identity->basic;struct ssx3_world_map_value out={0};
 struct ssx3_wscript_vm_argument args[3]={0};args[0].slot=0;args[0].value.type=1;args[0].value.value.bits=object->draw.lighting_subject.handle;
 args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=402;
 if(basic->base.attachments)return EBUSY;
 int e=ssx3_wscript_invoke_native(&f->world_scripts,28,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 if(!e){stage="spline only";const struct ssx3_grid_script_spline_parameters spline={-1,0x8008,1,0};e=ssx3_grid_script_attach_spline(owners,object,&spline);}
 if(!e&&(!basic->base.attachments||!basic->base.attachments->splines||basic->base.attachments->controller))e=EIO;
 if(!e){e=ssx3_wscript_invoke_native(&f->world_scripts,28,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 if(!e){stage="path1 attach";args[1].value.value.bits=0x8008;e=ssx3_wscript_invoke_native(&f->world_scripts,19,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 struct ssx3_grid_class4_controller *c=basic->base.attachments?basic->base.attachments->controller:NULL;
 if(!e&&(!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1||!isfinite(c->path.total)||c->path.total<=1.0f))e=EIO;
 if(!e){stage="path interior";float initial=ssx3_native_original_mul_f32(c->path.total,0.5f);
  args[2].slot=6;args[2].value.type=2;memcpy(&args[2].value.value.bits,&initial,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,19,args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  c=basic->base.attachments?basic->base.attachments->controller:NULL;if(!e&&(!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1))e=EIO;}
 if(!e){stage="native28 speed";float speed=0.03f;args[1].value.value.bits=400;
  args[2].slot=2;args[2].value.type=2;memcpy(&args[2].value.value.bits,&speed,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,28,args,3,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(!isfinite(c->speed)||c->speed<=0.0f))e=EIO;}
 if(!e){stage="native28 reverse";float speed=c->speed;args[1].value.value.bits=402;e=ssx3_wscript_invoke_native(&f->world_scripts,28,args,2,&out);
  ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});if(!e&&c->speed!=-speed)e=EIO;}
 if(!e){stage="actual frame";float before=c->distance;e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,NULL,owners->render,0);
  if(!e&&object->actor!=identity)e=EIO;
  if(!e)e=ssx3_grid_actor_process_update_spatial(owners->actors,1);
  if(!e&&(!isfinite(c->distance)||c->distance==before))e=EIO;}
 if(e)fprintf(stderr,"PLAYER_BASIC_FORWARD class=%u stage=%s error=%d\n",source_class,stage,e);
 else fprintf(stderr,"PLAYER_BASIC_FORWARD class=%u empty_spline_path1_reverse_frame=1\n",basic->base.actor.source_class);
 return e;
}

static int player_basic_variant_component(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_actor_process *actors,struct ssx3_grid_world *w,struct ssx3_scene_spatial_owner *scene,
 struct ssx3_grid_object *object,unsigned cls)
{
 if(!f||!p||!actors||!w||!scene||!object||(cls!=2&&cls!=3))return EINVAL;
 const char *variant_stage="native4/5";
 struct ssx3_wscript_vm_argument args[2]={0};struct ssx3_world_map_value out={0};
 args[0].slot=0;args[0].value.type=1;args[0].value.value.bits=object->draw.lighting_subject.handle;
 size_t n=1;
 if(cls==3){ /* Start 0; real default end -1 selects the model bound. */
  args[1].slot=10;args[1].value.type=2;args[1].value.value.bits=0;n=2;
 }
 int e=ssx3_wscript_invoke_native(&f->world_scripts,cls==2?4:5,args,n,&out);
 ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 struct ssx3_grid_basic_actor *basic=object->actor&&object->actor->kind==SSX3_GRID_ACTOR_BASIC?object->actor->basic:NULL;
 if(!e&&(!basic||basic->base.actor.source_class!=cls))e=EIO;
 if(!e){variant_stage="actor flush";e=ssx3_grid_actor_process_flush(actors,1);}
 float before_local[16]={0};
 if(!e&&cls==3){float transform[16];
  if(basic->base.part_count<=1||!basic->base.motions[1].secondary||!basic->base.motions[1].secondary->curve_count)e=ENODATA;
  if(!e)e=ssx3_grid_class4_part_transform(&basic->base,1,transform);
  if(!e)memcpy(before_local,basic->base.motions[1].local_matrix,sizeof before_local);
 }
 if(!e){variant_stage="native28";
  struct ssx3_wscript_vm_argument command[3]={0};
  command[0].slot=0;command[0].value.type=1;command[0].value.value.bits=object->draw.lighting_subject.handle;
  command[1].slot=1;command[1].value.type=1;command[1].value.value.bits=cls==2?0x8c:0x82;
  float magnitude=cls==2?30.0f:0.0f;command[2].slot=2;command[2].value.type=2;memcpy(&command[2].value.value.bits,&magnitude,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,28,command,3,&out);
  ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 }
 float before=0.0f;
 if(!e)before=cls==2?basic->base.position_28:((struct ssx3_grid_basic_class3 *)basic)->progress;
 variant_stage="initial frames";for(unsigned i=0;i<4&&!e;i++){
  e=ssx3_grid_actor_process_update(actors,1,w,scene,NULL,f->world.render,0);
  if(!e)e=ssx3_grid_actor_process_update_spatial(actors,1);
 }
 if(!e){float after=cls==2?basic->base.position_28:((struct ssx3_grid_basic_class3 *)basic)->progress;
  if(!isfinite(after)||ssx3_native_float_equal(before,after))e=EIO;}
 if(!e&&cls==3){
  struct ssx3_grid_basic_class3 *v=(void *)basic;float transform[16],expected[16];
  if(!v->active||v->finished||memcmp(v->snapshot[1],before_local,sizeof before_local))e=EIO;
  if(!e)e=ssx3_grid_class4_part_transform(&basic->base,1,transform);
  memcpy(expected,before_local,sizeof expected);ssx3_native_matrix_multiply(expected,before_local);
  if(!e&&(!player_dynamic_finite(transform,16)||!player_dynamic_finite(basic->base.motions[1].local_matrix,16)||
   memcmp(expected,basic->base.motions[1].local_matrix,sizeof expected)||
   !memcmp(before_local,basic->base.motions[1].local_matrix,sizeof before_local)))e=EIO;
 }
 int nearby=0;
 if(!e){e=ssx3_player_nearby_open(&p->nearby,scene);if(!e)nearby=1;}
 if(!e){variant_stage="original contact";e=player_controller_contact(f,p,object,0);}
 if(nearby)ssx3_player_nearby_close(&p->nearby);
 if(!e){variant_stage="existing controller commands";e=player_basic_controller_command(f,f->world_scripts.actor_services,object);}
 if(!e){variant_stage="existing particle";e=player_animated_particle_component(f,p,object,f->world_scripts.actor_services);}
 /* Replace the real path1 controller after the existing empty-attachment
  * checks; this is a separate collision with a real Player reset. */
 const char *snapshot_stage="native95 first replacement";int snapshot_started=!e;
 if(!e){
  struct ssx3_wscript_vm_argument target={0};struct ssx3_world_map_value result={0};
  target.slot=0;target.value.type=1;target.value.value.bits=object->draw.lighting_subject.handle;
  e=ssx3_wscript_invoke_native(&f->world_scripts,95,&target,1,&result);
  ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
  if(!e&&(!basic->base.attachments||!basic->base.attachments->controller||
     basic->base.attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT))e=EIO;
  if(!e){snapshot_stage="native95 second replacement";
   e=ssx3_wscript_invoke_native(&f->world_scripts,95,&target,1,&result);
   ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});}
  if(!e&&(!basic->base.attachments->controller||
     basic->base.attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT))e=EIO;
  if(!e){snapshot_stage="snapshot actor frame";e=ssx3_grid_actor_process_update(actors,1,w,scene,NULL,f->world.render,0);}
  if(!e){snapshot_stage="snapshot spatial";e=ssx3_grid_actor_process_update_spatial(actors,1);}
  int snapshot_nearby=0;
  if(!e){snapshot_stage="snapshot nearby";e=ssx3_player_nearby_open(&p->nearby,scene);if(!e)snapshot_nearby=1;}
  if(!e){snapshot_stage="snapshot Player reset";e=ssx3_player_reset(p,&f->reset);
   if(!e)e=ssx3_player_frame_pose(p,&f->reset);
   if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);}
  if(!e){snapshot_stage="snapshot contact";e=player_controller_contact(f,p,object,0);}
  if(snapshot_nearby)ssx3_player_nearby_close(&p->nearby);
 }
 if(!snapshot_started&&e)fprintf(stderr,"PLAYER_BASIC_VARIANT class=%u stage=%s error=%d\n",cls,variant_stage,e);
 if(snapshot_started&&e)fprintf(stderr,"PLAYER_SNAPSHOT class=%u stage=%s error=%d\n",cls,snapshot_stage,e);
 else if(snapshot_started)fprintf(stderr,"PLAYER_SNAPSHOT class=%u native95_replace_frame_contact=1\n",cls);
 if(basic&&object->actor&&object->actor->basic==basic){struct ssx3_grid_class4_actor *base=&basic->base;int close=ssx3_grid_class4_close(&base);if(close)fprintf(stderr,"PLAYER_BASIC_VARIANT class=%u actor retirement error=%d\n",cls,close);if(!e)e=close;}
 if(!e)fprintf(stderr,"PLAYER_DYNAMIC_BASIC_VARIANT class=%u explicit_native28 real_frames_contact=1\n",cls);
 return e;
}

/* Place the real Player at the loaded rail bounds and drive the owned view.
 * The actor callback itself performs the Source visibility and state work. */
static int player_rail_visible_draw(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_script_actor_services *owners,struct ssx3_player_rail *rail)
{
 struct ssx3_renderer *r=owners->render?owners->render->renderer:NULL;
 struct ssx3_renderer_process *rp=f->game.process->startup->renderer_process;
 if(!r||!r->owner||r->owner->world!=owners->render||!rp||!rp->renderer||&rp->renderer->renderer!=r||!f->game.views||
    !f->game.views->controllers[0]||!f->game.views->owned_views[0]||!r->current_draw_state)return ENODATA;
 if(!ssx3_renderer_state_scope_available(r))return EBUSY;
 int e=0,nearby=0,pushed=0,moved=0,camera_pushed=0;const char *stage="nearby owner";
 struct ssx3_camera_state *original_camera=r->camera,camera_saved;float first_saved[16];
 if(!original_camera||original_camera<r->owner->cameras||original_camera>=r->owner->cameras+3)return EBUSY;
 camera_saved=*original_camera;memcpy(first_saved,r->first_transform,sizeof first_saved);
 float original[4];memcpy(original,p->motion.position_990,sizeof original);
 if(!p->nearby.scene){e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 if(!e){stage="real rail-center placement";float delta[4]={0};
  for(unsigned i=0;i<3;i++)delta[i]=(rail->box.minimum[i]+rail->box.maximum[i])*0.5f-p->motion.position[i];
  e=ssx3_player_motion_displace(&p->motion,delta);if(!e)moved=1;}
 if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 if(!e){stage="camera and view scope";
  memcpy(original_camera+1,original_camera,sizeof *original_camera);r->camera=original_camera+1;r->matrix_dirty=1;camera_pushed=1;
  if(!ssx3_renderer_view_stack_push(r,&rp->view))e=EBUSY;else pushed=1;}
 if(!e){stage="real camera reset and apply";e=ssx3_game_view_controller_reset(f->game.views->controllers[0],ssx3_player_manager_tick(f->game.players));}
 if(!e)e=ssx3_game_view_update(f->game.views->owned_views[0]);
 if(!e)e=ssx3_game_view_apply(f->game.views->owned_views[0],&rp->view);
 if(!e){stage="loaded rail visibility";float projection[16];memcpy(projection,r->first_transform,sizeof projection);
  ssx3_native_matrix_multiply(projection,r->camera_matrix);
  if(ssx3_native_box_visibility(rail->box.minimum,rail->box.maximum,projection)==1)e=ENODATA;}
 if(!e){stage="visible actor draw";struct ssx3_patch_source_world patch={.light_cache=&f->world.light_cache,
   .light_regions=&f->world.light_regions,.setting_world=f->world.light_settings,.setting_query=&f->world.light_query,.frame=r->frame_number};
  struct ssx3_render_state *parent=r->current_draw_state;parent[1]=parent[0];r->current_draw_state=parent+1;
  struct ssx3_render_state expected=*r->current_draw_state;expected.texture_id[0]=-1;expected.raster=(expected.raster&~0x78u)|4u;
  struct ssx3_rail_draw_globals before=ssx3_rail_draw_globals;
  struct ssx3_patch_command *patch_cursor=r->patch_cursor;struct ssx3_mesh_strip_command *mesh_cursor=r->mesh_strip_cursor;
  struct ssx3_strip_chain_command *strip_cursor=r->strip_cursor;
  unsigned bank=(unsigned)(r->frame_number%2);size_t used=r->owner->commands.bank[bank].used;
  e=ssx3_grid_actor_process_draw(owners->actors,1,r,&patch);
  if(!e&&(memcmp(&expected,r->current_draw_state,sizeof expected)||!(ssx3_rail_draw_globals.flags&1u)||
     !player_dynamic_finite(&ssx3_rail_draw_globals.vectors[0][0],32)||ssx3_rail_draw_globals.vectors[1][0]<=0.0f||
     (!(before.flags&1u)&&!memcmp(before.vectors,ssx3_rail_draw_globals.vectors,sizeof before.vectors))||
     ((before.flags&1u)&&memcmp(before.vectors,ssx3_rail_draw_globals.vectors,sizeof before.vectors))||
     r->patch_cursor!=patch_cursor||r->mesh_strip_cursor!=mesh_cursor||r->strip_cursor!=strip_cursor||r->owner->commands.bank[bank].used!=used))e=EIO;
  r->current_draw_state=parent;
  if(!e)fprintf(stderr,"PLAYER_RAIL_VISIBLE class=%u actual_bounds_player_view=1 coefficients_state=1 geometry=0\n",(unsigned)rail->source_class);
 }
 if(moved){float delta[4]={0};for(unsigned i=0;i<3;i++)delta[i]=original[i]-p->motion.position_990[i];
  int x=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=x;
  if(!x){x=ssx3_player_frame_pose(p,&f->reset);if(!e)e=x;}
  if(!x)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
  if(!x&&pushed){x=ssx3_game_view_controller_reset(f->game.views->controllers[0],ssx3_player_manager_tick(f->game.players));if(!x)x=ssx3_game_view_update(f->game.views->owned_views[0]);if(!x)x=ssx3_game_view_apply(f->game.views->owned_views[0],&rp->view);if(!e)e=x;}}
 if(pushed&&!ssx3_renderer_view_stack_pop(r,&rp->view)&&!e)e=EIO;
 if(camera_pushed){ssx3_renderer_pop_camera(r);
  if(!e&&(r->camera!=original_camera||memcmp(original_camera,&camera_saved,sizeof camera_saved)||memcmp(r->first_transform,first_saved,sizeof first_saved)))e=EIO;}
 if(nearby)ssx3_player_nearby_close(&p->nearby);
 if(e)fprintf(stderr,"PLAYER_RAIL_VISIBLE stage=%s class=%u error=%d\n",stage,(unsigned)rail->source_class,e);
 return e;
}

/* Complete typed rail operation from genuine loaded node-object transforms.
 * Flags/controls are the Source native 49/70 defaults; node selectors are
 * explicit physical component inputs. */
static int player_rail_component(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *target,enum ssx3_player_rail_class cls)
{
 struct ssx3_player_rail_parameters params={0};for(unsigned i=0;i<8;i++)params.node_object[i]=params.node_part[i]=-1;
 params.node_object[0]=0x8e308;params.node_object[1]=0x2fe08;params.node_object[2]=0x08408;
 params.flags=1;float controls[3]={0.5f,0.5f,1.0f};memcpy(params.controls,controls,sizeof controls);
 struct ssx3_player_rail *rail=NULL;int created=0,e=ssx3_player_rail_construct_from_script(&rail,&created,
  owners->world,owners->object_pool,owners->scene,target,&owners->process->rail,owners->actors,owners->render,cls,&params);
 if(e||!created||!rail){if(rail){int x=ssx3_player_rail_close(&rail,owners->scene);if(x)return x;}return e?e:EIO;}
 e=ssx3_grid_actor_process_flush(owners->actors,1);
 if(!e){struct ssx3_renderer *r=f->reset.renderer;struct ssx3_patch_source_world patch={.light_cache=&f->world.light_cache,
   .light_regions=&f->world.light_regions,.setting_world=f->world.light_settings,.setting_query=&f->world.light_query,.frame=r->frame_number};
  if(!r->current_draw_state)e=ENODATA;else {float projection[16];memcpy(projection,r->first_transform,sizeof projection);
   ssx3_native_matrix_multiply(projection,r->camera_matrix);int visible=ssx3_native_box_visibility(rail->box.minimum,rail->box.maximum,projection);
   struct ssx3_render_state prior=*r->current_draw_state;struct ssx3_patch_command *cursor=r->patch_cursor;
   e=ssx3_grid_actor_process_draw(owners->actors,1,r,&patch);
   if(!e&&r->patch_cursor!=cursor)e=EIO;
   if(!e&&visible==1&&memcmp(&prior,r->current_draw_state,sizeof prior))e=EIO;
   if(!e&&visible!=1&&(r->current_draw_state->texture_id[0]!=-1||r->current_draw_state->raster!=((prior.raster&~0x78u)|4u)||!(ssx3_rail_draw_globals.flags&1u)))e=EIO;
   if(!e)fprintf(stderr,"PLAYER_RAIL_DRAW class=%u visible=%d state_checked=1\n",(unsigned)cls,visible!=1);
  }}
 if(!e)e=player_rail_visible_draw(f,p,owners,rail);
 float original[4],sample[4];memcpy(original,p->motion.position_990,16);
 if(!e)ssx3_player_curve_sample(rail->curves[0],0.5f,sample);
 if(!e)e=ssx3_player_nearby_open(&p->nearby,owners->scene);
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 int32_t hips=p->load_prefix.binding.hips;
 if(!e&&(!scene||hips<0||(size_t)hips>=scene->pose_count))e=ENODATA;
 if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 if(!e){float d[4];for(unsigned i=0;i<3;i++)d[i]=sample[i]-scene->bone_transforms[hips][i];d[3]=0;
  e=ssx3_player_motion_displace(&p->motion,d);}
 if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 if(!e){ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
  struct ssx3_scene_spatial_box box;memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
  e=ssx3_player_nearby_refresh(&p->nearby,&box);
  if(!e)e=ssx3_player_nearby_begin(&p->nearby,owners->object_pool,&box,&(int){0});}
 struct ssx3_player_ground_contact contact={0};int found=0;
 if(!e)e=ssx3_player_nearby_nearest_ground(&p->nearby,owners->render,scene->bone_transforms[hips],300,1,&contact,&found);
 if(!e&&(!found||contact.object!=target||contact.segment<0||!player_dynamic_finite(contact.normal,4)))e=EIO;
 if(!e)e=ssx3_grid_actor_surface_velocity(&rail->actor,&contact);
 if(!e&&!player_dynamic_finite(contact.auxiliary0,4))e=EDOM;
 float before[4]={0};size_t segment=contact.segment>=0?(size_t)contact.segment:0;
 unsigned lane=cls==SSX3_PLAYER_FLOAT_RAIL?0u:3u;
 if(!e){memcpy(before,rail->nodes[segment].other_vectors[lane],16);
  float impulse[4]={-contact.normal[1]*100.0f,contact.normal[0]*100.0f,0,0};
  if(fabsf(impulse[0])+fabsf(impulse[1])<0.01f){impulse[0]=100;impulse[1]=0;}
  e=ssx3_grid_actor_contact(&rail->actor,&contact,impulse);}
 if(!e&&(!player_dynamic_finite(rail->nodes[segment].other_vectors[lane],4)||
   !memcmp(before,rail->nodes[segment].other_vectors[lane],16)))e=EIO;
 size_t moving=segment+(cls==SSX3_PLAYER_SPRING_RAIL?1u:0u);
 float initial[4];if(!e)memcpy(initial,rail->nodes[moving].position,16);
 for(unsigned frame=0;frame<3&&!e;frame++){
  e=ssx3_grid_actor_process_update(owners->actors,1,owners->world,owners->scene,&owners->process->rail,owners->render,0);
  if(!e)e=ssx3_grid_actor_process_update_spatial(owners->actors,1);
 }
 if(!e&&(!player_dynamic_finite(rail->nodes[moving].position,4)||!memcmp(initial,rail->nodes[moving].position,16)))e=EIO;
 if(!e){float prior[4];memcpy(prior,contact.auxiliary0,16);e=ssx3_grid_actor_surface_velocity(&rail->actor,&contact);
  if(!e&&(!player_dynamic_finite(contact.auxiliary0,4)||!memcmp(contact.auxiliary0,prior,16)))e=EIO;}
 float restore[4];for(unsigned i=0;i<3;i++)restore[i]=original[i]-p->motion.position_990[i];restore[3]=0;
 int x=ssx3_player_motion_displace(&p->motion,restore);if(!e)e=x;
 if(rail){x=ssx3_player_rail_close(&rail,owners->scene);if(!e)e=x;}
 ssx3_player_nearby_close(&p->nearby);
 if(!e)fprintf(stderr,"PLAYER_DYNAMIC_RAIL class=%u actual_query_A4_A8_motion=1\n",(unsigned)cls);
 return e;
}

#include "physics/physics_mode4_probe.inc"
/* Original group9 supplies both frames of the actual group33 material.
 * The direct patch call is a bounded 1C0460 component: it does not claim the
 * enclosing actor's active-section draw gate. */
static int player_attachment_component(struct player_speech_fixture *f,struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *o,const char *dir)
{
 int e=0,group=0,queued=0;const char *stage="real object and textures";
 struct ssx3_grid_world *w=owners->world;struct ssx3_grid_world_load load={0};struct ssx3_renderer *r=owners->render?owners->render->renderer:NULL;
 const struct ssx3_grid_descriptor *d=&f->world.parent.grid.descriptor;struct ssx3_world_map_value result={0};
 if(!o||!o->model||!r||!r->owner||!d||d->group_count<=9||w->groups[9].entries||o->actor)return ENODATA;
 if(!ssx3_grid_world_open_group(w,9,d->groups[9].records))return ENOMEM;group=1;
 e=player_bam40_load_file(w,&load,9,9,0xa5ff,dir,1);if(!e)e=player_bam40_load_file(w,&load,9,9,0xa6ff,dir,1);
 if(!e)e=player_bam40_load_file(w,&load,33,23,8,dir,1);if(!e)e=player_bam40_load_file(w,&load,33,24,8,dir,1);
 struct ssx3_wscript_vm_argument actor_arg={.slot=0};actor_arg.value.type=1;actor_arg.value.value.bits=o->draw.lighting_subject.handle;
 if(!e){stage="real class17 actor";e=ssx3_wscript_invoke_native(&f->world_scripts,0,&actor_arg,1,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});}
 struct ssx3_grid_class0_actor *actor=o->actor&&o->actor->source_class==17?o->actor->class0:NULL;if(!e&&!actor)e=EIO;
 if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
 int32_t frequency=0;if(!e)e=ssx3_native_game_process_frequency(owners->process,&frequency);
 struct ssx3_wscript_vm_argument uv[4]={actor_arg},texture[2]={actor_arg};float initial=.125f,velocity=.25f,on=1.0f,rate=ssx3_native_original_i32_f32(frequency);
 uv[1].slot=2;uv[1].value.type=2;memcpy(&uv[1].value.value.bits,&initial,4);
 uv[2].slot=4;uv[2].value.type=2;memcpy(&uv[2].value.value.bits,&velocity,4);
 uv[3].slot=6;uv[3].value.type=2;memcpy(&uv[3].value.value.bits,&on,4);
 texture[1].slot=4;texture[1].value.type=2;memcpy(&texture[1].value.value.bits,&rate,4);
 if(!e){stage="native21/22 create";e=ssx3_wscript_invoke_native(&f->world_scripts,21,uv,4,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});}
 if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,22,texture,2,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
 struct ssx3_grid_class4_attachments *a=actor?actor->attachments:NULL;size_t binding_count=0;struct ssx3_patch_binding **bindings=NULL;float matrix[16];
 if(!e&&(!a||!a->uv||!a->texture))e=EIO;
 if(!e){bindings=ssx3_grid_texture_attachment_bindings(a->texture,&binding_count);e=ssx3_grid_uv_attachment_matrix(a->uv,matrix);}
 if(!e&&(!bindings||binding_count<2||!bindings[1]||bindings[1]->texture[0]!=0xa5||matrix[12]!=initial))e=EIO;
 struct ssx3_patch_command *command=r->patch_cursor;
 if(!e){stage="actual patch snapshot";struct ssx3_patch_source_world patch={.light_cache=&f->world.light_cache,.light_regions=&f->world.light_regions,.setting_world=f->world.light_settings,.setting_query=&f->world.light_query,.frame=r->frame_number};
  struct ssx3_patch_model_request q={.object=&o->draw,.bindings=bindings,.binding_count=binding_count,.binding_owner=a->texture,.transform=o->draw.lighting_subject.transform,.blend=actor->actor.draw_blend,.uv_offset=matrix+12,.flags=2};
  int submitted=ssx3_renderer_submit_patch_model(r,&patch,&q);queued=r->patch_cursor!=command;
  if(!submitted||!queued)e=EIO;
 }
 if(!e){stage="real frame and retained snapshot";e=ssx3_grid_class0_frame(actor);
  if(!e)e=ssx3_grid_uv_attachment_matrix(a->uv,matrix);
  if(!e&&(matrix[12]!=.375f||bindings[1]->texture[0]!=0xa6||command->bindings[1]->texture[0]!=0xa5||command->uv_offset[0]!=initial))e=EIO;}
 if(!e){stage="native28 material commands";struct ssx3_wscript_vm_argument cmd[3]={actor_arg};float zero=0;
  cmd[1].slot=1;cmd[1].value.type=1;cmd[1].value.value.bits=301;
  cmd[2].slot=2;cmd[2].value.type=2;memcpy(&cmd[2].value.value.bits,&zero,4);
  e=ssx3_wscript_invoke_native(&f->world_scripts,28,cmd,3,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
  if(!e&&bindings[1]->texture[0]!=0xa5)e=EIO;
  cmd[1].value.value.bits=302;if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,28,cmd,3,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
  if(!e&&(bindings[1]->texture[0]!=0xa6||command->bindings[1]->texture[0]!=0xa5))e=EIO;
 }
 if(!e){stage="real attachment replacement";e=ssx3_wscript_invoke_native(&f->world_scripts,21,uv,4,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
  if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,22,texture,2,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
  if(!e&&(command->bindings[1]->texture[0]!=0xa5||command->uv_offset[0]!=initial))e=EIO;}
 if(actor){int x=ssx3_grid_class0_close(&actor);if(!e)e=x;}
 if(queued){struct ssx3_command_banks *banks=&r->owner->commands;ssx3_command_bank_sort(r,banks);ssx3_command_bank_execute_before(banks,r,64);
  if(ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,(unsigned)r->frame_number%2)){fprintf(stderr,"PLAYER_ATTACHMENT retained GPU command\n");_Exit(1);}queued=0;}
 if(group&&!ssx3_grid_world_retire_group(w,9)&&!e)e=EBUSY;
 if(e)fprintf(stderr,"PLAYER_ATTACHMENT stage=%s error=%d\n",stage,e);
 else fprintf(stderr,"PLAYER_ATTACHMENT native21_22_frame_snapshot_replace_retire=1\n");return e;
}

/* Original object76 selects BAM8 LUN61 through material selection126/lane1.
 * Exercise the real VM, actor and manager owners twice; this is a component
 * caller of 167030, not a claim of natural section activation. */
static int player_bam8_authored_surface_component(struct player_speech_fixture *f,
 struct ssx3_grid_script_actor_services *owners)
{
 if(!f||!owners||!owners->world||!owners->actors||!owners->actors->changes||!owners->actors->changes->focus||!owners->render)return EINVAL;
 struct ssx3_grid_actor_change_queue *changes=owners->actors->changes;
 struct ssx3_grid_world *w=owners->world;struct ssx3_world_resource_collection *c=w->categories[8];
 if(!c||!c->slots[3]||c->count[3]<=76)return ENODATA;
 struct ssx3_grid_object *o=c->slots[3][76].object;
 if(!o||!o->model||!o->material)return ENODATA;
 if(o->actor||f->game.surface_effects)return EBUSY;
 uint32_t lane=UINT32_MAX;int e=ssx3_grid_metadata_parent_select(&f->world.parent.metadata,o,1,&lane);
 if(e)return e;if(lane!=0x3d08u)return EINVAL;
 const char *stage="manager open";size_t readers=o->query_readers,materials=o->material->object_references;
 unsigned script_borrowers=f->world_scripts.actor_borrowers;unsigned opened=0,geometry_updates=0;
 size_t initial_queued=0;
 for(size_t i=0;i<changes->focus->state;i++)if(changes->objects[i]==o)++initial_queued;
 e=ssx3_native_gameplay_open_surface_effects(&f->game,owners->render);if(!e)opened=1;
 struct ssx3_surface_effect_manager *m=f->game.surface_effects;
 for(unsigned pass=0;pass<2&&!e;pass++){
  stage="authored lane1";e=ssx3_wscript_execute_object_lane1(&f->world_scripts,o);
  struct ssx3_grid_disabled_actor *a=o->actor&&o->actor->source_class==10?o->actor->disabled:NULL;
  size_t queued=0;
  for(size_t i=0;i<changes->focus->state;i++)if(changes->objects[i]==o)++queued;
  /* The real changed-object list retains its own loan until queue/category
   * retirement. Actor retirement must preserve that still-live reader. */
  size_t queue_loans=queued-initial_queued;
  if(!e&&(!a||!m||m->actor_borrowers!=1||queued<initial_queued||
     o->query_readers!=readers+2+queue_loans||o->material->object_references!=materials||
     f->world_scripts.actor_borrowers!=script_borrowers+1)){
   fprintf(stderr,"PLAYER_AUTHORED_SURFACE_LOANS pass=%u query=%zu base=%zu queued=%zu initial=%zu script=%u base_script=%u manager=%zu\n",pass,o->query_readers,readers,queued,initial_queued,f->world_scripts.actor_borrowers,script_borrowers,m?m->actor_borrowers:0);
   e=EIO;
  }
  struct ssx3_surface_effect_entry *entry=m?&m->entries[0]:NULL;
  if(!e){stage="decoded parameters and retained geometry";
   if(!entry||entry->object_count!=1||entry->objects[0]!=o||entry->model_key!=o->model->source_key||
      entry->columns!=8||entry->rows!=5||!entry->strip.drawable||!entry->strip.positions||
      entry->config.flags[0]!=1||entry->config.flags[1]||entry->config.flags[2]||entry->config.flags[3]||
      entry->config.low[0]!=70.0f||entry->config.low[2]!=30.0f||entry->config.low[3]!=30.0f||
      entry->config.vector1[0]!=-210.0f||entry->config.scalar!=0.6f){
    fprintf(stderr,"PLAYER_AUTHORED_SURFACE_CONFIG rows=%d columns=%d flags=%u/%u/%u/%u low=%g/%g/%g vector1=%g scalar=%g\n",entry?entry->rows:-1,entry?entry->columns:-1,entry?entry->config.flags[0]:0,entry?entry->config.flags[1]:0,entry?entry->config.flags[2]:0,entry?entry->config.flags[3]:0,entry?entry->config.low[0]:0,entry?entry->config.low[2]:0,entry?entry->config.low[3]:0,entry?entry->config.vector1[0]:0,entry?entry->config.scalar:0);
    e=EIO;
   }
  }
  if(!e){stage="live manager and actor frames";float phase=entry->phase[0];
   struct ssx3_mesh_strip_drawable *strip=entry->strip.drawable;
   unsigned target=strip->selection==0?1u:0u;
   struct ssx3_native_stream *vertices=strip->renderer->buffer_groups[strip->group_id].slots[target].backing;
   unsigned char before[40*24];
   if(!vertices||!vertices->bytes||vertices->size<sizeof before)e=ENODATA;
   if(!e)memcpy(before,vertices->bytes,sizeof before);
   if(!e)e=ssx3_grid_actor_process_flush(owners->actors,1);
   if(!e)e=ssx3_grid_actor_process_update(owners->actors,1,w,owners->scene,NULL,owners->render,0);
   if(!e)e=ssx3_surface_effect_manager_update(m);
   if(!e&&(!isfinite(entry->phase[0])||entry->phase[0]==phase))e=EIO;
   if(!e){uint32_t tick_bits=ssx3_player_manager_tick(f->game.players);int32_t tick;memcpy(&tick,&tick_bits,4);
    int changed=memcmp(before,vertices->bytes,sizeof before)!=0;
    if(changed!=(tick%2==entry->frame_parity)){
     fprintf(stderr,"PLAYER_AUTHORED_SURFACE_GEOMETRY tick=%d parity=%d changed=%d phase=%g/%g\n",tick,entry->frame_parity,changed,phase,entry->phase[0]);e=EIO;
    }
    geometry_updates+=(unsigned)changed;
   }
  }
  if(!e){stage="manager borrow";if(ssx3_native_gameplay_close_surface_effects(&f->game)!=EBUSY||f->game.surface_effects!=m)e=EIO;}
  if(a){if(!e)stage="actor retirement";int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
  if(!e&&(o->actor||m->actor_borrowers||entry->object_count||entry->strip.drawable||entry->strip.positions||
     o->query_readers!=readers+queue_loans||o->material->object_references!=materials||
     f->world_scripts.actor_borrowers!=script_borrowers)){
   fprintf(stderr,"PLAYER_AUTHORED_SURFACE_RETIRE query=%zu base=%zu queue_loans=%zu script=%u base_script=%u\n",o->query_readers,readers,queue_loans,f->world_scripts.actor_borrowers,script_borrowers);e=EIO;
  }
 }
 /* A failed partial actor still owns the genuine manager/object references. */
 if(o->actor&&o->actor->source_class==10){struct ssx3_grid_disabled_actor *a=o->actor->disabled;
  int x=ssx3_grid_disabled_actor_close(&a);if(!e)e=x;}
 if(opened&&f->game.surface_effects){int x=ssx3_native_gameplay_close_surface_effects(&f->game);if(!e)e=x;}
 if(e)fprintf(stderr,"PLAYER_AUTHORED_SURFACE stage=%s error=%d\n",stage,e);
 else fprintf(stderr,"PLAYER_AUTHORED_SURFACE BAM8_object76_LUN61_frame_retire_reuse=1 geometry_updates=%u no_active_draw_or_natural_activation_claim\n",geometry_updates);
 return e;
}

/* Real BAM8 metadata selection 118/lane 1 resolves LUN 54 (0x3608).
 * The authored program creates its BASIC actor and invokes native31 with
 * default current object/bone -1 and sound 181. This is a 113130 component
 * check, not a claim that all 10BF9D predecessors have been joined. */
/* Authored BAM8 lane1 program54 starts BASIC and calls native31 with
 * 181. The real bank9 instrument31 directory entry is absent: FF870 returns
 * -8 and produces no monitor, but 112E10 still publishes the physical cell. */
static int player_bam8_object_sound_component(struct player_speech_fixture *f,
 struct ssx3_grid_script_actor_services *owners)
{
 if(!f||!f->sound||!owners||!owners->world||!owners->actors)return EINVAL;
 struct ssx3_grid_world *w=owners->world;struct ssx3_native_sound_context *sound=f->sound;
 struct ssx3_world_resource_collection *c=w->categories[8];
 if(!c||!c->slots[3]||!sound->inherited.clock.actor||
    sound->inherited.clock.actor!=sound->process->device.tick.actor)return ENODATA;
 struct ssx3_grid_object *object=NULL;
 for(size_t i=0;i<c->count[3];i++)if(c->slots[3][i].object){
  struct ssx3_grid_object *candidate=c->slots[3][i].object;uint32_t selected=UINT32_MAX;
  int e=ssx3_grid_metadata_parent_select(&f->world.parent.metadata,candidate,1,&selected);if(e)return e;
  if(selected==0x3608u&&!candidate->actor){object=candidate;break;}
 }
 if(!object)return ENODATA;
 struct ssx3_script_sound_effects *effects=&sound->inherited.effects;
 if(effects->count<=9||!effects->banks||effects->states[9].state!=1)return ENODATA;
 int32_t bank_slot=effects->states[9].bank_slot;int first=0;
 if(bank_slot<0||(size_t)bank_slot>=effects->banks->capacity)return ENODATA;
 int e=ssx3_native_audio_actor_lock(effects->banks->actor);if(e)return e;
 struct ssx3_script_sound_bank *bank=effects->banks->slots[bank_slot].bank;
 if(!bank||bank->count<=32||bank->instruments[31].encoded||!bank->instruments[32].encoded){
  fprintf(stderr,"PLAYER_SOUND_OBJECT_STOP stage=authored bank9 directory slot=%d count=%zu instrument31=%d instrument32=%d\n",
   bank_slot,bank?bank->count:0,bank&&bank->count>31&&bank->instruments[31].encoded!=NULL,
   bank&&bank->count>32&&bank->instruments[32].encoded!=NULL);first=EIO;
 }
 int unlock=ssx3_native_audio_actor_unlock(effects->banks->actor);if(!first)first=unlock;
 if(first)return first;
 struct ssx3_sound_bank_monitor *monitor=NULL;
 e=ssx3_sound_inherited_find_monitor(&sound->inherited,1,-8,&monitor);if(e)return e;
 if(monitor)return EBUSY; /* An unrelated pre-existing negative monitor is ambiguous. */
 unsigned old_active[30];for(unsigned i=0;i<30;i++)old_active[i]=sound->gameplay_active_sounds[i].active;
 size_t old_readers=object->property_readers;unsigned first_slot=30,slot=30,pass=0;
 const char *stage="slot admission";int32_t observed_handle=-1;
 for(pass=0;pass<2&&!first;pass++){
  stage="slot admission";slot=0;while(slot<30&&sound->gameplay_active_sounds[slot].active)++slot;
  if(slot==30){first=EBUSY;break;}
  if(!pass)first_slot=slot;else if(slot!=first_slot){first=EIO;break;}
  stage="first authentic LUN";e=ssx3_wscript_execute_object_lane1(&f->world_scripts,object);
  if(e){first=e;break;}
  stage="first producer publication";observed_handle=sound->gameplay_active_sounds[slot].handle;
  if(!object->actor||object->actor->kind!=SSX3_GRID_ACTOR_BASIC||
     sound->gameplay_active_sounds[slot].active!=1||sound->gameplay_active_sounds[slot].sound_id!=181||
     sound->gameplay_active_sounds[slot].bone!=-1||!sound->gameplay_active_sounds[slot].position||
     observed_handle!=-8||object->property_readers!=old_readers+1){first=EIO;break;}
  stage="first negative monitor";monitor=NULL;e=ssx3_sound_inherited_find_monitor(&sound->inherited,1,-8,&monitor);
  if(e||monitor){first=e?e:EIO;break;}
  stage="live object 113130";e=ssx3_sound_object_update(sound);if(e){first=e;break;}
  stage="duplicate authentic LUN";e=ssx3_wscript_execute_object_lane1(&f->world_scripts,object);
  if(e){first=e;break;}
  stage="duplicate physical cell";observed_handle=sound->gameplay_active_sounds[slot].handle;
  if(!object->actor||object->actor->kind!=SSX3_GRID_ACTOR_BASIC||
     sound->gameplay_active_sounds[slot].active!=1||sound->gameplay_active_sounds[slot].sound_id!=181||
     sound->gameplay_active_sounds[slot].bone!=-1||!sound->gameplay_active_sounds[slot].position||
     observed_handle!=-8||object->property_readers!=old_readers+1){first=EIO;break;}
  stage="duplicate negative monitor";monitor=NULL;e=ssx3_sound_inherited_find_monitor(&sound->inherited,1,-8,&monitor);
  if(e||monitor){first=e?e:EIO;break;}
  stage="real actor retirement";e=ssx3_grid_actor_retire(object->actor);if(e){first=e;break;}
  stage="actor unbinding";if(object->actor){first=EIO;break;}
  stage="expired object 113130";e=ssx3_sound_object_update(sound);if(e){first=e;break;}
  stage="expired slot and loan";
  if(sound->gameplay_active_sounds[slot].active||object->property_readers!=old_readers){first=EIO;break;}
  stage="expired negative monitor";monitor=NULL;e=ssx3_sound_inherited_find_monitor(&sound->inherited,1,-8,&monitor);
  if(e||monitor){first=e?e:EIO;break;}
 }
 if(first){unsigned active=slot<30?sound->gameplay_active_sounds[slot].active:0;
  int32_t id=slot<30?sound->gameplay_active_sounds[slot].sound_id:-1;
  int32_t bone=slot<30?sound->gameplay_active_sounds[slot].bone:-2;
  int position=slot<30&&sound->gameplay_active_sounds[slot].position!=NULL;
  fprintf(stderr,"PLAYER_SOUND_OBJECT_STOP stage=%s error=%d pass=%u slot=%u first_slot=%u object=%08x actor=%d active=%u id=%d bone=%d position=%d handle=%d bank=%d readers=%zu baseline=%zu map_handle=%d\n",
   stage,first,pass,slot,first_slot,object->draw.lighting_subject.handle,object->actor?(int)object->actor->kind:-1,
   active,id,bone,position,observed_handle,bank_slot,object->property_readers,old_readers,sound->game_audio.map_effect_handle);
 }
 if(object->actor){int x=ssx3_grid_actor_retire(object->actor);
  if(x)fprintf(stderr,"PLAYER_SOUND_OBJECT_CLEANUP actor error=%d\n",x);if(x&&!first)first=x;}
 for(unsigned i=0;i<30;i++)if(!old_active[i]&&sound->gameplay_active_sounds[i].active){
  int consumed=0,x=ssx3_sound_object_retire_slot(sound,i,&consumed);
  if(x||!consumed)fprintf(stderr,"PLAYER_SOUND_OBJECT_CLEANUP slot=%u error=%d consumed=%d\n",i,x,consumed);
  if((x||!consumed)&&!first)first=x?x:EBUSY;
 }
 if(!first)fprintf(stderr,"PLAYER_SOUND_OBJECT_NEGATIVE_COMPONENT bam8_lane1_54 sound181 bank9_missing_instrument31 return_minus8 no_monitor duplicate_cell actor_unbind_113130 slot_reuse=1\n");
 return first;
}
static int player_dynamic_probe(struct player_speech_fixture *f,struct ssx3_player *p,const char *dir)
{
 struct ssx3_gameplay_world *game=&f->world;struct ssx3_grid_world *w=&game->parent.grid.world;
 const struct ssx3_grid_descriptor *d=&game->parent.grid.descriptor;
 struct ssx3_grid_actor_change_queue changes={0};struct ssx3_grid_actor_process actors={0};
 struct ssx3_grid_class4_actor *actor=NULL;struct ssx3_grid_world_load load={0};
 struct ssx3_scene_spatial_owner *scene_owner=p->nearby.scene;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 float original[4];memcpy(original,p->motion.position_990,sizeof original);
 int error=0,category=0,group=0,capacity=0,bound=0,services_bound=0,changes_open=0,actors_open=0,nearby_closed=0,moved=0,occlusion_open=0;
 uint32_t track_children_before=f->game.process->track_child_count_37de38;
 int material35=getenv("SSX3_NATIVE_TEST_MATERIAL35")!=NULL;
 int class37=getenv("SSX3_NATIVE_TEST_CLASS37")!=NULL;
 const char *stage="admission";
 if(!dir||!scene||!scene_owner||!w->capacity||d->section_count<=8||d->group_count<=33||
    d->sections[8].group_index!=33||w->categories[8]||w->groups[33].entries)return EINVAL;
 error=ssx3_grid_capacity_open_section(w->capacity,8,"BAM8");if(error)goto done;capacity=1;
 if(!ssx3_grid_world_open_category(w,8,d->sections[8].resource_counts)){error=ENOMEM;goto done;}category=1;
 if(!ssx3_grid_world_open_group(w,33,d->groups[33].records)){error=ENOMEM;goto done;}group=1;
 if(material35||class37)goto material_resources;
 stage="kind20 original world Sound banks";
 if(!f->sound||!f->sound->process){error=ENODATA;goto done;}
 error=ssx3_grid_world_bind_sound(w,f->sound->process);if(error)goto done;
 for(unsigned i=0;i<2;i++){error=player_bam40_load_file(w,&load,33,20,(i<<8)|8,dir,1);if(error)goto done;}
 {struct ssx3_script_sound_effects *effects=&f->sound->inherited.effects;
  struct ssx3_script_sound_registry *banks=effects->banks;
  if(!banks||!banks->actor||!effects->states||effects->count<10)error=ENODATA;
  int locked=0;if(!error){error=ssx3_native_audio_actor_lock(banks->actor);if(!error)locked=1;}
  for(unsigned i=0;i<2&&!error;i++){
   struct ssx3_script_sound_effect *effect=&effects->states[8+i];int32_t slot=effect->bank_slot;
   if(!f->sound->world_resource_bank[i].loaded||f->sound->world_resource_bank[i].category!=8||
      effect->state!=1||effect->source_size!=0x20000||slot<0||(size_t)slot>=banks->capacity||!banks->slots[slot].bank){error=EIO;break;}
   struct ssx3_script_sound_bank *bank=banks->slots[slot].bank;int native_error=0;
   if(!ssx3_script_sound_bank_prepare(bank,&native_error)){error=native_error?native_error:EIO;break;}
   size_t instrument=i?0:1;if(bank->count!=(i?38u:33u)||!bank->instruments[instrument].encoded)error=EIO;
  }
  if(locked){int unlock=ssx3_native_audio_actor_unlock(banks->actor);if(!error)error=unlock;}
  if(!error&&effects->states[8].bank_slot==effects->states[9].bank_slot)error=EIO;
  if(!error&&ssx3_grid_world_unbind_sound(w)!=EBUSY)error=EIO;
  if(error)goto done;fprintf(stderr,"PLAYER_KIND20 original_world_banks_registered_directory=1\n");}
 stage="kind7 real spatial resource";
 error=player_bam40_load_file(w,&load,33,7,8,dir,1);if(error)goto done;
 {struct ssx3_world_resource_collection *c=w->categories[8];
  struct ssx3_grid_spatial_marker *marker=c&&c->slots[7]&&c->count[7]?c->slots[7][0].object:NULL;
  struct ssx3_scene_region_query *q=f->world.light_regions.slots[0].query;
  if(!marker||!marker->ready||marker->spatial.kind!=8||marker->flags!=0x20||!q)error=EIO;
  if(!error&&!ssx3_scene_region_query_update(q,&marker->box))error=EIO;
  int found=0;if(!error)for(int32_t i=0;i<q->all_count;i++)if(q->all[i]==&marker->spatial)found=1;
  if(!error&&!found)error=EIO;if(error)goto done;
  fprintf(stderr,"PLAYER_KIND7 original_record_spatial_cached=1\n");}
 stage="kind4/5 real curves and instances";
 for(unsigned i=0;i<7;i++){error=player_bam40_load_file(w,&load,33,4,(i<<8)|8,dir,1);if(error)goto done;}
 for(unsigned i=0;i<7;i++){error=player_bam40_load_file(w,&load,33,5,(i<<8)|8,dir,1);if(error)goto done;}
 {static const unsigned reference[7]={1,5,3,0,2,6,4};struct ssx3_world_resource_collection *c=w->categories[8];
  struct ssx3_scene_region_query *q=f->world.light_regions.slots[0].query;
  if(!c||c->count[4]<7||c->count[5]<7||!c->slots[4]||!c->slots[5]||!q)error=EIO;
  for(unsigned i=0;i<7&&!error;i++){
   struct ssx3_grid_curve_resource *curve=c->slots[4][reference[i]].object;
   struct ssx3_grid_curve_instance *instance=c->slots[5][i].object;
   if(!curve||!curve->ready||curve->part_count!=1||!curve->parts||!curve->parts[0].shape||
      (curve->parts[0].shape->count!=9&&curve->parts[0].shape->count!=29)||!instance||!instance->ready||instance->curve!=curve||instance->spatial.kind!=7){error=EIO;break;}
   if(!ssx3_scene_region_query_update(q,&instance->box)){error=EIO;break;}
   int found=0;for(int32_t j=0;j<q->all_count;j++)if(q->all[j]==&instance->spatial)found=1;if(!found)error=EIO;
  }
  if(error)goto done;fprintf(stderr,"PLAYER_KIND45 original7_curve_instance_query=1\n");}
 stage="kind11 resource and view";
 error=ssx3_native_gameplay_open_occlusion(&f->game);if(error)goto done;occlusion_open=1;
 if(w->categories[8]->count[11]!=17){error=EIO;goto done;}
 for(size_t i=0;i<17;i++){error=player_bam40_load_file(w,&load,33,11,((unsigned)i<<8)|8,dir,1);if(error)goto done;}
 if(!f->game.occlusion||f->game.occlusion->count!=17){error=EIO;goto done;}
 /* Explicit component bounds from the live Player; the enclosing D3416 view
  * bounds producer is not claimed by this fixture. */
 {struct ssx3_renderer *r=game->render?game->render->renderer:NULL;int blocked=0,pushed=0;
  struct ssx3_renderer_process *rp=f->game.process->startup->renderer_process;
  if(!r||!rp||!rp->renderer||&rp->renderer->renderer!=r||!f->game.views||
     !f->game.views->controllers[0]||!f->game.views->owned_views[0])error=ENODATA;
  else {struct ssx3_camera_state *camera=r->camera;
   if(!camera||camera<r->owner->cameras||camera>=r->owner->cameras+3)error=EBUSY;
   else {memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
    if(!ssx3_renderer_view_stack_push(r,&rp->view))error=EBUSY;else pushed=1;
    if(!error)error=ssx3_game_view_controller_reset(f->game.views->controllers[0],ssx3_player_manager_tick(f->game.players));
    if(!error)error=ssx3_game_view_update(f->game.views->owned_views[0]);
    if(!error)error=ssx3_game_view_apply(f->game.views->owned_views[0],&rp->view);
    if(!error)error=ssx3_grid_occlusion_view(f->game.occlusion,r,p->motion.pose_460,p->motion.pose_470);
    if(!error)error=ssx3_grid_occlusion_test(f->game.occlusion,p->bounds_center,&blocked);
    if(!error)fprintf(stderr,"PLAYER_KIND11 view candidates=%zu selected=%zu blocked=%d\n",f->game.occlusion->candidate_count,f->game.occlusion->selected_count,blocked);
    if(pushed&&!ssx3_renderer_view_stack_pop(r,&rp->view)&&!error)error=EIO;
    ssx3_renderer_pop_camera(r);
   }
  }
  if(error)goto done;}
 material_resources:
 stage="resource-load";
 /* Original group33: model 0x15F08 uses primary23/0x108 and object
  * 0x45B08 uses secondary24/0x208. The primary owns normals26/0x8.
  * Publish these before dependent models/objects for genuine reverse close. */
 error=player_bam40_load_file(w,&load,33,26,8,dir,1);if(error)goto done;
 error=player_bam40_load_file(w,&load,33,23,0x108,dir,1);if(error)goto done;
 error=player_bam40_load_file(w,&load,33,24,0x208,dir,1);if(error)goto done;
 if(material35||class37){error=player_bam40_load_file(w,&load,33,24,8,dir,1);if(error)goto done;}
 const unsigned kinds[]={0,2,3,8,12};
 for(size_t k=0;k<sizeof kinds/sizeof kinds[0];k++)for(size_t i=0;i<w->categories[8]->count[kinds[k]];i++){
  if(i>0xffffffu){error=EOVERFLOW;goto done;}
  error=player_bam40_load_file(w,&load,33,kinds[k],((unsigned)i<<8)|8,dir,kinds[k]==3||kinds[k]==8);if(error)goto done;
 }
 error=player_bam40_load_file(w,&load,33,16,8,dir,1);if(error)goto done;
 struct ssx3_grid_object *object=w->categories[8]->slots[3][1115].object;
 if(!object||!object->model||object->model->model.part_count!=2||!object->model->model.parts[1].secondary||
    !object->material||!(object->spatial.kind&0x20u)){error=ENODATA;goto done;}
 uint32_t lane;error=ssx3_grid_metadata_parent_select(&game->parent.metadata,object,1,&lane);if(error||lane!=0x4108u){if(!error)error=EIO;goto done;}
 for(unsigned i=2;i<6;i++){error=ssx3_grid_metadata_parent_select(&game->parent.metadata,object,i,&lane);if(error||lane!=UINT32_MAX){if(!error)error=EIO;goto done;}}
 stage="owners";
 error=ssx3_wscript_bind_map(&f->world_scripts,&game->maps);if(error)goto done;bound=1;
 error=ssx3_grid_actor_change_bind_focus(&changes,f->game.players->focus);if(error)goto done;changes_open=1;
 error=ssx3_grid_actor_process_initialize(&actors,&changes);if(error)goto done;actors_open=1;
 if(class37){error=ssx3_grid_actor_process_bind_counters(&actors,&f->game.process->actor_counters);if(error)goto done;}
 struct ssx3_grid_script_actor_services owners={.world=w,.scene=scene_owner,.actors=&actors,.render=game->render,
  .process=f->game.process,.script=&f->world_scripts};
 /* Source 15A510 defaults, with slots 1..5 from authored program 65. */
 const struct ssx3_grid_script_class4_parameters params={-1,1000.0f,0.0f,120.0f,0.5f,0.0f,0.6f,0,-1.0f,-1.0f,0};
 stage="authored-lane1";
 error=ssx3_wscript_bind_actor_services(&f->world_scripts,&owners);if(error)goto done;services_bound=1;
 if(class37){
  stage="authored Class37 collision and stream";
  ssx3_player_nearby_close(&p->nearby);nearby_closed=1;
  error=player_authored_collision_program(f,p,&owners);if(error)goto done;
  error=ssx3_wscript_process_frame(&f->world_scripts,w);if(error)goto done;
  goto material_cleanup;
 }
 if(material35){
  stage="authored BAM8 surface LUN61 component";
  error=player_bam8_authored_surface_component(f,&owners);if(error)goto done;
  goto material_cleanup;
 }
 stage="authored BAM8 object Sound 113130 component";
 error=player_bam8_object_sound_component(f,&owners);if(error)goto done;
 stage="authored-lane1";
 error=ssx3_wscript_execute_object_lane1(&f->world_scripts,object);
 if(object->actor&&object->actor->kind==SSX3_GRID_ACTOR_CLASS4)actor=object->actor->class4;
 if(error)goto done;
 error=ssx3_wscript_unbind_actor_services(&f->world_scripts);if(error)goto done;services_bound=0;
 if(!object->actor||object->actor->kind!=SSX3_GRID_ACTOR_CLASS4||!object->actor->class4){error=EIO;goto done;}
 actor=object->actor->class4;
 error=ssx3_grid_actor_process_flush(&actors,1);if(error)goto done;
 if(!actor->attachments||!actor->attachments->splines||actor->attachments->controller){error=EIO;goto done;}
 struct ssx3_grid_spline_instance *spline=actor->attachments->splines;
 float before[16],matrix[16],transform[16],sample[4];
 error=ssx3_grid_class4_part_transform(actor,1,before);if(error)goto done;
 ssx3_grid_spline_instance_transform(spline,before,transform);memcpy(matrix,transform,sizeof matrix);
 ssx3_native_matrix_multiply(matrix,spline->path->nodes[0].coefficients);ssx3_player_curve_sample(matrix,0.5f,sample);
 stage="physical-placement";error=ssx3_player_reset(p,&f->reset);if(error)goto done;
 memcpy(original,p->motion.position_990,sizeof original);error=ssx3_player_frame_pose(p,&f->reset);if(error)goto done;
 int32_t hips=p->load_prefix.binding.hips;if(hips<0||(size_t)hips>=scene->pose_count){error=ENODATA;goto done;}
 float delta[4];for(unsigned i=0;i<3;i++)delta[i]=sample[i]-scene->bone_transforms[hips][i];delta[3]=0;
 error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;moved=1;
 error=ssx3_player_frame_pose(p,&f->reset);if(error)goto done;
 struct ssx3_scene_spatial_box box;memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
 error=ssx3_player_nearby_begin(&p->nearby,owners.object_pool,&box,&(int){0});if(error)goto done;
 struct ssx3_player_ground_contact contact={0};int hit=0;
 stage="spline-query";error=ssx3_player_nearby_nearest_ground(&p->nearby,game->render,
  scene->bone_transforms[hips],300.0f,1,&contact,&hit);if(error)goto done;
 if(!hit||contact.object!=object||contact.kind!=2||contact.material_part!=1){error=EIO;goto done;}
 /* Choose a bounded physical hip offset from the actual moving part axis,
  * pivot and queried tangent. This supplies a real nonzero lever arm to A8;
  * no cached pose, force or contact result is changed. */
 float lever[3],offset[3],offset_length=0.0f,dot=0.0f;
 for(unsigned i=0;i<3;i++)lever[i]=contact.point[i]-before[12+i];
 offset[0]=before[5]*lever[2]-before[6]*lever[1];
 offset[1]=before[6]*lever[0]-before[4]*lever[2];
 offset[2]=before[4]*lever[1]-before[5]*lever[0];
 for(unsigned i=0;i<3;i++)dot+=offset[i]*contact.normal[i];
 for(unsigned i=0;i<3;i++){offset[i]-=dot*contact.normal[i];offset_length+=offset[i]*offset[i];}
 offset_length=sqrtf(offset_length);if(!(offset_length>0.001f)){error=ENODATA;goto done;}
 /* A8 applies (contact - pivot) cross force. 2B780's force opposes
  * this offset, so the negative sign directs torque into the real lower/
  * upper interval instead of selecting the constructor's lower stop. */
 for(unsigned i=0;i<3;i++)offset[i]*=-20.0f/offset_length;
 /* Explicit physical component input uses the real sampled surface normal. */
 for(unsigned i=0;i<4;i++)p->velocity[i]=contact.normal[i]*-1000.0f;
 struct ssx3_player_bailout_contact entry={0};memcpy(entry.point,contact.point,16);memcpy(entry.normal,contact.normal,16);entry.strength=1000.0f;
 error=ssx3_player_physics_change_mode(p,&f->reset,0);if(error)goto done;
 error=ssx3_player_bailout(p,&f->reset,0x148u,0,0,&entry);if(error)goto done;
 /* 2F5B0 rebases the Rider root and selects a new authored pose. Reapply
  * the explicit physical placement against that live pose, then refresh
  * the actual retained query before entering 2B780. */
 error=ssx3_player_frame_pose(p,&f->reset);if(error)goto done;
 for(unsigned i=0;i<3;i++)delta[i]=sample[i]+offset[i]-scene->bone_transforms[hips][i];delta[3]=0;
 error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;
 error=ssx3_player_frame_pose(p,&f->reset);if(error)goto done;
 memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
 error=ssx3_player_nearby_begin(&p->nearby,owners.object_pool,&box,&(int){0});if(error)goto done;
 stage="post-bailout-spline-query";hit=0;
 error=ssx3_player_nearby_nearest_ground(&p->nearby,game->render,scene->bone_transforms[hips],300.0f,1,&contact,&hit);
 if(error||!hit||contact.object!=object||contact.kind!=2||contact.material_part!=1){if(!error)error=EIO;goto done;}
 error=player_dynamic_incoming(p,scene->bone_transforms[hips],&contact);if(error)goto done;
 stage="actual-ground-response";float force_before=actor->force_4c,velocity_before_first[4];
 memcpy(velocity_before_first,p->velocity,sizeof velocity_before_first);
 error=ssx3_player_collision_ground_prefix(p,scene,&f->reset);
 if(error||!isfinite(actor->force_4c)||!player_dynamic_finite(p->velocity,4)||ssx3_native_float_equal(force_before,actor->force_4c)){
  fprintf(stderr,"PLAYER_DYNAMIC_RESPONSE error=%d force=%g->%g velocity_changed=%d mode=%d hips=(%g,%g,%g) point=(%g,%g,%g) normal=(%g,%g,%g)\n",
   error,force_before,actor->force_4c,memcmp(velocity_before_first,p->velocity,sizeof velocity_before_first)!=0,p->physics.mode,
   scene->bone_transforms[hips][0],scene->bone_transforms[hips][1],scene->bone_transforms[hips][2],
   contact.point[0],contact.point[1],contact.point[2],contact.normal[0],contact.normal[1],contact.normal[2]);
  if(!error)error=EIO;goto done;
 }
 /* The original frame first derives velocity from OLD acceleration, then
  * adds the force to acceleration. An actor initially at rest needs the
  * following actual frame before its position and authored pose change. */
 stage="actor-first-frame";float initial_acceleration=actor->acceleration_74,initial_position=actor->position_28;
 error=ssx3_grid_actor_process_update(&actors,1,w,scene_owner,NULL,game->render,0);
 if(error||!isfinite(actor->acceleration_74)||ssx3_native_float_equal(actor->acceleration_74,initial_acceleration)){
  fprintf(stderr,"PLAYER_DYNAMIC_FRAME first error=%d force=%g accel=%g->%g pos=%g lower=%g upper=%g\n",
   error,force_before,initial_acceleration,actor->acceleration_74,actor->position_28,actor->lower_5c,actor->upper_60);
  if(!error)error=EIO;goto done;
 }
 float after[16];unsigned actor_frames=1;
 stage="actor-moving-frame";
 do {
  error=ssx3_grid_actor_process_update(&actors,1,w,scene_owner,NULL,game->render,0);if(error)goto done;
  ++actor_frames;error=ssx3_grid_class4_part_transform(actor,1,after);if(error)goto done;
 }while(!memcmp(before,after,sizeof before)&&actor_frames<32);
 if(!player_dynamic_finite(before,16)||!player_dynamic_finite(after,16)||!isfinite(actor->position_28)||!memcmp(before,after,sizeof before)){
  fprintf(stderr,"PLAYER_DYNAMIC_FRAME moved frames=%u initial=%g pos=%g vel=%g accel=%g lower=%g upper=%g\n",
   actor_frames,initial_position,actor->position_28,actor->velocity_50,actor->acceleration_74,actor->lower_5c,actor->upper_60);
  error=EIO;goto done;
 }
 stage="actor-velocity";struct ssx3_player_ground_contact velocity_contact=contact;
 memset(velocity_contact.auxiliary0,0,sizeof velocity_contact.auxiliary0);
 error=ssx3_grid_actor_surface_velocity(&actor->actor,&velocity_contact);if(error)goto done;
 if(!player_dynamic_finite(velocity_contact.auxiliary0,4)||!memcmp(velocity_contact.auxiliary0,game->render->zero_vector,16)){error=EIO;goto done;}
 /* Re-enter the real 2B780 caller against the newly moved part, so A4's
  * nonzero velocity is consumed by a real response, not just sampled. */
 ssx3_grid_spline_instance_transform(spline,after,transform);memcpy(matrix,transform,sizeof matrix);
 ssx3_native_matrix_multiply(matrix,spline->path->nodes[0].coefficients);ssx3_player_curve_sample(matrix,0.5f,sample);
 for(unsigned i=0;i<3;i++)delta[i]=sample[i]+offset[i]-scene->bone_transforms[hips][i];delta[3]=0;
 error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;
 error=ssx3_player_frame_pose(p,&f->reset);if(error)goto done;
 memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
 error=ssx3_player_nearby_begin(&p->nearby,owners.object_pool,&box,&(int){0});if(error)goto done;
 hit=0;error=ssx3_player_nearby_nearest_ground(&p->nearby,game->render,scene->bone_transforms[hips],300.0f,1,&contact,&hit);
 if(error||!hit||contact.object!=object){if(!error)error=EIO;goto done;}
 error=player_dynamic_incoming(p,scene->bone_transforms[hips],&contact);if(error)goto done;
 float velocity_before[4];memcpy(velocity_before,p->velocity,sizeof velocity_before);
 force_before=actor->force_4c;stage="moving-surface-response";
 error=ssx3_player_collision_ground_prefix(p,scene,&f->reset);if(error)goto done;
 if(!player_dynamic_finite(p->velocity,4)||!isfinite(actor->force_4c)||!memcmp(velocity_before,p->velocity,sizeof velocity_before)||
    ssx3_native_float_equal(force_before,actor->force_4c)){
  fprintf(stderr,"PLAYER_DYNAMIC_MOVING error=%d force=%g->%g velocity_changed=%d\n",error,force_before,actor->force_4c,
   memcmp(velocity_before,p->velocity,sizeof velocity_before)!=0);error=EIO;goto done;
 }
 /* Continue the actual driven actor, allowing its authored spring/motion
  * to separate the moving surface before the real mesh query. */
 stage="actor-post-impact-frames";
 for(unsigned i=0;i<4;i++){
  error=ssx3_grid_actor_process_update(&actors,1,w,scene_owner,NULL,game->render,0);if(error)goto done;
  if(!isfinite(actor->position_28)||!isfinite(actor->velocity_50)){error=EIO;goto done;}
 }
 /* Use a triangle owned by the animated part to drive the real retained
  * object collector, 28FE0/A4, publication and 2ACE0 response. */
 stage="animated-mesh";
 const struct ssx3_grid_record12_output *mesh=ssx3_grid_record12_output(object->material->definition);
 if(!mesh||mesh->subtype!=1||mesh->count<2||!mesh->value.entries[1].count){error=ENODATA;goto done;}
 const struct ssx3_grid_collision_mesh *triangles=&mesh->value.entries[1].mesh;
 /* Select among the actual part's nondegenerate faces and real Rider
  * spheres. Each candidate is a genuine physical placement followed by the
  * unchanged complete nearby collector and 28FE0 priority operation. */
 size_t face_count=mesh->value.entries[1].count,face=SIZE_MAX;float areas[256];unsigned char used[256]={0};
 if(!face_count||face_count>256||!p->motion.rider||p->motion.rider->count<1){error=ENODATA;goto done;}
 for(size_t j=0;j<face_count;j++){
  const struct ssx3_grid_collision_triangle *t=&triangles->triangles[j];
  if(t->vertex[0]>=triangles->vertex_count||t->vertex[1]>=triangles->vertex_count||t->vertex[2]>=triangles->vertex_count){error=ERANGE;goto done;}
  const float *a=triangles->vertices[t->vertex[0]],*b=triangles->vertices[t->vertex[1]],*c=triangles->vertices[t->vertex[2]];
  float ab[3],ac[3],cross[3];for(unsigned i=0;i<3;i++){ab[i]=b[i]-a[i];ac[i]=c[i]-a[i];}
  cross[0]=ab[1]*ac[2]-ab[2]*ac[1];cross[1]=ab[2]*ac[0]-ab[0]*ac[2];cross[2]=ab[0]*ac[1]-ab[1]*ac[0];
  areas[j]=cross[0]*cross[0]+cross[1]*cross[1]+cross[2]*cross[2];
 }
 error=ssx3_grid_class4_part_transform(actor,1,matrix);if(error)goto done;
 error=ssx3_player_physics_change_mode(p,&f->reset,0);if(error)goto done;
 error=ssx3_player_frame_pose(p,&f->reset);if(error)goto done;
 struct ssx3_player_world_query query={0};struct ssx3_world_contact selected={0};float penetration=0.0f;int found=0,chosen=0;
 unsigned attempts=0,part_spheres=(unsigned)p->motion.rider->count;
 if(part_spheres>20){error=ERANGE;goto done;}
 for(size_t rank=0;rank<face_count&&!chosen;rank++){
  float largest=0.0f;face=SIZE_MAX;
  for(size_t j=0;j<face_count;j++)if(!used[j]&&areas[j]>largest){largest=areas[j];face=j;}
  if(face==SIZE_MAX)break;used[face]=1;
  const struct ssx3_grid_collision_triangle *tri=&triangles->triangles[face];
  float local[4],base_target[4],normal_local[4],normal_world[4];
  for(unsigned i=0;i<3;i++)local[i]=
   (triangles->vertices[tri->vertex[0]][i]+triangles->vertices[tri->vertex[1]][i]+triangles->vertices[tri->vertex[2]][i])*(object->draw.scale/3.0f);
  local[3]=1.0f;ssx3_native_project_vector(base_target,local,matrix);
  memcpy(normal_local,triangles->planes[face],3*sizeof(float));normal_local[3]=0.0f;
  ssx3_native_project_vector(normal_world,normal_local,matrix);
  float normal_length=sqrtf(normal_world[0]*normal_world[0]+normal_world[1]*normal_world[1]+normal_world[2]*normal_world[2]);
  if(!(normal_length>0.001f))continue;
  for(unsigned sphere=0;sphere<part_spheres&&!chosen;sphere++)for(unsigned side=0;side<2&&!chosen;side++){
   const struct ssx3_grid_collision_sphere *body=&p->motion.rider->parts[sphere];
   if(!(body->radius>0.0f)||!isfinite(body->radius))continue;
   float direction=side?-0.25f:0.25f;
   for(unsigned i=0;i<3;i++)delta[i]=base_target[i]+normal_world[i]*(body->radius*direction/normal_length)-body->center[i];delta[3]=0;
   error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;
   error=ssx3_player_frame_pose(p,&f->reset);if(error)goto done;
   memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
   error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
   error=ssx3_player_nearby_begin(&p->nearby,owners.object_pool,&box,&(int){0});if(error)goto done;
   query=(struct ssx3_player_world_query){0};selected=(struct ssx3_world_contact){0};found=0;penetration=0.0f;++attempts;
   error=ssx3_player_nearby_collect_impacts(&p->nearby,p->motion.rider,f->reset.world,
    f->game.process->player.impact_zero_direction,&query);
   if(!error)error=ssx3_player_nearby_select_impact(p,&query,&selected,&penetration,&found);
   if(error){fprintf(stderr,"PLAYER_DYNAMIC_MESH query_error=%d face=%zu sphere=%u side=%u contacts=%zu attempts=%u\n",
    error,face,sphere,side,query.count,attempts);goto done;}
   chosen=found&&selected.object==object&&selected.part==1;
  }
 }
 if(!chosen){
  fprintf(stderr,"PLAYER_DYNAMIC_MESH attempts=%u found=%d target=%08x selected=%08x part=%d face=%zu contacts=%zu\n",
   attempts,found,object->draw.lighting_subject.handle,found&&selected.object?selected.object->draw.lighting_subject.handle:0u,
   found?selected.part:-1,face,query.count);
  error=EIO;goto done;
 }
 if(!player_dynamic_finite(selected.auxiliary0,4)||!player_dynamic_finite(selected.normal,4)||!isfinite(penetration)||
    !memcmp(selected.auxiliary0,game->render->zero_vector,16)){error=EIO;goto done;}
 for(unsigned i=0;i<4;i++)p->velocity[i]=selected.normal[i]*-500.0f;
 memcpy(velocity_before,p->velocity,sizeof velocity_before);
 struct ssx3_player_impact impact;
 error=ssx3_player_impact_construct(p,game->render,f->game.process->player.impact_zero_direction,&selected,&impact);if(error)goto done;
 error=ssx3_player_impact_publish(&p->impact_publication,&selected,&impact);if(error)goto done;
 error=ssx3_player_impact_object_response(p,&f->reset,&selected,&impact,penetration);if(error)goto done;
 if(!player_dynamic_finite(p->velocity,4)||!memcmp(velocity_before,p->velocity,sizeof velocity_before)||
    p->impact_publication.contact.object!=object){error=EIO;goto done;}
 stage="24CD0 real actor collision Script enqueue";
 int32_t old_selector=f->world_scripts.selected_player,old_events=f->world_scripts.event_count;
 error=ssx3_player_contact_script(p,&f->reset);if(error)goto done;
 if(f->world_scripts.selected_player!=old_selector||f->world_scripts.current_object||
    f->world_scripts.current_impact||f->world_scripts.current_contact||
    f->world_scripts.event_count!=old_events+1||
    f->world_scripts.events[old_events].kind!=SSX3_WSCRIPT_OBJECT||
    f->world_scripts.events[old_events].value.object_handle!=object->draw.lighting_subject.handle||
    actor->countdown_1c<=0){error=EIO;goto done;}
 int32_t cooldown=actor->countdown_1c;
 error=ssx3_player_contact_script(p,&f->reset);if(error)goto done;
 if(actor->countdown_1c!=cooldown||f->world_scripts.event_count!=old_events+1){error=EIO;goto done;}
 int held_spline=0;for(int32_t i=0;i<p->nearby.other_count;i++)if(p->nearby.other[i]==&spline->spatial)held_spline=1;
 if(!held_spline){error=EIO;goto done;}
 stage="mode4 actual spline frames";
 error=ssx3_grid_class4_part_transform(actor,1,after);if(error)goto done;
 ssx3_grid_spline_instance_transform(spline,after,transform);memcpy(matrix,transform,sizeof matrix);
 ssx3_native_matrix_multiply(matrix,spline->path->nodes[0].coefficients);ssx3_player_curve_sample(matrix,0.5f,sample);
 error=player_physics_mode4_probe(f,p,sample,&contact,object);if(error)goto done;
 /* The mode-4 reset refreshed the live nearby list. Reacquire the actual
  * spline loan through physical placement before testing delayed actor close. */
 stage="reacquire actual spline loan";
 error=ssx3_player_frame_pose(p,&f->reset);if(error)goto done;
 for(unsigned i=0;i<3;i++)delta[i]=sample[i]-scene->bone_transforms[hips][i];delta[3]=0;
 error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;
 error=ssx3_player_frame_pose(p,&f->reset);if(error)goto done;
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
 error=ssx3_player_nearby_complete(&p->nearby,owners.object_pool);if(error)goto done;
 held_spline=0;for(int32_t i=0;i<p->nearby.other_count;i++)if(p->nearby.other[i]==&spline->spatial)held_spline=1;
 if(!held_spline){error=EIO;goto done;}
 fprintf(stderr,"PLAYER_DYNAMIC_CONTACT actual_BAM8_part=1 lane5_absent force=%g changed_pose=1 surface_velocity=1 mesh_attempts=%u face=%zu\n",actor->force_4c,attempts,face);
 done:
 if(moved){for(unsigned i=0;i<3;i++)delta[i]=original[i]-p->motion.position_990[i];delta[3]=0;
  int e=ssx3_player_motion_displace(&p->motion,delta);if(!error)error=e;}
 /* 24C78 consumes the real publication before actor/group retirement. */
 ssx3_player_impact_clear(&p->impact_publication);
 if(actor){int e=ssx3_grid_class4_close(&actor);if(!error)error=e;}
 if(bound&&!error&&ssx3_wscript_unbind_map(&f->world_scripts)!=EBUSY)error=EIO;
 if(scene_owner){ssx3_player_nearby_close(&p->nearby);nearby_closed=1;}
 if(actor){int e=ssx3_grid_class4_close(&actor);if(!error)error=e;}
 if(!error){
  /* Real borrower retirement has completed. Recreate the same authored
   * class-4 actor and path attachment using the same still-live resources. */
  stage="controller recreate class4";error=ssx3_grid_script_create_class4(&owners,object,&params);
  if(!error){if(!object->actor||!object->actor->class4)error=EIO;else actor=object->actor->class4;}
  if(!error){stage="controller recreate spline";const struct ssx3_grid_script_spline_parameters again={-1,0x8008,1,0};
   error=ssx3_grid_script_attach_spline(&owners,object,&again);}
  if(!error){stage="controller actor publication";error=ssx3_grid_actor_process_flush(&actors,1);}
  if(!error){stage="controller pool open";error=ssx3_native_gameplay_open_dynamic_objects(&f->game);}
  if(!error){
   stage="controller attach";owners.object_pool=f->game.dynamic_objects;
   /* Actual program 69 slot values and native-20 defaults; this is the
    * complete typed component operation, not execution of that LUN. */
   const struct ssx3_grid_script_controller_parameters ctl={-1,0x0608,3,35.0f,90.0f,0.0f,{1,0,0,0},1,3,0};
   error=ssx3_grid_script_attach_controller(&owners,object,&ctl);
  }
  if(!error){
   struct ssx3_grid_class4_controller *ctl=actor->attachments?actor->attachments->controller:NULL;
   if(!ctl||ctl->object_count!=3||!ctl->activation_count||!(object->spatial.kind&0x40u))error=EIO;
   else {
    stage="controller frame and spatial update";float before_position=ctl->distance;
    for(unsigned frame=0;frame<4&&!error;frame++){
     error=ssx3_grid_actor_process_update(&actors,1,w,scene_owner,NULL,game->render,0);
     if(!error)error=ssx3_grid_actor_process_update_spatial(&actors,1);
    }
    if(!error&&(!isfinite(ctl->distance)||ssx3_native_float_equal(before_position,ctl->distance)))error=EIO;
    if(!error){error=ssx3_player_nearby_open(&p->nearby,scene_owner);if(!error)nearby_closed=0;}
    if(!error){stage="controller root impact response";error=player_controller_contact(f,p,object,0);}
    if(!error){stage="controller clone impact response";error=player_controller_contact(f,p,ctl->objects[1],0);}
    if(!error){stage="class4 native25/69";error=player_animated_particle_component(f,p,object,&owners);}
    if(!nearby_closed){ssx3_player_nearby_close(&p->nearby);nearby_closed=1;}
    if(!error)fprintf(stderr,"PLAYER_DYNAMIC_CONTROLLER real_type2 root_clone_contacts count=%zu before=%g after=%g\n",ctl->object_count,before_position,ctl->distance);
   }
  }
  if(actor){int e=ssx3_grid_class4_close(&actor);if(!error)error=e;}
  if(!error){
   /* Program 69 calls native 3 with its real defaults; lane 5 is absent,
    * so advancing these real component frames invokes no fabricated event. */
   struct ssx3_grid_object *basic_object=w->categories[8]->slots[3][1592].object;
   const struct ssx3_grid_basic_parameters basic_params={-1,1,0,-1,-1,30,0,-1,0,0,0};
   if(!basic_object)error=ENODATA;
   if(!error){stage="basic actor construction";error=ssx3_grid_script_create_basic(&owners,basic_object,&basic_params);}
   struct ssx3_grid_basic_actor *basic=basic_object&&basic_object->actor&&basic_object->actor->kind==SSX3_GRID_ACTOR_BASIC?basic_object->actor->basic:NULL;
   if(!error&&!basic)error=EIO;
   if(!error){const struct ssx3_grid_script_controller_parameters ctl={-1,0x0608,3,35,90,0,{1,0,0,0},1,3,0};
    stage="basic controller attachment";error=ssx3_grid_script_attach_controller(&owners,basic_object,&ctl);}
   if(!error)error=ssx3_grid_actor_process_flush(&actors,1);
   if(!error){stage="basic actor frame";float before_basic=basic->base.position_28;
    for(unsigned frame=0;frame<4&&!error;frame++){
     error=ssx3_grid_actor_process_update(&actors,1,w,scene_owner,NULL,game->render,0);
     if(!error)error=ssx3_grid_actor_process_update_spatial(&actors,1);
    }
    if(!error&&(!isfinite(basic->base.position_28)||ssx3_native_float_equal(before_basic,basic->base.position_28)))error=EIO;
    if(!error)fprintf(stderr,"PLAYER_DYNAMIC_BASIC actual_program69 before=%g after=%g\n",before_basic,basic->base.position_28);
   }
   if(basic){struct ssx3_grid_class4_actor *base=&basic->base;int e=ssx3_grid_class4_close(&base);if(!error)error=e;}
  }
  if(!error){stage="variant bind real Script services";error=ssx3_wscript_bind_actor_services(&f->world_scripts,&owners);if(!error)services_bound=1;}
  if(!error){stage="mode 3 object impact";error=player_other_mode_impact(f,p,&owners,3);}
  if(!error){stage="mode 5 object impact";error=player_other_mode_impact(f,p,&owners,5);}
  if(!error){stage="authored lane2 collision";error=player_authored_collision_program(f,p,&owners);}
  if(!error){stage="native27 score commands";error=player_native27_score(f,p);}
  if(!error){stage="native27 trick commands";error=player_native27_tricks(f,p);}
  if(!error){stage="authored lane2 recovery";error=player_authored_recovery_program(f,p,&owners);}
  {struct ssx3_renderer *r=owners.render?owners.render->renderer:NULL;struct ssx3_effect_assets_outcome assets={0};int assets_owned=0;
   if(!error){stage="real particle texture owner";if(!r||!r->effect_assets)error=ENODATA;
    else if(r->effect_assets->selectors[22]<0){
     for(unsigned i=0;i<SSX3_EFFECT_ASSET_COUNT;i++)if(r->effect_assets->selectors[i]!=-1){error=EBUSY;break;}
     if(!error){assets_owned=1;if(!ssx3_native_effect_assets_load(r,f->sound->files,*f->live_priority,1,&assets))error=EIO;}
    }
    if(!error&&r->effect_assets->selectors[22]<0)error=ENODATA;
   }
   if(!error){stage="authored lane2 particle 1c";error=player_authored_particle_program(f,p,&owners,0x567,0x1c08);}
   if(!error){stage="authored lane2 particle 1e";error=player_authored_particle_program(f,p,&owners,0x34f,0x1e08);}
   if(assets_owned){int file_ok=ssx3_native_effect_assets_close_file(f->sound->files,*f->live_priority,&assets);
    int unload_ok=ssx3_native_effect_assets_unload(r);
    if(!file_ok||!unload_ok){fprintf(stderr,"PLAYER_AUTHORED_PARTICLE retained texture owner file=%d assets=%d\n",file_ok,unload_ok);_Exit(1);}}

  }
  if(!error){stage="basic class1 native28 forwarding";struct ssx3_world_map_value result={0};
   struct ssx3_wscript_vm_argument arg={.slot=0};arg.value.type=1;arg.value.value.bits=object->draw.lighting_subject.handle;
   error=ssx3_wscript_invoke_native(&f->world_scripts,3,&arg,1,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
   struct ssx3_grid_basic_actor *basic=object->actor&&object->actor->kind==SSX3_GRID_ACTOR_BASIC?object->actor->basic:NULL;
   if(!error&&(!basic||basic->base.actor.source_class!=1))error=EIO;
   if(!error)error=ssx3_grid_actor_process_flush(&actors,1);
   if(!error)error=player_basic_controller_command(f,&owners,object);
   if(!error)error=player_animated_particle_component(f,p,object,&owners);
   if(basic&&object->actor&&object->actor->basic==basic){struct ssx3_grid_class4_actor *base=&basic->base;int x=ssx3_grid_class4_close(&base);if(!error)error=x;}
  }
  if(!error){stage="surface native12";error=player_surface_effect_component(f,&owners,object);}
  if(!error){stage="UV and texture attachments";error=player_attachment_component(f,&owners,w->categories[8]->slots[3][0x1d3].object,dir);}
  if(!error){stage="debris native13";error=player_debris_component(f,p,&owners,object,w->categories[8]->slots[3][1592].object,dir);}
  if(!error){stage="fade native71";error=player_fade_component(f,p,&owners,object);}
  if(!error){stage="class17 native0";error=player_class17_component(f,p,&owners,object);}
  if(!error){stage="Boost native7";error=player_boost_component(f,p,&owners,object,w->categories[8]->slots[3][1592].object);}
  if(!error){stage="native24 contact impulse";error=player_impulse_attachment_component(f,p,&owners,object,w->categories[8]->slots[3][1592].object);}
  if(!error){stage="Counter native9";error=player_counter_component(f,p,&owners,object);}
  if(!error){stage="custom native90";error=player_custom_controller_component(f,p,&owners,object);}
  if(!error){stage="path1 native19";error=player_path1_component(f,p,&owners,object);}
  if(!error){stage="fixed and follower native callers";struct ssx3_grid_object *other=w->categories[8]->slots[3][1592].object;
   error=other?player_follower_component(f,p,&owners,other,object):ENODATA;}
  if(!error){stage="class2 native4 native28 and contact";error=player_basic_variant_component(f,p,&actors,w,scene_owner,object,2);}
  if(!error){stage="class3 native5 native28 and contact";error=player_basic_variant_component(f,p,&actors,w,scene_owner,object,3);}
  if(!error){stage="class15 native8 and contact";error=player_class15_component(f,p,&owners,object);}
  if(!error){stage="class0 native1 replacement and expiry";error=player_class0_component(f,p,&owners,object);}
  if(!error){stage="class5 native11 custom collector and reaction";error=player_class5_component(f,p,&owners,object);}
  if(!error){stage="class14 native14 controller and spline contact";error=player_class14_component(f,p,&owners,object);}
  if(services_bound){int e=ssx3_wscript_unbind_actor_services(&f->world_scripts);if(!e)services_bound=0;if(!error)error=e;}
  if(!error){stage="float rail component";error=player_rail_component(f,p,&owners,object,SSX3_PLAYER_FLOAT_RAIL);}
  if(!error){stage="spring rail component";error=player_rail_component(f,p,&owners,object,SSX3_PLAYER_SPRING_RAIL);}
  if(f->game.dynamic_objects){int e=ssx3_native_gameplay_close_dynamic_objects(&f->game);if(!error)error=e;}
 }
 material_cleanup:
 if((material35||class37)&&scene_owner&&!nearby_closed){ssx3_player_nearby_close(&p->nearby);nearby_closed=1;}
 if(actor){fprintf(stderr,"PLAYER_DYNAMIC_CONTACT retained actor during cleanup\n");_Exit(1);}
 if(actors_open){int e=ssx3_grid_actor_process_close(&actors);if(e){fprintf(stderr,"PLAYER_DYNAMIC_CONTACT retained actor process: %d\n",e);_Exit(1);}}
 if(changes_open)ssx3_grid_actor_change_close(&changes);
 if(!error&&f->game.process->track_child_count_37de38!=track_children_before){stage="track child retirement";error=EBUSY;}
 if(services_bound){int e=ssx3_wscript_unbind_actor_services(&f->world_scripts);if(e){fprintf(stderr,"PLAYER_DYNAMIC_CONTACT retained actor services: %d\n",e);_Exit(1);}}
 if(bound){int e=ssx3_wscript_unbind_map(&f->world_scripts);if(e){fprintf(stderr,"PLAYER_DYNAMIC_CONTACT retained WScript borrow: %d\n",e);_Exit(1);}}
 /* The real group33 kind14 payload replaces the process singleton. Save
  * restoration uses the actual earlier BAM record retained by the fixture. */
 int track_bound=0,track_replaced=0;
 if(!error&&!material35&&!class37){stage="kind14 authored AIPaths";
  const char *names[50];for(unsigned i=0;i<50;i++)names[i]=f->game.process->game_mode.map_catalog.track_section[i];
  error=ssx3_player_track_identifiers_construct(&f->track_ids,f->sound->process->services,d,names);
  if(!error){error=ssx3_grid_world_bind_ai_paths(w,f->game.process,f->sound->process->services,&f->track_ids,f->game.players);if(!error)track_bound=1;}
  unsigned char *old_backing=f->game.process->ai_paths.backing;
  if(!error)error=player_bam40_load_file(w,&load,33,14,8,dir,1);
  if(f->game.process->ai_paths.backing!=old_backing)track_replaced=1;
  if(!error){struct ssx3_ai_paths *a=&f->game.process->ai_paths;
   const struct ssx3_player_track_spawn *spawn=ssx3_player_track_find(&a->data,1,p->selection_index);
   if(a->data.primary_count!=129||a->data.secondary_count!=8||a->data.spawn_count!=14||
      !a->backing||a->replacing||!spawn||p->track.course_path!=spawn->course_path||
      p->track.other_path!=spawn->other_path)error=EIO;}
  if(!error&&!ssx3_grid_world_load(w,&load,33,14,0x108,NULL,0,0))error=load.track_error?load.track_error:EIO;
  if(!error&&!ssx3_grid_world_load(w,&load,33,14,0x208,NULL,0,0))error=load.track_error?load.track_error:EIO;
  if(!error){struct ssx3_world_resource_collection *c=w->categories[8];
   if(!c||c->count[14]<3||!c->slots[14][0].object||!c->slots[14][1].empty||!c->slots[14][2].empty)error=EIO;}
 }
 if(load.track.active&&!ssx3_grid_world_load_close(w,&load)){fprintf(stderr,"PLAYER_KIND14 retained partial owner error=%d\n",load.track_error);_Exit(1);}
 if(group&&!ssx3_grid_world_retire_group(w,33)&&!error){error=w->sound_retirement_error?w->sound_retirement_error:EBUSY;fprintf(stderr,"PLAYER_KIND20 group retirement error=%d\n",error);}
 if(track_bound){int e=ssx3_grid_world_unbind_ai_paths(w);if(!error)error=e;}
 if(track_replaced&&!f->game.process->ai_paths.replacing){
  int accepted=0,e=ssx3_ai_paths_select(&f->track_ids,f->sound->process->services,&f->game.process->game_mode.selection,1,&accepted);
  if(!e&&!accepted)e=EIO;unsigned char *copy=NULL;
  if(!e){copy=malloc(f->original_track_size);if(!copy)e=ENOMEM;else memcpy(copy,f->original_track,f->original_track_size);}
  if(!e)e=ssx3_ai_paths_replace(&f->game.process->ai_paths,f->game.players,&f->game.process->player,&copy,f->original_track_size);
  free(copy);if(!error)error=e;
  if(!e)fprintf(stderr,"PLAYER_KIND14 original_paths_gate_rebind_retire=1\n");
 }

 if(!error&&w->sound_process){for(unsigned i=0;i<2;i++)if(f->sound->world_resource_bank[i].loaded||f->sound->world_resource_bank[i].category!=-1||f->sound->inherited.effects.states[8+i].state!=0)error=EIO;
  if(!error)fprintf(stderr,"PLAYER_KIND20 real_bank_group_retirement=1\n");}
 if(w->sound_process){int e=ssx3_grid_world_unbind_sound(w);if(!error)error=e;}
 if(occlusion_open){int e=ssx3_native_gameplay_close_occlusion(&f->game);if(!error)error=e;if(!error)fprintf(stderr,"PLAYER_KIND11 original17 view_and_retire=1\n");}
 if(category&&!ssx3_grid_world_close_category(w,8)&&!error)error=EBUSY;
 if(capacity){int e=ssx3_grid_capacity_close_section(w->capacity,8);if(!error)error=e;}
 if(nearby_closed){int e=ssx3_player_nearby_open(&p->nearby,scene_owner);if(!error)error=e;}
 if(error)fprintf(stderr,"PLAYER_DYNAMIC_CONTACT stage=%s error=%d\n",stage,error);
 return error;
}

/* Unchanged BAM group 8/category 4 supplies actual kind-13 event 10 on
 * object 0x5F04. The initially absent effect-2 bank follows FF870's real
 * negative return; no voice or completion is supplied by the fixture. */
static double active_draw_time(void);
#include "audio/world_audio_retirement_probe.inc"
/* Join the actual loader and event owners; EBUSY can mean a real audio
 * callback still owns backing, so pump the real actors while waiting. */
static int player_world_sound_retire(struct player_speech_fixture *f)
{
 double deadline=active_draw_time()+30.0;
 for(;;){int consumed=0,e=ssx3_native_sound_context_retire_world(f->sound,&consumed);
  if(consumed)return e;
  if(e!=EBUSY&&e!=EAGAIN)return e?e:EIO;
  if(active_draw_time()>deadline)return ETIMEDOUT;
  int native=0;if(!ssx3_native_file_pump_actor(f->sound->files,&native))return native?native:EIO;
  ssx3_process_callbacks_dispatch(f->sound->process->callbacks,0);
  e=atomic_load(&f->sound->process->callbacks->error);if(e)return e;
  struct timespec delay={0,1000000};if(nanosleep(&delay,NULL))return errno;
 }
}
static int player_property_sound_probe(struct player_speech_fixture *f,struct ssx3_player *p,const char *dir)
{
 struct ssx3_grid_world *w=&f->world.parent.grid.world;const struct ssx3_grid_descriptor *d=&f->world.parent.grid.descriptor;
 struct ssx3_grid_world_load load={0};int e=0,capacity=0,category=0,group=0,nearby_closed=0,world_sound=0;
 const char *stage="admission";
 if(!dir||d->section_count<=4||d->group_count<=8||d->sections[4].group_index!=8||
    w->categories[4]||w->groups[8].entries||!f->sound||f->sound->inherited.effects.count<=2||
    f->sound->inherited.effects.states[2].state!=0)return EINVAL;
 e=ssx3_grid_capacity_open_section(w->capacity,4,"BAM4");if(e)goto done;capacity=1;
 if(!ssx3_grid_world_open_category(w,4,d->sections[4].resource_counts)){e=ENOMEM;goto done;}category=1;
 if(!ssx3_grid_world_open_group(w,8,d->groups[8].records)){e=ENOMEM;goto done;}group=1;
 stage="authored resources";
 const unsigned kinds[]={0,2,3,8,12};
 for(size_t k=0;k<sizeof kinds/sizeof kinds[0]&&!e;k++)for(size_t i=0;i<w->categories[4]->count[kinds[k]];i++){
  if(i>0xffffffu){e=EOVERFLOW;break;}
  e=player_bam40_load_file(w,&load,8,kinds[k],((unsigned)i<<8)|4,dir,kinds[k]==3||kinds[k]==8);if(e)break;
 }
 if(!e)e=player_bam40_load_file(w,&load,8,16,4,dir,1);
 if(!e)e=player_bam40_load_file(w,&load,8,13,4,dir,1);
 struct ssx3_grid_object *object=!e?w->categories[4]->slots[3][95].object:NULL;
 if(!e&&(!object||!object->property||!object->property->body||!object->property->body->attribute_count||
  object->property->body->attributes[0]!=10))e=ENODATA;
 stage="actual selected collision and absent-bank Sound";
 if(!e)e=player_controller_contact(f,p,object,1);
 if(!e)fprintf(stderr,"PLAYER_OBJECT_SOUND actual_BAM4 event=10 effect=2 absent_bank=1\n");
 if(!e){stage="explicit 77 resolver";e=player_collision_special77_probe(f,object);}
 if(!e){stage="Player reset between collision cases";e=ssx3_player_reset(p,&f->reset);
  if(!e)e=ssx3_player_frame_pose(p,&f->reset);
  if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);}
 if(!e){stage="109F80 actual ordered World Sound load";
  e=ssx3_native_sound_context_load_world(f->sound,&f->reset);
  world_sound=f->sound->world_start.load_stage!=0;
  if(!e&&(!f->sound->events.event_groups||!f->sound->events.crowd.complete||
    f->sound->world_buffer_stage!=2||f->sound->inherited.effects.states[2].state!=1))e=ENODATA;
  if(!e){stage="real authored named-bank request before 10A590";
   struct ssx3_world_audio_process *audio=f->sound->process->world_audio;
   struct ssx3_world_audio_triggers *triggers=audio?audio->published:NULL;
   if(!triggers||!triggers->definitions_available||triggers->definition_count<=55||
      triggers->definitions[55].kind!=3||!triggers->definitions[55].name[0])e=ENODATA;
   else {int result=-1;e=ssx3_native_sound_context_world_bank(f->sound,triggers->definitions[55].name,&result);
    if(!e&&!f->sound->inherited.loader.request)e=EIO;}
  }
  if(!e){stage="10A590 World Sound retirement";e=player_world_sound_retire(f);if(!e){world_sound=0;
    if(f->sound->inherited.loader.request||f->sound->world_buffer_stage||
       f->sound->inherited.effects.states[3].mode1_buffer||f->sound->events.event_groups)e=EIO;}}
  if(!e){stage="109F80 World Sound reentry";e=ssx3_native_sound_context_load_world(f->sound,&f->reset);
   world_sound=f->sound->world_start.load_stage!=0;}
  if(!e){stage="real World audio event retirement";e=player_world_audio_retirement_probe(f,object);}
  if(!e){stage="positive collision placement/frame";e=player_controller_contact(f,p,object,2);}}

 done:
 ssx3_player_impact_clear(&p->impact_publication);
 /* A real retained nearby object blocks resource retirement. 11DA30 then
  * clears the real selected/current Sound owner before the actual loan ends. */
 if(!e&&group&&ssx3_grid_world_retire_group(w,8)){fprintf(stderr,"PLAYER_OBJECT_SOUND_DETAIL group retired before nearby release\n");e=EIO;}
 if(f->sound&&f->sound->process->world_audio){int x=ssx3_world_audio_clear_selected(f->sound->process->world_audio);if(!e)e=x;}
 if(p->nearby.scene){ssx3_player_nearby_close(&p->nearby);nearby_closed=1;}
 if(group&&!ssx3_grid_world_retire_group(w,8)&&!e)e=EBUSY;
 if(category&&!ssx3_grid_world_close_category(w,4)&&!e)e=EBUSY;
 if(capacity){int x=ssx3_grid_capacity_close_section(w->capacity,4);if(!e)e=x;}
 if(nearby_closed){int x=ssx3_player_nearby_open(&p->nearby,&f->world.spatial);if(!e)e=x;}
 /* Retire the collision component through the real Player reset before the
  * next two-Human operation; the collision frame can alter animation and
  * Physics state even though the absent bank emits no Sound. */
 if(!e){stage="Player reset after collision Sound";e=ssx3_player_reset(p,&f->reset);}
 if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 if(world_sound){int x=player_world_sound_retire(f);if(!e)e=x;world_sound=0;}
 /* Subsequent independent Player components consume the actual MAIN bank. */
 if(!e){int loaded=0;stage="restore real WORLD/MAIN";e=ssx3_native_sound_context_world_main(f->sound,&loaded);if(!e&&!loaded)e=ENODATA;}
 if(!e)fprintf(stderr,"PLAYER_WORLD_SOUND ordered_load_retire_reentry=1\n");
 if(e)fprintf(stderr,"PLAYER_OBJECT_SOUND stage=%s error=%d\n",stage,e);
 return e;
}
