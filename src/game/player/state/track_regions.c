#include "player/state/track_regions.h"
#include "physics/routes/track_data.h"
#include "services/numeric/renderer_numeric.h"
size_t ssx3_player_track_enumerate_regions(const struct ssx3_player_track_path *p,float begin,float end,struct ssx3_player_track_region out[12])
{
 if(ssx3_native_original_compare_f32(end,begin)==SSX3_NUM_LESS)return 0;
 size_t n=0;
 for(size_t i=0;i<p->region_count&&n<12;i++){
  const struct ssx3_player_track_region *r=&p->regions[i];
  if(ssx3_native_original_compare_f32(end,r->begin)==SSX3_NUM_LESS)continue;
  if(ssx3_native_original_compare_f32(begin,r->end)==SSX3_NUM_GREATER)continue;
  out[n++]=*r;
 }
 return n;
}

size_t ssx3_player_track_enumerate_course_regions(const struct ssx3_player_track_path *p,float previous,float current,struct ssx3_player_track_region out[12])
{
 float begin=ssx3_native_original_sub_f32(p->length,previous);
 float end=ssx3_native_original_sub_f32(p->length,current);
 return ssx3_player_track_enumerate_regions(p,begin,end,out);
}
int ssx3_player_track_course_crosses_event(const struct ssx3_player_track_path *p,float previous,float current)
{
 float begin=ssx3_native_original_compare_f32(previous,0.0f)==SSX3_NUM_LESS?0.0f:ssx3_native_original_sub_f32(p->length,previous);
 float end=ssx3_native_original_compare_f32(current,0.0f)==SSX3_NUM_LESS?ssx3_player_track_length(p):ssx3_native_original_sub_f32(p->length,current);
 for(size_t i=0;i<p->region_count;i++){
  const struct ssx3_player_track_region *r=&p->regions[i];
  if(ssx3_native_original_compare_f32(end,r->begin)==SSX3_NUM_LESS||
     ssx3_native_original_compare_f32(begin,r->end)==SSX3_NUM_GREATER)continue;
  if(r->kind==20||r->kind==18)return 1;
 }
 return 0;
}
