#include "physics/routes/track_data.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
#include "services/numeric/renderer_numeric.h"

struct reader {const unsigned char *p;size_t n;};
static int word(struct reader *r,uint32_t *out)
{
 if(r->n<4)return EINVAL;
 *out=(uint32_t)r->p[0]|(uint32_t)r->p[1]<<8|(uint32_t)r->p[2]<<16|(uint32_t)r->p[3]<<24;
 r->p+=4;r->n-=4;return 0;
}
static int integer(struct reader *r,int32_t *out)
{uint32_t v;int e=word(r,&v);if(!e)memcpy(out,&v,4);return e;}
static int scalar(struct reader *r,float *out)
{uint32_t v;int e=word(r,&v);if(!e)memcpy(out,&v,4);return e;}
static int vector3(struct reader *r,float out[3])
{for(unsigned i=0;i<3;i++){int e=scalar(r,&out[i]);if(e)return e;}return 0;}
static int count(struct reader *r,size_t element,size_t *out)
{int32_t n;int e=integer(r,&n);if(e)return e;if(n<0||(size_t)n>SIZE_MAX/element)return EOVERFLOW;*out=(size_t)n;return 0;}
static void close_paths(struct ssx3_player_track_path *p,size_t n)
{if(!p)return;for(size_t i=0;i<n;i++){free(p[i].segments);free(p[i].regions);}free(p);}
void ssx3_player_track_data_close(struct ssx3_player_track_data *d)
{if(!d)return;close_paths(d->primary,d->primary_count);close_paths(d->secondary,d->secondary_count);free(d->spawns);memset(d,0,sizeof *d);}
static int read_path(struct reader *r,struct ssx3_player_track_path *p,int primary)
{
 static const int32_t region_ids[21]={-1,0,1,10,11,12,13,14,15,16,17,18,100,101,102,103,110,111,112,113,300};
 size_t attrs;int e=count(r,8,&attrs);if(e)return e;
 p->property=primary?46:0;p->enabled=1;
 for(size_t i=0;i<attrs;i++){
  int32_t id,size;if((e=integer(r,&id))||(e=integer(r,&size)))return e;
  if(size<0||(size_t)size>r->n)return EINVAL;
  if((primary&&(id==100||id==101))||(!primary&&id==0)){
   if(size<4)return EINVAL;struct reader field={r->p,(size_t)size};
   if(primary&&id==100)e=integer(&field,&p->property);
   else if(primary)e=integer(&field,&p->enabled);else e=scalar(&field,&p->length);
   if(e)return e;
  }
  r->p+=(size_t)size;r->n-=(size_t)size;
 }
 if((e=count(r,sizeof *p->segments,&p->segment_count))||(e=count(r,sizeof *p->regions,&p->region_count)))return e;
 if((e=vector3(r,p->origin))||(e=vector3(r,p->vector2))||(e=vector3(r,p->vector3)))return e;
 if(p->segment_count){p->segments=calloc(p->segment_count,sizeof *p->segments);if(!p->segments)return ENOMEM;}
 if(p->region_count){p->regions=calloc(p->region_count,sizeof *p->regions);if(!p->regions)return ENOMEM;}
 for(size_t i=0;i<p->segment_count;i++)if((e=vector3(r,p->segments[i].direction))||(e=scalar(r,&p->segments[i].length)))return e;
 for(size_t i=0;i<p->region_count;i++){
  int32_t id;if((e=integer(r,&id))||(e=integer(r,&p->regions[i].value))||(e=scalar(r,&p->regions[i].begin))||(e=scalar(r,&p->regions[i].end)))return e;
  p->regions[i].kind=0;for(int j=0;j<21;j++)if(region_ids[j]==id){p->regions[i].kind=j;break;}
 }
 return 0;
}
static int paths(struct reader *r,struct ssx3_player_track_path **p,size_t *n,int primary)
{
 int e=count(r,sizeof **p,n);if(e)return e;
 if(*n){*p=calloc(*n,sizeof **p);if(!*p)return ENOMEM;}
 for(size_t i=0;i<*n;i++)if((e=read_path(r,&(*p)[i],primary)))return e;
 return 0;
}
int ssx3_player_track_data_open(struct ssx3_player_track_data *d,const void *bytes,size_t size)
{
 if(!d||(!bytes&&size))return EINVAL;
 if(d->primary||d->secondary||d->spawns)return EBUSY;
 struct ssx3_player_track_data t={0};struct reader r={bytes,size};uint32_t version;int e=word(&r,&version);
 if(!e)e=paths(&r,&t.primary,&t.primary_count,1);
 if(!e)e=paths(&r,&t.secondary,&t.secondary_count,0);
 if(!e)e=count(&r,sizeof t.tuning[0],&t.tuning_count);
 if(!e&&t.tuning_count>6)e=EOVERFLOW;
 for(size_t i=0;!e&&i<t.tuning_count;i++)if((e=scalar(&r,&t.tuning[i].scalar))||(e=integer(&r,&t.tuning[i].value)))break;
 if(!e)e=count(&r,sizeof *t.spawns,&t.spawn_count);
 if(!e&&t.spawn_count){t.spawns=calloc(t.spawn_count,sizeof *t.spawns);if(!t.spawns)e=ENOMEM;}
 for(size_t i=0;!e&&i<t.spawn_count;i++){
  int32_t raw_type,a,b;struct ssx3_player_track_spawn *s=&t.spawns[i];
  if((e=integer(&r,&s->player))||(e=integer(&r,&raw_type))||(e=vector3(&r,s->position))||(e=vector3(&r,s->direction))||(e=integer(&r,&a))||(e=integer(&r,&b)))break;
  s->type=raw_type==-1?0:raw_type==0?1:raw_type==1?2:0;
  if(a<0||(size_t)a>=t.primary_count||b<0||(size_t)b>=t.secondary_count){e=EINVAL;break;}
  s->other_path=&t.primary[a];s->course_path=&t.secondary[b];
 }
 (void)version;
 if(e){ssx3_player_track_data_close(&t);return e;}
 *d=t;return 0;
}
const struct ssx3_player_track_spawn *ssx3_player_track_find(const struct ssx3_player_track_data *d,int32_t type,int32_t player)
{
 if(!d||!d->spawn_count)return NULL;
 for(size_t i=0;i<d->spawn_count;i++)if(d->spawns[i].type==type&&d->spawns[i].player==player)return &d->spawns[i];
 return &d->spawns[0];
}

/* EB7A0 evaluates actual decoded path segments. Both input and accumulated
 * segment distance are source F32 stores; vector operations are SSE. */
int ssx3_player_track_point(const struct ssx3_player_track_path *p,float distance,float out[4],int *within)
{
 if(!p||!out)return EINVAL;
 __m128 position=_mm_set_ps(1.0f,p->origin[2],p->origin[1],p->origin[0]);
 if(within)*within=1;
 for(size_t i=0;i<p->segment_count;i++){
  const struct ssx3_player_track_segment *segment=&p->segments[i];
  enum ssx3_numeric_order comparison=ssx3_native_original_compare_f32(distance,segment->length);
  __m128 direction=_mm_set_ps(0.0f,segment->direction[2],segment->direction[1],segment->direction[0]);
  if(comparison==SSX3_NUM_LESS){
   position=_mm_add_ps(position,_mm_mul_ps(direction,_mm_set1_ps(distance)));
   _mm_storeu_ps(out,position);return 0;
  }
  distance=ssx3_native_original_sub_f32(distance,segment->length);
  position=_mm_add_ps(position,_mm_mul_ps(direction,_mm_set1_ps(segment->length)));
 }
 if(within)*within=0;_mm_storeu_ps(out,position);return 0;
}

/* The two 35630 calls use EB260's planar branch. The cursor is the real
 * retained per-Player path cursor, including its source -1 initial index. */
int ssx3_player_track_nearest_2d(const struct ssx3_player_track_path *p,
 const float point[4],float nearest[4],struct ssx3_player_track_cursor *cursor,
 float *separation,float *travelled)
{
 if(!p||!point||!nearest||!cursor||!separation||!travelled)return EINVAL;
 int cached=cursor->segment>=0;size_t i=cached?(size_t)cursor->segment:0;
 __m128 start=cached?_mm_loadu_ps(cursor->segment_start):_mm_set_ps(1.0f,p->origin[2],p->origin[1],p->origin[0]);
 float base=cached?cursor->travelled:0.0f;
 float limit=cached?ssx3_native_original_add_f32(base,3000.0f):1e37f;
 float best=1e37f,best_distance=0.0f,along=0.0f;
 for(;i<p->segment_count;i++){
  const struct ssx3_player_track_segment *seg=&p->segments[i];
  __m128 direction=_mm_set_ps(0.0f,seg->direction[2],seg->direction[1],seg->direction[0]);
  __m128 difference=_mm_sub_ps(_mm_loadu_ps(point),start);float diff[4];_mm_storeu_ps(diff,difference);
  double y=ssx3_native_pc24_mul_pair_extended(seg->direction[1],diff[1]);
  double x=ssx3_native_pc24_mul_pair_extended(seg->direction[0],diff[0]);
  float projected=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(y,x)),part;
  enum ssx3_numeric_order c=ssx3_native_original_compare_f32(projected,0.0f);
  if(c==SSX3_NUM_LESS)part=0.0f;
  else {c=ssx3_native_original_compare_f32(projected,seg->length);part=c==SSX3_NUM_GREATER?seg->length:projected;}
  __m128 candidate=_mm_add_ps(start,_mm_mul_ps(direction,_mm_set1_ps(part)));
  difference=_mm_sub_ps(_mm_loadu_ps(point),candidate);_mm_storeu_ps(diff,difference);
  y=ssx3_native_pc24_mul_pair_extended(diff[1],diff[1]);
  x=ssx3_native_pc24_mul_pair_extended(diff[0],diff[0]);
  float squared=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(y,x));
  if(ssx3_native_original_compare_f32(squared,best)==SSX3_NUM_LESS){
   best=best_distance=squared;along=ssx3_native_original_add_f32(part,base);
   _mm_storeu_ps(nearest,candidate);_mm_storeu_ps(cursor->segment_start,start);
   cursor->travelled=base;cursor->segment=(int32_t)i;
   if(cached&&ssx3_native_float_equal(part,projected))break;
  }
  if(ssx3_native_original_compare_f32(base,limit)==SSX3_NUM_GREATER)break;
  base=ssx3_native_original_add_f32(seg->length,base);
  start=_mm_add_ps(start,_mm_mul_ps(direction,_mm_set1_ps(seg->length)));
 }
 *separation=ssx3_native_original_sqrt_f32(best_distance);*travelled=along;return 0;
}

/* 35630's path-binding tail, used after a real Player position exists.
 * The owning manager keeps AIPaths live while these pointers are borrowed. */
int ssx3_player_track_attach(struct ssx3_player_track_state *state,
 const struct ssx3_player_track_data *data,int32_t player,const float position[4],float ahead)
{
 if(!state||!data||!position)return EINVAL;
 const struct ssx3_player_track_spawn *spawn=ssx3_player_track_find(data,1,player);
 if(!spawn||!spawn->course_path||!spawn->other_path)return ENODATA;
 state->course_cursor.segment=-1;state->other_cursor.segment=-1;
 state->course_path=spawn->course_path;state->other_path=spawn->other_path;
 float nearest[4]={0.0f,0.0f,0.0f,1.0f},separation=0.0f,along=0.0f;
 int e=ssx3_player_track_nearest_2d(state->course_path,position,nearest,
  &state->course_cursor,&separation,&along);if(e)return e;
 if(ssx3_native_original_compare_f32(along,state->course_path->length)==SSX3_NUM_GREATER)along=0.0f;
 float remaining=ssx3_native_original_sub_f32(state->course_path->length,along);
 state->course_remaining=state->course_remaining_previous=remaining;
 e=ssx3_player_track_nearest_2d(state->other_path,position,state->other_nearest,
  &state->other_cursor,&state->other_separation,&along);if(e)return e;
 state->other_distance=state->other_distance_previous=along;
 return ssx3_player_track_point(state->other_path,ssx3_native_original_add_f32(along,ahead),state->other_ahead,NULL);
}

static float planar_squared(const float d[4])
{
 double y=ssx3_native_pc24_mul_pair_extended(d[1],d[1]);
 double x=ssx3_native_pc24_mul_pair_extended(d[0],d[0]);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(y,x));
}
static float vector_squared(__m128 d)
{
 __m128 q=_mm_mul_ps(d,d);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));
 q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));return _mm_cvtss_f32(q);
}
int ssx3_player_track_nearest(const struct ssx3_player_track_path *p,
 const float point[4],float nearest[4],float *separation,int planar,float *travelled)
{
 if(!p||!point||!nearest||!separation||!travelled)return EINVAL;
 __m128 start=_mm_set_ps(1.0f,p->origin[2],p->origin[1],p->origin[0]);
 float base=0.0f,best=1e37f,along=0.0f,selected_squared=0.0f;
 for(size_t i=0;i<p->segment_count;i++){
  const struct ssx3_player_track_segment *s=&p->segments[i];
  __m128 direction=_mm_set_ps(0.0f,s->direction[2],s->direction[1],s->direction[0]);
  __m128 difference=_mm_sub_ps(_mm_loadu_ps(point),start);float d[4];_mm_storeu_ps(d,difference);
  float projected;
  if(planar){
   double y=ssx3_native_pc24_mul_pair_extended(s->direction[1],d[1]);
   double x=ssx3_native_pc24_mul_pair_extended(s->direction[0],d[0]);
   projected=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(y,x));
  }else{
   __m128 q=_mm_mul_ps(direction,difference);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));
   q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));projected=_mm_cvtss_f32(q);
  }
  float part=projected;
  if(ssx3_native_original_compare_f32(part,0.0f)==SSX3_NUM_LESS)part=0.0f;
  else if(ssx3_native_original_compare_f32(part,s->length)==SSX3_NUM_GREATER)part=s->length;
  __m128 candidate=_mm_add_ps(start,_mm_mul_ps(direction,_mm_set1_ps(part)));
  difference=_mm_sub_ps(_mm_loadu_ps(point),candidate);_mm_storeu_ps(d,difference);
  float squared=planar?planar_squared(d):vector_squared(difference);
  if(ssx3_native_original_compare_f32(squared,best)==SSX3_NUM_LESS){
   best=squared;selected_squared=planar_squared(d);
   along=ssx3_native_original_add_f32(part,base);_mm_storeu_ps(nearest,candidate);
  }
  base=ssx3_native_original_add_f32(s->length,base);
  start=_mm_add_ps(start,_mm_mul_ps(direction,_mm_set1_ps(s->length)));
 }
 *separation=ssx3_native_original_sqrt_f32(selected_squared);*travelled=along;return 0;
}
float ssx3_player_track_length(const struct ssx3_player_track_path *p)
{
 float length=0.0f;size_t i=0;
 for(;i+3<p->segment_count;i+=4){
  double value=ssx3_native_pc24_add_memory_extended(length,p->segments[i].length);
  for(size_t j=1;j<4;j++)value=ssx3_native_pc24_add_memory_extended(value,p->segments[i+j].length);
  length=ssx3_native_pc24_store_extended(value);
 }
 for(;i<p->segment_count;i++)length=ssx3_native_original_add_f32(length,p->segments[i].length);
 return length;
}
int ssx3_player_track_following(const struct ssx3_player_track_path *p,float *distance,float out[4])
{
 if(!p||!distance||!out)return EINVAL;
 float low=ssx3_native_original_add_f32(*distance,50.0f),high=low;
 for(size_t i=0;i<p->region_count;i++){
  const struct ssx3_player_track_region *r=&p->regions[i];
  enum ssx3_numeric_order a=ssx3_native_original_compare_f32(*distance,r->begin);
  enum ssx3_numeric_order b=ssx3_native_original_compare_f32(*distance,r->end);
  /*EAACB/EAAD7 admit unordered region distances as well as endpoints. */
  if(a==SSX3_NUM_LESS||b==SSX3_NUM_GREATER)continue;
  if(r->kind==16){
   a=ssx3_native_original_compare_f32(low,r->end);
   if(a!=SSX3_NUM_GREATER)low=r->end;
  }else if(r->kind==12){
   a=ssx3_native_original_compare_f32(high,r->begin);
   if(a!=SSX3_NUM_LESS)high=r->begin;
  }else if(r->kind==14){
   a=ssx3_native_original_compare_f32(high,r->end);
   if(a!=SSX3_NUM_GREATER)high=r->end;
  }
 }
 *distance=ssx3_native_float_equal(high,*distance)?low:high;
 return ssx3_player_track_point(p,*distance,out,NULL);
}
int ssx3_player_track_direction(const struct ssx3_player_track_path *p,float distance,float out[4])
{
 if(!p||!out)return EINVAL;if(!p->segment_count)return ENODATA;
 size_t i=0;
 for(;i+1<p->segment_count;i++){
  enum ssx3_numeric_order c=ssx3_native_original_compare_f32(distance,p->segments[i].length);
  /* EB5C0 stops on LESS or EQUAL. An unordered input advances. */
  if(c==SSX3_NUM_LESS||c==SSX3_NUM_EQUAL)break;
  distance=ssx3_native_original_sub_f32(distance,p->segments[i].length);
 }
 memcpy(out,p->segments[i].direction,3*sizeof(float));out[3]=0.0f;return 0;
}
/* EB620's box distance is the greatest axial separation, not a Euclidean
 * distance. Keep its original ordered comparisons and tie selection. */
static float box_distance(const struct ssx3_player_track_path *p,const float point[4])
{
 float v[3]={0.0f,0.0f,0.0f};
 for(unsigned i=0;i<3;i++){
  if(ssx3_native_original_compare_f32(point[i],p->vector2[i])==SSX3_NUM_LESS)
   v[i]=ssx3_native_original_sub_f32(p->vector2[i],point[i]);
  else if(ssx3_native_original_compare_f32(point[i],p->vector3[i])==SSX3_NUM_GREATER)
   v[i]=ssx3_native_original_sub_f32(point[i],p->vector3[i]);
 }
 if(ssx3_native_original_compare_f32(v[0],v[1])==SSX3_NUM_GREATER)
  return ssx3_native_original_compare_f32(v[2],v[0])==SSX3_NUM_GREATER?v[2]:v[0];
 return ssx3_native_original_compare_f32(v[2],v[1])==SSX3_NUM_GREATER?v[2]:v[1];
}
static int path_candidates(const struct ssx3_player_track_path *paths,size_t path_count,const float point[4],
 const struct ssx3_player_track_path **out,size_t capacity,size_t *count,uint8_t enabled_only)
{
 if(!paths||!point||!out||!count||!capacity)return EINVAL;*count=0;
 if(!path_count)return 0;
 if(path_count>SIZE_MAX/sizeof(float))return EOVERFLOW;
 float *distances=malloc(path_count*sizeof *distances);if(!distances)return ENOMEM;
 size_t wanted=capacity<path_count?capacity:path_count;
 for(size_t i=0;i<path_count;i++){
  float distance=box_distance(&paths[i],point);
  if(enabled_only&&!paths[i].enabled)distance=1e37f;
  distances[i]=distance;
  if(ssx3_native_float_equal(distance,0.0f)){
   out[(*count)++]=&paths[i];distances[i]=1e37f;
   if(*count==wanted){free(distances);return 0;}
  }
 }
 while(*count<wanted){
  size_t best=0;float distance=distances[0];
  for(size_t i=1;i<path_count;i++)
   if(ssx3_native_original_compare_f32(distances[i],distance)==SSX3_NUM_LESS){best=i;distance=distances[i];}
  out[(*count)++]=&paths[best];distances[best]=1e37f;
 }
 free(distances);return 0;
}
int ssx3_player_track_candidates_filtered(const struct ssx3_player_track_data *d,const float point[4],
 const struct ssx3_player_track_path **out,size_t capacity,size_t *count,uint8_t enabled_only)
{if(!d||!point||!out||!count||!capacity)return EINVAL;if(!d->primary_count){if(!count)return EINVAL;*count=0;return 0;}return path_candidates(d->primary,d->primary_count,point,out,capacity,count,enabled_only);}
/* EB990 uses the distinct secondary table (+10/+14, stride3C). */
int ssx3_player_track_course_candidates(const struct ssx3_player_track_data *d,const float point[4],
 const struct ssx3_player_track_path **out,size_t capacity,size_t *count)
{if(!d||!point||!out||!count||!capacity)return EINVAL;if(!d->secondary_count){if(!count)return EINVAL;*count=0;return 0;}return path_candidates(d->secondary,d->secondary_count,point,out,capacity,count,0);}
int ssx3_player_track_candidates(const struct ssx3_player_track_data *d,const float point[4],
 const struct ssx3_player_track_path **out,size_t capacity,size_t *count)
{return ssx3_player_track_candidates_filtered(d,point,out,capacity,count,1);}
