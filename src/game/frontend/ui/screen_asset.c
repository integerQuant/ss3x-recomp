#include "frontend/ui/screen_asset.h"
#include "scene/assets/refpack.h"
#include <stdlib.h>
#include <string.h>
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t u32(const unsigned char *p){return (uint32_t)u16(p)|(uint32_t)u16(p+2)<<16;}
void ssx3_ui_screen_asset_close(struct ssx3_ui_screen_asset *o)
{if(o){free(o->owned_expanded);memset(o,0,sizeof *o);}}
enum ssx3_ui_screen_asset_status ssx3_ui_screen_asset_open(struct ssx3_ui_screen_asset *o,
 const void *lui,size_t bytes,uint32_t id)
{
 if(!o||o->nodes||o->owned_expanded||!lui||bytes<16)return SSX3_UI_SCREEN_ASSET_INVALID;
 const unsigned char *base=lui;size_t directory=u32(base+12);
 if(directory>bytes||bytes-directory<4)return SSX3_UI_SCREEN_ASSET_INVALID;
 const unsigned char *table=base+directory;size_t available=bytes-directory,count=u32(table);
 if(count>(available-4)/8)return SSX3_UI_SCREEN_ASSET_INVALID;
 size_t i=0;while(i<count&&u32(table+4+i*8)!=id)i++;
 if(i==count)return SSX3_UI_SCREEN_ASSET_MISSING;
 size_t off=u32(table+8+i*8);if(off>available||available-off<2)return SSX3_UI_SCREEN_ASSET_INVALID;
 const unsigned char *screen=table+off;size_t size=available-off,expanded=0;
 enum ssx3_scene_expand_status status=ssx3_scene_refpack_allocation(screen,size,&expanded);
 if(status==SSX3_SCENE_EXPAND_INVALID)return SSX3_UI_SCREEN_ASSET_INVALID;
 if(status==SSX3_SCENE_EXPAND_OK){
  if(expanded<12)return SSX3_UI_SCREEN_ASSET_INVALID;
  unsigned char *p=malloc(expanded);if(!p)return SSX3_UI_SCREEN_ASSET_NOMEM;
  size_t written=0;status=ssx3_scene_refpack_decode(screen,size,p,expanded,&written);
  if(status!=SSX3_SCENE_EXPAND_OK||written!=expanded){free(p);return SSX3_UI_SCREEN_ASSET_INVALID;}
  o->owned_expanded=p;screen=p;size=expanded;
 }
 if(size<12){ssx3_ui_screen_asset_close(o);return SSX3_UI_SCREEN_ASSET_INVALID;}
 size_t nodes=u32(screen+4),actions=u32(screen+8);
 if(nodes>size||size-nodes<4||actions>size||size-actions<4){ssx3_ui_screen_asset_close(o);return SSX3_UI_SCREEN_ASSET_INVALID;}
 o->nodes=screen+nodes;o->node_bytes=size-nodes;
 o->actions=screen+actions;o->action_bytes=size-actions;
 return SSX3_UI_SCREEN_ASSET_OK;
}
