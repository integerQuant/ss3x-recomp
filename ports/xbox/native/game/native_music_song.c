#include "native_music_song.h"
#include <stdlib.h>
struct ssx3_native_music_song *ssx3_native_music_song_create(void)
{
 struct ssx3_native_music_song *song=malloc(sizeof *song);if(!song)return NULL;
 /* 102C20 writes the first character, not the unspecified string tails. */
 song->path_data[0]=0;song->music_data[0]=0;song->loop_data[0]=0;
 song->loop_count=0;
 song->beats_per_measure=4;song->measures_per_bar=2;
 song->phrases_per_bank=4;song->beats_per_phrase=8;song->phrase_align=16;
 song->delay_count=0;song->delay_feedback=90;song->delay_time=100;
 song->delay_level=50;song->path_level=100;song->async_level=100;
 song->bpm=120.0f;song->duck_to_loops=1;song->sed_value=-1;
 song->low_pass=65535;song->preview=-1;song->song_big=1;
 return song;
}
void ssx3_native_music_song_destroy(struct ssx3_native_music_song **owner)
{if(owner){free(*owner);*owner=NULL;}}
