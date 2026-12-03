#include "native_grid_basic_owner.h"
#include "native_grid_class4_controller.h"
#include "native_grid_class4_attachments.h"
#include "native_grid_actor_change_queue.h"
#include "native_grid_metadata_parent.h"
#include "native_player_focus.h"
/* The positions below are explicit Focus component inputs, published by the
 * actual box writer. Paused full frames retain them and advance their own tick. */
static void focus28_positions(struct ssx3_player_manager *m,const float position[4])
{for(unsigned i=0;i<2;i++)ssx3_player_focus_update(m->humans[i]->focus_box,position);}
static int focus28_pause_frame(struct player_speech_fixture *f)
{int done=0;uint32_t tick=f->game.players->tick;int e=manager28_pump_frame(f,&done);return e?e:!done||f->game.players->tick!=tick+1u?EIO:0;}
static int player_focus28_probe(struct player_speech_fixture *f,struct ssx3_grid_object *a,struct ssx3_grid_object *b)
{
 struct ssx3_player_manager *m=f->game.players;struct ssx3_gameplay_actor_registry *registry=f->game.actor_registry;
 struct ssx3_grid_actor_change_queue *q=&registry->changes;
 struct ssx3_grid_script_actor_services *s=&registry->services;
 int e=0,expected=0;uint32_t flags=f->game.process->camera.frame_flags;
 uint32_t tick=m->tick;
 struct ssx3_grid_basic_actor *aa=a->actor?a->actor->basic:NULL,*bb=b->actor?b->actor->basic:NULL;
 if(!aa||!bb||a->draw.lighting_subject.handle>=b->draw.lighting_subject.handle)return ENODATA;
 const struct ssx3_grid_script_controller_parameters ctl={-1,0x0608,3,35,90,0,{1,0,0,0},1,1,0};
 f->stage="focus28 real type2 controllers";
 e=ssx3_grid_script_attach_controller(s,b,&ctl);if(e)goto done;
 e=ssx3_grid_script_attach_controller(s,a,&ctl);if(e)goto done;
 e=ssx3_grid_actor_process_flush(&registry->actors,1);if(e)goto done;
 e=ssx3_grid_actor_process_update(&registry->actors,1,s->world,s->scene,NULL,s->render,0);if(e)goto done;
 e=ssx3_grid_actor_process_update_spatial(&registry->actors,1);if(e)goto done;
 struct ssx3_grid_class4_controller *ac=aa->base.attachments?aa->base.attachments->controller:NULL;
 struct ssx3_grid_class4_controller *bc=bb->base.attachments?bb->base.attachments->controller:NULL;
 if(!ac||!bc||ac->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2||bc->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2){e=EIO;goto done;}
 uint32_t na=ac->activation_count,nb=bc->activation_count;
 const float far[4]={1000000,1000000,1000000,1};float near[4];memcpy(near,a->center_radius,16);near[3]=1;
 f->game.process->camera.frame_flags=flags|1u;
 f->stage="focus28 actual leave enter and retained membership";
 focus28_positions(m,far);e=focus28_pause_frame(f);if(e)goto done;
 if(ac->activation_count!=na-1u||bc->activation_count!=nb-1u){e=EIO;goto done;}
 focus28_positions(m,near);e=focus28_pause_frame(f);if(e)goto done;
 if(ac->activation_count!=na||bc->activation_count!=nb||!(a->spatial.kind&0x100u)||!(b->spatial.kind&0x100u)){e=EIO;goto done;}
 e=focus28_pause_frame(f);if(e)goto done;
 if(ac->activation_count!=na||bc->activation_count!=nb){e=EIO;goto done;}
 /* An actual missing authored path request fails its controller constructor.
  * Source's new-before-old order leaves the earlier live controller owned. */
 f->stage="focus28 callback failure and sorted continuation";
 struct ssx3_grid_script_controller_parameters missing=ctl;missing.path=0x0508;
 expected=ssx3_grid_script_attach_controller(s,b,&missing);
 if(!expected||bb->base.controller_error!=expected){e=EIO;goto done;}
 focus28_positions(m,far);int complete=0;uint32_t before=m->tick;
 e=manager28_pump_frame(f,&complete);
 if(e!=expected||complete||m->tick!=before||m->frame.stage!=5||m->focus->frame.stage!=1||
    m->focus->frame.removed_count<2||m->focus->frame.index==0||ac->activation_count!=na-1u||bc->activation_count!=nb||
    q->update_failure!=expected||!a->query_readers||!b->query_readers){e=EIO;goto done;}
 if(ssx3_native_gameplay_close_actor_registry(&f->game)!=EBUSY||ssx3_native_gameplay_close_views(&f->game)!=EBUSY||
    ssx3_player_manager_transition_reset(m,f->sound->process->services)!=EBUSY){e=EIO;goto done;}
 if(ssx3_player_manager_frame_abort(m)!=expected||m->frame.active||m->focus->frame.stage||q->update_failure!=expected){e=EIO;goto done;}
 e=0;
 fprintf(stderr,"FOCUS28_PASS actual_BAM_objects type2_leave_enter no_duplicate_callbacks sorted_error retained_old_objects no_tick abort real_reset_required explicit_box_inputs\n");
 done:
 f->game.process->camera.frame_flags=flags;
 if(m->frame.active){int c=ssx3_player_manager_frame_abort(m);if(m->frame.active)return c?c:EBUSY;}
 /* The actual queue reset is required after its latched callback failure. */
 ssx3_grid_actor_change_reset(q);
 for(unsigned i=0;i<2;i++)ssx3_player_publish_focus(m->humans[i]);
 if(e)fprintf(stderr,"FOCUS28_FAILURE stage=%s error=%d expected=%d tick=%u start=%u\n",f->stage,e,expected,m->tick,tick);
 return e;
}
