#include "scripts/world/mission_asset.h"
#include "grid/resources/record16.h"
#include "scripts/world/program.h"
#include "services/process/execution_manager.h"
#include <sched.h>
/* The ordinary Manager fixture publishes only section A's collision inputs.
 * Admit its unchanged authored object/metadata resources through the same
 * real World loaders; the enclosing World owns their reverse retirement. */
static int career_awards28_world(struct player_speech_fixture *f,int32_t course,unsigned *section)
{
 const char *dir=ssx3_test_path("SSX3_NATIVE_TEST_COLLECTIBLE28_DIR");if(!dir)return ENODATA;
 struct ssx3_grid_world *w=&f->world.parent.grid.world;
 const struct ssx3_grid_descriptor *d=&f->world.parent.grid.descriptor;
 if(course<0||course>=22||!section)return EINVAL;
 const char *name=f->game.process->game_mode.map_catalog.course_section[course];
 size_t selected=0;while(selected<d->section_count&&strcmp(d->sections[selected].name,name))++selected;
 if(selected>=d->section_count||selected>=w->category_count)return ENODATA;
 size_t group=d->sections[selected].group_index;if(group>=d->group_count)return ENODATA;
 *section=(unsigned)selected;
 if(!w->categories[selected]){
  int e=ssx3_grid_capacity_open_section(w->capacity,(unsigned)selected,name);if(e)return e;
  if(!ssx3_grid_world_open_category(w,(unsigned)selected,d->sections[selected].resource_counts))return ENOMEM;
 }
 if(!w->groups[group].entries&&!ssx3_grid_world_open_group(w,group,d->groups[group].records))return ENOMEM;
 /* An earlier course retired its WScript category, while the real group
  * still owns kind16 and its original bytes. Re-run 1A5D20's publication
  * from that owned body, rather than pretending an existing claim reloads it. */
 struct ssx3_grid_metadata_parent *metadata=&f->world.parent.metadata;
 struct ssx3_world_resource_collection *collection=w->categories[selected];
 if(selected<metadata->count&&!metadata->slots[selected].value&&collection->slots[16]&&collection->count[16]&&
    !collection->slots[16][0].empty&&collection->slots[16][0].object){
  struct ssx3_grid_record16 *record=collection->slots[16][0].object;
  if(!record->ready||!record->bytes||!record->size)return ENODATA;
  return ssx3_grid_metadata_parent_publish(metadata,(unsigned)selected,record->bytes,record->size);
 }
 struct ssx3_grid_world_load load={0};int e=0;
 const unsigned kinds[]={26,23,24,0,2,3,8,12,16};
 for(unsigned k=0;k<sizeof kinds/sizeof kinds[0]&&!e;k++){
  unsigned kind=kinds[k];f->stage="collectible28 original object and metadata resource admission";
  for(size_t i=0;i<w->categories[selected]->count[kind]&&!e;i++)
   e=player_bam40_load_file(w,&load,group,kind,((unsigned)i<<8)|(unsigned)selected,dir,1);
 }
 if(!ssx3_grid_world_load_close(w,&load)&&!e)e=EBUSY;
 return e;
}
struct career_awards28_contact_task {struct ssx3_native_execution_task task;struct ssx3_player *player;const struct ssx3_player_reset_services *reset;int result;};
static void career_awards28_contact_worker(struct ssx3_native_execution_task *base)
{
 struct career_awards28_contact_task *task=(struct career_awards28_contact_task *)base;
 task->result=ssx3_player_contact_script(task->player,task->reset);
}
static int career_awards28_contact_off_actor(struct player_speech_fixture *f,struct ssx3_player *p)
{
 struct ssx3_native_execution_manager *manager=f->game.process->frontend->game_loop->execution;
 if(!manager||ssx3_native_execution_manager_pending(manager))return EBUSY;
 struct career_awards28_contact_task task={.task={.run=career_awards28_contact_worker},.player=p,.reset=&f->reset};
 int native=0;if(!ssx3_native_execution_manager_submit(manager,&task.task,&native))return native?native:EIO;
 /* The task retains this stack and the real Player/impact owners through
  * acknowledgement. Source services its actual kind10/write callbacks. */
 int service_error=0;
 while(ssx3_native_execution_manager_pending(manager)){
  if(!ssx3_native_execution_manager_service_callback(manager,&native)&&!service_error)service_error=native?native:EIO;
  sched_yield();
 }
 return service_error?service_error:task.result;
}
/* Real collision query and impact publication shared with the challenge
 * fixture. Caller retains the Player's nearby owner and clears the resulting
 * impact publication after its actual authored contact callback. */
static int career_awards28_publish_contact(struct player_speech_fixture *f,struct ssx3_player *p,
 const struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *object)
{
 unsigned nearby_active=p->nearby.functional_active;
 const char *stage="authored contact geometry";int e=0,found=0;
 struct ssx3_world_contact contact={0};struct ssx3_player_impact impact={0};
 if(!object||!object->material||!object->model||!p->motion.rider||
    p->motion.rider->count<1||p->motion.rider->count>20||p->impact_publication.contact.object||
    p->nearby.scene!=owners->scene)return ENODATA;
 if(!e){stage="ground mode admission";e=ssx3_player_physics_change_mode(p,&f->reset,0);}
 if(!e){stage="rider pose admission";e=ssx3_player_frame_pose(p,&f->reset);}
 for(int32_t part=0;part<object->model->model.part_count&&!found&&!e;part++){
  const struct ssx3_patch_source_group *group=object->model->model.groups[part];if(!group)continue;
  float matrix[16];stage="authored object part transform";e=ssx3_grid_actor_object_part_transform(object,part,matrix);if(e)break;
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
    stage="rider contact placement";e=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=ssx3_player_frame_pose(p,&f->reset);if(e)break;
    ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
    struct ssx3_scene_spatial_box box;memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
    stage="nearby scene refresh";e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)break;
    e=ssx3_player_nearby_begin(&p->nearby,owners->object_pool,&box,&(int){0});if(e)break;
    struct ssx3_player_world_query query={0};struct ssx3_world_contact selected={0};float depth=0;int selected_hit=0;
    stage="nearby impact collection";e=ssx3_player_nearby_collect_impacts(&p->nearby,p->motion.rider,f->reset.world,f->game.process->player.impact_zero_direction,&query);
    if(!e){stage="nearby impact selection";e=ssx3_player_nearby_select_impact(p,&query,&selected,&depth,&selected_hit);}if(e)break;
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
 if(e)fprintf(stderr,"CAREER_AWARDS28_CONTACT_GEOMETRY_STOP stage=%s error=%d object=%08x\n",
  stage,e,object->draw.lighting_subject.handle);
 if(!nearby_active&&p->nearby.functional_active){int x=ssx3_player_nearby_complete(&p->nearby,owners->object_pool);if(!e)e=x;}
 return e;
}
/* Component helper: caller has performed real 167F50 registration and D5230
 * threshold initialization. object is a real registered handle and bit is
 * its ordinal in that same list, never a supplied pickup/result. */
static int career_awards28_authored_contact(struct player_speech_fixture *f,struct ssx3_player *p,
 const struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *object,unsigned bit,int failure)
{
 const char *stage="collectible admission";int e=0,nearby=0,found=0;float original[4];memcpy(original,p->motion.position_990,16);
 struct ssx3_wscript_process *script=&f->world_scripts;
 if(!object||!object->material||object->material->kind!=2||!object->model||!p->motion.rider||
    p->motion.rider->count<1||p->motion.rider->count>20||p->impact_publication.contact.object||
    bit>=(unsigned)script->challenge_reset_count||(uint32_t)script->challenge_reset_values[bit]!=object->draw.lighting_subject.handle)return ENODATA;
 struct ssx3_character_process *c=f->inputs.characters;unsigned active=c->active_selections[0];int32_t profile;
 if(active>=6||!ssx3_character_selected_category(c,0,&profile)||profile<0||profile>=3)return ERANGE;
 int32_t character=c->selections[active].character;uint32_t record=c->active_selections[16]+(uint32_t)script->challenge_reset_selector;
 if(character<0||character>=10||record>=23||bit>=64)return ERANGE;
 struct ssx3_character_record *entry=&c->profiles[profile][character].records[record];int old_set=0;
 if(!ssx3_character_record_test_bit(entry,bit,&old_set)||old_set)return ENODATA;
 uint8_t expected=0;for(unsigned i=0;i<64;i++)expected+=(uint8_t)((entry->value[i/32]>>(i&31))&1u);
 ++expected;uint32_t lane=UINT32_MAX;
 e=ssx3_grid_metadata_parent_select(&f->world.parent.metadata,object,2,&lane);
 if(!e&&lane==UINT32_MAX)e=ENODATA;
 if(!e){stage="nearby owner admission";
  if(p->nearby.scene){if(p->nearby.scene!=owners->scene)e=EINVAL;else nearby=2;}
  else {e=ssx3_player_nearby_open(&p->nearby,owners->scene);if(!e)nearby=1;}
 }
 /* 166E80 declines disqualified riders outside state4. Establish the real
  * course reset before presenting a new physical pickup contact. */
 if(!e){stage="real pickup Player course reset";e=ssx3_player_reset(p,&f->reset);}
 if(!e){stage="real authored collision and impact";e=career_awards28_publish_contact(f,p,owners,object);found=!e;}
 int32_t old_selector=script->selected_player,old_count=script->event_count;
 if(!e){stage=failure?"real worker Sound affinity refusal":"real authored lane2 Player contact";
  uint32_t progress=f->game.process->rider_awards.progress_total;
  e=failure?career_awards28_contact_off_actor(f,p):ssx3_player_contact_script(p,&f->reset);
  int set=0;int valid=ssx3_character_record_test_bit(entry,bit,&set)&&set&&entry->enabled==expected&&
   script->selected_player==old_selector&&!script->current_object&&!script->current_impact&&!script->current_contact&&
   script->event_count==old_count+1&&script->events[old_count].kind==SSX3_WSCRIPT_OBJECT&&
   script->events[old_count].value.object_handle==object->draw.lighting_subject.handle;
  if(failure){
   if(e!=EPERM||script->collectible_error!=EPERM||!valid||f->game.process->rider_awards.progress_total!=progress){
    fprintf(stderr,"COLLECTIBLE28_FAILURE_PREFIX actual=%d retained=%d valid=%d bit=%d count=%u/%u events=%d/%d state=%d disqualified=%u view=%u\n",
     e,script->collectible_error,valid,set,entry->enabled,expected,script->event_count,old_count,
     f->game.state_service.current,p->score_disqualified_4e0,p->view_icon_class);e=EIO;
   }
   else {int retry=ssx3_player_contact_script(p,&f->reset);
    if(retry!=EPERM||script->event_count!=old_count+1||entry->enabled!=expected||
       f->game.process->rider_awards.progress_total!=progress)e=EIO;else e=0;}
  }else if(!e&&!valid)e=EIO;
 }
 ssx3_player_impact_clear(&p->impact_publication);
 if(nearby){int x=ssx3_player_reset(p,&f->reset);if(!e)e=x;
  if(!x){x=ssx3_player_frame_pose(p,&f->reset);if(!e)e=x;}
  if(!x){float delta[4];for(unsigned k=0;k<3;k++)delta[k]=original[k]-p->motion.position_990[k];delta[3]=0;
   x=ssx3_player_motion_displace(&p->motion,delta);if(!x)x=ssx3_player_frame_pose(p,&f->reset);if(!e)e=x;}
  if(nearby==1)ssx3_player_nearby_close(&p->nearby);
 }
 if(e)fprintf(stderr,"CAREER_AWARDS28_COLLECTIBLE_FAILURE stage=%s error=%d found=%d lane=%08x bit=%u\n",stage,e,found,lane,bit);
 return e;
}

/* Consume actual registered and metadata-backed pickup objects. This must
 * be called with the real course phase, WScript table14 and state10 owners
 * already initialized. No registration, bit, queue or threshold is seeded. */
static int career_awards28_registered_pickups(struct player_speech_fixture *f,
 const struct ssx3_grid_script_actor_services *owners,int failure)
{
 f->stage="collectible28 authored registration and threshold admission";
 struct ssx3_wscript_process *script=&f->world_scripts;
 struct ssx3_player *player=f->game.players?f->game.players->humans[0]:NULL;
 /* Admission contract for this connected component: original metadata and
  * registration, completed real state4 entry, loaded Human, Source/Sound
  * actor and idle Manager. These are produced above, never seeded here. */
 const struct ssx3_native_gameplay_state *g=&f->game;
 if(!g->state_service.initialized||!g->state_service.current_present||g->state_service.current!=4||g->state_service.entry_incomplete||g->state_service.hud_closing||
    !player||player->load_state!=7||f->game.players->frame.active||
    !ssx3_process_callbacks_is_actor(f->sound->process->callbacks)||
    script->course_reset_stage!=6||script->course_reset_error||
    script->challenge_reset_count!=script->challenge_reset_value){
  fprintf(stderr,"COLLECTIBLE28_ADMISSION state=%d/%d/%d/%d/%d load=%d frame=%u actor=%d reset=%u/%d registered=%d/%d\n",
   g->state_service.initialized,g->state_service.current_present,g->state_service.current,g->state_service.entry_incomplete,g->state_service.hud_closing,
   player?player->load_state:-1,f->game.players->frame.active,
   ssx3_process_callbacks_is_actor(f->sound->process->callbacks),script->course_reset_stage,script->course_reset_error,
   script->challenge_reset_count,script->challenge_reset_value);return ENODATA;
 }
 if(!player||!owners||!owners->world||script->challenge_reset_selector<0||script->challenge_reset_count<=0||script->challenge_reset_count>64)return ENODATA;
 int32_t course;memcpy(&course,&f->inputs.characters->active_selections[16],4);
 if(course<0||course>=23)return ERANGE;
 int32_t peak=f->game.process->game_mode.map_catalog.course_peak[course];if(peak<0||peak>=3)return ERANGE;
 int32_t original_next=f->game.process->rider_award_collectible_next[peak];
 if(original_next<=0)return ENODATA;
 int made=0;
 for(int32_t bit=0;bit<script->challenge_reset_count;bit++){
  uint32_t handle=(uint32_t)script->challenge_reset_values[bit];unsigned category=(uint8_t)handle;size_t index=handle>>8;
  struct ssx3_grid_world *world=owners->world;
  struct ssx3_world_resource_collection *collection=category==255?world->shared:category<world->category_count?world->categories[category]:NULL;
  struct ssx3_grid_object *object=collection&&collection->slots[3]&&index<collection->count[3]?collection->slots[3][index].object:NULL;
  if(!object||object->actor||!object->material||object->material->kind!=2||!object->model)continue;
  uint32_t selector=UINT32_MAX;int e=ssx3_grid_metadata_parent_select(&f->world.parent.metadata,object,2,&selector);if(e)return e;
  if(selector==UINT32_MAX)continue;
  struct ssx3_wscript_mission_program_ref ref={0};const struct ssx3_wscript_program *program=NULL;
  e=ssx3_wscript_mission_program_resolve(&f->world.parent,selector,&ref);
  if(!e)e=ssx3_wscript_program_catalog_get(&script->programs,&ref,&program);
  int calls39=0;if(!e)for(size_t i=0;i<program->instruction_count;i++){
   uint32_t op=program->instructions[i];if((op&255u)==33u&&((op>>16)&255u)==39u){calls39=1;break;}}
  ssx3_wscript_mission_program_release(&ref);if(e)return e;if(!calls39)continue;
  unsigned active=f->inputs.characters->active_selections[0];int32_t profile;
  if(active>=6||!ssx3_character_selected_category(f->inputs.characters,0,&profile)||profile<0||profile>=3)return ERANGE;
  int32_t character=f->inputs.characters->selections[active].character;
  uint32_t row=f->inputs.characters->active_selections[16]+(uint32_t)script->challenge_reset_selector;
  if(character<0||character>=10||row>=23)return ERANGE;
  int set=0;if(!ssx3_character_record_test_bit(&f->inputs.characters->profiles[profile][character].records[row],(unsigned)bit,&set))return ERANGE;
  if(set)continue;
  uint32_t before=f->game.process->rider_awards.progress_total;
  e=career_awards28_authored_contact(f,player,owners,object,(unsigned)bit,failure);if(e)return e;
  if(failure){e=finish28_wscript_pending(f);return e;}
  if(f->game.replay&&(f->game.replay->state==0||f->game.replay->state>=10)){
   uint32_t amount=peak==1?1000u:peak==2?2000u:500u;
   if(f->game.process->rider_awards.progress_total!=before+amount)return EIO;
  }
  ++made;e=finish28_wscript_pending(f);if(e)return e;
 }
 if(!made)return ENODATA;
 fprintf(stderr,"CAREER_AWARDS28_COLLECTIBLE_COURSE actual_registered_handles_authored_lane2_real_impact count=%d peak=%d threshold=%d/%d\n",
  made,peak,original_next,f->game.process->rider_award_collectible_next[peak]);
 return 0;
}

/* D5230 calls 52EC0 and 167F50 itself; this fixture does not initialize
 * either award threshold or registered list. Caller owns the live course,
 * actor registry, sound, UI and Player parents and retires them normally. */
static int career_awards28_collectible_probe(struct player_speech_fixture *f,int failure)
{
 f->stage="collectible28 actual state10 owners";
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_gameplay_course_phase *phase=&g->course_phase;
 if(!g->process||!g->course||!g->actor_registry||!f->world_scripts.actor_services||!g->replay||
    g->process->game_mode.selection.session!=0||phase->script||phase->state10_entry_stage||phase->state10_exit_stage)return ENODATA;
 int e=0,opened_timer=0;
 if(!g->timer){e=ssx3_native_gameplay_open_timer(g);if(e)return e;opened_timer=1;}
 ssx3_gameplay_course_phase_construct(phase);
 e=finish28_wscript_pending(f);
 if(!e){f->stage="collectible28 real course request";e=ssx3_native_gameplay_request_course(g,0,0);}
 if(!e){f->stage="collectible28 actual Course script acquire";e=ssx3_gameplay_course_phase_acquire(g,phase);}
 if(!e){f->stage="collectible28 D5230 career and authored registration";e=ssx3_gameplay_course_state10_enter(g,phase);}
 if(!e){f->stage="collectible28 real state4 Human contact admission";e=ssx3_gameplay_state_request_four(g,0);}
 if(!e)e=career_awards28_registered_pickups(f,f->world_scripts.actor_services,failure);
 if(!e&&failure)e=ssx3_gameplay_course_state10_exit(g,phase);
 if(!e&&failure){
  ssx3_gameplay_course_phase_construct(phase);
  e=ssx3_native_gameplay_request_course(g,0,0);
  if(!e)e=ssx3_gameplay_course_phase_acquire(g,phase);
  if(!e)e=ssx3_gameplay_course_state10_enter(g,phase);
  if(!e)e=ssx3_gameplay_state_request_four(g,0);
  if(!e&&f->world_scripts.collectible_error)e=EIO;
  if(!e)e=career_awards28_registered_pickups(f,f->world_scripts.actor_services,0);
  if(!e)fprintf(stderr,"CAREER_AWARDS28_COLLECTIBLE_FAILURE_REUSE_PASS real_worker_Source_record_Sound_EPERM retained_no_duplicate abort_real_course_reinitialize_actor_contact\n");
 }
 if(e)fprintf(stderr,"COLLECTIBLE28_STOP stage=%s error=%d phase=%u/%u/%d script_reset=%u/%d registration=%d/%d course=%u next=%d/%d/%d\n",
  f->stage,e,phase->state10_entry_stage,phase->state10_exit_stage,phase->state10_entry_error,
  f->world_scripts.course_reset_stage,f->world_scripts.course_reset_error,
  f->world_scripts.challenge_reset_selector,f->world_scripts.challenge_reset_count,f->inputs.characters->active_selections[16],
  g->process->rider_award_collectible_next[0],g->process->rider_award_collectible_next[1],g->process->rider_award_collectible_next[2]);
 if(phase->script&&phase->state10_entry_stage==18){int x=ssx3_gameplay_course_state10_exit(g,phase);if(!e)e=x;}
 if(e&&phase->script&&phase->state10_entry_stage<7){int x=ssx3_gameplay_course_phase_leave(g,phase);if(!e)e=x;}
 if(phase->script)return e?e:EBUSY;
 if(opened_timer){int x=ssx3_native_gameplay_close_timer(g);if(!e)e=x;}
 return e;
}

static int career_awards28_collectible_component(struct player_speech_fixture *f)
{
 struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 struct ssx3_game_mode_selection saved=mode->selection;struct ssx3_character_selection selections[6];
 struct ssx3_game_services_owner *services=f->sound->process->services;int e=0,native=0,accepted=0;
 for(unsigned i=0;i<6;i++){unsigned k=f->inputs.characters->active_selections[i];if(k>=6)return ERANGE;selections[i]=f->inputs.service_data->current_selections[k];}
 f->stage="collectible28 actual authored Free Ride selection";
 if(!ssx3_game_services_mode_session(services,0,&native)){e=native?native:EIO;goto restore;}
 if(!ssx3_game_services_mode_category(services,4,&accepted,&native)||!accepted){e=native?native:ENODATA;goto restore;}
 int32_t event=-1;
 for(int32_t i=0;i<14;i++)if(mode->selection.title->event_category[i]==4){event=i;break;}
 if(event<0){e=ENODATA;goto restore;}
 if(!ssx3_game_services_mode_event(services,event,&accepted,&native)||!accepted){e=native?native:ENODATA;goto restore;}
 /* The retained World component is A. Select its authored Free Ride
  * course before 167F50 runs the real registration programs. */
 if(!ssx3_game_services_mode_variant(services,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto restore;}
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)){e=native?native:EIO;goto restore;}
 /* These authored peak-A collections total65: A5, Snow Jam30, ASS1 30.
  * The first pickup's real failure still commits its original record bit.
  * Each complete course exit precedes actual metadata retirement and reuse. */
 const int32_t courses[]={17,0,5};int32_t starting_next=0;
 for(unsigned pass=0;pass<3&&!e;pass++){
  unsigned section=0;
  if(!ssx3_game_services_mode_course(services,courses[pass],&native)){e=native?native:EIO;break;}
  if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)){e=native?native:EIO;break;}
  e=career_awards28_world(f,courses[pass],&section);
  if(!e)e=computer28_human_controllers(f);
  if(!e){ssx3_gameplay_course_phase_construct(&f->game.course_phase);e=career_awards28_collectible_probe(f,pass==0);}
  if(!e&&pass==0)starting_next=f->game.process->rider_award_collectible_next[0];
  if(!e)e=ssx3_wscript_retire_category(&f->world_scripts,section);
 }
 if(!e&&(!starting_next||f->game.process->rider_award_collectible_next[0]==starting_next))e=ENODATA;
 if(!e)fprintf(stderr,"CAREER_AWARDS28_COLLECTIBLES_PASS original_A_ARA1_ASS1_collections_real_course_exits_metadata_retirement threshold=%d/%d\n",
  starting_next,f->game.process->rider_award_collectible_next[0]);
restore:
 if(!ssx3_game_services_mode_session(services,saved.session,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_category(services,saved.category,&accepted,&native)&&!e)e=native?native:EIO;
 for(unsigned i=0;i<6;i++){int x=color27_selection(services,i,selections[i].character,selections[i].variant);if(!e)e=x;}
 if(!ssx3_game_services_mode_event(services,saved.event,&accepted,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_course(services,saved.course,&native)&&!e)e=native?native:EIO;
 ssx3_game_mode_selection_set_base(&mode->selection,saved.base);
 if(!ssx3_game_services_mode_variant(services,saved.variant,&accepted,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)&&!e)e=native?native:EIO;
 {int x=computer28_human_controllers(f);if(!e)e=x;}
 return e;
}
