#include "player/state/script_markers.h"
#include "physics/routes/ai_paths.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

int ssx3_player_script_marker_group_open(struct ssx3_player_script_marker_group *g,const void *data,size_t size)
{
 if(!g||g->selectors||g->count||(!data&&size))return EINVAL;
 size_t count=size/4;if(count>SIZE_MAX/sizeof *g->selectors)return EOVERFLOW;
 int32_t *selectors=count?malloc(count*sizeof *selectors):NULL;
 if(count&&!selectors)return ENOMEM;
 const unsigned char *p=data;
 for(size_t i=0;i<count;i++){
  uint32_t bits=(uint32_t)p[4*i]|(uint32_t)p[4*i+1]<<8|(uint32_t)p[4*i+2]<<16|(uint32_t)p[4*i+3]<<24;
  memcpy(&selectors[i],&bits,sizeof bits);
 }
 g->selectors=selectors;g->count=count;return 0;
}
void ssx3_player_script_marker_group_close(struct ssx3_player_script_marker_group *g)
{if(g){free(g->selectors);*g=(struct ssx3_player_script_marker_group){0};}}
static int index_for(const struct ssx3_player_track_identifiers *ids,uint8_t identifier,size_t *index)
{
 if(!ids||!index)return EINVAL;
 for(size_t i=0;i<50;i++)if(ids->identifier[i]==(int32_t)identifier){*index=i;return 0;}
 /* DF700 returns 50 on no match; F8A80's source write would be outside the
  * actual 50-slot owner. Do not fabricate an in-range destination. */
 return ERANGE;
}
int ssx3_player_script_markers_publish(struct ssx3_player_script_markers *o,
 const struct ssx3_player_track_identifiers *ids,uint8_t id,struct ssx3_player_script_marker_group *group)
{
 if(!o)return EINVAL;size_t index;int error=index_for(ids,id,&index);if(error)return error;
 o->groups[index]=group;return 0;
}
int ssx3_player_script_markers_unpublish(struct ssx3_player_script_markers *o,
 const struct ssx3_player_track_identifiers *ids,uint8_t id)
{
 if(!o)return EINVAL;size_t index;int error=index_for(ids,id,&index);if(error)return error;
 o->groups[index]=NULL;return 0;
}
int ssx3_player_script_markers_select(const struct ssx3_player_script_markers *o,unsigned table,
 const int32_t *course_id,unsigned element,int32_t *selector,int *present)
{
 if(!o||!selector||!present)return EINVAL;*present=0;
 /* F9330 special table 50 reads the live 4FD30 course ID through the
  * authenticated 2D9A20 mapping: 0..21 map to themselves, 22 to 49. */
 if(table==50){if(!course_id)return EINVAL;if(*course_id<0||*course_id>22)return ERANGE;table=*course_id==22?49u:(unsigned)*course_id;}
 if(table>=50)return ERANGE;
 const struct ssx3_player_script_marker_group *g=o->groups[table];if(!g)return 0;
 if(element>=g->count)return ERANGE;
 if(g->selectors[element]==-1)return 0;
 *selector=g->selectors[element];*present=1;return 0;
}
