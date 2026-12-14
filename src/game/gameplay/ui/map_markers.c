#include "gameplay/ui/map_markers.h"
#include "gameplay/session/owner.h"
#include "gameplay/course/course.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "rendering/textures/map_textures.h"
#include "physics/routes/ai_paths.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/first_state_context.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static int marker_coordinate(float coordinate,float low,float high,float scale,uint32_t offset,float *out)
{
 double numerator=ssx3_native_pc24_sub_extended(coordinate,low);
 double denominator=ssx3_native_pc24_sub_extended(high,low);
 float fraction=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(numerator,denominator));
 if(ssx3_native_original_compare_f32(fraction,0.0f)==SSX3_NUM_LESS)fraction=-fraction;
 uint32_t value=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(fraction),scale));
 *out=ssx3_native_original_sub_f32(ssx3_native_original_u32_f32(value+offset),5.0f);return 0;
}
static int marker_attach(struct ssx3_gameplay_map_markers *o,struct ssx3_ui_sprite **slot,
 const float position[3],const char *texture,uint32_t mask,uint32_t flags,float size,const float initial[3])
{
 struct ssx3_ui_sprite *sprite=calloc(1,sizeof *sprite);if(!sprite)return ENOMEM;
 ssx3_ui_sprite_construct(sprite,initial);sprite->object.position[0]=position[0];sprite->object.position[1]=position[1];sprite->object.position[2]=position[2];
 sprite->object.parameters[0]=size;sprite->object.parameters[1]=size;sprite->object.parameters[2]=0.0f;
 ssx3_ui_sprite_set_texture(sprite,o->screen->context->engine->textures,ssx3_ui_name_id(texture));
 ssx3_ui_object_set_visible(&sprite->object,0);sprite->object.flags=(sprite->object.flags&~mask)|flags;
 if(!ssx3_ui_screen_append_dynamic(o->screen,&sprite->object)){sprite->object.node_ops->destroy(&sprite->object);free(sprite);return EINVAL;}
 *slot=sprite;return 0;
}
int ssx3_gameplay_map_markers_open(struct ssx3_gameplay_map_markers *o,struct ssx3_native_gameplay_state *g,struct ssx3_ui_screen *screen,const float initial[3])
{
 if(!o||!g||!g->process||!g->process->frontend||!screen||!screen->context||!screen->context->engine||!screen->context->engine->textures||!initial)return EINVAL;
 if(!o->phase){struct ssx3_ai_paths *paths=&g->process->ai_paths;
  if(!paths->initialized||paths->replacing||paths->retiring)return EBUSY;if(paths->world_borrowers==UINT_MAX)return EOVERFLOW;
  ++paths->world_borrowers;o->paths=paths;o->borrowed=1;o->screen=screen;o->pulse=1.0f;o->delta=0.16f;o->phase=1;
 }else if(o->screen!=screen||o->paths!=&g->process->ai_paths)return EBUSY;
 struct ssx3_game_mode_process *mode=&g->process->game_mode;struct ssx3_game_services_owner *services=g->process->frontend->services;
 if(!services||!mode->prepared)return ENODATA;struct ssx3_ui_object *map_pic=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id("MapPic"));
 if(!map_pic)return ENODATA;
 if(o->phase==1){int32_t course=mode->selection.course;if(course<0||course>=23)return ERANGE;o->course=mode->map_catalog.course_id[course];
  if(!g->players||!g->players->players[0])return ENODATA;struct ssx3_course_descriptor descriptor;
  int e=ssx3_game_services_course_descriptor(services,o->course,&descriptor);if(e)return e;float bounds[5];memcpy(bounds,descriptor.tail,sizeof bounds);
  const float *player=g->players->players[0]->motion.position;float position[3];
  marker_coordinate(player[0],bounds[1],bounds[3],356.0f,252,&position[0]);
  marker_coordinate(player[1],bounds[2],bounds[4],266.0f,97,&position[1]);position[2]=map_pic->position[2];
  e=marker_attach(o,&o->location,position,"location",UINT32_C(0x1200),UINT32_C(0xd00),17.0f,initial);if(e)return e;o->phase=2;}
 if(o->phase==2){int e=ssx3_game_services_course_count(services,o->course,&o->count);if(e)return e;if(o->count<0||o->count>8)return ERANGE;o->phase=3;}
 while(o->phase==3&&o->cursor<(unsigned)o->count){unsigned i=o->cursor;int32_t index=(int32_t)i+1;int found=0;
  for(size_t j=0;j<o->paths->data.spawn_count;j++)if(o->paths->data.spawns[j].type==2&&o->paths->data.spawns[j].player==index){found=1;break;}
  if(!found){++o->cursor;continue;}
  const struct ssx3_player_track_spawn *spawn=ssx3_player_track_find(&o->paths->data,2,index);if(!spawn)return ENODATA;
  struct ssx3_course_descriptor descriptor;int e=ssx3_game_services_course_descriptor(services,o->course,&descriptor);if(e)return e;
  float bounds[5];memcpy(bounds,descriptor.tail,sizeof bounds);float position[3];
  marker_coordinate(spawn->position[0],bounds[1],bounds[3],356.0f,252,&position[0]);
  marker_coordinate(spawn->position[1],bounds[2],bounds[4],266.0f,97,&position[1]);position[2]=map_pic->position[2];
  if(!o->visited[i]){e=marker_attach(o,&o->visited[i],position,"dot_visited",UINT32_C(0x1400),UINT32_C(0xb00),18.0f,initial);if(e)return e;memcpy(o->positions[i],position,sizeof position);}else memcpy(position,o->positions[i],sizeof position);
  if(!o->indicator[i]){e=marker_attach(o,&o->indicator[i],position,"indicator",UINT32_C(0x1300),UINT32_C(0xc00),18.0f,initial);if(e)return e;}
  ++o->cursor;
 }
 if(o->phase==3)o->phase=4;return 0;
}
int ssx3_gameplay_map_markers_nearest(struct ssx3_gameplay_map_markers *o,struct ssx3_native_gameplay_state *g,int32_t *out)
{
 if(!o||o->phase!=4||!g||!g->course||!g->players||!g->players->players[0]||!g->process||!g->process->frontend||!out)return EINVAL;
 struct ssx3_game_services_owner *services=g->process->frontend->services;if(!services)return ENODATA;
 float best=10000000.0f;int32_t selected=-1;const float *position=g->players->players[0]->motion.position;
 for(size_t i=0;i<o->paths->data.spawn_count;i++){const struct ssx3_player_track_spawn *spawn=&o->paths->data.spawns[i];if(spawn->type!=2||spawn->player==0)continue;
  struct ssx3_course_descriptor descriptor;int e=ssx3_game_services_course_descriptor(services,g->course->mapping.selection,&descriptor);if(e)return e;
  int32_t limit;memcpy(&limit,&descriptor.tail[0],4);if(descriptor.key!=g->course->mapping.selection||spawn->player>limit)continue;
  float z=ssx3_native_original_sub_f32(spawn->position[2],position[2]);
  float y=ssx3_native_original_sub_f32(spawn->position[1],position[1]);
  float x=ssx3_native_original_sub_f32(spawn->position[0],position[0]);
  double x2=ssx3_native_pc24_mul_pair_extended(x,x),y2=ssx3_native_pc24_mul_pair_extended(y,y),z2=ssx3_native_pc24_mul_pair_extended(z,z);
  float square=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_add_registers(x2,y2),z2));
  float distance=ssx3_native_pc24_store_extended(ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_load_extended(square)));
  if(ssx3_native_original_compare_f32(distance,best)==SSX3_NUM_LESS){best=distance;selected=spawn->player;}
 }
 *out=selected;return 0;
}
int ssx3_gameplay_map_markers_select(struct ssx3_gameplay_map_markers *o,int32_t selected)
{
 if(!o||o->phase!=4||selected<1||selected>8)return EINVAL;
 if(o->location)ssx3_ui_object_set_visible(&o->location->object,1);
 for(int32_t i=0;i<o->count;i++){
  if(o->visited[i])ssx3_ui_object_set_visible(&o->visited[i]->object,i!=selected-1);
  if(o->indicator[i])ssx3_ui_object_set_visible(&o->indicator[i]->object,i==selected-1);
 }
 return 0;
}
int ssx3_gameplay_map_markers_advance(struct ssx3_gameplay_map_markers *o)
{
 if(!o||o->phase!=4)return EINVAL;
 enum ssx3_numeric_order direction=ssx3_native_original_compare_f32(o->delta,0.0f);
 enum ssx3_numeric_order upper=ssx3_native_original_compare_f32(o->pulse,21.5f);
 enum ssx3_numeric_order lower=ssx3_native_original_compare_f32(o->pulse,18.0f);
 if(direction==SSX3_NUM_GREATER){if(upper==SSX3_NUM_GREATER)o->delta=-0.16f;}
 else if(lower==SSX3_NUM_LESS)o->delta=0.16f;
 o->pulse=ssx3_native_original_add_f32(o->pulse,o->delta);
 float shift=ssx3_native_pc24_div_store(ssx3_native_pc24_sub_extended(o->pulse,18.0f),2.0f);
 for(unsigned i=0;i<8;i++)if(o->indicator[i]){struct ssx3_ui_object *v=&o->indicator[i]->object;
  v->position[0]=ssx3_native_original_sub_f32(o->positions[i][0],shift);v->position[1]=ssx3_native_original_sub_f32(o->positions[i][1],shift);v->position[2]=0.0f;
  v->parameters[0]=o->pulse;v->parameters[1]=o->pulse;v->parameters[2]=0.0f;}
 return 0;
}
int ssx3_gameplay_map_markers_close(struct ssx3_gameplay_map_markers *o)
{
 if(!o)return EINVAL;
 if(o->location){ssx3_ui_screen_detach(o->screen,&o->location->object);o->location->object.node_ops->destroy(&o->location->object);free(o->location);o->location=NULL;}
 for(unsigned i=0;i<8;i++){struct ssx3_ui_sprite **slots[2]={&o->visited[i],&o->indicator[i]};
  for(unsigned j=0;j<2;j++)if(*slots[j]){struct ssx3_ui_sprite *sprite=*slots[j];ssx3_ui_screen_detach(o->screen,&sprite->object);
   sprite->object.node_ops->destroy(&sprite->object);free(sprite);*slots[j]=NULL;}}
 if(o->borrowed){if(!o->paths||!o->paths->world_borrowers)return EINVAL;--o->paths->world_borrowers;o->borrowed=0;}
 memset(o,0,sizeof *o);return 0;
}
