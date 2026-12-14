#include "frontend/scenes/mesh_builder.h"
#include "frontend/scenes/mesh_scene.h"
#include "scene/assets/refpack.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static int16_t i16(const unsigned char *p){uint16_t u=u16(p);int16_t v;memcpy(&v,&u,2);return v;}
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static unsigned fold(unsigned c){return c>='A'&&c<='Z'?c+('a'-'A'):c;}
static int same_name(const char *name,const unsigned char *other)
{
 for(size_t i=0;i<16;i++) {
  unsigned a=(unsigned char)name[i],b=other[i];
  if(fold(a)!=fold(b))return 0;
  if(!a)return 1;
 }
 return 0;
}
int ssx3_menu_mesh_builder_insert_pass(struct ssx3_menu_mesh_scene *scene,
 struct ssx3_scene_asset_entry *entry,const char *name,unsigned pass,int8_t selector,int *inserted,int *error)
{
 if(inserted)*inserted=0;
 if(error)*error=0;
 if(!scene||!entry||!name||!inserted||!error||entry->state!=1||!entry->bytes||
    !scene->groups||scene->ready||pass>=4||selector<0||(size_t)selector>=scene->variant_count)
  {if(error)*error=EINVAL;return 0;}
 const unsigned char *src=entry->bytes;size_t size=entry->allocation_size;
 if(size<12){*error=EINVAL;return 0;}
 int16_t count=i16(src+4),table=i16(src+6);size_t payload=u32(src+8);
 if(count<0||table<0||(size_t)table>size||payload>size||
    (size_t)count>(size-(size_t)table)/0x1c0){*error=EINVAL;return 0;}
 const unsigned char *h=NULL;
 for(int i=0;i<count;i++) {
  const unsigned char *candidate=src+(size_t)table+(size_t)i*0x1c0;
  if(!memchr(candidate,0,16)){*error=EINVAL;return 0;}
  if(same_name(name,candidate)){h=candidate;break;}
 }
 if(!h)return 1;
 size_t expanded=u32(h+0x14),offset=u32(h+0x10);
 if(expanded>SIZE_MAX-0x1c0||offset>size-payload){*error=EINVAL;return 0;}
 struct ssx3_scene_backing *backing=ssx3_scene_backing_create(0x1c0+expanded);
 if(!backing){*error=ENOMEM;return 0;}
 unsigned char *copy=ssx3_scene_backing_data(backing);memcpy(copy,h,0x1c0);
 if(expanded) {
  size_t written=0;
  if(ssx3_scene_refpack_decode(src+payload+offset,size-payload-offset,
       copy+0x1c0,expanded,&written)!=SSX3_SCENE_EXPAND_OK||written!=expanded) {
   ssx3_scene_backing_release(&backing);*error=EINVAL;return 0;
  }
 }
 int32_t key=(int8_t)copy[0x1be];size_t g=0;
 while(g<scene->group_count&&scene->groups[g].sort_key!=key)g++;
 struct ssx3_menu_mesh_scene_group fresh={0};
 if(g==scene->group_count) {
  if(g>=scene->group_capacity){ssx3_scene_backing_release(&backing);*error=ENOSPC;return 0;}
  fresh.sort_key=key;fresh.selected_variant=(size_t)selector;
  fresh.canonical_backing=backing;
  fresh.morph_weight_count=i16(copy+0x1ac);
  int16_t bones=i16(copy+0x1aa);
  fresh.hierarchy=calloc(1,sizeof *fresh.hierarchy);
  if(!fresh.hierarchy){ssx3_scene_backing_release(&backing);*error=ENOMEM;return 0;}
  enum ssx3_mesh_hierarchy_result hr=ssx3_mesh_hierarchy_decode(fresh.hierarchy,
      copy+0x1c0,expanded,u32(copy+0x24),bones);
  if(hr!=SSX3_MESH_HIERARCHY_OK){free(fresh.hierarchy);ssx3_scene_backing_release(&backing);*error=hr==SSX3_MESH_HIERARCHY_NOMEM?ENOMEM:EINVAL;return 0;}
  for(size_t p=0;p<4;p++) {
   fresh.passes[p]=calloc(scene->variant_count,sizeof *fresh.passes[p]);
   if(!fresh.passes[p]) {
    while(p)free(fresh.passes[--p]);
    ssx3_mesh_hierarchy_close(fresh.hierarchy);free(fresh.hierarchy);
    ssx3_scene_backing_release(&backing);*error=ENOMEM;return 0;
   }
   fresh.pass_count[p]=scene->variant_count;
  }
 }
 if(scene->mesh_backing_count==scene->mesh_backing_capacity) {
  size_t n=scene->mesh_backing_capacity?scene->mesh_backing_capacity*2:16;
  struct ssx3_scene_backing **v=NULL;
  if(n>=scene->mesh_backing_capacity&&n<=SIZE_MAX/sizeof *v)v=realloc(scene->mesh_backings,n*sizeof *v);
  if(!v) {
   for(size_t p=0;p<4;p++)free(fresh.passes[p]);
   if(fresh.hierarchy){ssx3_mesh_hierarchy_close(fresh.hierarchy);free(fresh.hierarchy);}
   ssx3_scene_backing_release(&backing);*error=ENOMEM;return 0;
  }
  scene->mesh_backings=v;scene->mesh_backing_capacity=n;
 }
 scene->mesh_backings[scene->mesh_backing_count++]=backing;
 if(g==scene->group_count){scene->groups[g]=fresh;scene->group_count++;}
 struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
 group->draw_enabled[pass]=1;group->passes[pass][(size_t)selector].backing=backing;
 *inserted=1;return 1;
}

int ssx3_menu_mesh_builder_insert(struct ssx3_menu_mesh_scene *scene,
 struct ssx3_scene_asset_entry *entry,const char *name,int8_t selector,int *inserted,int *error)
{return ssx3_menu_mesh_builder_insert_pass(scene,entry,name,0,selector,inserted,error);}
