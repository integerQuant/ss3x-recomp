#include "gameplay/session/stream_frame.h"
#include "gameplay/session/simulation_frame.h"
#include "gameplay/ui/ui_runtime.h"
#include "gameplay/hud/message_center.h"
#include "scripts/world/vm.h"
#include "services/process/game_process_input.h"
#include "services/process/game_loop.h"
#include "scripts/world/missions.h"
#include "grid/resources/metadata_parent.h"
#include "gameplay/world/game_world_parent.h"
#include "gameplay/ui/screen9.h"
#include "frontend/ui/first_state_context.h"
#include "rendering/frames/frame.h"
#include "gameplay/ui/challenge_ui.h"
#include "gameplay/views/viewport_effect.h"
#include "frontend/ui/update.h"
#include "frontend/ui/menu.h"
#include "grid/objects/class0_owner.h"
#include "grid/objects/class14_owner.h"
#include "grid/class4/owner.h"
#include "grid/objects/basic_owner.h"
/* Read only the actual 1DC440 countdown for its backed animated actors. */
static int career_awards28_actor_delay(const struct ssx3_grid_actor *a,int32_t *delay)
{
 if(!delay)return EINVAL;*delay=0;if(!a)return 0;
 if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4)*delay=a->class4->countdown_1c;
 else if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic)*delay=a->basic->base.countdown_1c;
 else if(a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0)*delay=a->class0->countdown;
 else if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14)*delay=a->class14->countdown;
 return 0;
}
/* 1DC9B0 decrements the Source countdown in real actor frames. Space these
 * component frames by the live loop frequency and retain all normal actor
 * callbacks; the existing process owns pending/retired actors. */
static int career_awards28_actor_ready(struct player_speech_fixture *f,
 const struct ssx3_grid_script_actor_services *owners,struct ssx3_grid_object *object)
{
 struct ssx3_grid_actor *a=object->actor;int32_t delay=0,frequency=0;int e=career_awards28_actor_delay(a,&delay);
 if(e||delay<=0)return e;
 if(!owners->actors||!owners->scene||!owners->render||!owners->process||!a->bound||a->process!=owners->actors||a->bucket>=9)return ENODATA;
 e=ssx3_native_game_process_frequency(owners->process,&frequency);if(e)return e;
 if(frequency<=0||frequency>1000)return ERANGE;
 unsigned bucket=a->bucket;if(a->pending){e=ssx3_grid_actor_process_flush(owners->actors,bucket);if(e)return e;}
 double next=active_draw_time()+1.0/(double)frequency,deadline=active_draw_time()+30.0;
 for(;;){
  a=object->actor;e=career_awards28_actor_delay(a,&delay);if(e||delay<=0)return e;
  if(!a||!a->bound||a->process!=owners->actors||a->bucket!=bucket||a->pending)return ENODATA;
  double now=active_draw_time();if(now>deadline)return ETIMEDOUT;
  if(now<next){e=active_draw_pump(f);if(e)return e;continue;}
  float step;e=ssx3_native_game_process_step(owners->process,&step);if(e)return e;
  e=ssx3_grid_actor_process_update(owners->actors,bucket,owners->world,owners->scene,&owners->process->rail,owners->render,step);if(e)return e;
  next=active_draw_time()+1.0/(double)frequency;
 }
}
/* Snow Jam metadata lane2 0x9408 is the real interaction program for
 * descriptor 0x0472bfb2. The original section8 object handle is 0x99c08.
 * Use the same retained World, nearby and impact owners as the pickup probe. */
static int career_awards28_challenge_contact(struct player_speech_fixture *f,uint32_t handle)
{
 const struct ssx3_grid_script_actor_services *owners=f->world_scripts.actor_services;
 struct ssx3_player *p=f->game.players?f->game.players->humans[0]:NULL;
 if(!owners||!owners->world||!p||!p->nearby.scene||p->nearby.scene!=owners->scene)return ENODATA;
 unsigned category=(uint8_t)handle;size_t index=handle>>8;
 struct ssx3_grid_world *w=owners->world;
 struct ssx3_world_resource_collection *c=category==255?w->shared:category<w->category_count?w->categories[category]:NULL;
 struct ssx3_grid_object *object=c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;
 if(!object||!object->model||!object->material||p->impact_publication.contact.object)return ENODATA;
 float original[4];memcpy(original,p->motion.position_990,sizeof original);
 int32_t before_delay=0;struct ssx3_grid_actor *actor=object->actor;
 career_awards28_actor_delay(actor,&before_delay);
 fprintf(stderr,"CHALLENGE28_CONTACT_BEFORE handle=%08x actor=%d class=%d bucket=%d pending=%d delay=%d state=%d/%d incomplete=%d disqualified=%u icon=%u events=%d\n",
  handle,actor?(int)actor->kind:-1,actor?(int)actor->source_class:-1,actor?(int)actor->bucket:-1,actor?(int)actor->pending:-1,before_delay,
  f->game.state_service.current_present,f->game.state_service.current,f->game.state_service.entry_incomplete,
  p->score_disqualified_4e0,p->view_icon_class,f->world_scripts.event_count);
 int e=career_awards28_actor_ready(f,owners,object);
 if(!e)e=ssx3_player_reset(p,&f->reset);
 if(!e)e=career_awards28_publish_contact(f,p,owners,object);
 if(!e)e=ssx3_player_contact_script(p,&f->reset);
 int32_t after_delay=0;career_awards28_actor_delay(object->actor,&after_delay);
 fprintf(stderr,"CHALLENGE28_CONTACT_AFTER handle=%08x error=%d actor=%d class=%d delay=%d state=%d/%d disqualified=%u icon=%u events=%d ring=%d/%d\n",
  handle,e,object->actor?(int)object->actor->kind:-1,object->actor?(int)object->actor->source_class:-1,after_delay,
  f->game.state_service.current_present,f->game.state_service.current,p->score_disqualified_4e0,p->view_icon_class,
  f->world_scripts.event_count,f->world_scripts.challenge_messages.read,f->world_scripts.challenge_messages.write);
 ssx3_player_impact_clear(&p->impact_publication);
 int x=ssx3_player_reset(p,&f->reset);if(!e)e=x;
 if(!x){x=ssx3_player_frame_pose(p,&f->reset);if(!e)e=x;}
 if(!x){float delta[4];for(unsigned k=0;k<3;k++)delta[k]=original[k]-p->motion.position_990[k];delta[3]=0;
  x=ssx3_player_motion_displace(&p->motion,delta);if(!x)x=ssx3_player_frame_pose(p,&f->reset);if(!e)e=x;}
 return e;
}
/* Partial producer only: caller has loaded Snow Jam, run D5230/D5440 with
 * category4 and one actual Human, and owns the real WScript, World and UI.
 * It leaves the genuine 166620 message for the real interaction UI. */
static int career_awards28_challenge_prompt(struct player_speech_fixture *f)
{
 struct ssx3_wscript_process *p=&f->world_scripts;unsigned slot=(unsigned)p->challenge_messages.write;
 if(slot>=16||p->challenge_messages.read!=p->challenge_messages.write)return EBUSY;
 int found=0;for(struct ssx3_wscript_mission_node *n=p->mission_standby;n;n=n->next)
  if(n->is_challenge&&n->definition.source_kind==0x0472bfb2){found=1;break;}
 if(!found)return ENODATA;
 int e=career_awards28_challenge_contact(f,0x00099c08);if(e)return e;
 if(p->challenge_messages.write!=(int32_t)((slot+1)&15)||p->challenge_messages.entries[slot].id!=0x0472bfb2||
    p->challenge_messages.entries[slot].request!=8){
  struct ssx3_grid_world *w=p->actor_services->world;struct ssx3_grid_object *o=w->categories[8]->slots[3][0x99c].object;
  struct ssx3_grid_actor *a=o?o->actor:NULL;struct ssx3_player *human=f->game.players->humans[0];int32_t delay=0;
  career_awards28_actor_delay(a,&delay);
  fprintf(stderr,"CHALLENGE28_PROMPT_CONTACT_STOP actor=%d class=%d bucket=%d pending=%d countdown=%d state=%d/%d disqualified=%u icon=%u events=%d ring=%d/%d\n",
   a?(int)a->kind:-1,a?(int)a->source_class:-1,a?(int)a->bucket:-1,a?(int)a->pending:-1,delay,
   f->game.state_service.current_present,f->game.state_service.current,human->score_disqualified_4e0,human->view_icon_class,
   p->event_count,p->challenge_messages.read,p->challenge_messages.write);return EIO;}

 return 0;
}
/* The caller owns the actual one-Human roster and category4 saved selection.
 * This starts the real course, then its state10 exit constructs the authored
 * ten Snow Jam challenge nodes and performs Playback setup and exit programs. */
static int career_awards28_challenge_prepare(struct player_speech_fixture *f,int32_t course,unsigned *section,int *opened_timer,int *script_owned)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_gameplay_course_phase *phase=&g->course_phase;
 if(!section||!opened_timer||!script_owned||!g->players||g->players->human_count!=1||!g->replay||
    phase->script||phase->entry_stage||
    (phase->state10_exit_stage!=7&&(phase->state10_entry_stage||phase->state10_exit_stage)))return ENODATA;
 *opened_timer=0;int e=career_awards28_world(f,course,section);if(e)return e;
 f->stage="challenge28 original course initialization and state4 admission";
 if(!g->timer){e=ssx3_native_gameplay_open_timer(g);if(e)return e;*opened_timer=1;}
 ssx3_gameplay_course_phase_construct(phase);e=finish28_wscript_pending(f);
 if(!e)e=ssx3_native_gameplay_request_course(g,0,0);
 if(!e)e=ssx3_gameplay_course_phase_acquire(g,phase);
 if(!e&&getenv("SSX3_NATIVE_TEST_HUD47_DECLINE")){
  struct ssx3_native_script_runtime *r=phase->script;struct ssx3_native_file_result result={0};int native=0,ready=0;
  if(!r||r!=f->script_owner||!r->archives||!r->course.channels_constructed||r->course.entry_stage){e=ENODATA;}
  else if(course<0||course>=22||!g->process->game_mode.map_catalog.course_section[course])e=ERANGE;
  else{const char *name=g->process->game_mode.map_catalog.course_section[course];
   f->stage="challenge28 real D4CF0 Replay and Script course admission";
   e=ssx3_native_replay_reset_recording(g->replay,g->players->human_count);
   if(!e){int ok=ssx3_script_course_entry(r,name,&result,&native);*script_owned=r->course.entry_stage!=0;
    if(!ok)e=native?native:EIO;}
   double deadline=active_draw_time()+30.0;
   while(!e&&!ready){
    if(!ssx3_script_course_ready(r,&ready,&result,&native)){e=native?native:EIO;break;}
    if(!ready){e=active_draw_pump(f);if(e)break;if(active_draw_time()>deadline){e=ETIMEDOUT;break;}}
   }
   if(!e&&(!r->course.groups||!r->course.group_count||!r->archives->slots[1].publication))e=ENODATA;
   if(!e)fprintf(stderr,"HUD47_DECLINE_SCRIPT_COURSE_PASS section=%s groups=%zu real_filter_and_archive_published\n",name,r->course.group_count);
  }
  if(e)fprintf(stderr,"HUD47_DECLINE_SCRIPT_COURSE_STOP error=%d native=%d entry=%u filter=%p groups=%zu archive=%p\n",e,native,
   r?r->course.entry_stage:0,r?(void *)r->course.filter_operation:NULL,r?r->course.group_count:0,
   r&&r->archives?(void *)r->archives->slots[1].publication:NULL);
 }
 if(!e)e=ssx3_gameplay_course_state10_enter(g,phase);
 if(!e)e=ssx3_gameplay_state_request_four(g,0);
 if(!e&&(!g->state_service.current_present||g->state_service.current!=4||g->state_service.entry_incomplete))e=ENODATA;
 if(!e){f->stage="challenge28 original challenge construction and exit programs";e=ssx3_gameplay_course_state10_exit(g,phase);}
 if(!e&&course==0){unsigned count=0;for(struct ssx3_wscript_mission_node *n=f->world_scripts.mission_standby;n;n=n->next)
   if(n->is_challenge&&n->section==(int32_t)*section)++count;
  if(count!=10)e=ENODATA;}
 if(e)fprintf(stderr,"CHALLENGE28_PREPARE_STOP error=%d section=%u entry=%u exit=%u transition=%d\n",
  e,*section,phase->state10_entry_stage,phase->state10_exit_stage,f->world_scripts.frame_transition);
 return e;
}
struct career_awards28_challenge_frame_task {struct ssx3_native_execution_task task;struct ssx3_wscript_process *script;struct ssx3_grid_world *world;int result;};
static void career_awards28_challenge_frame_worker(struct ssx3_native_execution_task *base)
{struct career_awards28_challenge_frame_task *task=(void *)base;task->result=ssx3_wscript_process_frame(task->script,task->world);}
/* The actor waits and keeps the actual WScript, node, World, contact object,
 * Player and Sound owners live until the execution-manager task joins. */
static int career_awards28_challenge_frame_off_actor(struct player_speech_fixture *f)
{
 struct ssx3_native_execution_manager *manager=f->game.process->frontend->game_loop->execution;
 if(!manager||ssx3_native_execution_manager_pending(manager))return EBUSY;
 struct career_awards28_challenge_frame_task task={.task={.run=career_awards28_challenge_frame_worker},
  .script=&f->world_scripts,.world=&f->world.parent.grid.world};int native=0,service_error=0;
 if(!ssx3_native_execution_manager_submit(manager,&task.task,&native))return native?native:EIO;
 while(ssx3_native_execution_manager_pending(manager)){
  if(!ssx3_native_execution_manager_service_callback(manager,&native)&&!service_error)service_error=native?native:EIO;
  sched_yield();}
 return service_error?service_error:task.result;
}
/* Resume only a real retained VM/Sound wait, while the actual actor,
 * node, metadata and event owners stay live. */
static int career_awards28_challenge_frame(struct player_speech_fixture *f)
{
 double deadline=active_draw_time()+30.0;int e;
 do{e=ssx3_wscript_process_frame(&f->world_scripts,&f->world.parent.grid.world);
  if(e!=EBUSY||!f->world_scripts.vm_continuation)break;
  e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }while(1);
 if(!e&&(f->world_scripts.frame_flags[1]||f->world_scripts.frame_flags[2])&&
    f->world_scripts.mission_selector!=-1&&ssx3_wscript_mission_has_active_challenge(&f->world_scripts)){
  struct ssx3_hud_notice *hud=f->gameplay_hud.hud.hud;if(!hud)return ENODATA;
  unsigned mode=ssx3_hud_notice_challenge_flags(hud,&f->world_scripts,0);
  if((f->world_scripts.frame_flags[1]&&!(hud->hud_flags&0x800u))||
     (f->world_scripts.frame_flags[2]&&mode!=2)||hud->source_18c!=f->world_scripts.mission_selector)return EIO;
 }
 return e;
}
/* Run only after the actual challenge UI has accepted its message and the
 * real 1680F0 transition has activated the selected mission. These are the
 * exact object handles compared by the two authored child event programs. */
static int career_awards28_challenge_children(struct player_speech_fixture *f)
{
 struct ssx3_wscript_process *p=&f->world_scripts;struct ssx3_wscript_mission_node *node=p->mission_active;
 while(node&&node->definition.source_kind!=0x0472bfb2)node=node->next;
 if(!node||!node->is_challenge||node->current_child!=0)return ENODATA;
 if(node->state==1){int e=career_awards28_challenge_frame(f);if(e)return e;}
 struct ssx3_character_process *c=f->inputs.characters;unsigned active=c->active_selections[0];
 if(active>=6)return ERANGE;int32_t character=c->selections[active].character;
 if(character<0||character>=10)return ERANGE;
 const struct ssx3_frontend_map_catalog *catalog=&f->game.process->game_mode.map_catalog;int descriptor=-1;
 for(int i=0;i<88;i++)if(catalog->descriptor_ids[i]==0x0472bfb2){descriptor=i;break;}
 if(descriptor<0)return ENODATA;uint32_t before=c->profiles[0][character].descriptors[descriptor];
 uint32_t progress=f->game.process->rider_awards.progress_total;
 if(before&8u)return ENODATA;
 /* The first real object contact queues its actual event. Dispatch it on a
  * joined worker: native61 succeeds, then actual Sound actor affinity fails
  * before native47 can advance the child. Abort and reuse on the Source actor. */
 int failure=career_awards28_challenge_contact(f,0x00077008);if(failure)return failure;
 if(!p->event_count)return ENODATA;failure=career_awards28_challenge_frame_off_actor(f);
 if(failure!=EPERM||p->mission_frame.error!=EPERM||node->current_child!=0||
    c->profiles[0][character].descriptors[descriptor]!=before||f->game.process->rider_awards.progress_total!=progress)return EIO;
 if(ssx3_wscript_process_frame(p,&f->world.parent.grid.world)!=EPERM)return EIO;
 failure=ssx3_wscript_process_frame_abort(p);
 if(failure!=EPERM||p->mission_frame.active||p->mission_current||p->mission_child_current||p->current_object)return EIO;
 fprintf(stderr,"CAREER_AWARDS28_CHALLENGE_FAILURE_REUSE_PASS real_child_event_Sound_EPERM_retained_abort_actor_retry\n");
 const uint32_t handles[2]={0x00077008,0x00021008};
 for(unsigned i=0;i<2;i++){
  int e=career_awards28_challenge_contact(f,handles[i]);if(e)return e;
  if(!p->event_count)return ENODATA;
  e=career_awards28_challenge_frame(f);if(e)return e;
  if(i==0&&node->current_child!=1)return EIO;
 }
 if(!(c->profiles[0][character].descriptors[descriptor]&8u))return EIO;
 if(f->game.process->rider_awards.progress_total<=progress)return EIO;
 fprintf(stderr,"CAREER_AWARDS28_CHALLENGE_SUCCESS_PASS authored_child_contacts_descriptor_progress\n");return 0;
}
/* Inspect authored LUN words only to select their real contact objects. */
static int career28_program_matches(const struct ssx3_wscript_program *program,uint32_t identity)
{
 /* Admit exactly the authored native40(id,8) operands. A literal ID in an
  * abort/query handler is insufficient and must not trigger that object. */
 if(!program||!program->function_count)return 0;
 uint32_t values[256]={0},args[2]={0};uint8_t known[256]={0},have[2]={0};
 for(size_t pc=program->functions[0].instruction;pc<program->instruction_count;){
  uint32_t w=program->instructions[pc++];unsigned op=w&255u,dst=(w>>8)&255u,a=(w>>16)&255u;
  if(op>=20&&op<=23){if(pc>=program->instruction_count)return 0;values[dst]=program->instructions[pc++];known[dst]=1;}
  else if(op==19||op==11){values[dst]=values[a];known[dst]=known[a];}
  else if(op==32){if(dst<2){have[dst]=known[a];args[dst]=values[a];}}
  else if(op>=37&&op<=41){uint32_t bits;
   if(op<=39){if(pc>=program->instruction_count)return 0;bits=program->instructions[pc++];}
   else if(op==40)bits=a;else {float f=(float)a;memcpy(&bits,&f,4);}
   if(dst<2){have[dst]=1;args[dst]=bits;}
  }else if(op==33){if(a==40&&have[0]&&have[1]&&args[0]==identity&&args[1]==8)return 1;
   have[0]=have[1]=0;known[dst]=0;
  }else if(op==29||op==36){if(pc>=program->instruction_count)return 0;++pc;known[dst]=0;}
  else if(op!=0&&op!=1&&op!=2&&op!=26&&op!=31&&op!=42)known[dst]=0;
  if(op==31||op==42)break;
 }
 return 0;
}
static int career28_prompt_for(struct player_speech_fixture *f,unsigned section,uint32_t identity)
{
 struct ssx3_wscript_process *p=&f->world_scripts;struct ssx3_grid_world *world=p->actor_services->world;
 if(!p->map_process||!p->map_process->parent||section>=world->category_count)return ENODATA;
 struct ssx3_world_resource_collection *c=world->categories[section];if(!c||!c->slots[3])return ENODATA;
 unsigned slot=(unsigned)p->challenge_messages.write;if(slot>=16||p->challenge_messages.read!=p->challenge_messages.write)return EBUSY;
 for(size_t i=0;i<c->count[3];i++){
  struct ssx3_grid_object *o=c->slots[3][i].object;if(!o||!o->model||!o->material)continue;
  if(o->actor&&o->actor->source_class==16)continue; /* Original disabled prompt */
  uint32_t selector=UINT32_MAX;int e=ssx3_grid_metadata_parent_select(&p->map_process->parent->metadata,o,2,&selector);if(e)return e;
  if(selector==UINT32_MAX)continue;struct ssx3_wscript_mission_program_ref ref={0};const struct ssx3_wscript_program *program=NULL;
  e=ssx3_wscript_mission_program_resolve(p->map_process->parent,selector,&ref);
  if(!e)e=ssx3_wscript_program_catalog_get(&p->programs,&ref,&program);
  int match=!e&&career28_program_matches(program,identity);ssx3_wscript_mission_program_release(&ref);if(e)return e;
  if(!match)continue;e=career_awards28_challenge_contact(f,o->draw.lighting_subject.handle);if(e)return e;
  if(p->challenge_messages.write!=(int32_t)slot){
   if(p->challenge_messages.write!=(int32_t)((slot+1)&15)||p->challenge_messages.entries[slot].id!=(int32_t)identity||p->challenge_messages.entries[slot].request!=8)return EIO;
   return 0;
  }
 }
 return ENODATA;
}
/* Native61 result compared against immediate integer: extract each authored
 * contact, including all alternatives in multi-contact children. */
static int career28_child_contacts(struct ssx3_wscript_process *p,const struct ssx3_wscript_mission_program_ref *ref,uint32_t handles[32],unsigned *count)
{
 const struct ssx3_wscript_program *program=NULL;int e=ssx3_wscript_program_catalog_get(&p->programs,ref,&program);if(e)return e;
 *count=0;size_t pc=program->functions[0].instruction;
 while(pc+3<program->instruction_count){uint32_t w=program->instructions[pc++];unsigned op=w&255u;
  if(op==33&&((w>>16)&255u)==61&&!(w>>24)&&pc+2<program->instruction_count){
   uint32_t load=program->instructions[pc],cmp=program->instructions[pc+2];unsigned ld=load&255u,reg=(load>>8)&255u,out=(w>>8)&255u;
   if((ld==21||ld==22)&&(cmp&255u)==3&&((cmp>>16)&255u)==out&&(cmp>>24)==reg){
    uint32_t key=program->instructions[pc+1];int seen=0;for(unsigned i=0;i<*count;i++)if(handles[i]==key)seen=1;
    if(!seen){if(*count>=32)return ERANGE;handles[(*count)++]=key;}
   }
  }
  if(op==20||op==21||op==22||op==23||op==29||op==36||op==37||op==38||op==39){if(pc>=program->instruction_count)return EINVAL;++pc;}
  if(op==31||op==42)break;
 }
 return *count?0:ENODATA;
}
static int career_awards28_route_children(struct player_speech_fixture *f,uint32_t identity,int retry)
{
 struct ssx3_wscript_process *p=&f->world_scripts;struct ssx3_character_process *characters=f->inputs.characters;
 unsigned selected=characters->active_selections[0];if(selected>=6)return ERANGE;int32_t character=characters->selections[selected].character;
 if(character<0||character>=10)return ERANGE;struct ssx3_character_settings *profile=&characters->profiles[0][character];
 int descriptor=-1;for(int i=0;i<88;i++)if(f->game.process->game_mode.map_catalog.descriptor_ids[i]==identity){descriptor=i;break;}
 if(descriptor<0||(!retry&&(profile->descriptors[descriptor]&8u)))return ENODATA;
 for(unsigned pass=0;pass<64;pass++){
  struct ssx3_wscript_mission_node *node=p->mission_active;while(node&&node->definition.source_kind!=(int32_t)identity)node=node->next;
  if(!node||!node->is_challenge)return ENODATA;
  if(node->state==1){int e=career_awards28_challenge_frame(f);if(e)return e;continue;}
  int32_t child=node->current_child;if(child<0||(size_t)child>=node->definition.child_count)return ERANGE;
  const struct ssx3_wscript_mission_program_ref *ref=&node->definition.children[child].handlers[3];
  if(!ref->data){int e=career_awards28_challenge_frame(f);if(e)return e;
   node=p->mission_active;while(node&&node->definition.source_kind!=(int32_t)identity)node=node->next;
   if(!node)return profile->descriptors[descriptor]&8u?0:EIO;continue;}
  uint32_t handles[32];unsigned count=0;int e=career28_child_contacts(p,ref,handles,&count);if(e)return e;
  for(unsigned i=0;i<count;i++){
   unsigned category=(uint8_t)handles[i];size_t index=handles[i]>>8;struct ssx3_grid_world *world=p->actor_services->world;
   struct ssx3_world_resource_collection *collection=category==255?world->shared:category<world->category_count?world->categories[category]:NULL;
   struct ssx3_grid_object *object=collection&&collection->slots[3]&&index<collection->count[3]?collection->slots[3][index].object:NULL;
   if(!object)return ENODATA;
   /* Used targets become class16 or passive class0 (1E3710). Both real
    * collision callbacks decline; choose another authored comparison. */
   if(object->actor&&(object->actor->source_class==16||
      (object->actor->kind==SSX3_GRID_ACTOR_CLASS0&&object->actor->source_class==0)))continue;
   e=career_awards28_challenge_contact(f,handles[i]);if(e)return e;
   if(!p->event_count)return ENODATA;e=career_awards28_challenge_frame(f);if(e)return e;
   node=p->mission_active;while(node&&node->definition.source_kind!=(int32_t)identity)node=node->next;
   if(!node)return profile->descriptors[descriptor]&8u?0:EIO;if(node->current_child!=child)break;
  }
 }
 return ELOOP;
}
/* An already-earned B843 still executes both real child programs. Its final
 * native47 commits stop/standby/map release before the Source-only profile
 * borrow rejects this joined worker. No later award operation may execute. */
static int career28_completed_worker_failure(struct player_speech_fixture *f,uint32_t identity)
{
 struct ssx3_wscript_process *p=&f->world_scripts;struct ssx3_wscript_mission_node *node=p->mission_active;
 while(node&&node->definition.source_kind!=(int32_t)identity)node=node->next;
 if(!node||!node->is_challenge||node->definition.child_count!=2)return ENODATA;
 if(node->state==1){int e=career_awards28_challenge_frame(f);if(e)return e;}
 uint32_t progress=f->game.process->rider_awards.progress_total;
 for(unsigned child=0;child<2;child++){
  if(node->current_child!=(int32_t)child)return EIO;uint32_t handles[32];unsigned count=0;
  int e=career28_child_contacts(p,&node->definition.children[child].handlers[3],handles,&count);if(e)return e;
  if(count!=1)return ENODATA;e=career_awards28_challenge_contact(f,handles[0]);if(e)return e;
  if(!p->event_count)return ENODATA;
  if(!child){e=career_awards28_challenge_frame(f);if(e)return e;continue;}
  struct ssx3_character_process *characters=f->inputs.characters;unsigned selected=characters->active_selections[0];
  if(selected>=6)return ERANGE;int32_t character=characters->selections[selected].character;
  if(character<0||character>=10)return ERANGE;
  unsigned char before[sizeof(struct ssx3_character_settings)];memcpy(before,&characters->profiles[0][character],sizeof before);
  e=career_awards28_challenge_frame_off_actor(f);
  fprintf(stderr,"CHALLENGE28_LATE_WORKER error=%d frame_error=%d completion=%u/%d amount=%d progress=%u/%u\n",e,p->mission_frame.error,node->completion_stage,node->completion_error,node->completion_amount,f->game.process->rider_awards.progress_total,progress);
  int standby=0;for(struct ssx3_wscript_mission_node *n=p->mission_standby;n;n=n->next)if(n==node)standby=1;
  if(e!=EPERM||p->mission_frame.error!=EPERM||node->completion_error!=EPERM||node->completion_stage!=1||
     node->state!=3||node->runtime_values||!standby||memcmp(before,&characters->profiles[0][character],sizeof before)||
     f->game.process->rider_awards.progress_total!=progress)return EIO;
  if(ssx3_wscript_process_frame(p,&f->world.parent.grid.world)!=EPERM)return EIO;
  e=ssx3_wscript_process_frame_abort(p);
  if(e!=EPERM||p->mission_frame.active||p->mission_current||p->mission_child_current||p->current_object||
     f->game.process->rider_awards.progress_total!=progress)return EIO;
 }
 fprintf(stderr,"CAREER_AWARDS28_LATE_FAILURE_PASS committed_stop_standby_map_release_real_worker_profile_EPERM_unchanged_awards_abort\n");return 0;
}

/* Exercise the original CBE60 context constructor and the admitted 1AB700
 * menu component. The action is delivered by the real selected LUI node. */
static int career_awards28_challenge_ui_and_children(struct player_speech_fixture *f,struct ssx3_command_banks *banks,uint32_t route_id,int route_mode)
{
 struct ssx3_native_gameplay_state *g=&f->game;int e,continue_frame=0,frame_package=getenv("SSX3_NATIVE_TEST_HUD47_FRAME_PACKAGE")!=NULL||getenv("SSX3_NATIVE_TEST_HUD47_FAILURE")!=NULL;double prompt_deadline=active_draw_time()+30.0;
 do {e=frame_package?ssx3_gameplay_frame_ui(g,&continue_frame):ssx3_gameplay_hud_transition_tick(g);if(e!=EBUSY||!f->world_scripts.challenge_ui_stage||f->world_scripts.challenge_ui_error)break;
  e=active_draw_pump(f);if(e)return e;if(active_draw_time()>prompt_deadline)return ETIMEDOUT;
 } while(1);if(e)return e;
 if(frame_package&&continue_frame)return EIO;
 if(frame_package)fprintf(stderr,"CBE60_REQUEST8_SKIP_PASS authored_queue real_prompt_source_false retained_sound_completion\n");
 struct ssx3_ui_context *challenge=NULL;
 for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)
  if(ssx3_gameplay_challenge_ui_is_context(c)){challenge=c;break;}
 if(!challenge||!g->ui->input)return ENODATA;
 int native=0;double deadline=active_draw_time()+30.0;
 while(!challenge->first_screen||!(challenge->state_flags&0x20u)||((challenge->state_flags>>8)&0x3fu)!=5u){
  enum ssx3_native_ui_update_status st=ssx3_native_ui_engine_update(g->ui,g->ui->input,&native);
  if(st!=SSX3_NATIVE_UI_UPDATE_OK||native||g->ui->native_error)return native?native:g->ui->native_error?g->ui->native_error:EIO;
  ssx3_native_renderer_frame(f->world.render->renderer,banks);
  if(ssx3_renderer_has_error(f->world.render->renderer))return f->world.render->renderer->native_error?f->world.render->renderer->native_error:EIO;
  e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 struct ssx3_ui_screen *screen=challenge->first_screen;if(!screen)return ENODATA;
 e=state2_draw_screen9(g,challenge,f->world.render->renderer,banks);if(e)return e;
 struct ssx3_ui_menu *menu=NULL;unsigned selected=0;
 for(size_t i=0;i<screen->graph.count&&!menu;i++){
  struct ssx3_ui_object *o=screen->graph.objects[i];if(!o||!o->definition||o->definition->node_kind!=3)continue;
  struct ssx3_ui_menu *m=(void *)o;unsigned index=0;
  for(struct ssx3_ui_object *item=m->group.first;item;item=item->next,++index)
   if(item->identifier==ssx3_ui_name_id("yes")){menu=m;selected=index;break;}
 }
 if(!menu||selected>255||!screen->input_enabled||(screen->root.flags&0x20u)||
    !(menu->group.object.flags&0x10u)||(menu->group.object.flags&0x20u))return ENODATA;
 if(!ssx3_ui_menu_select_index(menu,(uint8_t)selected,&native)||!ssx3_ui_menu_action(menu,0,&native))return native?native:EIO;
 e=ssx3_gameplay_hud_transition_tick(g);if(e)return e;
 deadline=active_draw_time()+30.0;
 do{e=ssx3_wscript_process_frame(&f->world_scripts,&f->world.parent.grid.world);
  if(e!=EBUSY||f->world_scripts.frame_transition_error||f->world_scripts.frame_transition_stage!=2)break;
  e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }while(1);if(e)return e;
 if(!getenv("SSX3_NATIVE_TEST_HUD47_FAILURE")){e=route_mode==2?career28_completed_worker_failure(f,route_id):route_id?career_awards28_route_children(f,route_id,route_mode==3):career_awards28_challenge_children(f);if(e)return e;}
 /* Qualify the real 1AAF80 primary-context retirement. The separate
  * A7170 secondary riding HUD is outside this challenge component and
  * retains its existing category/state guard after camera flags restore. */
 f->stage="challenge28 primary UI context retirement";
 deadline=active_draw_time()+30.0;
 for(;;){int live=0;for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)if(c==challenge){live=1;break;}
  if(!live)break;
  enum ssx3_native_ui_update_status st=ssx3_native_ui_engine_update_primary(g->ui,g->ui->input,&native);
  if(st!=SSX3_NATIVE_UI_UPDATE_OK||native||g->ui->native_error)return native?native:g->ui->native_error?g->ui->native_error:EIO;
  e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 if(getenv("SSX3_NATIVE_TEST_HUD47_MISSION")&&!getenv("SSX3_NATIVE_TEST_HUD47_FAILURE")&&!getenv("SSX3_NATIVE_TEST_HUD47_DECLINE")){
  if(route_id||route_mode)return EINVAL;
  f->stage="challenge28 actual HUD mission banner frame and draw";
  e=hud47_mission_draw(f,banks);if(e)return e;
 }
 return 0;
}
static int career_awards28_failure_popup(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_wscript_process *p=&f->world_scripts;
 const char *stage="attach";unsigned cycle=0;int e=hud47_frame_package_attach(f),advance=0;
 if(e)goto failed;
 struct ssx3_wscript_mission_node *node=p->mission_active;
 while(node&&node->definition.source_kind!=p->mission_selector)node=node->next;
 if(!node||!node->is_challenge){e=ENODATA;goto failed;}
 int32_t id=node->definition.source_kind,stack=g->process->camera.frame_stack_index,flags=g->process->camera.frame_flags;
 for(cycle=1;cycle<=2;cycle++){
  stage="Native40 request9";struct ssx3_wscript_vm_argument args[2]={0};struct ssx3_world_map_value out={0};
  args[0].slot=0;args[0].value.type=1;args[0].value.value.bits=(uint32_t)id;
  args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=9;
  int32_t previous=p->challenge_messages.write;if(previous<0||previous>=16){e=ERANGE;goto failed;}
  e=ssx3_wscript_invoke_native(p,40,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});if(e)goto failed;
  if(p->challenge_messages.write!=((previous+1)&15)||p->challenge_messages.entries[previous].request!=9||p->challenge_messages.entries[previous].id!=id){e=EIO;goto failed;}
  stage="CBE60 failure request";double deadline=active_draw_time()+45.0;
  do{advance=0;e=ssx3_gameplay_frame_ui(g,&advance);if(e!=EBUSY&&e!=EAGAIN)break;
   e=active_draw_pump(f);if(e)goto failed;if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}
  }while(1);if(e)goto failed;if(advance){e=EIO;goto failed;}
  struct ssx3_ui_context *popup=g->ui->first_primary_context;
  while(popup&&!ssx3_gameplay_challenge_ui_is_context(popup))popup=popup->next;
  if(!popup){e=ENODATA;goto failed;}
  stage="failure popup activation";
  while(!popup->first_screen||!(popup->state_flags&0x20u)||((popup->state_flags>>8)&63u)!=5u){
   e=hud47_frame_package_input(f);if(e)goto failed;advance=0;e=ssx3_gameplay_frame_ui(g,&advance);if(e)goto failed;
   ssx3_native_renderer_frame(f->world.render->renderer,banks);e=active_draw_pump(f);if(e)goto failed;
   if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}}
  if(popup->identity!=(int32_t)ssx3_ui_name_id("90bc_fail")){e=EIO;goto failed;}
  if(cycle==1){struct ssx3_ui_menu *menu=NULL;
   for(size_t i=0;i<popup->first_screen->graph.count&&!menu;i++){struct ssx3_ui_object *o=popup->first_screen->graph.objects[i];
    if(o&&o->definition&&o->definition->node_kind==3){struct ssx3_ui_menu *m=(void *)o;if(m->selected)menu=m;}}
   if(!menu||!menu->selected||menu->selected->command!=0){fprintf(stderr,"HUD47_FAILURE_RETRY_SELECTION selected=%p command=%u\n",menu?(void *)menu->selected:NULL,menu&&menu->selected?(unsigned)menu->selected->command:UINT_MAX);e=ENODATA;goto failed;}}
  stage="failure popup draw";e=state2_draw_screen9(g,popup,f->world.render->renderer,banks);if(e)goto failed;
  fprintf(stderr,"HUD47_FAILURE_INPUT_READY cycle=%u action=%s\n",cycle,cycle==1?"retry":"back");fflush(stderr);
  stage="real SDL action and retirement";
  for(;;){e=hud47_frame_package_input(f);if(e)goto failed;advance=0;e=ssx3_gameplay_frame_ui(g,&advance);
   if(e!=EBUSY&&e!=EAGAIN&&e)goto failed;if(e){e=active_draw_pump(f);if(e)goto failed;}
   int live=0;for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)if(c==popup){live=1;break;}
   if(!live&&p->frame_transition)break;
   if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}}
  if(p->frame_transition!=(cycle==1?2:3)){e=EIO;goto failed;}
  stage="actual WScript transition after UI and camera gate";
  for(;;){e=hud47_frame_package_input(f);if(e)goto failed;advance=0;e=ssx3_gameplay_frame_ui(g,&advance);
   if(e==EBUSY||e==EAGAIN){e=active_draw_pump(f);if(e)goto failed;}
   else if(e)goto failed;
   else if(advance&&!(g->process->camera.frame_flags&1u)){
    e=ssx3_wscript_process_frame(p,&f->world.parent.grid.world);
    if(e==EBUSY&&!p->frame_transition_error){e=active_draw_pump(f);if(e)goto failed;}
    else if(e)goto failed;else if(!p->frame_transition)break;
   }
   if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}}
  if(g->process->camera.frame_stack_index!=stack||g->process->camera.frame_flags!=flags){e=EIO;goto failed;}
  if(cycle==2&&g->state_service.pending){
   if(g->state_service.current!=4||g->state_service.pending!=1||g->state_service.pending_argument!=1){e=ENOTSUP;goto failed;}
   stage="actual deferred State4 to State1";
   do{e=ssx3_gameplay_state_step_course_transition(g);
    if(e==EBUSY||e==EAGAIN){e=active_draw_pump(f);if(e)goto failed;}
    else if(e)goto failed;
    if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}
   }while(g->state_service.state_one_stage||g->state_service.entry_incomplete||g->state_service.pending);
   if(g->state_service.current!=1){e=EIO;goto failed;}
   fprintf(stderr,"HUD47_FAILURE_STATE1_PASS real_deferred_argument1 Source_entry\n");
  }
  if(cycle==1){node=p->mission_active;while(node&&node->definition.source_kind!=id)node=node->next;
   if(!node||!node->is_challenge||p->mission_selector!=id){e=ENODATA;goto failed;}}
 }
 fprintf(stderr,"HUD47_FAILURE_POPUP_PASS real_Native40_request9_retry_back two_GPU_lifetimes WScript_transitions camera_restored\n");return 0;
failed:
 fprintf(stderr,"HUD47_FAILURE_POPUP_STOP stage=%s cycle=%u error=%d frame=%u/%d ui=%d transition=%d/%u/%d failure=%u/%d selector=%d camera=%x\n",stage,cycle,e,g->ui_frame.stage,g->ui_frame.error,g->ui?g->ui->native_error:0,p->frame_transition,p->frame_transition_stage,p->frame_transition_error,p->challenge_failure.stage,p->challenge_failure.error,p->mission_selector,(unsigned)g->process->camera.frame_flags);
 return e;
}
static int career_awards28_decline_prompt(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_wscript_process *p=&f->world_scripts;
 int e=hud47_frame_package_attach(f),advance=0;unsigned cycle=0;const char *stage="attach";
 if(e)goto failed;
 int32_t stack=g->process->camera.frame_stack_index,flags=g->process->camera.frame_flags;
 for(cycle=1;cycle<=2;cycle++){
  if(cycle==2){stage="authored prompt reuse";e=career_awards28_challenge_prompt(f);if(e)goto failed;}
  stage="CBE60 request8";double deadline=active_draw_time()+45.0;
  do{advance=0;e=ssx3_gameplay_frame_ui(g,&advance);if(e!=EBUSY&&e!=EAGAIN)break;
   e=active_draw_pump(f);if(e)goto failed;if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}
  }while(1);if(e)goto failed;if(advance){e=EIO;goto failed;}
  struct ssx3_ui_context *prompt=g->ui->first_primary_context;
  while(prompt&&!ssx3_gameplay_challenge_ui_is_context(prompt))prompt=prompt->next;
  if(!prompt){e=ENODATA;goto failed;}
  stage="prompt activation";
  while(!prompt->first_screen||!(prompt->state_flags&0x20u)||((prompt->state_flags>>8)&63u)!=5u){
   e=hud47_frame_package_input(f);if(e)goto failed;advance=0;e=ssx3_gameplay_frame_ui(g,&advance);if(e)goto failed;
   ssx3_native_renderer_frame(f->world.render->renderer,banks);e=active_draw_pump(f);if(e)goto failed;
   if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}}
  struct ssx3_ui_menu *menu=NULL;struct ssx3_ui_screen *screen=prompt->first_screen;
  for(size_t i=0;i<screen->graph.count&&!menu;i++){struct ssx3_ui_object *o=screen->graph.objects[i];
   if(o&&o->definition&&o->definition->node_kind==3){struct ssx3_ui_menu *m=(void *)o;if(m->selected)menu=m;}}
  if(!menu||!menu->selected){e=ENODATA;goto failed;}
  stage="prompt draw";e=state2_draw_screen9(g,prompt,f->world.render->renderer,banks);if(e)goto failed;
  if(cycle==1&&menu->selected->command!=1){
   fprintf(stderr,"HUD47_DECLINE_MOVE_READY selected=%u\n",(unsigned)menu->selected->command);fflush(stderr);
   while(menu->selected&&menu->selected->command!=1){e=hud47_frame_package_input(f);if(e)goto failed;
    advance=0;e=ssx3_gameplay_frame_ui(g,&advance);if(e)goto failed;
    if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}}
   if(!menu->selected){e=ENODATA;goto failed;}
  }
  fprintf(stderr,"HUD47_DECLINE_INPUT_READY cycle=%u action=%s\n",cycle,cycle==1?"no":"back");fflush(stderr);
  stage="SDL decline and primary retirement";
  for(;;){e=hud47_frame_package_input(f);if(e)goto failed;advance=0;e=ssx3_gameplay_frame_ui(g,&advance);
   if(e==EBUSY||e==EAGAIN){e=active_draw_pump(f);if(e)goto failed;}else if(e)goto failed;
   int live=0;for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)if(c==prompt){live=1;break;}
   if(!live&&p->frame_transition)break;if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}}
  if(p->frame_transition!=3){e=EIO;goto failed;}
  stage="WScript cancel";
  while(p->frame_transition){e=hud47_frame_package_input(f);if(e)goto failed;advance=0;e=ssx3_gameplay_frame_ui(g,&advance);
   if(e==EBUSY||e==EAGAIN){e=active_draw_pump(f);if(e)goto failed;}else if(e)goto failed;
   else if(advance&&!(g->process->camera.frame_flags&1u)){
    e=ssx3_wscript_process_frame(p,&f->world.parent.grid.world);
    if(e==EBUSY&&!p->frame_transition_error){e=active_draw_pump(f);if(e)goto failed;}else if(e)goto failed;}
   if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}}
  if(g->process->camera.frame_stack_index!=stack||g->process->camera.frame_flags!=flags){e=EIO;goto failed;}
  if(g->state_service.pending){stage="deferred State1";do{e=ssx3_gameplay_state_step_course_transition(g);
   if(e==EBUSY||e==EAGAIN){e=active_draw_pump(f);if(e)goto failed;}else if(e)goto failed;
   if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}
  }while(g->state_service.pending||g->state_service.entry_incomplete||g->state_service.state_one_stage);}
 }
 fprintf(stderr,"HUD47_DECLINE_PROMPT_PASS two_real_authored_requests SDL_no_back GPU_draw WScript_cancel stack_retirement\n");
 stage="Native67 explicit component admission";
 if(!g->state_service.initialized||!g->state_service.current_present||g->state_service.current!=4||
    g->state_service.pending||g->state_service.entry_incomplete||g->process->game_mode.selection.session!=0||
    g->process->game_mode.selection.category!=4||p->selected_player!=0||!g->players||g->players->human_count!=1||
    !g->players->players[0]||!g->players->players[0]->player_class||!g->players->players[0]->player_class->track_class||
    g->players->players[0]->player_class->track_class(g->players->players[0])!=0||!g->course||
    g->course->mapping.selection==14||g->course->mapping.selection==15||g->course->mapping.selection==16){e=ENODATA;goto failed;}
 struct ssx3_wscript_vm_argument args[2]={0};struct ssx3_world_map_value result={0};
 args[0].slot=0;args[0].value.type=1;args[0].value.value.bits=0;
 args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=0;
 stage="Native67 explicit component";e=ssx3_wscript_invoke_native(p,67,args,2,&result);
 ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});if(e)goto failed;
 if(g->state_service.current!=4||g->state_service.pending!=1||g->state_service.pending_argument!=1||
    g->process->game_mode.selection.category!=0||g->process->game_mode.selection.event!=0){e=EIO;goto failed;}
 stage="Native67 real deferred State1 entry";double deadline=active_draw_time()+45.0;
 do{e=ssx3_gameplay_state_step_course_transition(g);
  if(e==EBUSY||e==EAGAIN){e=active_draw_pump(f);if(e)goto failed;}else if(e)goto failed;
  if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}
 }while(g->state_service.pending||g->state_service.entry_incomplete||g->state_service.state_one_stage);
 if(g->state_service.current!=1||g->state_service.previous!=4){e=EIO;goto failed;}
 if(!g->script_channels){e=ENODATA;goto failed;}
 if(getenv("SSX3_NATIVE_TEST_HUD47_CC090")){
  stage="actual stream and UI frame before State1 scheduler";int stream_advance=0,ui_advance=0;
  int32_t status=0;e=ssx3_script_course_source_state(g->script_channels,0,&status);if(e)goto failed;
  if(status!=0){e=ENODATA;goto failed;}
  while(!stream_advance||!ui_advance){
   stream_advance=ui_advance=0;e=ssx3_gameplay_stream_frame(g,&stream_advance);
   if(e==EBUSY||e==EAGAIN){e=active_draw_pump(f);if(e)goto failed;}
   else if(e)goto failed;
   else if(stream_advance){e=hud47_frame_package_input(f);if(e)goto failed;
    e=ssx3_gameplay_frame_ui(g,&ui_advance);if(e)goto failed;}
   if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}
  }
  if(!g->field_a8_ready||(g->process->camera.frame_flags&1u)||g->input_gate||(g->replay->state!=14&&g->replay->state!=15)){e=ENODATA;goto failed;}
  uint32_t old_tick=g->players->tick,old_frame=(uint32_t)g->field_a8;int completed=0;
  stage="actual CC090 simulation callback";
  do{e=ssx3_gameplay_simulation_frame(g,&completed);
   if(e==EBUSY||e==EAGAIN){if(g->simulation_frame.error)goto failed;e=active_draw_pump(f);if(e)goto failed;}
   else if(e)goto failed;if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}
  }while(!completed);
  if(g->players->tick!=old_tick+1u||(uint32_t)g->field_a8!=old_frame+1u){e=EIO;goto failed;}
  fprintf(stderr,"HUD47_CC090_FRAME_PASS real_stream_UI_null_gate_CAC90_script_actors_Manager_WScript_crowds_effects_views_property_audio Replay_idle\n");
 }
 stage="Native67 State1 real Script channel retirement";
 do{e=ssx3_script_course_cancel_channel(g->script_channels,0);
  if(e==EBUSY||e==EAGAIN){e=active_draw_pump(f);if(e)goto failed;}else if(e)goto failed;
  if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}
 }while(g->script_channels->course.channels[0].state||g->script_channels->course.channels[0].queue_full||
        g->script_channels->course.channels[0].queue_read!=g->script_channels->course.channels[0].queue_write);
 fprintf(stderr,"HUD47_NATIVE67_STATE1_PASS explicit_args0_0 real_Human_mode_commit_deferred1_Source_entry channel_retired\n");return 0;
failed:
 fprintf(stderr,"HUD47_DECLINE_PROMPT_STOP stage=%s cycle=%u error=%d ui=%u/%d challenge=%u/%d transition=%d/%u/%d pending=%d\n",stage,cycle,e,g->ui_frame.stage,g->ui_frame.error,p->challenge_ui_stage,p->challenge_ui_error,p->frame_transition,p->frame_transition_stage,p->frame_transition_error,g->state_service.pending);
 if(g->state_service.state_one_stage)fprintf(stderr,"HUD47_STATE1_ENTRY_STOP stage=%u argument=%d current=%d previous=%d incomplete=%d timer=%p script=%p channels=%d groups=%p group_count=%zu replay=%d humans=%d mode=%d/%d/%d\n",
  g->state_service.state_one_stage,g->state_service.state_one_entry_argument,g->state_service.current,g->state_service.previous,
  g->state_service.entry_incomplete,(void *)g->timer,(void *)g->script_channels,
  g->script_channels?(int)g->script_channels->course.channels_constructed:-1,
  g->script_channels?(void *)g->script_channels->course.groups:NULL,
  g->script_channels?g->script_channels->course.group_count:0,g->replay?g->replay->state:-1,
  g->players?g->players->human_count:-1,g->process->game_mode.selection.session,
  g->process->game_mode.selection.category,g->process->game_mode.selection.event);
 return e;
}
struct career_awards28_menu_task {struct ssx3_native_execution_task task;struct ssx3_native_gameplay_state *game;
 struct ssx3_native_script_observer_registry *scripts;struct ssx3_native_game_action_owner *actions;int result;};
static void career_awards28_menu_worker(struct ssx3_native_execution_task *base)
{struct career_awards28_menu_task *task=(void *)base;task->result=ssx3_native_gameplay_open_menu_after_views(task->game,task->scripts,task->actions);}
static int career_awards28_menu_off_actor(struct player_speech_fixture *f,struct ssx3_native_game_action_owner *actions)
{
 struct ssx3_native_execution_manager *m=f->game.process->frontend->game_loop->execution;
 if(!m||ssx3_native_execution_manager_pending(m))return EBUSY;int native=0,service_error=0;
 struct career_awards28_menu_task task={.task={.run=career_awards28_menu_worker},.game=&f->game,
  .scripts=&f->script_owner->observers,.actions=actions};
 if(!ssx3_native_execution_manager_submit(m,&task.task,&native))return native?native:EIO;
 while(ssx3_native_execution_manager_pending(m)){
  if(!ssx3_native_execution_manager_service_callback(m,&native)&&!service_error)service_error=native?native:EIO;sched_yield();}
 return service_error?service_error:task.result;
}
/* Focused real Manager component. Ownership unwinds through the same UI,
 * WScript category and timer retire paths even when a later operation fails. */
static int career_awards28_message_popup(struct player_speech_fixture *f,struct ssx3_command_banks *banks,struct ssx3_ui_context *inbox,struct ssx3_ui_context *popup,double deadline)
{
 struct ssx3_native_gameplay_state *g=&f->game;int native=0,e=0;
 f->stage="HUD47 message popup activation";
 while(!popup->first_screen||!(popup->state_flags&0x20u)||((popup->state_flags>>8)&0x3fu)!=5u){
  int advance=0;native=ssx3_gameplay_frame_ui(g,&advance);
  if(native||g->ui->native_error)return native?native:g->ui->native_error;
  ssx3_native_renderer_frame(f->world.render->renderer,banks);e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
 f->stage="HUD47 message popup draw";e=hud47_frame_package_draw(f,popup,banks);if(e)return e;
 struct ssx3_ui_menu *child=NULL;for(size_t i=0;i<popup->first_screen->graph.count;i++){struct ssx3_ui_object *o=popup->first_screen->graph.objects[i];
  if(o&&o->definition&&o->definition->node_kind==3&&((struct ssx3_ui_menu *)o)->selected){child=(void *)o;break;}}
 f->stage="HUD47 message popup keep and retirement";
 if(!child)return ENODATA;if(!ssx3_ui_menu_action(child,1,&native))return native?native:EIO;
 while(g->ui->first_primary_context!=inbox){int advance=0;native=ssx3_gameplay_frame_ui(g,&advance);
  if(native||g->ui->native_error)return native?native:g->ui->native_error;
  e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
 return 0;
}
static int career_awards28_message_center(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_native_gameplay_state *g=&f->game;int e=hud47_frame_package_attach(f),native=0;unsigned cycle=0;
 if(e)return e;unsigned selection=f->inputs.characters->active_selections[0];int32_t category=-1;
 if(selection>=6||!ssx3_character_selected_category(f->inputs.characters,0,&category)||category<0||category>=3)return ERANGE;
 int32_t character=f->inputs.service_data->current_selections[selection].character;if(character<0||character>=10)return ERANGE;
 struct ssx3_character_settings *profile=&f->inputs.characters->profiles[category][character],before=*profile;
 int32_t stack_index=g->process->camera.frame_stack_index,stack_flags=g->process->camera.frame_flags;
 e=ssx3_gameplay_message_center_maintenance(g,atomic_load(&g->process->engine->loop.game_updates));if(e)return e;
 for(cycle=0;cycle<2;cycle++){
  f->stage="HUD47 message native100 request and construction";
  struct ssx3_world_map_value result={0};e=ssx3_wscript_invoke_native(&f->world_scripts,100,NULL,0,&result);if(e)goto failed;
  int advance=0;double deadline=active_draw_time()+30.0;
  do{e=ssx3_gameplay_frame_ui(g,&advance);if(e!=EBUSY&&e!=EAGAIN)break;e=active_draw_pump(f);if(e)goto failed;if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}}while(1);
  if(e||advance||g->ui_frame.stage||g->process->message_center_request!=-1){if(!e)e=EIO;goto failed;}
  struct ssx3_ui_context *inbox=g->process->message_center.context;if(!inbox){e=ENODATA;goto failed;}
  f->stage="HUD47 message inbox initial activation";
  while(!inbox->first_screen||((g->ui->first_primary_context==inbox)&&(!(inbox->state_flags&0x20u)||((inbox->state_flags>>8)&0x3fu)!=5u))){
   int advance=0;native=ssx3_gameplay_frame_ui(g,&advance);
   if(native||g->ui->native_error){e=native?native:g->ui->native_error;goto failed;}
   ssx3_native_renderer_frame(f->world.render->renderer,banks);e=active_draw_pump(f);if(e)goto failed;if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}}
  struct ssx3_ui_context *popup=g->ui->first_primary_context;
  if(popup&&popup!=inbox&&popup->parent==inbox){e=career_awards28_message_popup(f,banks,inbox,popup,deadline);if(e)goto failed;}
  f->stage="HUD47 message inbox reactivation";
  while(!(inbox->state_flags&0x20u)||((inbox->state_flags>>8)&0x3fu)!=5u){
   int advance=0;native=ssx3_gameplay_frame_ui(g,&advance);
   if(native||g->ui->native_error){e=native?native:g->ui->native_error;goto failed;}
   e=active_draw_pump(f);if(e)goto failed;if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}}
  f->stage="HUD47 message inbox draw and row selection";e=hud47_frame_package_draw(f,inbox,banks);if(e)goto failed;
  struct ssx3_ui_object *o=ssx3_ui_graph_find(&inbox->first_screen->graph,ssx3_ui_name_id("MenuFroms"));
  if(!o||!o->definition||o->definition->node_kind!=3){e=ENODATA;goto failed;}struct ssx3_ui_menu *menu=(void *)o;
  if(!menu->selected){e=ENODATA;goto failed;}popup=NULL;
  unsigned next=(unsigned)menu->selected_index+1u;if(next<menu->selection_limit&&!ssx3_ui_menu_select_index(menu,(uint8_t)next,&native)){e=native?native:EIO;goto failed;}
  for(unsigned attempt=0;!popup&&attempt<8;attempt++){
   if(!ssx3_ui_menu_action(menu,0,&native)){e=native?native:EIO;goto failed;}
   popup=g->ui->first_primary_context;if(popup&&popup!=inbox&&popup->parent==inbox)break;popup=NULL;
   if(attempt+1>=menu->item_count||!ssx3_ui_menu_select_index(menu,(uint8_t)(attempt+1),&native)){e=native?native:ENODATA;goto failed;}
  }
  if(!popup){e=ENODATA;goto failed;}
  e=career_awards28_message_popup(f,banks,inbox,popup,deadline);if(e)goto failed;
  f->stage="HUD47 message inbox close and retirement";
  if(!ssx3_ui_menu_action(menu,1,&native)){e=native?native:EIO;goto failed;}
  while(g->process->message_center.context){struct ssx3_ui_context *top=g->ui->first_primary_context;
   if(top&&top!=inbox&&top->parent==inbox){e=career_awards28_message_popup(f,banks,inbox,top,deadline);if(e)goto failed;continue;}
   int advance=0;native=ssx3_gameplay_frame_ui(g,&advance);
   if(native||g->ui->native_error){e=native?native:g->ui->native_error;goto failed;}e=active_draw_pump(f);if(e)goto failed;if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}}
 }
 struct ssx3_character_settings after=*profile;
 if(before.result_enabled>25){e=ERANGE;goto failed;}
 uint32_t readable=before.result_enabled?(UINT32_C(1)<<before.result_enabled)-1u:0;
 if((after.challenge_flags&before.challenge_flags)!=before.challenge_flags||((after.challenge_flags^before.challenge_flags)&~readable)){e=EIO;goto failed;}
 after.challenge_flags=before.challenge_flags;
 if(memcmp(&after,&before,sizeof before)||g->process->camera.frame_stack_index!=stack_index||g->process->camera.frame_flags!=stack_flags||g->players->sound_start_borrowers||g->message_sound.stage){e=EIO;goto failed;}
 fprintf(stderr,"HUD47_MESSAGE_CENTER_PASS real_native100 two_inbox_popup_draw_keep_retire_reuse profile_and_camera_sound_loans\n");return hud47_frame_package_join(f,banks);
failed:
 fprintf(stderr,"HUD47_MESSAGE_CENTER_STOP stage=%s cycle=%u error=%d native=%d ui=%d request=%d frame=%u/%d message=%u/%d selection=%u controller=%d context=%x pda=%d\n",f->stage,cycle,e,native,g->ui?g->ui->native_error:0,g->process->message_center_request,g->ui_frame.stage,g->ui_frame.error,g->process->message_center.operation_stage,g->process->message_center.operation_error,selection,f->inputs.service_data->current_selections[selection].identity,g->ui&&g->ui->first_primary_context?g->ui->first_primary_context->state_flags:0,g->process->message_center.pda!=NULL);
 {int x=ssx3_gameplay_frame_ui_abort(g);if(!e)e=x;x=ssx3_gameplay_message_center_abort(g);if(!e)e=x;}return e;
}
static int career_awards28_challenge_component(struct player_speech_fixture *f,struct ssx3_command_banks *banks,int route12)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_game_mode_process *mode=&g->process->game_mode;
 struct ssx3_game_mode_selection saved=mode->selection;struct ssx3_character_selection selections[6];
 struct ssx3_game_services_owner *services=f->sound->process->services;int e=0,native=0,accepted=0,retired_human=0;
 unsigned section=0;int loaded=0,opened_timer=0,opened_menu=0,opened_viewport=0,reported=0,script_owned=0;
 for(unsigned i=0;i<6;i++){unsigned k=f->inputs.characters->active_selections[i];if(k>=6)return ERANGE;selections[i]=f->inputs.service_data->current_selections[k];}
 f->stage="challenge28 real one-Human roster and category";
 if(g->players->human_count==2){e=finish28_retire_second_human(f,&retired_human);if(e)goto cleanup;}
 if(g->players->human_count!=1||g->players->player_count!=1){e=EIO;goto cleanup;}
 if(getenv("SSX3_NATIVE_TEST_HUD47_MISSION")){
  const struct ssx3_game_configuration *config=NULL;struct ssx3_game_configuration *live=NULL;
  if(route12){e=EINVAL;goto cleanup;}
  if(!ssx3_game_services_configuration(services,&live,&native)||!live){e=native?native:ENODATA;goto cleanup;}
  config=live;
  f->stage="challenge28 one-Human HUD owner retirement and activation";
  e=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(e)goto cleanup;
  e=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,g,config);if(e)goto cleanup;
 }

 /* CCEF3/125970 component with real already-constructed views and
  * borrowed controller; its font and texture survive to outer CC908. */
 if(!g->views||!g->views->owned_views[0]||!g->views->owned_views[0]->manual){e=ENODATA;goto cleanup;}
 struct ssx3_native_game_action_owner *actions=g->views->owned_views[0]->manual->actions;
 if(!actions){e=ENODATA;goto cleanup;}
 if(!g->debug_font){e=ssx3_native_gameplay_open_debug_font(g);if(e)goto cleanup;}
 if(g->menu){e=EBUSY;goto cleanup;}
 e=career_awards28_menu_off_actor(f,actions);if(e!=EPERM||g->menu){e=EIO;goto cleanup;}
 e=ssx3_native_gameplay_open_menu_after_views(g,&f->script_owner->observers,actions);opened_menu=g->menu!=NULL;if(e)goto cleanup;
 if(!ssx3_native_gameplay_menu_ready(g)||ssx3_native_gameplay_open_menu_after_views(g,&f->script_owner->observers,actions)!=EBUSY||
    ssx3_native_gameplay_close_views(g)!=EBUSY){e=EIO;goto cleanup;}
 fprintf(stderr,"CAREER_AWARDS28_MENUSYS_PASS real_worker_EPERM_actor_open_duplicate_refusal_borrowed_view_loan\n");
 if(!g->viewport_effect){e=ssx3_native_gameplay_open_viewport_effect(g,f->world.render->renderer);opened_viewport=g->viewport_effect!=NULL;if(e)goto cleanup;}
 if(!ssx3_game_services_mode_session(services,0,&native)){e=native?native:EIO;goto cleanup;}
 if(!ssx3_game_services_mode_category(services,4,&accepted,&native)||!accepted){e=native?native:ENODATA;goto cleanup;}
 int32_t event=-1;for(int32_t i=0;i<14;i++)if(mode->selection.title->event_category[i]==4){event=i;break;}
 if(event<0){e=ENODATA;goto cleanup;}
 if(!ssx3_game_services_mode_event(services,event,&accepted,&native)||!accepted){e=native?native:ENODATA;goto cleanup;}
 if(!ssx3_game_services_mode_variant(services,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto cleanup;}
 if(!route12){
  if(!ssx3_game_services_mode_course(services,0,&native)){e=native?native:EIO;goto cleanup;}
  if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)){e=native?native:EIO;goto cleanup;}
  f->stage="challenge28 authored Snow Jam state10 and prompt";
  e=career_awards28_challenge_prepare(f,0,&section,&opened_timer,&script_owned);loaded=section!=0;
  if(!e)e=career_awards28_challenge_prompt(f);
  if(!e&&getenv("SSX3_NATIVE_TEST_HUD47_DECLINE")){f->stage="challenge28 real decline and back";e=career_awards28_decline_prompt(f,banks);}
  else if(!e){f->stage="challenge28 real UI and two authored child contacts";e=career_awards28_challenge_ui_and_children(f,banks,0,0);}
  if(!e&&getenv("SSX3_NATIVE_TEST_HUD47_FAILURE")){f->stage="challenge28 real failure popup";e=career_awards28_failure_popup(f,banks);}
  if(!e&&getenv("SSX3_NATIVE_TEST_HUD47_FRAME_PACKAGE")){f->stage="challenge28 real message center";e=career_awards28_message_center(f,banks);}
 }else{
  static const struct {int32_t course;unsigned count;uint32_t ids[3];} route[]={
   {0,2,{0x0472bfb2,0x0472b843}}, {5,2,{0x0672cea2,0x0672be72}},
   {14,3,{0x0672b907,0x0672b917,0x0672bea2}}, {11,3,{0x0372be22,0x0372be33,0x0372be27}},
   {1,1,{0x0482bd22}}, {8,1,{0x0472b9b2}}};
  struct ssx3_character_process *characters=f->inputs.characters;unsigned selected=characters->active_selections[0];
  if(selected>=6){e=ERANGE;goto cleanup;}int32_t character=characters->selections[selected].character,profile_index=-1;
  if(character<0||character>=10||!ssx3_character_selected_category(characters,0,&profile_index)||profile_index!=0){e=ERANGE;goto cleanup;}
  struct ssx3_character_settings *profile=&characters->profiles[profile_index][character],*notices=NULL;
  int complete=0;e=ssx3_game_services_finish_completion(services,&mode->map_catalog,characters,profile_index,character,0,2,&complete);if(e)goto cleanup;
  if(complete||(profile->summary&(1u<<11))){e=ENODATA;goto cleanup;}
  e=ssx3_game_services_finish_notice_profile(services,&notices);if(e)goto cleanup;
  if(!notices||notices->result_enabled>25||(notices->result_flags[1]&(1u<<22))){e=ENODATA;goto cleanup;}
  for(unsigned i=0;i<notices->result_enabled;i++)if(notices->challenges[i].value==0xf9){e=ENODATA;goto cleanup;}
  unsigned completed=0;
  for(unsigned c=0;c<sizeof route/sizeof route[0]&&!e;c++){
   f->stage="challenge28 route original course selection";
   if(!ssx3_game_services_mode_course(services,route[c].course,&native)){e=native?native:EIO;break;}
   if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)){e=native?native:EIO;break;}
   e=career_awards28_challenge_prepare(f,route[c].course,&section,&opened_timer,&script_owned);loaded=section!=0;
   for(unsigned i=0;i<route[c].count&&!e;i++){
    uint32_t id=route[c].ids[i];f->stage="challenge28 route real authored prompt";
    e=career28_prompt_for(f,section,id);if(e)break;
    f->stage="challenge28 route real UI and contacts";
    e=career_awards28_challenge_ui_and_children(f,banks,completed?id:0,1);
    if(!e){++completed;fprintf(stderr,"CAREER_AWARDS28_ROUTE_MARK id=%08x count=%u summary=%08x next=%d\n",id,completed,profile->summary,g->process->rider_award_challenge_next[0]);}
   }
   if(!e&&g->course_phase.script)e=ssx3_gameplay_course_state10_exit(g,&g->course_phase);
   if(!e)e=finish28_wscript_pending(f);
   if(!e&&loaded){e=ssx3_wscript_retire_category(&f->world_scripts,section);if(!e)loaded=0;}
   if(!e&&opened_timer){e=ssx3_native_gameplay_close_timer(g);if(!e)opened_timer=0;}
  }
  if(!e&&completed!=12)e=EIO;
  if(!e)e=ssx3_game_services_finish_completion(services,&mode->map_catalog,characters,profile_index,character,0,2,&complete);
  if(!e&&(!complete||!(profile->summary&(1u<<11))||!(notices->result_flags[1]&(1u<<22))))e=EIO;
  if(!e){int found=0;for(unsigned i=0;i<notices->result_enabled;i++)if(notices->challenges[i].value==0xf9)found=1;
   if(!found||!f->gameplay_hud.hud.hud||!f->gameplay_hud.hud.hud->notice_active)e=EIO;}
  if(!e)fprintf(stderr,"CAREER_AWARDS28_ROUTE12_PASS twelve_authored_contacts_recursive_kind2_reward11_notice_F9_live_HUD\n");
  /* Preserve the positive proof before the independent late-failure replay. */
  uint32_t persistent_progress=profile->progress[1],summary=profile->summary;
  for(unsigned replay=0;replay<2&&!e;replay++){
   if(!ssx3_game_services_mode_course(services,0,&native)){e=native?native:EIO;break;}
   if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)){e=native?native:EIO;break;}
   e=career_awards28_challenge_prepare(f,0,&section,&opened_timer,&script_owned);loaded=section!=0;
   /* D5230 resets the per-course award result accumulator. Compare its
    * repeat against the real post-reset value; persistent earnings survive. */
   uint32_t progress=f->game.process->rider_awards.progress_total;
   if(!e)e=career28_prompt_for(f,section,0x0472b843);
   if(!e)e=career_awards28_challenge_ui_and_children(f,banks,0x0472b843,replay?3:2);
   if(!e&&(f->game.process->rider_awards.progress_total!=progress||profile->progress[1]!=persistent_progress||profile->summary!=summary))e=EIO;
   if(!e&&g->course_phase.script)e=ssx3_gameplay_course_state10_exit(g,&g->course_phase);
   if(!e)e=finish28_wscript_pending(f);
   if(!e&&loaded){e=ssx3_wscript_retire_category(&f->world_scripts,section);if(!e)loaded=0;}
   if(!e&&opened_timer){e=ssx3_native_gameplay_close_timer(g);if(!e)opened_timer=0;}
  }
  if(!e)fprintf(stderr,"CAREER_AWARDS28_LATE_FAILURE_REUSE_PASS original_course_reopen_actor_retry_zero_duplicate_progress\n");
 }

cleanup:
 if(getenv("SSX3_NATIVE_TEST_HUD47_CC090")){
  if(g->simulation_frame.stage||g->simulation_frame.error){int done=0;int x=ssx3_gameplay_simulation_frame_abort(g,&done);if(!e)e=x;
   if(!done){fprintf(stderr,"HUD47_CC090_RETAINED error=%d first=%d stage=%u\n",x,e,g->simulation_frame.stage);_Exit(1);}}
  if(g->state_service.state_one_source_owner||g->state_service.state_one_update_error){int done=0;
   int x=ssx3_gameplay_state_one_abort(g,&done);if(!e)e=x;if(!done){fprintf(stderr,"HUD47_STATE1_FRAME_RETAINED error=%d first=%d\n",x,e);_Exit(1);}}
  if(g->stream_frame.stage||g->stream_frame.error){int x=ssx3_gameplay_stream_frame_abort(g);if(!e)e=x;
   if(g->stream_frame.stage||g->stream_frame.error){fprintf(stderr,"HUD47_STREAM_FRAME_RETAINED error=%d first=%d\n",x,e);_Exit(1);}}
 }
 if(getenv("SSX3_NATIVE_TEST_HUD47_FRAME_PACKAGE")||getenv("SSX3_NATIVE_TEST_HUD47_FAILURE")||getenv("SSX3_NATIVE_TEST_HUD47_DECLINE")){int x=ssx3_gameplay_frame_ui_abort(g);if(!e)e=x;x=ssx3_gameplay_message_center_abort(g);if(!e)e=x;}
 if(e){reported=1;fprintf(stderr,"CHALLENGE28_STOP stage=%s error=%d section=%u loaded=%d ui_error=%d ui_stack=%u msg=%d/%d frame=%u/%u/%d event=%d/%d transition=%d/%u/%d vm=%d sound=%u/%u/%d cue=%u/%d\n",
  f->stage,e,section,loaded,f->world_scripts.challenge_ui_error,f->world_scripts.challenge_ui_stack_pending,
  f->world_scripts.challenge_messages.read,f->world_scripts.challenge_messages.write,
  f->world_scripts.mission_frame.active,f->world_scripts.mission_frame.stage,f->world_scripts.mission_frame.error,
  f->world_scripts.mission_frame.index,f->world_scripts.mission_frame.count,f->world_scripts.frame_transition,
  f->world_scripts.frame_transition_stage,f->world_scripts.frame_transition_error,f->world_scripts.vm_continuation!=NULL,
  f->sound->challenge_sound.kind,f->sound->challenge_sound.stage,f->sound->challenge_sound.error,
  f->sound->challenge_object_cue.active,f->sound->challenge_object_cue.error);}
 if(f->world_scripts.mission_frame.active||f->world_scripts.frame_transition_error||f->world_scripts.frame_transition_stage){int x=ssx3_wscript_process_frame_abort(&f->world_scripts);if(!e)e=x;}
 if(f->world_scripts.challenge_ui_error||f->world_scripts.challenge_ui_stage){int x=ssx3_gameplay_challenge_ui_abort(g);if(!e)e=x;}
 if(f->world_scripts.challenge_failure.stage){int x=ssx3_wscript_challenge_failure_abort(&f->world_scripts);if(!e)e=x;}
 if(getenv("SSX3_NATIVE_TEST_HUD47_DECLINE")&&g->course&&g->course->return_stage){int x=ssx3_native_gameplay_return_from_challenge_abort(g);if(!e)e=x;}
 if((getenv("SSX3_NATIVE_TEST_HUD47_FAILURE")||getenv("SSX3_NATIVE_TEST_HUD47_DECLINE"))&&(g->ui_frame.stage||g->message_sound.stage||g->state_service.state_one_stage||g->state_service.entry_incomplete||(g->course&&g->course->return_stage)||
    f->world_scripts.challenge_ui_stage||f->world_scripts.challenge_ui_error||f->world_scripts.challenge_failure.stage||
    f->world_scripts.cancel_sound.stage||f->world_scripts.frame_transition||f->world_scripts.frame_transition_stage||f->world_scripts.frame_transition_error||
    f->world_scripts.mission_frame.active||f->world_scripts.vm_continuation)){
  fprintf(stderr,"HUD47_FAILURE_CLEANUP_RETAINED error=%d ui=%u challenge=%u/%d failure=%u sound=%u transition=%d/%u/%d vm=%d\n",
   e,g->ui_frame.stage,f->world_scripts.challenge_ui_stage,f->world_scripts.challenge_ui_error,
   f->world_scripts.challenge_failure.stage,f->world_scripts.cancel_sound.stage,f->world_scripts.frame_transition,
   f->world_scripts.frame_transition_stage,f->world_scripts.frame_transition_error,f->world_scripts.vm_continuation!=NULL);
  _Exit(1);
 }
 if((getenv("SSX3_NATIVE_TEST_HUD47_FAILURE")||getenv("SSX3_NATIVE_TEST_HUD47_DECLINE"))&&g->state_service.pending){
  fprintf(stderr,"HUD47_FAILURE_STATE_RETAINED error=%d current=%d pending=%d argument=%d\n",e,g->state_service.current,g->state_service.pending,g->state_service.pending_argument);
  _Exit(1);
 }
 if(g->ui){struct ssx3_ui_context *c=g->ui->first_primary_context;
  while(c){struct ssx3_ui_context *next=c->next;if(ssx3_gameplay_challenge_ui_is_context(c)){int x=0;
    if(c->ops&&c->ops->close_screens&&!c->ops->close_screens(c,&x)){if(!e)e=x?x:EBUSY;break;}
    if(!ssx3_ui_context_retire(c)){if(!e)e=EBUSY;break;}}c=next;}}
 if(g->course_phase.script&&g->course_phase.state10_entry_stage==18){int x=ssx3_gameplay_course_state10_exit(g,&g->course_phase);if(!e)e=x;}
 if(g->course_phase.script&&g->course_phase.state10_entry_stage<7){int x=ssx3_gameplay_course_phase_leave(g,&g->course_phase);if(!e)e=x;}
 if(!e){int x=finish28_wscript_pending(f);if(x)e=x;}
 if(script_owned){struct ssx3_native_script_runtime *r=f->script_owner;struct ssx3_native_file_result result={0};
  int x=0,done=0;double deadline=active_draw_time()+30.0;
  if(g->course_phase.script){fprintf(stderr,"HUD47_DECLINE_SCRIPT_PARENT_RETAINED error=%d phase=%u\n",e,g->course_phase.entry_stage);_Exit(1);}
  do{int native_error=0;done=ssx3_script_course_close(r,&result,&native_error);
   if(!done){x=native_error?native_error:EIO;if(x!=EBUSY&&x!=EAGAIN)break;
    x=active_draw_pump(f);if(x)break;if(active_draw_time()>deadline){x=ETIMEDOUT;break;}}
  }while(!done);
  if(!done){if(!e)e=x;fprintf(stderr,"HUD47_DECLINE_SCRIPT_RETAINED error=%d first=%d entry=%u pending=%u groups=%zu\n",x,e,r->course.entry_stage,r->archives?r->archives->pending:0,r->course.group_count);_Exit(1);}
  script_owned=0;fprintf(stderr,"HUD47_DECLINE_SCRIPT_RETIRE_PASS actual_filter_archive_owner_closed\n");
 }
 if(loaded&&!g->course_phase.script){int x=ssx3_wscript_retire_category(&f->world_scripts,section);if(!e)e=x;}
 if(opened_timer&&!g->course_phase.script){int x=ssx3_native_gameplay_close_timer(g);if(!e)e=x;}
 if(opened_viewport){int x=ssx3_native_gameplay_close_viewport_effect(g);if(!e)e=x;}
 if(opened_menu){int x=ssx3_native_gameplay_close_menu_component(g);if(!e)e=x;}
 if(!ssx3_game_services_mode_session(services,saved.session,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_category(services,saved.category,&accepted,&native)&&!e)e=native?native:EIO;
 for(unsigned i=0;i<6;i++){int x=manager28_restore_selection(services,i,&selections[i]);if(!e)e=x;}
 if(!ssx3_game_services_mode_event(services,saved.event,&accepted,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_course(services,saved.course,&native)&&!e)e=native?native:EIO;
 ssx3_game_mode_selection_set_base(&mode->selection,saved.base);
 if(!ssx3_game_services_mode_variant(services,saved.variant,&accepted,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)&&!e)e=native?native:EIO;
 if(e&&!reported)fprintf(stderr,"CHALLENGE28_CLEANUP_STOP stage=%s error=%d section=%u\n",f->stage,e,section);
 if(!e&&getenv("SSX3_NATIVE_TEST_HUD47_DECLINE"))fprintf(stderr,"CAREER_AWARDS28_DECLINE_COMPONENT_PASS prompt_no_back_mode_restore\n");
 else if(!e&&getenv("SSX3_NATIVE_TEST_HUD47_FAILURE"))fprintf(stderr,"CAREER_AWARDS28_FAILURE_COMPONENT_PASS prompt_failure_retry_cancel_mode_restore\n");
 else if(!e)fprintf(stderr,"CAREER_AWARDS28_CHALLENGE_COMPONENT_PASS original_prompt_children_award_primary_UI_retirement_mode_restore_no_secondary_HUD_frame_claim\n");
 return e;
}
