#include "grid/world/course_progress.h"
#include "player/state/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
/* 9FB20: x87 subtraction/multiplication remain in PC24 registers until the
 * two products have been added and the source result is spilled once. */
static float lateral(const struct ssx3_course_segment *s,const float position[4])
{
 double y=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(position[1],s->origin[1]),s->direction[1]);
 double x=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(position[0],s->origin[0]),s->direction[0]);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(y,x));
}
static int update_one(struct ssx3_course_progress *o,size_t index,const struct ssx3_player *player)
{
 const struct ssx3_course_geometry *g=o->geometry;
 struct ssx3_course_progress_row *row=&o->rows[index];
 if(!g->segments||!g->segment_count)return ENODATA;
 float distance=ssx3_native_original_sub_f32(g->total_distance,player->track.course_remaining);
 if(!row->dirty){
  float difference=ssx3_native_original_sub_f32(distance,row->distance);
  float rate=ssx3_native_original_mul_div_f32(o->progress_rate,27.77777862548828125f,60.0f);
  if(ssx3_native_original_compare_f32(difference,rate)==SSX3_NUM_GREATER)
   distance=ssx3_native_original_add_f32(rate,row->distance);
  else if(ssx3_native_original_compare_f32(ssx3_native_original_negate_f32(rate),difference)==SSX3_NUM_GREATER)
   distance=ssx3_native_original_sub_f32(row->distance,rate);
 }
 enum ssx3_numeric_order positive=ssx3_native_original_compare_f32(distance,0.0f);
 if(positive==SSX3_NUM_LESS||positive==SSX3_NUM_EQUAL){row->segment=0;row->distance=0.0f;}
 else {
  size_t last=g->segment_count-1;enum ssx3_numeric_order final=ssx3_native_original_compare_f32(distance,g->segments[last].distance);
  if(final!=SSX3_NUM_LESS&&final!=SSX3_NUM_UNORDERED){row->segment=(int32_t)last;row->distance=g->total_distance;}
  else {
   int32_t i=row->segment;
   if(i<0||(size_t)i>=g->segment_count)return ENODATA;
   while((size_t)i<g->segment_count&&ssx3_native_original_compare_f32(distance,g->segments[i].distance)!=SSX3_NUM_LESS&&
         ssx3_native_original_compare_f32(distance,g->segments[i].distance)!=SSX3_NUM_UNORDERED)++i;
   if((size_t)i>=g->segment_count)return ERANGE;
   while(i>=0&&ssx3_native_original_compare_f32(distance,g->segments[i].distance)==SSX3_NUM_LESS)--i;
   if(i<0)return ERANGE;
   row->segment=i;row->distance=distance;
  }
 }
 row->lateral=lateral(&g->segments[row->segment],player->motion.position);
 if(row->dirty)row->display_active=0; /* 9FB9D, after lateral evaluation */
 return 0;
}
int ssx3_course_progress_update(struct ssx3_course_progress *o,struct ssx3_player *const *players,size_t count)
{
 if(!o||(!players&&count))return EINVAL;if(!o->geometry)return 0;if(count>6)return EOVERFLOW;
 for(size_t i=0;i<count;i++){
  if(!players[i])return EINVAL;int e=update_one(o,i,players[i]);if(e)return e;o->rows[i].dirty=0;
 }
 o->reset_pending=0;return 0;
}
