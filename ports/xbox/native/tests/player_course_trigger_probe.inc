#include "physics/player_course_trigger.h"
#include "physics/player_course_trigger_record.h"
#include "gameplay/game_view_controller.h"
#include "gameplay/game_view_algorithm.h"
/* Real group-2 kind-17 payload, Source 6C780/6C9B0, and actual view owners. */
static int player_course_trigger_probe(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_native_game_action_owner *actions,const char *dir)
{
 const char *stage="views and kind-17 group resource";int e=0,views=0,load_started=0;
 struct ssx3_grid_world *grid=&f->world.parent.grid.world;struct ssx3_grid_world_load load={0};
 struct ssx3_player_course_trigger *owner=&f->game.process->player.course_triggers;
 struct ssx3_scene_region_query *query=f->world.light_regions.slots[0].query;
 float initial[4],delta[4];memcpy(initial,p->motion.position_990,sizeof initial);
 if(!query||!grid->groups||!grid->groups[2].entries)return ENODATA;
 e=player_fixture_open_views(f,actions,0);if(e)goto done;views=1;
 load_started=1;e=player_bam40_load_file(grid,&load,2,17,1,dir,1);if(e)goto done;
 if(owner->record_count!=1||!owner->records[0]||!owner->records[0]->inserted){e=EIO;goto done;}
 struct ssx3_course_trigger_record *record=owner->records[0];
 struct ssx3_game_view_chase_controller *controller=f->game.views->controllers[p->local_human_index];
 if(!controller){e=ENODATA;goto done;}
 stage="live Player entry and camera 42";
 for(unsigned i=0;i<3;i++)delta[i]=record->data.center[i]-p->motion.position[i];delta[3]=0;
 e=ssx3_player_motion_displace(&p->motion,delta);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 e=ssx3_player_course_trigger_update(owner,&f->world,p);if(e)goto done;
 if(!owner->active[p->local_human_index]||owner->event_count[p->local_human_index]!=1||controller->last_added!=0x42){e=EIO;goto done;}
 e=ssx3_game_view_controller_frame(controller,f->game.players->tick,f->game.replay);if(e)goto done;
 struct ssx3_game_view_algorithm_sample sample;
 e=ssx3_game_view_algorithms_pose(controller->algorithms,f->reset.render_world,&sample);if(e)goto done;
 if(!player_dynamic_finite(sample.position,4)||!player_dynamic_finite(sample.target,4)){e=EIO;goto done;}
 stage="actual spatial cache borrow";
 struct ssx3_scene_spatial_box box;memcpy(box.minimum,p->motion.position,16);memcpy(box.maximum,p->motion.position,16);
 if(!ssx3_scene_region_query_update(query,&box)){e=EIO;goto done;}
 int retained=0;for(int32_t i=0;i<query->all_count;i++)if(query->all[i]==&record->item)retained=1;
 if(!retained||record->life.references<2){e=EIO;goto done;}
 stage="real exit and preferred camera restoration";
 float distance=record->data.scale[0];for(unsigned i=1;i<3;i++)if(record->data.scale[i]>distance)distance=record->data.scale[i];
 delta[0]=distance*3.0f+1000.0f;delta[1]=delta[2]=delta[3]=0;
 e=ssx3_player_motion_displace(&p->motion,delta);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 e=ssx3_player_course_trigger_update(owner,&f->world,p);if(e)goto done;
 if(owner->active[p->local_human_index]||owner->event_count[p->local_human_index]||controller->last_added!=controller->selected){e=EIO;goto done;}
 e=ssx3_game_view_controller_frame(controller,f->game.players->tick,f->game.replay);if(e)goto done;
 stage="CC7CA removal and retained cache lifetime";
 e=ssx3_native_gameplay_close_course_triggers(&f->game);if(e)goto done;
 if(!record->life.references||record->item.kind!=4||f->world.course_trigger_borrowers){e=EIO;goto done;}
 uintptr_t retired_item=(uintptr_t)&record->item;
 memcpy(box.minimum,p->motion.position,16);memcpy(box.maximum,p->motion.position,16);
 if(!ssx3_scene_region_query_update(query,&box)){e=EIO;goto done;} /* releases the real old query loan */
 for(int32_t i=0;i<query->all_count;i++)if((uintptr_t)query->all[i]==retired_item){e=EIO;goto done;}
 record=NULL; /* the refresh can have destroyed the formerly retained record */
 stage="real owner reopen and same published resource";
 e=ssx3_native_gameplay_open_course_triggers(&f->game);if(e)goto done;
 struct ssx3_world_resource_slot *slot=&grid->categories[1]->slots[17][0];
 struct ssx3_grid_trigger_resource *resource=slot->object;if(!resource||!resource->bytes){e=ENODATA;goto done;}
 e=ssx3_player_course_trigger_load(owner,&f->world,resource->bytes,resource->size);if(e)goto done;
 if(owner->record_count!=1||!owner->records[0]||!owner->records[0]->inserted){e=EIO;goto done;}
 e=ssx3_native_gameplay_close_course_triggers(&f->game);if(e)goto done;
 e=ssx3_native_gameplay_open_course_triggers(&f->game);if(e)goto done;
 load_started=0;
 done:
 if(owner->constructed&&load_started){int close=ssx3_native_gameplay_close_course_triggers(&f->game);if(!e)e=close;}
 if(!ssx3_grid_world_load_close(grid,&load)&&!e)e=EBUSY;
 for(unsigned i=0;i<4;i++)delta[i]=initial[i]-p->motion.position_990[i];
 {int move=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=move;}
 if(views){int close=ssx3_native_gameplay_close_view_effects(&f->game);if(!close)close=ssx3_native_gameplay_close_views(&f->game);if(!e)e=close;}
 if(e)fprintf(stderr,"PLAYER_COURSE_TRIGGER stage=%s error=%d\n",stage,e);
 else puts("PLAYER_COURSE_TRIGGER_PASS BAM17 enter42 exit4c cache_retire reopen");
 return e;
}
