#include "player_focus28_probe.inc"
#include "player_danger28_probe.inc"
#include "player_focus28_metadata_probe.inc"
#include "services/grid_capacity.h"

/* Real group33 resources. Focus actors are exercised before the actual script
 * metadata publication; Danger uses retained material nodes after real detach.
 * This does not qualify populated metadata script callbacks. */
static int manager28_resources(struct player_speech_fixture *f,const char *dir,int metadata)
{
 struct ssx3_grid_world *w=&f->world.parent.grid.world;
 struct ssx3_grid_world_load load={0};int e=0;
 e=player_bam40_load_file(w,&load,33,26,8,dir,1);
 for(unsigned kind=23;kind<=24&&!e;kind++)for(size_t i=0;i<w->categories[8]->count[kind]&&!e;i++)
  e=player_bam40_load_file(w,&load,33,kind,((unsigned)i<<8)|8,dir,1);
 const unsigned kinds[]={0,2,3,8,12};
 for(unsigned k=0;k<5&&!e;k++)for(size_t i=0;i<w->categories[8]->count[kinds[k]]&&!e;i++){
  if(!metadata&&kinds[k]==8&&i==5)continue;
  e=player_bam40_load_file(w,&load,33,kinds[k],((unsigned)i<<8)|8,dir,kinds[k]==3||kinds[k]==8);
 }
 if(!e&&metadata)e=player_bam40_load_file(w,&load,33,16,8,dir,1);
 int c=ssx3_grid_world_load_close(w,&load);return e?e:c?0:EBUSY;
}
static int manager28_clear_objects(struct player_speech_fixture *f)
{
 struct ssx3_gameplay_actor_registry *r=f->game.actor_registry;
 ssx3_grid_actor_change_reset(&r->changes);
 int e=ssx3_grid_actor_process_flush(&r->actors,1);if(e)return e;
 e=ssx3_grid_actor_process_retire_all(&r->actors,1);if(e)return e;
 e=ssx3_grid_actor_process_retire_all(&r->actors,8);if(e)return e;
 for(unsigned i=0;i<2;i++){
  struct ssx3_player *p=f->game.players->humans[i];
  ssx3_player_impact_clear(&p->impact_publication);
  ssx3_player_nearby_close(&p->nearby);
 }
 return 0;
}
static int manager28_reopen_nearby(struct player_speech_fixture *f)
{
 for(unsigned i=0;i<2;i++)if(!f->game.players->humans[i]->nearby.scene){
  int e=ssx3_player_nearby_open(&f->game.players->humans[i]->nearby,&f->world.spatial);if(e)return e;
 }
 return 0;
}
static int manager28_missing_hazard(struct player_speech_fixture *f,const char *dir,struct ssx3_grid_object *o)
{
 struct ssx3_player_manager *m=f->game.players;struct ssx3_danger_manager *d=m->danger;
 struct ssx3_grid_world *w=&f->world.parent.grid.world;
 struct ssx3_gameplay_actor_registry *r=f->game.actor_registry;
 int e=danger28_command(f,101,o,1000000,1,0);if(e)return e;
 e=manager28_clear_objects(f);if(e)return e;
 /* Source logically stops Crowd2D before World retirement. Its renderer
  * material must retain the actual model loan through that interval. */
 struct ssx3_grid_crowd2d *crowd=f->game.crowd2d;
 struct ssx3_renderer *renderer=crowd->renderer;
 struct ssx3_native_sound_process *sound=crowd->sound;
 struct ssx3_game_random *random=crowd->random;
 struct ssx3_native_first_state_process *front=f->game.process->frontend;
 unsigned sound_loans=sound->world_resource_borrowers;
 if(renderer->owner->crowd2d_model_borrowers!=1||!sound_loans)return EIO;
 f->stage="focus28 stopped material retains actual model loan";
 e=ssx3_grid_crowd2d_close(crowd,*front->file_priority);if(e)return e;
 if(renderer->owner->crowd2d_material_active||renderer->owner->crowd2d_model_borrowers!=1||
    sound->world_resource_borrowers!=sound_loans-1u)return EIO;
 e=ssx3_grid_crowd2d_open(crowd,renderer,front->files,*front->file_priority,f->game.process,sound,random);
 if(e!=EBUSY||crowd->initialized||sound->world_resource_borrowers!=sound_loans-1u)return EIO;
 f->stage="danger28 actual resource retirement and absent key";
 if(!ssx3_grid_world_retire_group(w,33))return EBUSY;
 if(renderer->owner->crowd2d_model_borrowers)return EIO;
 e=ssx3_grid_crowd2d_open(crowd,renderer,front->files,*front->file_priority,f->game.process,sound,random);if(e)return e;
 if(!crowd->initialized||!renderer->owner->crowd2d_material_active||sound->world_resource_borrowers!=sound_loans)return EIO;
 fprintf(stderr,"FOCUS28_MATERIAL_LIFETIME_PASS logical_stop live_model_reopen_refusal no_Sound_loan_change actual_model_retirement releases_renderer_loan actual_reopen\n");
 e=manager28_reopen_nearby(f);if(e)return e;
 uint32_t flags=f->game.process->camera.frame_flags,tick=m->tick;
 f->game.process->camera.frame_flags=flags|1u;int done=0;
 e=manager28_pump_frame(f,&done);
 if(e!=ENODATA||done||m->tick!=tick||!m->frame.active||d->frame_stage!=4||
    !w->danger_frame_borrowers||!r->actors.danger_frame_borrowers||!f->game.dynamic_objects->danger_frame_borrowers)
  {f->game.process->camera.frame_flags=flags;return EIO;}
 if(ssx3_grid_actor_process_flush(&r->actors,1)!=EBUSY||
    ssx3_grid_dynamic_object_pool_close(f->game.dynamic_objects)!=EBUSY||ssx3_grid_world_retire_group(w,33))
  {f->game.process->camera.frame_flags=flags;return EIO;}
 int a=ssx3_player_manager_frame_abort(m);
 if(a!=ENODATA||m->frame.active||d->frame_stage||w->danger_frame_borrowers||r->actors.danger_frame_borrowers||f->game.dynamic_objects->danger_frame_borrowers)
  {f->game.process->camera.frame_flags=flags;return EIO;}
 f->stage="danger28 real group reload and same-key registration removal";
 const struct ssx3_grid_descriptor *desc=&f->world.parent.grid.descriptor;
 if(!ssx3_grid_world_open_group(w,33,desc->groups[33].records))e=ENOMEM;
 else e=manager28_resources(f,dir,1);
 if(!e)e=ssx3_wscript_retire_category(&f->world_scripts,8);
 o=!e?w->categories[8]->slots[3][1592].object:NULL;
 if(!e)e=danger28_command(f,102,o,0,0,0);
 if(!e&&(d->count||d->registration_error))e=EIO;
 if(!e)e=manager28_pump_frame(f,&done);
 f->game.process->camera.frame_flags=flags;
 if(!e&&(!done||m->tick!=tick+1u))e=EIO;
 if(!e)fprintf(stderr,"DANGER28_RETIRE_PASS actual_group_unload missing_key_no_tick retained_world_actor_pool abort original_reload same_key_remove frame_reuse\n");
 return e;
}
static int player_focus_danger28_probe(struct player_speech_fixture *f)
{
 const char *dir=ssx3_test_path("SSX3_NATIVE_TEST_BAM8_DIR");if(!dir)return ENODATA;
 struct ssx3_grid_world *w=&f->world.parent.grid.world;
 const struct ssx3_grid_descriptor *d=&f->world.parent.grid.descriptor;
 struct ssx3_grid_actor_change_queue *q=&f->game.actor_registry->changes;
 int e=0,capacity=0,category=0,group=0;
 if(!w->capacity||d->section_count<=8||d->group_count<=33||d->sections[8].group_index!=33||w->categories[8]||w->groups[33].entries)return ENODATA;
 f->stage="manager28 actual BAM8 resource parents";
 e=ssx3_grid_capacity_open_section(w->capacity,8,"BAM8");if(e)goto out;capacity=1;
 if(!ssx3_grid_world_open_category(w,8,d->sections[8].resource_counts)){e=ENOMEM;goto out;}category=1;
 if(!ssx3_grid_world_open_group(w,33,d->groups[33].records)){e=ENOMEM;goto out;}group=1;
 e=manager28_resources(f,dir,0);if(e)goto out;
 struct ssx3_grid_object *a=w->categories[8]->slots[3][1592].object,*b=w->categories[8]->slots[3][2780].object;
 const struct ssx3_grid_basic_parameters basic={-1,1,0,-1,-1,30,0,-1,0,0,0};
 if(!a||!b){e=ENODATA;goto out;}
 e=ssx3_grid_script_create_basic(&f->game.actor_registry->services,a,&basic);if(e)goto out;
 e=ssx3_grid_script_create_basic(&f->game.actor_registry->services,b,&basic);if(e)goto out;
 e=player_focus28_probe(f,a,b);if(e)goto out;
 e=manager28_clear_objects(f);if(e)goto out;
 e=manager28_reopen_nearby(f);if(e)goto out;
 f->stage="danger28 actual metadata publication and detachment";
 {struct ssx3_grid_world_load load={0};e=player_bam40_load_file(w,&load,33,8,0x508,dir,1);
  if(!e)e=player_bam40_load_file(w,&load,33,16,8,dir,1);
  int c=ssx3_grid_world_load_close(w,&load);if(!e&&!c)e=EBUSY;}
 if(e)goto out;
 e=player_focus28_metadata_probe(f);if(e)goto out;
 e=ssx3_wscript_retire_category(&f->world_scripts,8);if(e)goto out;
 if(!a->material||!a->material->definition){e=ENODATA;goto out;}
 e=ssx3_grid_script_create_basic(&f->game.actor_registry->services,a,&basic);if(e)goto out;
 {float near[4];memcpy(near,a->center_radius,16);near[3]=1;focus28_positions(f->game.players,near);}
 e=player_danger28_probe(f,a,a->actor->basic);if(e)goto out;
 e=manager28_missing_hazard(f,dir,a);
 out:
 if(f->game.players->frame.active){int c=ssx3_player_manager_frame_abort(f->game.players);if(f->game.players->frame.active)return c?c:EBUSY;}
 int c=manager28_clear_objects(f);if(!e)e=c;
 if(!c&&group&&!ssx3_grid_world_retire_group(w,33)&&!e)e=EBUSY;
 if(category&&!ssx3_grid_world_close_category(w,8)&&!e)e=EBUSY;
 if(capacity){c=ssx3_grid_capacity_close_section(w->capacity,8);if(!e)e=c;}
 c=manager28_reopen_nearby(f);if(!e)e=c;
 ssx3_grid_actor_change_reset(q);
 for(unsigned i=0;i<2;i++)ssx3_player_publish_focus(f->game.players->humans[i]);
 if(e)fprintf(stderr,"MANAGER28_POPULATED_FAILURE stage=%s error=%d\n",f->stage,e);
 return e;
}
