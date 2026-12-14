#include "frontend/first_state_sound.h"
#include <stdlib.h>
#include <errno.h>
int ssx3_native_first_state_sound_install(struct ssx3_ui_engine *engine,struct ssx3_native_ui_sound_owner **owned,
 struct ssx3_native_game_audio **live_audio,int *error)
{
 if(!engine||!owned||!live_audio||!error||*owned||engine->sound){if(error)*error=EINVAL;return 0;}
 struct ssx3_native_ui_sound_owner *sound=malloc(sizeof *sound);
 if(!sound){engine->sound=NULL;return 1;} /* Original allocation-failure fallback. */
 ssx3_native_ui_sound_construct(sound,live_audio);*owned=sound;engine->sound=&sound->base;return 1;
}
int ssx3_native_first_state_sound_close(struct ssx3_ui_engine *engine,struct ssx3_native_ui_sound_owner **owned,int *error)
{
 if(!engine||!owned||!error){if(error)*error=EINVAL;return 0;}
 if(!*owned)return engine->sound==NULL;
 if(engine->sound!=&(*owned)->base){*error=EBUSY;return 0;}
 engine->sound=NULL;free(*owned);*owned=NULL;return 1;
}
