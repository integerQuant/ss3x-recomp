#include "frontend/scenes/scene_admission.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
enum kind { HEADER, HIERARCHY, INFLUENCE_TABLE, INFLUENCE_DATA,
 MORPH_TABLE, MORPH_DATA, PART_TABLE, INDEX_DATA, MATERIAL_NAMES, VERTEX_DATA };
struct span {uintptr_t begin,end;enum kind kind;};
struct spans {struct span *items;size_t count,capacity;int nomem;};
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static int16_t i16(const unsigned char *p){uint16_t u=u16(p);int16_t v;memcpy(&v,&u,2);return v;}
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int32_t i32(const unsigned char *p){uint32_t u=u32(p);int32_t v;memcpy(&v,&u,4);return v;}
static int add(struct spans *all,const void *base,size_t size,size_t offset,size_t len,enum kind kind)
{
 if(!base||offset>size||len>size-offset)return 0;
 if(!len)return 1;
 uintptr_t b=(uintptr_t)base;
 if(b>UINTPTR_MAX-offset||b+offset>UINTPTR_MAX-len)return 0;
 struct span next={b+offset,b+offset+len,kind};
 for(size_t i=0;i<all->count;i++) {
  struct span old=all->items[i];if(next.begin>=old.end||old.begin>=next.end)continue;
  if(kind!=old.kind)return 0;
  if(kind==MATERIAL_NAMES)continue;
  if(kind==INDEX_DATA && !((next.begin^old.begin)&1u))continue;
  if(kind==INFLUENCE_DATA && !((next.begin^old.begin)&3u))continue;
  if((kind==HIERARCHY && next.begin==old.begin && next.end==old.end) ||
     ((kind==INFLUENCE_DATA||kind==MORPH_DATA)&&next.begin==old.begin))continue;
  return 0;
 }
 if(all->count==all->capacity) {
  size_t cap=all->capacity?all->capacity*2:32;
  if(cap<all->capacity||cap>SIZE_MAX/sizeof *all->items)return 0;
  struct span *v=realloc(all->items,cap*sizeof *v);if(!v){all->nomem=1;return 0;}
  all->items=v;all->capacity=cap;
 }
 all->items[all->count++]=next;return 1;
}
static int mesh(struct spans *ranges,const struct ssx3_menu_mesh_call *call)
{
 if(!call->asset&&!call->backing)return 1;
 unsigned char *b;const unsigned char *h;size_t n;
 if(!ssx3_menu_mesh_call_span(call,&h,&b,&n))return 0;
 int16_t bones=i16(h+0x1aa),morph=i16(h+0x1ac),inf=i16(h+0x1b2),parts=i16(h+0x1b4),vertices=i16(h+0x1bc);
 if(bones<0||morph<0||morph>64||inf<0||parts<0||vertices<0)return 0;
 size_t ho=u32(h+0x24),mo=u32(h+0x2c),io=u32(h+0x34),po=u32(h+0x38),vo=u32(h+0x40);
 if(!add(ranges,h,0x1be,0,0x1be,HEADER)||!add(ranges,b,n,ho,(size_t)bones*80,HIERARCHY)||
    !add(ranges,b,n,mo,(size_t)morph*8,MORPH_TABLE)||!add(ranges,b,n,io,(size_t)inf*12,INFLUENCE_TABLE)||
    !add(ranges,b,n,po,(size_t)parts*24,PART_TABLE)||!add(ranges,b,n,vo,(size_t)vertices*24,VERTEX_DATA))return 0;
 for(int i=0;i<morph;i++){const unsigned char *d=b+mo+(size_t)i*8;int32_t count=i32(d);if(count>0 &&
   ((size_t)count>SIZE_MAX/8||!add(ranges,b,n,u32(d+4),(size_t)count*8,MORPH_DATA)))return 0;}
 for(int i=0;i<inf;i++){const unsigned char *d=b+io+(size_t)i*12;int32_t count=i32(d);if(count<0||count>3||
   (count&&!add(ranges,b,n,u32(d+4),(size_t)count*4,INFLUENCE_DATA)))return 0;}
 for(int i=0;i<parts;i++){
  const unsigned char *d=b+po+(size_t)i*24;int16_t indices=i16(d+8),palette=i16(d+10),material=i16(d+14);
  if(indices<0||palette<0||material<0||u32(d+4)>n||
    !add(ranges,b,n,u32(d),((size_t)indices+(size_t)palette)*2,INDEX_DATA)||
    !add(ranges,b,n,(size_t)material*32,20,MATERIAL_NAMES))return 0;
 }
 return 1;
}
enum ssx3_menu_mesh_scene_result ssx3_menu_mesh_scene_load_admitted(
 struct ssx3_menu_mesh_scene *scene,struct ssx3_renderer *renderer,
 struct ssx3_texture_registry *registry,const int32_t environment[10],const float zero_vector[4],
 struct ssx3_texture_load_outcome *outcome,int32_t *partial_texture)
{
 if(!scene||(!scene->groups&&scene->group_count))return SSX3_MENU_SCENE_INVALID;
 struct spans ranges={0};int ok=1;
 for(size_t g=0;g<scene->group_count&&ok;g++){
  const struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
  if(!group->hierarchy||!group->hierarchy->source_base||group->hierarchy->count>SIZE_MAX/80) {ok=0;break;}
  /* Decode already admitted this actual source span. Include it here so a
   * mesh cannot silently alias the group's hierarchy with another kind. */
  size_t start=group->hierarchy->source_offset,len=group->hierarchy->count*80;
  if(start>SIZE_MAX-len || !add(&ranges,group->hierarchy->source_base,start+len,
                                start,len,HIERARCHY)){ok=0;break;}
  for(size_t p=0;p<4&&ok;p++){
   if(group->pass_count[p]&&!group->passes[p]){ok=0;break;}
   for(size_t i=0;i<group->pass_count[p]&&ok;i++)ok=mesh(&ranges,&group->passes[p][i]);
  }
 }
 free(ranges.items);
 if(!ok)return ranges.nomem?SSX3_MENU_SCENE_NOMEM:SSX3_MENU_SCENE_INVALID;
 return ssx3_menu_mesh_scene_load(scene,renderer,registry,environment,zero_vector,outcome,partial_texture);
}
