#include "services/process/game_process_context.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "rendering/renderer/owner.h"
#include "grid/actors/actor_change_queue.h"
#include "grid/actors/disabled_actor.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "player/state/focus.h"
#include "replay/player_focus_replay.h"
#include "replay/player_replay_aux.h"
#include "services/process/process_callbacks.h"
#include "replay/replay_original_actors.h"
#include "gameplay/metrics/metrics.h"
#include "scene/assets/world_resource_slots.h"
#include "scripts/world/vm.h"
#include "grid/objects/basic_owner.h"
#include "grid/objects/basic_variant.h"
#include "grid/class4/activation.h"
#include "grid/class4/attachments.h"
#include "grid/class4/controller.h"
#include "grid/motion/path.h"
#include "grid/actors/actor_process.h"
#include "services/process/actor.h"
#include "grid/objects/object.h"
#include "gameplay/world/game_world_parent.h"
#include "scripts/world/process.h"
#include "player/physics/step_time.h"
#include "grid/actors/actor_timing.h"
#include "grid/actors/actor_restore_plan.h"
#include "replay/grid_basic_replay.h"
#include "grid/actors/script_actor_ops.h"
#include "grid/world/world.h"
#include "scene/patches/model_asset.h"
#include "replay/replay_frames.h"
#include "replay/replay_timing.h"
#include <stdlib.h>
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <math.h>
#include <string.h>

static int basic_activation(unsigned cls,unsigned steps)
{
 struct ssx3_grid_basic_actor one={0};
 struct ssx3_grid_basic_class2 two={.remaining=6.0f};
 struct ssx3_grid_basic_class3 three={.active=1,.rate=3.0f,.upper=1.0f,.stop_at_end=1};
 struct ssx3_grid_basic_actor *a=cls==1?&one:cls==2?&two.basic:&three.basic;
 struct ssx3_grid_actor_change_queue changes={0};
 struct ssx3_grid_actor_process actors={.physics_rate=90,.physics_owner=&actors,.source_actor=ssx3_native_actor_current()};
 if(ssx3_grid_actor_process_initialize(&actors,&changes))return 0;
 actors.buckets[1].active.first=actors.buckets[1].active.last=&a->base.actor;
 struct ssx3_grid_object object={.actor=&a->base.actor};
 struct ssx3_wscript_process script={0};
 a->base.actor.kind=SSX3_GRID_ACTOR_BASIC;a->base.actor.source_class=cls;a->base.actor.bound=1;
 a->base.actor.basic=a;a->base.actor.bucket=1;a->base.actor.process=&actors;a->base.object=&object;a->base.script=&script;
 a->motion=(struct ssx3_grid_basic_motion){.enabled=1,.step=3.0f,.upper=steps>2?200.0f:20.0f};
 int alive=0;struct ssx3_player_step_time time;
 if(ssx3_player_step_time_init(&time,90)||ssx3_grid_actor_physics_legacy_admit(&actors,&actors)||
    ssx3_grid_basic_update_effects(a,&alive)||!alive||a->physics_step_seen||a->physics_script_due||
    a->physics_receipt_count||a->base.position_28!=0.0f||two.remaining!=6.0f||three.progress!=0.0f)return 0;
 a->physics_receipt_borrowed=1;
 if(ssx3_grid_actor_physics_legacy_admit(&actors,&actors)!=EBUSY)return 0;
 a->physics_receipt_borrowed=0;actors.physics_running=1;
 if(ssx3_grid_basic_physics_step(a,&time)||!a->physics_step_seen||!a->physics_script_due||
    ssx3_grid_basic_physics_step(a,&time))return 0;
 if(cls==3){
  if(!a->physics_crossing_due||!three.finished||three.active||three.progress!=1.0f||a->base.position_28!=0.0f)return 0;
 }else if(a->physics_segment_count!=2||a->base.position_28!=4.0f)return 0;
 for(unsigned i=2;i<steps;i++){
  if(ssx3_grid_basic_physics_admit(a)||ssx3_grid_basic_physics_step(a,&time)||
     a->base.position_28!=(i+1)*2.0f||a->physics_segment_count>16)return 0;
 }
 if(steps>16){
  struct ssx3_grid_basic_timing saved={0};
  if(ssx3_grid_basic_timing_capture(a,&saved)||saved.segment_count!=16)return 0;
  struct ssx3_grid_basic_actor split=*a;
  for(unsigned i=0;i<16;i++){
   split.physics_segments[i][0]=i*4.0f;split.physics_segments[i][1]=i*4.0f+1;
  }
  if(ssx3_grid_basic_physics_admit(&split)!=EAGAIN||ssx3_grid_basic_physics_step(&split,&time)!=EAGAIN||
     split.base.position_28!=a->base.position_28||split.physics_segment_count!=16)return 0;
  split.physics_segments[1][0]=2;split.physics_segments[1][1]=1;
  if(ssx3_grid_basic_physics_admit(&split)!=EAGAIN)return 0;
 }
 struct ssx3_grid_metadata_slot slot={0};
 struct ssx3_game_world_parent parent={.metadata={.count=1,.slots=&slot}};
 struct ssx3_game_world_map_process map={.parent=&parent};
 actors.physics_running=0;
 if(ssx3_grid_actor_physics_legacy_admit(&actors,&actors)||ssx3_wscript_bind_map(&script,&map)||ssx3_grid_basic_update_effects(a,&alive)||!alive||
    a->physics_step_seen||a->physics_script_due||a->physics_crossing_due||a->physics_segment_count||
    ssx3_grid_actor_physics_legacy_admit(&actors,&actors)||ssx3_wscript_unbind_map(&script))return 0;
 if(steps>16){
  for(unsigned i=0;i<steps*2;i++)if(!ssx3_grid_basic_crossed(a,(float)i))return 0;
  return !ssx3_grid_basic_crossed(a,steps*2.0f)&&!ssx3_grid_basic_handback(a,1)&&
   a->base.previous_30==0&&a->base.previous_34==steps*2.0f;
 }
 if(cls==3)return a->physics_receipt_count==1&&three.progress==1.0f;
 if(a->physics_receipt_count!=2||!ssx3_grid_basic_crossed(a,3.0f)||(cls==2&&two.remaining!=3.0f))return 0;
 return !ssx3_grid_basic_update_effects(a,&alive)&&alive&&!a->physics_receipt_count&&
        a->base.position_28==4.0f&&(cls!=2||two.remaining==3.0f);
}

static int world_timing_ranges(struct ssx3_grid_basic_actor *wrap)
{
 struct ssx3_grid_basic_timing basic={0};
 if(ssx3_grid_basic_timing_capture(wrap,&basic))return 0;
 basic.script_due=1;basic.segment_count=16;
 for(unsigned i=0;i<16;i++){basic.segments[i][0]=(float)i;basic.segments[i][1]=(float)i+0.5f;}
 float c4[]={-0.0f,-0.25f},c14[]={-0.25f,0.5f,-1.0f},deform[15]={0},floating[12]={0},spring[12]={0};
 deform[14]=-7.5f;floating[7]=1.5f;spring[0]=2.0f;
 struct ssx3_grid_actor_timing rows[]={
  {.bucket=1,.source_class=1,.source_id=0,.basic=&basic},
  {.bucket=1,.source_class=4,.source_id=1,.controller=2,.pose_dirty=1,.motion_rate=90,.values=c4},
  {.bucket=1,.source_class=14,.source_id=2,.contact_rate=90,.values=c14},
  {.bucket=1,.source_class=5,.source_id=3,.contact_rate=90,.nodes=3,.values=deform},
  {.bucket=1,.source_class=20,.source_id=4,.contact_rate=90,.nodes=3,.values=floating},
  {.bucket=1,.source_class=21,.source_id=5,.contact_rate=90,.nodes=3,.values=spring},
  {.bucket=8,.source_class=6,.source_id=0,.has_object=1,.object=42}
 };
 struct ssx3_replay_timing_step step={.epoch=3,.step=17,.world_step=21,.paused_ns=827,.legacy_tick=UINT32_MAX,.roster=1};
 struct ssx3_grid_timing_image image={.epoch=3,.step=17,.world_step=21,.paused_ns=827,.legacy_tick=UINT32_MAX,.roster=1,
  .next_id=6,.next_class6_id=1,.count=sizeof rows/sizeof *rows,.actors=rows},decoded={0};
 void *bytes=NULL,*round=NULL;size_t size=0,n=0;int ok=0;
 rows[3].contact_rate=0;
 if(ssx3_grid_timing_encode(&image,&step,&bytes,&size)!=EILSEQ||bytes)goto done;
 rows[3].contact_rate=90;rows[5].nodes=2;
 if(ssx3_grid_timing_encode(&image,&step,&bytes,&size)!=EILSEQ||bytes)goto done;
 rows[5].nodes=3;rows[2].source_id=1;
 if(ssx3_grid_timing_encode(&image,&step,&bytes,&size)!=EEXIST||bytes)goto done;
 rows[2].source_id=2;basic.receipt_count=18;
 if(ssx3_grid_timing_encode(&image,&step,&bytes,&size)!=EILSEQ||bytes)goto done;
 basic.receipt_count=2;basic.step_seen=0;
 if(ssx3_grid_timing_encode(&image,&step,&bytes,&size)!=EILSEQ||bytes)goto done;
 basic.step_seen=1;
 if(ssx3_grid_timing_encode(&image,&step,&bytes,&size))goto done;
 ++step.world_step;
 if(ssx3_grid_timing_decode(bytes,size,&step,&decoded)!=ESTALE||decoded.actors)goto done;
 --step.world_step;
 if(ssx3_grid_timing_decode(bytes,size-1,&step,&decoded)!=EILSEQ||decoded.actors)goto done;
 if(ssx3_grid_timing_decode(bytes,size,&step,&decoded)||decoded.count!=image.count||
    decoded.actors[3].values[14]!=-7.5f||decoded.actors[4].values[7]!=1.5f||decoded.actors[5].values[0]!=2.0f)goto done;
 if(ssx3_grid_timing_encode(&decoded,&step,&round,&n)||n!=size||memcmp(round,bytes,n))goto done;
 struct ssx3_grid_basic_actor restored={0};
 restored.physics_receipt_borrowed=1;
 if(ssx3_grid_basic_timing_restore(&restored,decoded.actors[0].basic)!=EBUSY||restored.physics_started)goto done;
 restored.physics_receipt_borrowed=0;
 if(ssx3_grid_basic_timing_restore(&restored,decoded.actors[0].basic)||!restored.physics_script_due||
    !restored.physics_step_seen||restored.physics_segment_count!=16||restored.physics_segments[15][1]!=15.5f||
    !ssx3_grid_basic_crossed(&restored,0.2f)||!ssx3_grid_basic_crossed(&restored,1.0f)||
    ssx3_grid_basic_crossed(&restored,0.5f))goto done;
 ok=1;
done:
 free(bytes);free(round);ssx3_grid_timing_close(&decoded);return ok;
}

static int recovery_ranges(const struct ssx3_grid_basic_actor *motion,unsigned cls)
{
 struct ssx3_grid_basic_actor one=*motion;
 struct ssx3_grid_basic_class2 two={.basic=*motion,.remaining=7.5f};
 struct ssx3_grid_basic_class3 three={.basic=*motion,.rate=2.5f,.keep_final=1};
 struct ssx3_grid_basic_actor *a=cls==1?&one:cls==2?&two.basic:&three.basic;
 struct ssx3_grid_world world={0};
 struct ssx3_grid_script_actor_services services={.world=&world};
 struct ssx3_patch_model_asset model={0};
 struct ssx3_grid_object object={.model=&model};
 a->base.object=a->base.actor.object=&object;
 a->base.actor.kind=SSX3_GRID_ACTOR_BASIC;a->base.actor.bound=1;
 a->base.actor.source_class=cls;a->base.actor.source_id=56;
 struct ssx3_replay_frame frame={0},view={0};
 struct ssx3_grid_actor_restore_plan *plan=NULL;
 unsigned char header[8]={1};
 int ok=0;
 if(ssx3_replay_frame_allocate(&frame,256))return 0;
 if(ssx3_grid_basic_replay_write(a,&world,&frame)!=ENOTSUP||frame.bytes)goto done;
 frame.timing=SSX3_FRAME_RECOVERY;
 a->physics_receipt_borrowed=1;
 if(ssx3_grid_basic_replay_write(a,&world,&frame)!=EBUSY||frame.bytes)goto done;
 a->physics_receipt_borrowed=0;
 if(ssx3_replay_frame_write(&frame,header,sizeof header)||ssx3_grid_basic_replay_write(a,&world,&frame))goto done;
 unsigned char *suffix=frame.payload+8+26;
 suffix[17]=18;
 if(ssx3_grid_actor_restore_plan_open(&frame,1,&plan)!=EILSEQ||plan||frame.reference_borrowers)goto done;
 suffix[17]=(unsigned char)a->physics_receipt_count;
 float invalid=INFINITY;memcpy(suffix+41,&invalid,4);
 if(ssx3_grid_actor_restore_plan_open(&frame,1,&plan)!=EILSEQ||plan||frame.reference_borrowers)goto done;
 memcpy(suffix+41,&a->physics_receipt[0][0],4);
 --frame.bytes;
 if(ssx3_grid_actor_restore_plan_open(&frame,1,&plan)!=ENODATA||plan||frame.reference_borrowers)goto done;
 ++frame.bytes;
 if(ssx3_grid_actor_restore_plan_open(&frame,1,&plan)||frame.read_cursor!=frame.payload||
    ssx3_grid_actor_restore_plan_end(plan)!=frame.bytes||ssx3_grid_actor_restore_plan_bind_saved_record(plan,0,&view))goto done;
 struct ssx3_grid_basic_replay_prefix prefix;
 struct ssx3_grid_replay_actor_stage stage={.stage=2};
 struct ssx3_grid_basic_actor restored={0};
 struct ssx3_grid_basic_class2 second={0};
 struct ssx3_grid_basic_class3 third={0};
 struct ssx3_grid_basic_actor *b=cls==1?&restored:cls==2?&second.basic:&third.basic;
 if(ssx3_grid_basic_replay_read_prefix(&prefix,&view)||prefix.type!=cls||prefix.id!=56)goto done;
 b->base.actor.source_class=cls;b->base.object=&object;
 if(ssx3_grid_basic_replay_restore_finish(b,&services,&view,&stage)||stage.stage!=4||view.read_cursor!=view.payload+view.bytes||
    !b->physics_segments_active||b->physics_started||b->physics_receipt_count!=a->physics_receipt_count||
    memcmp(b->physics_receipt,a->physics_receipt,a->physics_receipt_count*sizeof a->physics_receipt[0])||
    !ssx3_grid_basic_crossed(b,0.2f)||!ssx3_grid_basic_crossed(b,1.0f)||ssx3_grid_basic_crossed(b,0.5f)||
    (cls==2&&second.remaining!=two.remaining)||(cls==3&&(third.rate!=three.rate||!third.keep_final)))goto done;
 if(ssx3_replay_frame_close(&view)||ssx3_grid_actor_restore_plan_close(&plan))goto done;
 a->physics_segments_active=a->physics_receipt_count=0;
 if(ssx3_replay_frame_rewind_write(&frame)||ssx3_grid_basic_replay_write(a,&world,&frame))goto done;
 unsigned char original[91];uint32_t bytes=frame.bytes;
 if(bytes!=67u+(cls==2?4u:cls==3?24u:0u))goto done;
 memcpy(original,frame.payload,bytes);
 frame.timing=SSX3_FRAME_STANDARD;
 if(ssx3_replay_frame_rewind_write(&frame)||ssx3_grid_basic_replay_write(a,&world,&frame)||
    bytes!=frame.bytes||memcmp(original,frame.payload,bytes))goto done;
 ok=1;
done:
 if(view.payload&&ssx3_replay_frame_close(&view))ok=0;
 if(plan&&ssx3_grid_actor_restore_plan_close(&plan))ok=0;
 return !ssx3_replay_frame_close(&frame)&&ok;
}
struct replay_import_check {
 struct ssx3_native_actor *actor;
 struct ssx3_native_game_process_context process;
 struct ssx3_native_gameplay_state game;
 struct ssx3_gameplay_world world;
 struct ssx3_render_world render;
 struct ssx3_player_manager players;
 struct ssx3_player player;
 int ok;
};
static int focus_leave_motion(struct ssx3_native_game_process_context *process)
{
 struct ssx3_grid_actor_process actors={.physics_rate=90,.physics_running=1};
 struct ssx3_grid_path path={0};
 struct ssx3_grid_class4_actor actor={0};
 struct ssx3_grid_object object={.actor=&actor.actor};
 struct ssx3_grid_class4_controller c={.kind=SSX3_GRID_CLASS4_CONTROLLER_TYPE2,
  .actor=&actor,.process=process,.path={.path=&path,.total=30.0f},.speed=90.0f};
 struct ssx3_grid_class4_attachments attachments={.controller=&c};
 actor.attachments=&attachments;actor.object=&object;
 actor.actor.kind=SSX3_GRID_ACTOR_CLASS4;actor.actor.class4=&actor;actor.actor.process=&actors;actor.actor.bound=1;
 struct ssx3_player_step_time time;
 int handled=0,changed=0;
 if(ssx3_player_step_time_init(&time,90)||ssx3_grid_class4_object_enter(&actor,&object,&handled)||!handled||
    ssx3_grid_class4_object_leave(&actor,&object,&handled)||!handled||c.activation_count)return 0;
 for(unsigned i=0;i<2;i++){
  if(ssx3_grid_type2_motion_admit(&actor.actor,&c)||ssx3_grid_class4_controller_update_time(&c,&time,&changed)||
     changed||c.distance!=(float)(i+1)||c.activation_count)return 0;
 }
 if(ssx3_grid_class4_controller_update_effects(&c,&changed)||changed||c.distance!=2.0f||
    ssx3_grid_class4_object_leave(&actor,&object,&handled)||!handled||c.activation_count!=UINT32_MAX||
    ssx3_grid_type2_motion_admit(&actor.actor,&c))return 0;
 if(ssx3_grid_class4_object_enter(&actor,&object,&handled)||!handled||c.activation_count)return 0;
 actor.actor.retire_pending=1;
 if(ssx3_grid_type2_motion_admit(&actor.actor,&c)!=EBUSY)return 0;
 actor.actor.retire_pending=0;actor.actor.bound=0;
 if(ssx3_grid_type2_motion_admit(&actor.actor,&c)!=EBUSY)return 0;
 actor.actor.bound=1;c.path.path=NULL;
 return ssx3_grid_type2_motion_admit(&actor.actor,&c)==ENODATA;
}
static int world_actor_batches(struct replay_import_check *c)
{
 struct ssx3_grid_actor_change_queue changes={0};
 struct ssx3_grid_world *w=&c->world.parent.grid.world;
 struct ssx3_scene_spatial_owner *scene=&c->world.spatial;
 struct ssx3_grid_actor_process actors={.source_actor=c->actor,.source_world=w,.source_rail=&c->process.rail};
 struct ssx3_grid_object *objects=calloc(65,sizeof *objects);
 struct ssx3_grid_disabled_actor *slots[65]={0};
 struct ssx3_player_step_time time;
 int done=0,ok=0;
 if(!objects)return 0;
 w->spatial_owner=scene;scene->world_owners=1;c->render.grid_scene=&w->scene;c->render.scene_spatial=scene;
 if(ssx3_grid_actor_process_initialize(&actors,&changes)||ssx3_player_step_time_init(&time,90)||
    ssx3_grid_actor_physics_begin(&actors,&actors,90))goto out;
 for(unsigned n=0;n<=65;n++){
  if(n&&ssx3_grid_disabled_actor_open(&slots[n-1],&actors,&objects[n-1],6))goto out;
  if(n&&n<64)continue;
  if(ssx3_grid_actor_physics_step(&actors,&actors,w,scene,&c->process.rail,&c->render,&time,&done)||
     !done||actors.physics_advanced!=n||actors.physics_failed_index!=SIZE_MAX)goto out;
  for(unsigned i=0;i<n;i++)if(slots[i]->lifetime.references!=1)goto out;
 }
 ok=actors.physics_completed==3;
out:
 if(actors.physics_owner&&(ssx3_grid_actor_physics_end(&actors,&actors,&done)||!done))ok=0;
 for(unsigned i=0;i<65;i++)if(slots[i]&&(ssx3_grid_disabled_actor_close(&slots[i])||objects[i].actor||objects[i].query_readers))ok=0;
 w->spatial_owner=NULL;scene->world_owners=0;c->render.grid_scene=NULL;c->render.scene_spatial=NULL;
 free(objects);return ok;
}
static int focus_recovery(const struct ssx3_grid_script_actor_services *services)
{
 struct ssx3_player_focus_list list;
 struct ssx3_player_focus_box *rider=NULL,script={0};
 struct ssx3_grid_actor_change_queue queue={0};
 struct ssx3_player_focus_replay_restore restore={0};
 struct ssx3_replay_frame frame={0};
 int ok=0,done=0;
 ssx3_player_focus_list_construct(&list);
 script.position[0]=42;
 if(ssx3_grid_actor_change_bind_focus(&queue,&list)||ssx3_player_focus_open(&list,&rider)||
    ssx3_player_focus_register(&list,&script)||ssx3_replay_frame_allocate(&frame,128))goto end;
 if(ssx3_player_focus_replay_write(&list,&queue,&frame)!=ENODATA||frame.bytes)goto end;
 frame.timing=SSX3_FRAME_RECOVERY;list.current=1;
 if(ssx3_player_focus_replay_write(&list,&queue,&frame)!=ENODATA||frame.bytes)goto end;
 list.current=-1;list.enabled=0;
 if(ssx3_player_focus_replay_write(&list,&queue,&frame))goto end;
 list.current=8;list.enabled=1;list.entries[0].registered_published=1;list.entries[1].registered_position[0]=0;
 ssx3_replay_frame_rewind_read(&frame);
 if(ssx3_player_focus_replay_restore(&restore,&list,&queue,services,&frame,&done)||!done||
    frame.read_cursor!=frame.write_cursor||list.current!=-1||list.enabled||list.entries[0].registered_published||
    !list.entries[1].registered_published||memcmp(list.entries[1].registered_position,script.position,16))goto end;
 ok=1;
end:
 if(restore.stage){struct ssx3_sound_cancel_outcome out={0};ssx3_player_focus_replay_abort_continue(&restore,&out);}
 ssx3_grid_actor_change_close(&queue);
 if(ssx3_player_focus_close(&list,&rider)||ssx3_replay_frame_close(&frame))ok=0;
 return ok;
}
static void replay_import_check(void *context)
{
 struct replay_import_check *c=context;
 struct ssx3_replay_frame frame={0},from={0},view={0};struct ssx3_grid_actor_restore_plan *plan=NULL;
 struct ssx3_grid_actor_restore_record record={0};
 struct ssx3_process_callbacks callbacks;ssx3_process_callbacks_init(&callbacks,c->actor);
 struct ssx3_grid_actor_change_queue changes={0};struct ssx3_grid_actor_process actors={.changes=&changes};
 struct ssx3_grid_object object={0};struct ssx3_world_resource_slot slot={.object=&object};
 struct ssx3_world_resource_collection shared={0};shared.slots[3]=&slot;shared.count[3]=1;
 struct ssx3_grid_world *world=&c->world.parent.grid.world;world->shared=&shared;world->world=&c->render;
 struct ssx3_grid_script_actor_services services={.world=world,.actors=&actors,.process=&c->process,.render=&c->render};
 c->process.gameplay=&c->game;c->process.callbacks=&callbacks;c->game.process=&c->process;c->game.world=&c->world;
 if(!focus_recovery(&services)||!focus_leave_motion(&c->process)||!world_actor_batches(c))goto done;
 uint32_t source[]={2,0,22,37,255,0x3500,19,44,255,0xa500,0,0};
 if(ssx3_replay_frame_allocate(&frame,512)||ssx3_replay_frame_bind(&from,(unsigned char *)source,sizeof source)||
    ssx3_replay_original_actors(&c->game,&from,&frame)||!frame.xbox_fade_records||
    frame.bytes!=sizeof source||memcmp(frame.payload,source,sizeof source))goto done;
 struct ssx3_grid_disabled_actor *fade=NULL;
 frame.xbox_fade_records=0;
 if(ssx3_grid_actor_restore_plan_open(&frame,1,&plan)!=ENODATA||plan||frame.reference_borrowers)goto done;
 frame.xbox_fade_records=1;
 if(ssx3_grid_actor_restore_plan_open(&frame,1,&plan)||ssx3_grid_actor_restore_plan_end(plan)!=40||
    ssx3_grid_actor_restore_plan_count(plan)!=2||ssx3_grid_actor_restore_plan_saved_record(plan,1,&record)||
    record.offset!=24||record.source_class!=19||record.source_id!=44||
    ssx3_grid_actor_restore_plan_bind_saved_record(plan,0,&view)||view.bytes!=16||!view.xbox_fade_records)goto done;
 object.draw.lighting_subject.flags=0x80450211u;object.retired=1;
 if(ssx3_grid_fade_replay_restore(&fade,&services,1,&view)!=EBUSY||fade||object.actor||
    object.draw.lighting_subject.flags!=0x80450211u)goto done;
 object.retired=0;ssx3_replay_frame_rewind_read(&view);
 if(ssx3_grid_fade_replay_restore(&fade,&services,1,&view)||fade||object.actor||
    view.read_cursor!=view.payload+16||object.draw.lighting_subject.flags!=0xffff8247u||
    object.spatial.kind!=object.draw.lighting_subject.flags||ssx3_replay_frame_close(&view)||
    ssx3_grid_actor_restore_plan_close(&plan)||frame.reference_borrowers||ssx3_replay_frame_rewind_write(&frame)||
    frame.xbox_fade_records)goto done;
 struct ssx3_rider_metrics metrics={0};
 struct ssx3_wscript_process script={.actor_services=&services};
 c->game.players=&c->players;c->players.player_count=1;c->players.players[0]=&c->player;
 c->player.manager_owner=&c->players;c->player.metrics=&metrics;
 metrics.statistics.source_130=0x89876543u;metrics.statistics.source_134=0x34567891u;
 metrics.filtered_speed=64.25f;
 if(ssx3_player_replay_metrics_write(&frame,&metrics)||frame.bytes!=0x1a4)goto done;
 ssx3_game_result_initialize(&metrics.statistics,0);metrics.filtered_speed=0;
 ssx3_replay_frame_rewind_read(&frame);
 if(metrics.statistics.source_130||metrics.statistics.source_134||ssx3_player_replay_metrics_read(&frame,&metrics)||
    metrics.filtered_speed!=64.25f)goto done;
 for(unsigned i=0;i<4;i++){
  struct ssx3_wscript_vm_argument arg={.slot=0,.value={.type=1,.value.bits=16+(i&1u)}};
  struct ssx3_world_map_value out={0};
  if(ssx3_wscript_invoke_native(&script,i<2?50:79,&arg,1,&out)||out.type!=1||
     out.value.bits!=((i&1u)?0x34567891u:0x89876543u))goto done;
 }
 c->ok=1;
done:
 if(ssx3_replay_frame_close(&view)||ssx3_grid_actor_restore_plan_close(&plan)||
    ssx3_replay_frame_close(&frame)||ssx3_replay_frame_close(&from))c->ok=0;
}
int ssx3_test_basic_motion_receipt(void)
{
 if(!ssx3_native_numeric_thread_init())return 0;
 struct ssx3_native_actor *actor=NULL;int error=0;
 if(!ssx3_native_actor_open(&actor,&error))return 0;
 struct replay_import_check *check=calloc(1,sizeof *check);
 int activated=0;
 if(check){
  check->actor=actor;
  activated=ssx3_native_actor_call(actor,replay_import_check,check,&error)&&check->ok&&basic_activation(1,2)&&basic_activation(2,2)&&basic_activation(3,2)&&basic_activation(1,64);
  free(check);
 }
 if(!ssx3_native_actor_close(&actor,&error)||!activated)return 0;
 struct ssx3_grid_basic_actor a={0};a.physics_segments_active=1;a.physics_receipt_count=2;
 a.physics_receipt[0][0]=1.0f;a.physics_receipt[0][1]=2.0f;
 a.physics_receipt[1][0]=2.0f;a.physics_receipt[1][1]=4.0f;
 if(!ssx3_grid_basic_crossed(&a,1.5f)||!ssx3_grid_basic_crossed(&a,2.5f)||ssx3_grid_basic_crossed(&a,4.0f))return 0;
 float first=0,last=0;int present=0;
 if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)||!present||first!=1.0f||last!=4.0f)return 0;
 a.physics_receipt[0][0]=4.0f;a.physics_receipt[0][1]=2.0f;
 a.physics_receipt[1][0]=2.0f;a.physics_receipt[1][1]=1.0f;
 if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)||!present||first!=4.0f||last!=1.0f||!ssx3_grid_basic_crossed(&a,1.5f)||ssx3_grid_basic_crossed(&a,4.0f))return 0;
 struct ssx3_grid_basic_actor saved=a;
 a.physics_receipt[1][0]=0.5f;a.physics_receipt[1][1]=0.1f;if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)!=ENOTSUP)return 0;
 a=saved;a.physics_receipt[1][1]=3.0f;if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)||!present||first!=2.0f||last!=4.0f)return 0;
 a=saved;a.physics_receipt_count=18;if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)!=ERANGE)return 0;
 a=saved;a.physics_receipt_count=0;if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)||present)return 0;
 a.physics_receipt_count=1;a.physics_receipt[0][0]=3.0f;a.physics_receipt[0][1]=3.0f;
 if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)||!present||first!=3.0f||last!=3.0f||ssx3_grid_basic_crossed(&a,3.0f))return 0;
 a.physics_receipt_count=1;a.physics_receipt[0][0]=0.9f;a.physics_receipt[0][1]=1.1f;
 if(!ssx3_grid_basic_crossed(&a,1.05f)||ssx3_grid_basic_crossed(&a,1.1f))return 0;
 a.physics_receipt[0][0]=1.0f;a.physics_receipt[0][1]=1.2f;
 if(!ssx3_grid_basic_crossed(&a,1.1f)||ssx3_grid_basic_crossed(&a,1.2f))return 0;
 a.physics_receipt_count=2;a.physics_receipt[0][0]=0.8f;a.physics_receipt[0][1]=1.1f;
 a.physics_receipt[1][0]=0.1f;a.physics_receipt[1][1]=0.3f;
 if(!ssx3_grid_basic_crossed(&a,0.2f)||!ssx3_grid_basic_crossed(&a,1.0f)||ssx3_grid_basic_crossed(&a,0.5f)||ssx3_grid_basic_receipt_native(&a,&first,&last,&present)!=ENOTSUP)return 0;
 a.physics_started=a.physics_endpoint_armed=a.physics_step_seen=1;
 struct ssx3_grid_basic_actor wrap=a;
 if(!world_timing_ranges(&wrap))return 0;
 if(ssx3_grid_basic_handback(&a,0)||memcmp(&a,&wrap,sizeof a))return 0;
 if(ssx3_grid_basic_handback(&a,1)||a.physics_started||a.physics_endpoint_armed||a.physics_step_seen||
    !a.physics_segments_active||a.physics_receipt_count!=2||!ssx3_grid_basic_crossed(&a,0.2f)||
    !ssx3_grid_basic_crossed(&a,1.0f)||ssx3_grid_basic_crossed(&a,0.5f))return 0;
 if(!recovery_ranges(&a,1)||!recovery_ranges(&a,2)||!recovery_ranges(&a,3))return 0;
 struct ssx3_grid_basic_actor full=a;
 full.physics_receipt_count=17;
 for(unsigned i=2;i<17;i++)full.physics_receipt[i][0]=full.physics_receipt[i][1]=(float)i;
 if(ssx3_grid_basic_handback(&full,1)||!recovery_ranges(&full,3))return 0;
 if(ssx3_grid_basic_handback(&a,1)||!ssx3_grid_basic_crossed(&a,1.0f))return 0;
 a.physics_receipt_borrowed=1;if(ssx3_grid_basic_handback(&a,1)!=EBUSY)return 0;
 a=wrap;a.physics_segment_count=1;if(ssx3_grid_basic_handback(&a,1)!=EBUSY)return 0;
 a=wrap;a.physics_receipt[1][1]=INFINITY;if(ssx3_grid_basic_handback(&a,1)!=ENOTSUP||!a.physics_started)return 0;
 a=wrap;
 a.physics_receipt[1][0]=1.0f;a.physics_receipt[1][1]=0.7f;
 if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)||!present||first!=1.1f||last!=0.7f||!ssx3_grid_basic_crossed(&a,0.75f))return 0;
 struct ssx3_grid_basic_actor reflection=a;
 if(ssx3_grid_basic_handback(&reflection,1)||reflection.physics_segments_active||reflection.physics_receipt_count||
    reflection.base.previous_30!=1.1f||reflection.base.previous_34!=0.7f)return 0;
 a.physics_receipt[1][0]=a.physics_receipt[1][1]=1.0f;if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)!=ENOTSUP)return 0;
 if(ssx3_grid_basic_handback(&a,1)||!a.physics_segments_active||a.physics_receipt_count!=2||!ssx3_grid_basic_crossed(&a,0.9f))return 0;
 a.physics_receipt_count=1;
 {uint32_t sentinel=UINT32_C(0x501502f9);memcpy(&a.physics_receipt[0][0],&sentinel,4);a.physics_receipt[0][1]=a.physics_receipt[0][0]+4096.0f;
  if(ssx3_grid_basic_crossed(&a,a.physics_receipt[0][0])||ssx3_grid_basic_receipt_native(&a,&first,&last,&present)||present)return 0;}
 return 1;
}
