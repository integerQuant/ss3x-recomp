#include "frontend/ui_sound_owner.h"
/* 82CC0 → 10F8E0. Values are game event IDs, not SDK commands. Out of
 * range follows 82D23's original return; no completion is manufactured. */
static int play(struct ssx3_ui_sound *base,uint32_t selector,int *error)
{
 static const uint8_t game_event[6]={2,1,4,13,3,3};
 struct ssx3_native_ui_sound_owner *sound=(struct ssx3_native_ui_sound_owner *)base;
 if(selector==0||selector>6)return 1;
 return ssx3_native_game_audio_submit_ui_event(*sound->audio,game_event[selector-1],error);
}
void ssx3_native_ui_sound_construct(struct ssx3_native_ui_sound_owner *sound,struct ssx3_native_game_audio **audio)
{sound->base.play=play;sound->audio=audio;}
