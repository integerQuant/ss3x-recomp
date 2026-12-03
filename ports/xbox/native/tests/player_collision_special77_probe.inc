#include "native_world_audio_triggers.h"
/* Explicit 77 is a component input, not an authored collision delivery. The
 * definition, object, GameModule, Player and Sound are all the loaded owners. */
static int player_collision_special77_probe(struct player_speech_fixture *f,
 struct ssx3_grid_object *object)
{
 struct ssx3_native_sound_context *s=f->sound;
 if(!s||!s->process||!s->process->world_audio)return ENODATA;
 struct ssx3_world_audio_process *process=s->process->world_audio;
 const struct ssx3_world_audio_triggers *o=process->published;
 if(!o||!o->definitions_available||o->definition_count<=77||o->definitions[77].kind!=4)return ENODATA;
 int e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
 int prior=0;
 for(unsigned i=0;i<10;i++)if(s->speech.timers[i].active&&s->speech.timers[i].voice==0&&
  s->speech.timers[i].event==0x20c4)prior=1;
 int unlock=ssx3_native_audio_actor_unlock(s->settings.actor);if(unlock)return unlock;
 int32_t effect=-1,instrument=-1;int found=-1;
 e=ssx3_world_audio_collision_resolve(process,s->process,&f->reset,object,77,
  s->process->random,&effect,&instrument,&found);if(e)return e;
 if(found||effect||instrument)return EIO;
 e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
 int mapped=0,pending=0;
 for(unsigned i=0;i<10;i++){
  const struct ssx3_sound_speech_mapping *m=&s->speech.timers[i];
  if(m->active&&m->voice==0&&m->event==0x20c4){
   if(m->entity||m->category!=11||m->parameter||m->completion)e=EIO;
   mapped=1;
  }
 }
 for(unsigned i=0;i<16;i++){
  const struct ssx3_speech_pending_event *p=&s->process->speech_schedule.pending[i];
  if(p->active&&p->request.event_id==UINT32_C(0x010020c4)){
   if(p->request.parameter_count!=3)e=EIO;
   pending=1;
  }
 }
 unlock=ssx3_native_audio_actor_unlock(s->settings.actor);if(!e)e=unlock;
 if(!e)fprintf(stderr,"PLAYER_COLLISION_SPECIAL77 explicit_input real_definition=4 mapping_before=%d mapping_after=%d scheduler_pending=%d\n",prior,mapped,pending);
 return e;
}
