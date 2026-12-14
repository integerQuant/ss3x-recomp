#include "services/game/game_services_data.h"
#include "services/modes/game_mode_selection.h"
#include <stdlib.h>
#include "replay/replay_file.h"
struct ssx3_game_save_stream {size_t capacity;uint8_t bytes[];};
size_t ssx3_game_services_data_stream_capacity(const struct ssx3_game_services_data *data)
{return data&&data->save_stream?data->save_stream->capacity:0;}
/* 51470 -> 509D0 -> 509F0 -> virtual +4 -> 509D0. These are
 * value copies between separate, live game-owned selection arrays. */
void ssx3_game_services_selection_construct(struct ssx3_game_services_data *data,struct ssx3_character_process *characters)
{
 for(unsigned i=0;i<6;i++)data->current_selections[i]=characters->selections[i];
 for(unsigned i=0;i<6;i++){
  characters->selections[i].flags|=2u;
  characters->selections[i].values[0]=0;
 }
 for(unsigned i=0;i<6;i++)data->current_selections[i]=characters->selections[i];
}
/* 56160 copies each profile/mode's seven live values, ordered by mode then
 * profile, into the service's independent snapshot. */
void ssx3_game_services_values_construct(struct ssx3_game_services_data *data,const struct ssx3_character_process *characters)
{
 for(unsigned mode=0;mode<10;mode++)for(unsigned profile=0;profile<3;profile++)
  for(unsigned i=0;i<7;i++)data->current_values[profile][mode][i]=characters->profiles[profile][mode].values[i];
}
/* 4C400 copies all 85 six-byte option groups, not merely the 15 reset groups. */
void ssx3_game_services_options_construct(struct ssx3_game_services_data *data,const struct ssx3_character_process *characters)
{
 for(unsigned profile=0;profile<3;profile++)for(unsigned mode=0;mode<10;mode++)
  for(unsigned i=0;i<85;i++)data->current_options[profile][mode][i]=characters->profiles[profile][mode].options[i];
}

int ssx3_game_services_data_initialize(struct ssx3_game_services_data *data,struct ssx3_character_process *characters,unsigned kind)
{
 if(!data||!characters||kind>=14)return 0;
 switch(kind){
 case 0:if(!data->mode_selection)return 0;ssx3_game_mode_selection_capture(data->mode_selection,characters);break;
 case 1:ssx3_game_services_selection_construct(data,characters);break;
 case 3:ssx3_game_services_values_construct(data,characters);break;
 case 5:data->save_status=0;break;
 case 6:ssx3_game_services_options_construct(data,characters);break;
 case 8:ssx3_game_result_transfer_initialize(&data->results);break;
 default:break;
 }
 return 1;
}

void ssx3_game_services_data_snapshot_close(struct ssx3_game_services_data *data)
{
 if(!data)return;free(data->save_snapshot);data->save_snapshot=NULL;
}
int ssx3_game_services_data_stream_open(struct ssx3_game_services_data *data,size_t size,uint8_t **bytes)
{
 if(!data||!bytes)return 0;*bytes=NULL;
 if(!ssx3_replay_payload_valid(size))return 0;
 if(ssx3_game_services_data_stream_capacity(data)!=size){
  struct ssx3_game_save_stream *next=malloc(sizeof *next+size);if(!next)return 0;
  next->capacity=size;free(data->save_stream);data->save_stream=next;
 }
 data->save_status=1;
 data->save_stream_bytes=0;*bytes=data->save_stream->bytes;return 1;
}
void ssx3_game_services_data_stream_close(struct ssx3_game_services_data *data)
{if(!data)return;free(data->save_stream);data->save_stream=NULL;data->save_stream_bytes=0;data->save_status=0;}
struct ssx3_game_save_stream *ssx3_game_services_data_stream_unpublish(struct ssx3_game_services_data *data)
{
 if(!data)return NULL;struct ssx3_game_save_stream *stream=data->save_stream;
 data->save_stream=NULL;data->save_stream_bytes=0;data->save_status=0;return stream;
}

int ssx3_game_services_data_stream_view(struct ssx3_game_services_data *data,const void **bytes,size_t *size)
{if(!data||!bytes||!size||!data->save_stream)return 0;*bytes=data->save_stream->bytes;*size=data->save_stream_bytes;return 1;}
