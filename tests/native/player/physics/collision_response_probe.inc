#include "physics/sound_player_queue.h"
#include "player/speech/speech_listener.h"
#include "physics/sound_player_object.h"
/* find_monitor can retire cells, so inspect only under the real audio actor. */
static int player_collision_response_queue_contains(struct ssx3_native_sound_context *o,
 struct ssx3_grid_object *object,int32_t part,int *found)
{
 int e=ssx3_native_audio_actor_lock(o->inherited.clock.actor);if(e)return e;
 e=ssx3_sound_player_queue_contains_object(o,object,part,found);
 int unlock=ssx3_native_audio_actor_unlock(o->inherited.clock.actor);return e?e:unlock;
}
static int player_collision_response_monitor(struct ssx3_native_sound_context *o,
 struct ssx3_player *p,int32_t handle,int check_fields,int *live)
{
 int e=ssx3_native_audio_actor_lock(o->inherited.clock.actor);if(e)return e;
 struct ssx3_sound_bank_monitor *m=NULL;
 e=ssx3_sound_inherited_find_monitor(&o->inherited,1,handle,&m);
 if(!e){*live=m!=NULL;
  if(check_fields&&(!m||m->bank_slot!=o->inherited.effects.states[2].bank_slot||
     m->attachment_owner||m->attachment!=&m->attachment_storage||
     m->attachment_storage.vector!=m->attachment_storage.values||
     memcmp(m->attachment_storage.values,p->speech_entity->position.vector,16)))e=EIO;
 }
 int unlock=ssx3_native_audio_actor_unlock(o->inherited.clock.actor);return e?e:unlock;
}
/* Invoked at the real BAM4 selected-contact placement, before restoring the
 * Rider. WORLD/MOUNTAIN was loaded through the actual Sound owner. */
static int player_collision_response_positive_sound(struct player_speech_fixture *f,
 struct ssx3_player *p,struct ssx3_grid_object *object,int32_t part)
{
 struct ssx3_native_sound_context *o=f->sound;int e,found=0;
 e=player_collision_response_queue_contains(o,object,part,&found);if(e||found)return e?e:EBUSY;
 e=ssx3_game_view_controller_reset(f->game.views->controllers[0],ssx3_player_manager_tick(f->game.players));
 if(!e)e=ssx3_game_view_update(f->game.views->owned_views[0]);
 int32_t listener=-1;if(!e)e=ssx3_player_speech_listener(f->game.views,p->motion.position,
  f->game.process->player.crash_sound_listener_range,&listener);
 if(!e&&listener<0){fprintf(stderr,"PLAYER_OBJECT_SOUND_POSITIVE no actual listener\n");e=ENODATA;}
 if(!e)e=ssx3_player_collision_frame(p,ssx3_menu_scene_lifetime_scene(p->scene_lifetime),
  &f->reset,f->game.process->player.impact_zero_direction);
 if(e){
  const struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
  fprintf(stderr,"PLAYER_OBJECT_SOUND_POSITIVE camera_or_collision error=%d mode=%d submode=%d hips=%d board=%d poses=%zu scene=%d nearby=%d rider=%d cameras=%u active=%u local=%d op_fault=%d\n",
   e,p->physics.mode,p->physics.submode,p->load_prefix.binding.hips,p->load_prefix.binding.board_root,
   scene?scene->pose_count:0,scene&&scene->bone_transforms!=NULL,p->nearby.scene!=NULL,p->motion.rider!=NULL,
   f->game.views->camera_count,f->game.views->active_count,p->local_human_index,p->rider_sound?p->rider_sound->fault:0);
  return e;
 }
 e=player_collision_response_queue_contains(o,object,part,&found);if(e||!found){fprintf(stderr,"PLAYER_OBJECT_SOUND_POSITIVE queue error=%d found=%d\n",e,found);return e?e:EIO;}
 if(!o->process->world_audio||!o->process->world_audio->published||
    o->process->world_audio->published->current!=object)return EIO;
 /* Inspect the actual queue record produced by collision, including its real
  * monitor and its copied Player position; never insert or complete one here. */
 int32_t handle=-1;uint32_t cap=o->sound_handle_ring.capacity;
 for(uint32_t i=o->sound_handle_ring.read;i!=o->sound_handle_ring.write;i=(i+5u)%cap){
  struct ssx3_sound_queue_word *w=&o->sound_handle_ring.entries[i];
  if(w->object==object&&o->sound_handle_ring.entries[(i+4u)%cap].value==part){
   handle=o->sound_handle_ring.entries[(i+1u)%cap].value;break;
  }
 }
 if(handle<0)return EIO;
 int live=0;e=player_collision_response_monitor(o,p,handle,1,&live);if(e)return e;
 /* Repeated object/part admission must observe the live queue record. */
 uint32_t read=o->sound_handle_ring.read,write=o->sound_handle_ring.write;
 e=ssx3_sound_player_object_collision(p,object,part,&f->reset);if(e)return e;
 if(read!=o->sound_handle_ring.read||write!=o->sound_handle_ring.write)return EIO;
 for(unsigned wait=0;wait<5000;wait++){
  e=player_collision_response_monitor(o,p,handle,0,&live);if(e)return e;
  if(!live)break;
  if(wait==4999)return ETIMEDOUT;
  int native=0;if(!ssx3_native_file_pump_actor(o->files,&native))return native?native:EIO;
  ssx3_process_callbacks_dispatch(o->process->callbacks,0);
  e=atomic_load(&o->process->callbacks->error);if(e)return e;
  struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
 }
 e=ssx3_sound_player_queue_update(o);if(e)return e;
 e=player_collision_response_queue_contains(o,object,part,&found);if(e)return e;
 if(found)return EIO;
 fprintf(stderr,"PLAYER_OBJECT_SOUND actual_BAM4 event=10 MOUNTAIN_bank2 live_queue natural_retirement=1\n");
 return 0;
}
