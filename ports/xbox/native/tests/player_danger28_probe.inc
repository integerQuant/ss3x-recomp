#include "native_player_danger.h"
#include "native_grid_basic_owner.h"
#include "native_grid_dynamic_object_pool.h"
#include "native_grid_actor_binding.h"
#include "native_player_rail_construct.h"

/* Explicit WScript component inputs, with real World key and typed arguments. */
static int danger28_command(struct player_speech_fixture *f,unsigned op,struct ssx3_grid_object *o,
 float radius,float lifetime,int severity)
{
 struct ssx3_wscript_vm_argument a[3]={0};struct ssx3_world_map_value result={0};
 a[0].slot=0;a[0].value.type=1;a[0].value.value.bits=o->draw.lighting_subject.handle;
 size_t n=1;
 if(op==101){a[1].slot=1;a[1].value.type=2;memcpy(&a[1].value.value.bits,&radius,4);
  a[2].slot=2;a[2].value.type=2;memcpy(&a[2].value.value.bits,&lifetime,4);n=3;}
 if(op==103){a[1].slot=1;a[1].value.type=1;a[1].value.value.bits=(uint32_t)severity;n=2;}
 int e=ssx3_wscript_invoke_native(&f->world_scripts,op,a,n,&result);
 ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});return e;
}

/* Caller owns original BAM8 group33, registry, pool and BASIC actor. This
 * component performs an authentic contact query with explicit placement;
 * paused Manager frames then consume its actual collision-key producer. */
static int player_danger28_probe(struct player_speech_fixture *f,struct ssx3_grid_object *o,
 struct ssx3_grid_basic_actor *basic)
{
 struct ssx3_player_manager *m=f->game.players;struct ssx3_danger_manager *d=m?m->danger:NULL;
 struct ssx3_gameplay_actor_registry *r=f->game.actor_registry;
 struct ssx3_player *p=m&&m->player_count?m->players[0]:NULL;
 struct ssx3_grid_dynamic_object_pool *pool=f->game.dynamic_objects;
 struct ssx3_grid_world *w=&f->world.parent.grid.world;
 const char *stage="admission";int e=0,done=0;uint32_t flags=0,tick=0;int paused=0,moved=0;unsigned current_class=0;float old_player[4]={0};struct ssx3_grid_object *clone=NULL;
 if(!d||!r||!p||!pool||!o||!basic||!o->actor||o->actor->basic!=basic||
    o->actor->source_class!=1||d->active||d->count||d->flags||d->frame_stage||m->frame.active)return ENODATA;
#define D28_CHECK(x) do { if(!(x)){e=EIO;goto out;} } while(0)
#define D28_CALL(x) do { e=(x);if(e)goto out; } while(0)
 stage="actual collision and registration";
 /* Helper selects actual BAM geometry with the real Rider, restores placement
  * via displacement and leaves the contact producer's keys for paused frame. */
 D28_CALL(player_controller_contact(f,p,o,0));
 {int found=0;for(unsigned i=0;i<64&&p->collision_object_keys[i]!=-1;i++)
   if((uint32_t)p->collision_object_keys[i]==o->draw.lighting_subject.handle)found=1;
  D28_CHECK(found);}
 D28_CALL(danger28_command(f,101,o,1000000.0f,0.01f,0));
 D28_CHECK(d->count==1);
 D28_CALL(danger28_command(f,103,o,0,0,3));
 D28_CALL(danger28_command(f,103,o,0,0,1));
 D28_CHECK(d->active&&d->active->references==2&&d->active->severity==3);
 flags=f->game.process->camera.frame_flags;f->game.process->camera.frame_flags=flags|1u;paused=1;
 tick=m->tick;stage="paused real collision severity and hazard position";
 D28_CALL(manager28_pump_frame(f,&done));D28_CHECK(done&&m->tick==tick+1u);
 D28_CHECK(d->group_count[0]==3&&d->group_state[0]==3&&d->group_timer[0]>0&&d->count==1);
 {float matrix[16];D28_CALL(ssx3_grid_actor_object_part_transform(o,-1,matrix));
  unsigned i=0;while(i<64&&d->states[i]==2)i++;D28_CHECK(i<64&&d->states[i]==0);
  D28_CHECK(!memcmp(d->hazards[i].position,matrix+12,3*sizeof(float)));}
 stage="secondary references and explicit removal";
 D28_CALL(ssx3_grid_dynamic_object_clone(pool,o,&clone));
 D28_CALL(danger28_command(f,103,clone,0,0,0));
 D28_CALL(danger28_command(f,104,o,0,0,0));D28_CHECK(d->active);
 D28_CALL(danger28_command(f,104,o,0,0,0));D28_CHECK(d->active&&d->group_count[0]==3);
 /* The real contact key is the original object, not this clone; severity
  * therefore stops refreshing while the remaining secondary keeps the timer. */
 stage="real group timer countdown";
 {uint32_t left=d->group_timer[0];D28_CHECK(left>0&&left<=120);
  while(left){tick=m->tick;D28_CALL(manager28_pump_frame(f,&done));
   D28_CHECK(done&&m->tick==tick+1u&&d->group_timer[0]==--left);}
  D28_CHECK(!d->group_count[0]&&!d->group_state[0]);}
 D28_CALL(danger28_command(f,104,clone,0,0,0));D28_CHECK(!d->active);
 D28_CALL(ssx3_grid_dynamic_object_release(pool,&clone,w->spatial_owner));
 D28_CALL(danger28_command(f,102,o,0,0,0));D28_CHECK(!d->count);
 /* Register again then replace the BASIC through the actual native1 producer.
  * Its class0 +40 returns true; successive real paused frames enter state1
  * and consume the requested lifetime. */
 stage="hazard inactive and expiry";
 D28_CALL(danger28_command(f,101,o,1000000.0f,0.01f,0));D28_CHECK(d->count==1);
 D28_CALL(danger28_command(f,1,o,0,0,0));D28_CHECK(o->actor&&o->actor->source_class==0);
 tick=m->tick;D28_CALL(manager28_pump_frame(f,&done));D28_CHECK(done&&m->tick==tick+1u&&d->count==1);
 {unsigned i=0;while(i<64&&d->states[i]==2)i++;D28_CHECK(i<64&&d->states[i]==1);}
 tick=m->tick;D28_CALL(manager28_pump_frame(f,&done));D28_CHECK(done&&m->tick==tick+1u&&!d->count);
 /* Restore actual BASIC through WScript defaults; caller must reacquire its
  * pointer from o->actor because replacement retires the original actor. */
 stage="BASIC reuse and Counter availability";
 D28_CALL(danger28_command(f,3,o,0,0,0));D28_CHECK(o->actor&&o->actor->source_class==1);
 D28_CALL(danger28_command(f,101,o,1000000.0f,0.01f,0));D28_CHECK(d->count==1);
 D28_CALL(danger28_command(f,9,o,0,0,0));D28_CHECK(o->actor&&o->actor->source_class==7);
 tick=m->tick;D28_CALL(manager28_pump_frame(f,&done));D28_CHECK(done&&m->tick==tick+1u&&d->count==1);
 {unsigned i=0;while(i<64&&d->states[i]==2)i++;D28_CHECK(i<64&&d->states[i]==1);}
 tick=m->tick;D28_CALL(manager28_pump_frame(f,&done));D28_CHECK(done&&m->tick==tick+1u&&!d->count);
 D28_CALL(danger28_command(f,3,o,0,0,0));D28_CHECK(o->actor&&o->actor->source_class==1);
 /* Original-backed new +40 owners on the same BAM8 object. Each cycle
  * first registers a real BASIC hazard, replaces the actor through WScript,
  * and lets real paused Manager frames expire it. It then tests native101's
  * direct decline and recreates BASIC to prove object/registry reuse. */
 {static const struct {unsigned native_id,source_class,target_slot;} cases[]={
   {0,17,0},{8,15,0},{14,14,0},{11,5,8},{13,11,0},{71,22,0}};
  for(size_t k=0;k<sizeof cases/sizeof cases[0];k++){
   current_class=cases[k].source_class;stage="new class BASIC hazard";
   D28_CHECK(o->actor&&o->actor->source_class==1&&!d->count);
   D28_CALL(danger28_command(f,101,o,1000000.0f,0.01f,0));D28_CHECK(d->count==1);
   stage="new class real WScript constructor";
   struct ssx3_wscript_vm_argument arg[2]={0};struct ssx3_world_map_value result={0};
   arg[0].slot=cases[k].target_slot;arg[0].value.type=1;arg[0].value.value.bits=o->draw.lighting_subject.handle;
   size_t argc=1;
   if(cases[k].native_id==11){arg[1].slot=7;arg[1].value.type=1;arg[1].value.value.bits=4;argc=2;}
   e=ssx3_wscript_invoke_native(&f->world_scripts,cases[k].native_id,arg,argc,&result);
   ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});if(e)goto out;
   D28_CHECK(o->actor&&o->actor->source_class==cases[k].source_class);
   stage="new class paused hazard expiry";
   tick=m->tick;D28_CALL(manager28_pump_frame(f,&done));D28_CHECK(done&&m->tick==tick+1u&&d->count==1);
   {unsigned i=0;while(i<64&&d->states[i]==2)i++;D28_CHECK(i<64&&d->states[i]==1);}
   tick=m->tick;D28_CALL(manager28_pump_frame(f,&done));D28_CHECK(done&&m->tick==tick+1u&&!d->count);
   stage="new class native101 argument admission";
   {struct ssx3_wscript_vm_argument bad={0};struct ssx3_world_map_value returned={0};
    bad.slot=4;bad.value.type=1;struct ssx3_grid_actor *before=o->actor;
    int invalid=ssx3_wscript_invoke_native(&f->world_scripts,101,&bad,1,&returned);
    ssx3_world_map_value_assign(&returned,&(struct ssx3_world_map_value){0});
    D28_CHECK(invalid==ERANGE&&o->actor==before&&!d->count&&!d->registration_error);}
   stage="new class direct decline";
   D28_CALL(danger28_command(f,101,o,1000000.0f,0.01f,0));D28_CHECK(!d->count&&!d->registration_error);
   /* Real Focus leave consumes each actor's exit/finish before its typed
    * retirement. Debris/fade may replace themselves with Source class6. */
   stage="new class actual Focus exit";
   {const float far[4]={1000000,1000000,1000000,1};focus28_positions(m,far);
    tick=m->tick;D28_CALL(manager28_pump_frame(f,&done));D28_CHECK(done&&m->tick==tick+1u);
    float near[4];memcpy(near,o->center_radius,16);near[3]=1;focus28_positions(m,near);}
   /* Same actual actor retires through its real typed owner. */
   stage="new class typed retirement";
   if(o->actor)D28_CALL(ssx3_grid_actor_retire(o->actor));D28_CHECK(!o->actor);
   stage="new class BASIC reuse";
   D28_CALL(danger28_command(f,3,o,0,0,0));D28_CHECK(o->actor&&o->actor->source_class==1);
   D28_CALL(danger28_command(f,101,o,1000000.0f,0.01f,0));D28_CHECK(d->count==1);
   D28_CALL(danger28_command(f,102,o,0,0,0));D28_CHECK(!d->count);
  }
 }
 /* Source 15EAE2/15EDD4 typed constructor, using the original loaded
  * BAM8 node selectors and Source parameter values from the existing rail
  * component. No VM native49/70 wrapper is claimed here. */
 for(unsigned k=0;k<2;k++){
  stage="real rail constructor";
  D28_CALL(ssx3_grid_actor_retire(o->actor));D28_CHECK(!o->actor);
  struct ssx3_grid_script_actor_services const *services=f->world_scripts.actor_services;
  D28_CHECK(services&&services->process&&services->actors&&services->scene&&services->render);
  struct ssx3_player_rail_parameters v={0};for(unsigned j=0;j<8;j++)v.node_object[j]=v.node_part[j]=-1;
  v.node_object[0]=0x8e308;v.node_object[1]=0x2fe08;v.node_object[2]=0x08408;v.flags=1;
  {float controls[3]={0.5f,0.5f,1.0f};memcpy(v.controls,controls,sizeof controls);}
  struct ssx3_player_rail *rail=NULL;int created=0;
  D28_CALL(ssx3_player_rail_construct_from_script(&rail,&created,w,services->object_pool,services->scene,o,&services->process->rail,
    services->actors,services->render,k?SSX3_PLAYER_SPRING_RAIL:SSX3_PLAYER_FLOAT_RAIL,&v));
  D28_CHECK(created&&rail&&o->actor&&o->actor->source_class==20+k);
  D28_CALL(danger28_command(f,101,o,1000000.0f,0.01f,0));D28_CHECK(!d->count&&!d->registration_error);
  stage="real rail retirement and BASIC reuse";
  D28_CALL(ssx3_grid_actor_retire(o->actor));D28_CHECK(!o->actor);
  D28_CALL(danger28_command(f,3,o,0,0,0));D28_CHECK(o->actor&&o->actor->source_class==1);
  D28_CALL(danger28_command(f,101,o,1000000.0f,0.01f,0));D28_CHECK(d->count==1);
  D28_CALL(danger28_command(f,102,o,0,0,0));D28_CHECK(!d->count);
 }
 /* Native25 can create class13 only when the real object has no actor and
  * the real player is in its proximity region. Keep that actual movement
  * reversible even when construction or retirement fails. */
 current_class=13;stage="particle class13 real proximity and constructor";
 D28_CALL(ssx3_grid_actor_retire(o->actor));D28_CHECK(!o->actor);
 memcpy(old_player,p->motion.position_990,sizeof old_player);
 {float delta[4];for(unsigned j=0;j<3;j++)delta[j]=o->draw.lighting_subject.transform[12+j]-p->motion.position[j];delta[3]=0;
  D28_CALL(ssx3_player_motion_displace(&p->motion,delta));moved=1;}
 {struct ssx3_wscript_vm_argument arg={0};struct ssx3_world_map_value result={0};
  arg.slot=54;arg.value.type=1;arg.value.value.bits=o->draw.lighting_subject.handle;
  e=ssx3_wscript_invoke_native(&f->world_scripts,25,&arg,1,&result);
  ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});if(e)goto out;}
 D28_CHECK(o->actor&&o->actor->source_class==13);
 D28_CALL(danger28_command(f,101,o,1000000.0f,0.01f,0));D28_CHECK(!d->count&&!d->registration_error);
 D28_CALL(ssx3_grid_actor_retire(o->actor));D28_CHECK(!o->actor);
 {float delta[4];for(unsigned j=0;j<3;j++)delta[j]=old_player[j]-p->motion.position_990[j];delta[3]=0;
  D28_CALL(ssx3_player_motion_displace(&p->motion,delta));moved=0;}
 D28_CALL(danger28_command(f,3,o,0,0,0));D28_CHECK(o->actor&&o->actor->source_class==1);
 D28_CALL(danger28_command(f,101,o,1000000.0f,0.01f,0));D28_CHECK(d->count==1);
 D28_CALL(danger28_command(f,102,o,0,0,0));D28_CHECK(!d->count);
 tick=m->tick;D28_CALL(manager28_pump_frame(f,&done));D28_CHECK(done&&m->tick==tick+1u);
 fprintf(stderr,"DANGER28_PASS real_contact paused_manager WScript101_104 severity timer actor_position expiry counter timer_countdown classes5_11_13_14_15_17_20_21_22 actual_Focus_exit typed_retirement reuse\n");
 out:
 if(moved){float delta[4];for(unsigned j=0;j<3;j++)delta[j]=old_player[j]-p->motion.position_990[j];delta[3]=0;
  int a=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=a;}
 if(paused)f->game.process->camera.frame_flags=flags;
 if(m->frame.active){int a=ssx3_player_manager_frame_abort(m);if(!e)e=a;}
 if(clone&&!m->frame.active){int a=danger28_command(f,104,clone,0,0,0);if(!e)e=a;
  a=ssx3_grid_dynamic_object_release(pool,&clone,w->spatial_owner);if(!e)e=a;}
 /* Remove live registrations by their real producer before owner retirement. */
 if(!m->frame.active&&o&&o->actor){for(unsigned j=0;j<2;j++){int a=danger28_command(f,104,o,0,0,0);if(a){if(!e)e=a;break;}}
  if(d->count){int a=danger28_command(f,102,o,0,0,0);if(!e)e=a;}}
 if(e)fprintf(stderr,"DANGER28_FAILURE stage=%s error=%d danger_stage=%u manager_stage=%u class=%u actual=%d\n",stage,e,d->frame_stage,m->frame.stage,current_class,o&&o->actor?(int)o->actor->source_class:-1);
#undef D28_CALL
#undef D28_CHECK
 return e;
}
