#include "gameplay/views/view.h"
#include "platform/common/frame_profile.h"
#include "replay/replay_owner.h"
#include "player/state/owner.h"
#include "gameplay/views/layout.h"
#include "services/process/game_loop.h"
#include "services/process/process_callbacks.h"
#include "grid/world/sections.h"
#include <stdatomic.h>
#include "scripts/runtime/script_embedded.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "services/process/game_process_context.h"
#include "services/game/game_action_owner.h"
#include "player/manager/manager.h"
#include "rendering/renderer/owner.h"
#include "rendering/frames/source.h"
#include "scripts/runtime/script_runtime.h"
#include "scripts/runtime/script_program_asset.h"
#include "scripts/player/target.h"
#include "services/game/game_services.h"
#include "frontend/startup/owner.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include <limits.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

struct view_input_call {
 struct ssx3_native_game_action_owner *actions;unsigned index;
 struct ssx3_native_ui_controller **input;struct ssx3_native_game_action_owner **owner;int error;
};
static void view_input_on_source(void *context)
{
 struct view_input_call *c=context;
 c->error=ssx3_native_game_actions_acquire_controller(c->actions,c->index,c->input);
 if(!c->error)*c->owner=c->actions;
}
static int borrow_input(struct ssx3_game_view *view,struct ssx3_native_game_action_owner *actions,unsigned index,
 struct ssx3_native_ui_controller **input,struct ssx3_native_game_action_owner **owner)
{
 struct view_input_call call={actions,index,input,owner,0};int native=0;
 if(!ssx3_renderer_source_call(view->game->world->render->renderer,view_input_on_source,&call,&native))return native?native:EIO;
 return call.error;
}
struct view_script_call {struct ssx3_native_script_observer_registry *registry;struct ssx3_game_view_script_object *object;unsigned index;int error;};
static void view_script_on_source(void *context)
{
 struct view_script_call *c=context;size_t slot=SIZE_MAX;int native=0;
 if(!ssx3_native_script_observer_module_register(c->registry,&c->object->module,&slot,&native)){c->error=native?native:EIO;return;}
 if(c->registry->embedded)c->error=ssx3_native_script_embedded_channel_bind(c->registry->embedded,(int32_t)c->index,c->object);
}
int ssx3_game_view_manual_select(struct ssx3_game_view *o,int32_t selection,uint32_t tick)
{
 if(!o||!o->manual||!o->manual->algorithms)return EINVAL;
 /*5EA10 has a genuine no-op default, not a fallback camera. */
 struct ssx3_game_view_algorithm *a;
 if(selection==0x51)a=o->manual->manual;
 else if(selection==0x50)a=o->manual->editor;
 else return 0;
 if(!a)return ENODATA;
 int e=ssx3_game_view_algorithms_close(o->manual->algorithms);if(e)return e;
 return ssx3_game_view_algorithms_insert(o->manual->algorithms,&a,1.0f,0,tick);
}
int ssx3_game_view_reset_active(struct ssx3_game_view *o,uint32_t tick,unsigned *stage)
{
 if(!o||!o->constructed||!o->game||!stage)return EINVAL;
 struct ssx3_game_view_algorithm_list *list=NULL;
 if(o->selected_controller==1)list=o->manual?o->manual->algorithms:NULL;
 else if(o->selected_controller==2){if(!o->controller)return ENODATA;
  if(o->controller->pending_algorithm)return EBUSY;list=o->controller->algorithms;
 }else if(o->selected_controller==3)list=o->script?o->script->algorithms:NULL;
 else return ENOTSUP;
 if(!list)return ENODATA;if(list->retiring)return EBUSY;
 unsigned owner=(unsigned)o->selected_controller<<28;
 if(*stage&&(*stage&0xf0000000u)!=owner)return EBUSY;
 unsigned phase=(*stage>>24)&15u,index=*stage&0xffffffu;
 if(phase>4||list->count>0xfffffeu)return EINVAL;
 if(!*stage){ssx3_gameplay_camera_history_clear(&o->game->schedule,"active_reset");*stage=owner;}
 int e=0;
 if(phase==0){
  struct ssx3_game_view_algorithm_node *node=list->first;
  for(unsigned n=0;n<index;n++){if(!node)return EBUSY;node=node->next;}
  while(node){if(!node->algorithm)return EINVAL;
   e=ssx3_game_view_algorithm_reset(node->algorithm,tick);if(e)return e;
   if(index==0xfffffeu)return EOVERFLOW;++index;*stage=owner|index;node=node->next;
  }
  *stage=owner|0x01000000u;phase=1;
 }
 if(phase==1){e=ssx3_game_view_chase_reset(&o->chase,ssx3_game_view_target_identity(&o->chase.calculation.target),tick);if(e)return e;*stage=owner|0x02000000u;phase=2;}
 if(phase==2){e=ssx3_game_splash_reset_for_view(&o->game->splash,o);if(e)return e;*stage=owner|0x03000000u;phase=3;}
 if(phase==3&&o->selected_controller==1){if(!o->manual->manual)return ENODATA;e=ssx3_game_view_algorithm_reset(o->manual->manual,tick);if(e)return e;}
 if(phase==3)*stage=owner|0x04000000u;
 return 0;
}
static const struct ssx3_player *live_target(const struct ssx3_game_view *o)
{
 if(!o||!o->constructed||!o->game||o->selected_controller!=2||!o->controller||!o->chase.constructed)return NULL;
 const struct ssx3_game_view_algorithm_list *list=o->controller->algorithms;
 const struct ssx3_native_gameplay_state *game=o->game;
 const struct ssx3_player *target=o->chase.calculation.target.player;
 if(!target||target->local_human_index<0||!list||list->retiring||
    o->controller->pending_algorithm||o->controller->replay_busy||!list->first||
    !game->views||game->views->camera_count!=1||game->views->owned_views[0]!=o||
    game->replay_restore_active||game->replay_restore_damaged||
    (game->replay&&(game->replay->timed_position||(game->replay->state>0&&game->replay->state<10))))return NULL;
 for(const struct ssx3_game_view_algorithm_node *n=list->first;n;n=n->next)
  if(ssx3_game_view_algorithm_player(n->algorithm)!=target)return NULL;
 return target;
}
int ssx3_game_view_follows_other_rider(const struct ssx3_game_view *o,const struct ssx3_player *player)
{
 if(!player||player->local_human_index>=0||player->selection_index<0)return 0;
 const struct ssx3_player *target=live_target(o);
 return target&&target->selection_index!=player->selection_index;
}
int ssx3_game_view_chases_rider(const struct ssx3_game_view *o,const struct ssx3_player *player)
{
 if(!player||live_target(o)!=player)return 0;
 const struct ssx3_game_view_chase_controller *c=o->controller;
 int selection=ssx3_game_view_algorithm_selection(c->algorithms->first->algorithm);
 return c->algorithms->count==1&&selection>=60&&selection<=62;
}
int ssx3_game_view_reset_player(struct ssx3_game_view *o,const struct ssx3_player *player,uint32_t tick)
{
 if(!o||!o->constructed||!o->game||!player)return EINVAL;
 int32_t identity=player->selection_index;
 struct ssx3_game_view_algorithm_list *list;
 if(o->selected_controller==0||o->selected_controller==1)list=o->manual?o->manual->algorithms:NULL;
 else if(o->selected_controller==2)list=o->controller?o->controller->algorithms:NULL;
 else if(o->selected_controller==3)list=o->script?o->script->algorithms:NULL;
 else return ENOTSUP;
 if(!list)return ENODATA;if(list->retiring)return EBUSY;
 if(!o->chase.constructed||!o->chase.calculation.target.player)return ENODATA;
 int keep=ssx3_game_view_follows_other_rider(o,player);
 if(ssx3_frame_profile_enabled()){
  const struct ssx3_player *active=list->first?ssx3_game_view_algorithm_player(list->first->algorithm):NULL;
  ssx3_frame_profile_log("NATIVE_CAMERA_RECOVERY tick=%u rider=%d active=%d chase=%d nodes=%u keep=%d step=%llu\n",
   tick,identity,active?active->selection_index:-1,ssx3_game_view_target_identity(&o->chase.calculation.target),
   list->count,keep,(unsigned long long)o->game->schedule.committed);
 }
 if(!keep)ssx3_gameplay_camera_history_clear(&o->game->schedule,"player_reset");
 for(struct ssx3_game_view_algorithm_node *n=list->first;n;n=n->next){
  int e=ssx3_game_view_algorithm_reset_player(n->algorithm,identity,tick);if(e)return e;
 }
 int e=ssx3_game_view_chase_reset(&o->chase,ssx3_game_view_target_identity(&o->chase.calculation.target),tick);
 if(e)return e;return ssx3_game_splash_reset_for_view(&o->game->splash,o);
}
static int construct_script(struct ssx3_game_view *o,struct ssx3_native_gameplay_state *game,
 struct ssx3_native_script_observer_registry *registry,unsigned index)
{
 o->script=calloc(1,sizeof *o->script);if(!o->script)return ENOMEM;
 struct ssx3_game_view_script_controller *s=o->script;s->view=o;s->registry=registry;
 s->algorithms=calloc(1,sizeof *s->algorithms);if(!s->algorithms)return ENOMEM;
 s->objects=calloc(2,sizeof *s->objects);if(!s->objects)return ENOMEM;
 for(unsigned i=0;i<2;i++){
  struct ssx3_game_view_script_object *object=calloc(1,sizeof *object);if(!object)return ENOMEM;
  s->objects[i]=object;object->module.kind=1;object->module.registry_slot=SIZE_MAX;
  object->selection=-1;object->view_index=(int32_t)index;object->view=o;
  memcpy(object->relative_matrix,game->world->render->identity_matrix,sizeof object->relative_matrix);
  /*F4A60/F4A70: no handlers. Do not register dummy accepts or substitute
   * the counter-only base for this class's effectful F5050/F4B70 methods. */
  struct view_script_call call={registry,object,index,0};int native=0;
  if(!ssx3_renderer_source_call(game->world->render->renderer,view_script_on_source,&call,&native))return native?native:EIO;
  if(call.error)return call.error;
 }
 return 0;
}
int ssx3_game_view_construct(struct ssx3_game_view *o,struct ssx3_native_gameplay_state *game,
 struct ssx3_native_script_observer_registry *registry,struct ssx3_native_game_action_owner *actions,
 unsigned index,float far_depth)
{
 if(!o||o->constructed||!game||!game->process||!game->world||!game->players||
    !registry||!actions||index>=2||!game->players->humans[index])return EINVAL;
 struct ssx3_render_world *w=game->world->render;if(!w)return ENODATA;
 o->constructed=1;o->game=game;o->view_index=(int32_t)index;
 ssx3_native_game_camera_construct(&o->camera,w->unit_axes[0]);
 int e=ssx3_game_view_chase_construct(&o->chase,game->players->humans[index],&game->process->camera,
  w,w->normalization_refinement,w->normalization_half);if(e)return e;
 o->manual=calloc(1,sizeof *o->manual);if(!o->manual)return ENOMEM;
 o->manual->view=o;o->manual->algorithms=calloc(1,sizeof *o->manual->algorithms);
 if(!o->manual->algorithms)return ENOMEM;
 e=ssx3_game_view_algorithm_create_manual(w->homogeneous_origin,0,&o->manual->manual);if(e)return e;
 e=ssx3_game_view_algorithm_create_manual(w->homogeneous_origin,1,&o->manual->editor);if(e)return e;
 uint32_t tick=ssx3_player_manager_tick(game->players);
 e=ssx3_game_view_manual_select(o,0x51,tick);if(e)return e;
 o->controller=calloc(1,sizeof *o->controller);if(!o->controller)return ENOMEM;
 e=ssx3_game_view_controller_construct(o->controller,&o->chase,o,&game->splash,index);if(e)return e;
 e=construct_script(o,game,registry,index);if(e)return e;
 /*5AED0's final stores precede virtual5C5D0 configuration. */
 o->selected_controller=0;o->field_440=o->field_444=o->field_44c=0;
 o->flag_448=o->flag_449=o->flag_b4=o->flag_480=0;o->flag_481=1;
 memcpy(o->vector_450,w->unit_axes[2],sizeof o->vector_450);
 memcpy(o->vector_470,w->homogeneous_origin,sizeof o->vector_470);
 o->camera.target_projection[0]=game->process->camera.initial_field_of_view;
 o->camera.target_projection[1]=30.0f;o->camera.target_projection[2]=far_depth;
 e=borrow_input(o,actions,0,&o->manual->input,&o->manual->actions);if(e)return e;
 e=ssx3_game_view_manual_select(o,0x51,tick);if(e)return e;
 e=borrow_input(o,actions,index,&o->controller->input,&o->controller->actions);if(e)return e;
 e=ssx3_game_view_controller_select(o->controller,0x4c,0,1.0f,tick);if(e)return e;
 e=ssx3_game_view_chase_reset(&o->chase,ssx3_game_view_target_identity(&o->chase.calculation.target),tick);if(e)return e;
 e=borrow_input(o,actions,0,&o->script->input,&o->script->actions);if(e)return e;
 /*5B080(2) fromCA500 selects the actual Chase controller. */
 o->selected_controller=2;return 0;
}
static int close_script(struct ssx3_game_view_script_controller *s)
{
 if(!s)return 0;
 if(s->objects)for(unsigned i=0;i<2;i++)if(s->objects[i]){
  struct ssx3_game_view_script_object *object=s->objects[i];
  if(object->handler||object->algorithm||object->module.active_groups)return EBUSY;
  if(object->composite){int e=ssx3_native_script_embedded_channel_unbind(object);if(e)return e;}
  if(object->module.registry_slot!=SIZE_MAX){unsigned char removed=0;int native=0;
   if(!ssx3_native_script_observer_module_remove(s->registry,object->module.registry_slot,&removed,&native))return native?native:EIO;
   if(!removed)return EBUSY;}
  free(object);s->objects[i]=NULL;
 }
 free(s->objects);s->objects=NULL;
 if(s->algorithms){int e=ssx3_game_view_algorithms_close(s->algorithms);if(e)return e;
  free(s->algorithms);s->algorithms=NULL;}
 if(s->input){int e=ssx3_native_game_actions_release_controller(s->actions);if(e)return e;s->input=NULL;s->actions=NULL;}
 return 0;
}
static int view_close_report(const char *where,int error)
{
 static unsigned reports;
 if(reports++<16)fprintf(stderr,"HUD47_VIEW_CLOSE where=%s error=%d\n",where,error);
 return error;
}
int ssx3_game_view_close(struct ssx3_game_view *o)
{
 if(!o)return EINVAL;if(!o->constructed)return 0;
 /* Bound Script scopes retain their actual view until F57A0/F4B70. */
 if(o->script&&o->script->objects)for(unsigned i=0;i<2;i++){
  struct ssx3_game_view_script_object *v=o->script->objects[i];
  if(v&&v->composite){int e=ssx3_native_script_embedded_channel_unbind(v);if(e)return view_close_report("script_unbind",e);}
  if(v&&(v->handler||v->algorithm||v->module.active_groups)){
   static unsigned reports;
   if(reports++<16)fprintf(stderr,"HUD47_VIEW_SCRIPT_CLOSE object=%u handler=%d algorithm=%d groups=%u leave=%u\n",i,v->handler!=NULL,v->algorithm!=NULL,(unsigned)v->module.active_groups,(unsigned)v->leave_phase);
   return EBUSY;
  }
 }
 o->frame_ready=0;
 ssx3_world_placement_hint_clear(&o->placement_hint);
 /*5B000 empties all three lists before deleting any controller. */
 struct ssx3_game_view_algorithm_list *lists[3]={o->manual?o->manual->algorithms:NULL,
  o->controller?o->controller->algorithms:NULL,o->script?o->script->algorithms:NULL};
 for(unsigned i=0;i<3;i++)if(lists[i]){int e=ssx3_game_view_algorithms_close(lists[i]);if(e){char where[32];snprintf(where,sizeof where,"algorithms_%u",i);return view_close_report(where,e);}}
 if(o->manual){struct ssx3_game_view_manual_controller *m=o->manual;
  int e=ssx3_game_view_algorithm_destroy(&m->manual);if(e)return view_close_report("manual_algorithm",e);
  e=ssx3_game_view_algorithm_destroy(&m->editor);if(e)return view_close_report("editor_algorithm",e);
  if(m->input){e=ssx3_native_game_actions_release_controller(m->actions);if(e)return view_close_report("manual_input",e);m->input=NULL;}
  free(m->algorithms);free(m);o->manual=NULL;}
 if(o->controller){int e=ssx3_game_view_controller_close(o->controller);if(e)return view_close_report("controller",e);
  free(o->controller);o->controller=NULL;}
 if(o->script){int e=close_script(o->script);if(e)return view_close_report("script",e);free(o->script);o->script=NULL;}
 int e=ssx3_game_view_chase_close(&o->chase);if(e)return view_close_report("chase",e);
 o->constructed=0;o->frame_ready=0;o->game=NULL;return 0;
}

/* F4BF0 command0: real authored metadata, then FA5B0, then composition. */
static int script_rotate(float matrix[16],const struct ssx3_render_world *w,const float angles[3])
{
 float rotation[16];
 const unsigned axes[3]={2,1,0};
 for(unsigned i=0;i<3;i++){
  float angle=i?angles[i]:ssx3_native_original_negate_f32(angles[i]);
  if(!ssx3_native_matrix_axis_angle(rotation,w->unit_axes[axes[i]],angle))return EDOM;
  ssx3_native_matrix_multiply(matrix,rotation);
 }
 return 0;
}
static int script_relative(struct ssx3_game_view_script_object *o)
{
 struct ssx3_game_view *view=o->view;struct ssx3_native_gameplay_state *game=view->game;
 struct ssx3_render_world *w=game->world->render;
 const struct ssx3_native_script_scope *scope=o->handler->scope;
 if(!scope||!scope->command||!scope->task||!scope->task->program_owner||
    !scope->task->context||!scope->task->context->descriptor)return ENODATA;
 const struct ssx3_script_program_command *command=scope->command;
 if(command->observer_key>3||!command->encoded_metadata)return ENOTSUP;
 if(command->observer_key==3){if(command->metadata_bytes<31)return ENODATA;
  memcpy(o->relative_matrix,w->identity_matrix,sizeof o->relative_matrix);float degrees[3];memcpy(degrees,command->encoded_metadata+8,sizeof degrees);
  for(unsigned i=0;i<3;i++)o->rotation[i]=ssx3_native_original_mul_f32(degrees[2-i],0x1.1df46ap-6f);
  const float angles[3]={o->rotation[2],o->rotation[1],o->rotation[0]};return script_rotate(o->relative_matrix,w,angles);}
 if(command->metadata_bytes<36)return ENODATA;
 const unsigned char *metadata=command->encoded_metadata;
 int8_t frame;memcpy(&frame,metadata+32,1);
 memcpy(o->relative_matrix,w->identity_matrix,sizeof o->relative_matrix);memset(o->rotation,0,sizeof o->rotation);
 float degrees[3],position[4],authored[16];
 memcpy(position,metadata+8,3*sizeof(float));position[3]=1.0f;
 memcpy(degrees,metadata+20,sizeof degrees);
 o->rotation[0]=ssx3_native_original_mul_f32(degrees[2],0x1.1df46ap-6f);
 o->rotation[1]=ssx3_native_original_mul_f32(degrees[1],0x1.1df46ap-6f);
 o->rotation[2]=ssx3_native_original_mul_f32(degrees[0],0x1.1df46ap-6f);
 memcpy(authored,w->identity_matrix,sizeof authored);ssx3_native_matrix_append_translation(authored,position);
 const float angles[3]={o->rotation[2],o->rotation[1],o->rotation[0]};
 int e=script_rotate(authored,w,angles);if(e)return e;
 if(!game->process->frontend||!game->process->frontend->services)return ENODATA;
 int present=0;e=ssx3_game_services_kind_access(game->process->frontend->services,0,&present);if(e)return e;
 int32_t course=game->process->game_mode.selection.course;if(course<0||course>=23)return ERANGE;
 int32_t course_id=game->process->game_mode.map_catalog.course_id[course];
 struct ssx3_native_script_runtime *runtime=o->composite?o->composite->runtime:NULL;
 if(!runtime||game->world->parent.grid.world.script_markers!=&runtime->markers||
    !game->world->parent.grid.world.script_identifiers||!game->player_world)return ENODATA;
 float relative_angles[3];
 e=ssx3_player_script_relative_frame(frame,scope->task->program_owner->asset.relative_frame_mode,&course_id,
  game->players,scope->task->context->descriptor->roles,&game->process->ai_paths.data,&runtime->markers,
  &game->world->parent.grid.world,game->player_world,position,relative_angles);if(e)return e;
 ssx3_native_matrix_append_translation(o->relative_matrix,position);
 const float relative_zyx[3]={relative_angles[2],relative_angles[1],relative_angles[0]};
 e=script_rotate(o->relative_matrix,w,relative_zyx);if(e)return e;
 ssx3_native_matrix_multiply(o->relative_matrix,authored);
 for(unsigned i=0;i<3;i++)o->rotation[i]=ssx3_native_original_add_f32(relative_angles[i],o->rotation[i]);
 return 0;
}
/* F4B70/68D10. Retain each real native destructor prefix on failure. */
static int script_leave(struct ssx3_game_view_script_object *o,int clear_relative)
{
 struct ssx3_game_view *view=o->view;struct ssx3_game_view_script_controller *s=view->script;
 struct ssx3_render_world *w=view->game->world->render;int e;
 if(!o->leave_phase){
  if(clear_relative){memcpy(o->relative_matrix,w->identity_matrix,sizeof o->relative_matrix);memset(o->rotation,0,sizeof o->rotation);}
  --o->module.active_groups;o->weight=0.0f;o->leave_phase=1;
 }
 if(o->leave_phase==1){
  if(o->algorithm){
   if(o->algorithm_linked)e=ssx3_game_view_algorithms_remove_exact(s->algorithms,o->algorithm);
   else e=ssx3_game_view_algorithm_destroy(&o->algorithm);
   if(e)return e;o->algorithm=NULL;o->algorithm_linked=0;
  }
  s->active=(uint8_t)(s->algorithms->count!=0);o->leave_phase=2;
 }
 uint32_t tick=ssx3_player_manager_tick(view->game->players);
 if(o->leave_phase==2){
  if(!s->active){e=ssx3_game_view_select_controller(view,2);if(e)return e;
   e=ssx3_game_view_controller_reset(view->controller,tick);if(e)return e;}
  o->leave_phase=3;
 }
 if(o->leave_phase==3){
  if(!s->active){e=ssx3_game_view_algorithms_reset(view->manual->algorithms,tick);if(e)return e;}
  o->leave_phase=4;
 }
 if(!o->handler||!o->handler->view_borrowers)return EINVAL;
 --o->handler->view_borrowers;o->handler=NULL;o->selection=-1;o->leave_phase=0;o->native_error=0;return 0;
}
int ssx3_game_view_script_bind(struct ssx3_game_view_script_object *o,struct ssx3_native_script_handler *handler)
{
 if(!o||!o->view||!o->view->game||!o->view->game->world||!o->view->script||!o->view->script->algorithms)return EINVAL;
 if(!handler)return o->handler?script_leave(o,1):0;
 if(o->native_error)return o->native_error;if(o->leave_phase)return EBUSY;
 struct ssx3_game_view *view=o->view;struct ssx3_game_view_script_controller *s=view->script;
 if(!handler->scope||!handler->scope->command||handler->scope->command->observer_key>3)return ENOTSUP;
 if(!o->composite||!o->composite->runtime)return ENODATA;
 struct ssx3_native_script_observer_registry *r=&o->composite->runtime->observers;
 if(handler->registry_slot>=30||r->entries[handler->registry_slot].handler!=handler||
    r->entries[handler->registry_slot].state!=1)return ENODATA;
 if(handler->view_borrowers==UINT_MAX)return EOVERFLOW;
 int32_t selection=r->entries[handler->registry_slot].active_script_id;
 if(o->handler){int e=script_leave(o,0);if(e)return e;}
 o->handler=handler;++handler->view_borrowers;o->selection=selection;
 ++o->module.active_groups;o->weight=1.0f;
 int e=script_relative(o);if(e)goto failed;
 e=handler->scope->command->observer_key==3?
  ssx3_game_view_algorithm_create_script_class3(o,view->game->world->render,&o->algorithm):
  handler->scope->command->observer_key==2?
  ssx3_game_view_algorithm_create_script_class2(o,view->game->world->render,&o->algorithm):
  handler->scope->command->observer_key==1?
  ssx3_game_view_algorithm_create_script_class1(o,view->game->world->render,&o->algorithm):
  ssx3_game_view_algorithm_create_script_class0(o,view->game->world->render,&o->algorithm);if(e)goto failed;
 struct ssx3_game_view_algorithm *transfer=o->algorithm;
 e=ssx3_game_view_algorithms_insert(s->algorithms,&transfer,1.0f,1,ssx3_player_manager_tick(view->game->players));
 if(e)goto failed;o->algorithm_linked=1;s->active=1;
 e=ssx3_game_view_select_controller(view,3);if(e)goto failed;return 0;
failed:
 o->native_error=e;return e;
}

int ssx3_game_view_stream_update(struct ssx3_game_view *o)
{
 if(!o||!o->constructed||!o->game||!o->game->process||!o->game->views||!o->game->world)return EINVAL;
 struct ssx3_native_gameplay_state *g=o->game;
 if(g->views->closing)return EBUSY;
 if(g->views->construction_error)return g->views->construction_error;
 if(o->view_index<0||o->view_index>=2||!g->process->frontend||!g->process->frontend->game_loop||!g->process->callbacks)return ENODATA;
 struct ssx3_grid_sections *sections=&g->world->parent.grid.sections;
 if(!sections->scheduler||!sections->scheduler->descriptor||!sections->sections)return ENODATA;
 float far=o->camera.projection[2];enum ssx3_numeric_order order;
 if(g->views->active_count!=1){
  order=ssx3_native_original_compare_f32(far,0.0f);
  if(order==SSX3_NUM_LESS)far=0.0f;
  else {order=ssx3_native_original_compare_f32(far,15000.0f);if(order==SSX3_NUM_GREATER)far=15000.0f;}
 }
 float radius=ssx3_native_original_mul_f32(far,1.5f);
 float threshold=ssx3_native_original_mul_f32(far,0x1.555556p-1f);
 order=ssx3_native_original_compare_f32(threshold,15000.0f);
 if(order==SSX3_NUM_LESS)threshold=15000.0f;
 else {order=ssx3_native_original_compare_f32(threshold,30000.0f);if(order==SSX3_NUM_GREATER)threshold=30000.0f;}
 unsigned index=(unsigned)o->view_index;sections->views[index].enabled=1;
 int e=ssx3_grid_sections_set_view(sections,index,o->camera.position,radius);if(e)return e;
 o->flag_b4=0;
 uint32_t tick=atomic_load_explicit(&g->process->frontend->game_loop->game_updates,memory_order_relaxed);
 uint32_t elapsed=atomic_load_explicit(&g->process->callbacks->elapsed_ticks,memory_order_relaxed);
 int32_t st,se;memcpy(&st,&tick,sizeof st);memcpy(&se,&elapsed,sizeof se);
 float distance;int valid=0;e=ssx3_grid_sections_query_current_view(sections,index,st,se,&distance,&valid);if(e)return e;
 if(valid){
  order=ssx3_native_original_compare_f32(distance,threshold);
  if(order!=SSX3_NUM_LESS&&order!=SSX3_NUM_UNORDERED)o->flag_b4=1;
  else {order=ssx3_native_original_compare_f32(distance,far);
   if(order!=SSX3_NUM_LESS&&order!=SSX3_NUM_UNORDERED)o->flag_b4=1;}
 }
 return 0;
}

int ssx3_game_view_retarget(struct ssx3_game_view *o,struct ssx3_player *player,int reset,unsigned *stage)
{
 if(!o||!o->constructed||!o->game||!o->game->players||!player||!stage||!o->controller||!o->controller->algorithms)return EINVAL;
 struct ssx3_game_view_chase_controller *c=o->controller;
 if(c->pending_algorithm||c->replay_busy||c->algorithms->retiring)return EBUSY;
 if(!*stage){
  struct ssx3_player *previous=o->chase.calculation.target.player;if(!previous)return ENODATA;
  ssx3_gameplay_camera_history_clear(&o->game->schedule,"retarget");
  for(struct ssx3_game_view_algorithm_node *n=c->algorithms->first;n;n=n->next){
   int e=ssx3_game_view_algorithm_retarget(n->algorithm,previous,player);if(e)return e;
  }
  int e=ssx3_game_view_target_replace(&o->chase.calculation.target,player);if(e)return e;*stage=1;
 }
 if(reset){
  uint32_t tick=ssx3_player_manager_tick(o->game->players);
  if(*stage==1){int e=ssx3_game_view_algorithms_reset(c->algorithms,tick);if(e)return e;*stage=2;}
  if(*stage==2){int e=ssx3_game_view_chase_reset(&o->chase,ssx3_game_view_target_identity(&o->chase.calculation.target),tick);if(e)return e;*stage=3;}
  if(*stage==3){int e=ssx3_game_splash_reset_for_view(c->splash_views,c->outer_view);if(e)return e;*stage=4;}
 }
 return 0;
}
