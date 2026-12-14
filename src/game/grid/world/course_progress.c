#include "grid/world/course_progress.h"
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float scalar(const unsigned char *p)
{uint32_t u=word(p);float f;memcpy(&f,&u,4);return f;}
void ssx3_course_progress_construct(struct ssx3_course_progress *o)
{
 memset(o,0,sizeof *o);o->progress_rate=300.0f;o->lateral_rate=100.0f;
 o->center_fraction=0.5f;o->line_half_width=0x1.5ff856p+2f;
 o->lateral_range=20.0f;o->horizontal_scale=10.0f;o->visible_distance=20.0f;
}
int ssx3_course_geometry_decode(struct ssx3_course_geometry **out,const void *bytes,size_t size)
{
 if(!out||*out||!bytes||size<20)return EINVAL;
 const unsigned char *b=bytes;uint32_t n=word(b),a=word(b+4),m=word(b+8),z=word(b+12);
 if(!n||n>INT32_MAX||a>size||n>(size-a)/20||z>size||m>(size-z)/8)return EINVAL;
 struct ssx3_course_segment *segments=calloc(n,sizeof *segments);if(!segments)return ENOMEM;
 struct ssx3_course_marker *markers=m?calloc(m,sizeof *markers):NULL;
 if(m&&!markers){free(segments);return ENOMEM;}
 for(size_t i=0;i<n;i++){
  const unsigned char *p=b+a+i*20;
  segments[i]=(struct ssx3_course_segment){{scalar(p),scalar(p+4)},{scalar(p+8),scalar(p+12)},scalar(p+16)};
 }
 /* 9FC70 walks this table without a per-access bounds check. Establish
  * its ordered search domain and backing once at record admission. */
 if(!isfinite(scalar(b+16))||!isfinite(segments[0].distance)||segments[0].distance>0.0f){free(segments);free(markers);return EINVAL;}
 for(size_t i=1;i<n;i++)if(!isfinite(segments[i].distance)||segments[i].distance<segments[i-1].distance){free(segments);free(markers);return EINVAL;}
 for(size_t i=0;i<m;i++){
  const unsigned char *p=b+z+i*8;uint32_t raw=word(p);memcpy(&markers[i].kind,&raw,4);markers[i].distance=scalar(p+4);
  /* 9D840 indexes its three real marker-asset entries with this value. */
  if(markers[i].kind<0||markers[i].kind>2){free(segments);free(markers);return EINVAL;}
 }
 struct ssx3_course_geometry *geometry=malloc(sizeof *geometry);
 if(!geometry){free(segments);free(markers);return ENOMEM;}
 *geometry=(struct ssx3_course_geometry){segments,n,markers,m,scalar(b+16)};
 *out=geometry;return 0;
}
void ssx3_course_geometry_close(struct ssx3_course_geometry **slot)
{
 if(!slot||!*slot)return;struct ssx3_course_geometry *g=*slot;*slot=NULL;
 free(g->segments);free(g->markers);free(g);
}
void ssx3_course_progress_publish(struct ssx3_course_progress *o,const struct ssx3_course_geometry *g)
{
 o->geometry=g;memset(o->rows,0,sizeof o->rows);
 for(size_t i=0;i<6;i++)o->rows[i].dirty=1;
 o->reset_pending=1;
}
void ssx3_course_progress_unpublish(struct ssx3_course_progress *o)
{if(o)o->geometry=NULL;}
void ssx3_course_progress_set_enabled(struct ssx3_course_progress *o,uint8_t enabled)
{o->enabled=enabled;}
int ssx3_course_progress_mark_dirty(struct ssx3_course_progress *o,int32_t index)
{if(!o||index<0||index>=6)return EINVAL;o->rows[index].dirty=1;return 0;}
