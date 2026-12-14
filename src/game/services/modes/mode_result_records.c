#include "services/modes/mode_result_records.h"
#include "frontend/riders/character_process.h"
#include "services/modes/game_result.h"
#include "frontend/mountain/map.h"
#include "services/modes/game_mode_selection.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
/* 55320 thresholds at 2F3BC8; 8 source records × 3 signed thresholds. */
static const int16_t thresholds[8][3]={{2500,12000,30000},{3,5,8},{5,8,9},{3,6,10},
 {5,8,10},{5,8,10},{1500,5000,10000},{10,20,100}};
static int32_t as_signed(uint32_t u){int32_t v;memcpy(&v,&u,4);return v;}
static void level_update(struct ssx3_character_settings *s,unsigned type,int32_t value)
{
 unsigned shift=(type%4)*8;uint32_t *word=&s->secondary_counters[type/4];
 int old=(int8_t)(uint8_t)(*word>>shift),level=0;
 for(int i=2;i>=0;i--)if(thresholds[type][i]<=value){level=i+1;break;}
 if(level>old)*word=(*word&~(UINT32_C(255)<<shift))|((uint32_t)level<<shift);
}
static int32_t rounded(float f)
{return as_signed(ssx3_native_pc24_integer_low_word(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(f),0.5f)));}
int ssx3_mode_result_update_records(struct ssx3_character_process *characters,const struct ssx3_frontend_map_catalog *catalog,unsigned player,
 const struct ssx3_game_result *stats,int32_t score,int32_t time)
{
 if(!characters||!catalog||player>=19||characters->active_selections[player]>=6)return EINVAL;
 struct ssx3_game_mode_selection saved={0};ssx3_game_mode_selection_capture(&saved,characters);
 if(saved.session)return 0;
 int32_t profile;if(!ssx3_character_selected_category(characters,player,&profile))return EINVAL;
 if(profile<0||profile>=3)return 0;
 int character=characters->selections[characters->active_selections[player]].character;
 if(character<0||character>=10||saved.course<0||saved.course>22)return ERANGE;
 struct ssx3_character_settings *settings=&characters->profiles[profile][character];
 int32_t course=catalog->course_id[saved.course];if(course==22)course=0;
 if(stats&&saved.event!=12){
  int32_t values[8]={as_signed(stats->knockdowns),as_signed(stats->source_10c),as_signed(stats->source_110),
   as_signed(stats->source_114),as_signed(stats->longest_chain_count),rounded(stats->source_150),rounded(stats->source_14c),rounded(stats->source_144)};
  static const int8_t level_types[8]={3,-1,5,4,7,1,0,2};
  for(unsigned i=0;i<8;i++)if(values[i]>=as_signed(settings->results[i*2])){
   memcpy(&settings->results[i*2],&values[i],4);settings->results[i*2+1]=(uint32_t)course;
   if(level_types[i]>=0)level_update(settings,(unsigned)level_types[i],values[i]);
  }
 }
 if(time>0&&saved.event==0){int32_t old=as_signed(settings->results[16]);if(old==0||time<=old){memcpy(&settings->results[16],&time,4);settings->results[17]=(uint32_t)course;}}
 if(score>0&&(saved.event==1||saved.event==2||saved.event==3||saved.category==6)&&score>=as_signed(settings->results[18])){
  memcpy(&settings->results[18],&score,4);settings->results[19]=(uint32_t)course;level_update(settings,6,score/100);
 }
 if(stats&&as_signed(stats->longest_chain_count)>=as_signed(settings->results[20]))settings->results[20]=stats->longest_chain_count;
 return 0;
}
