#include "frontend/equipment_icon.h"
#include "scene/scene_asset_release.h"
#include <errno.h>
#include <string.h>

const char *ssx3_equipment_icon_base(unsigned character)
{
 static const char *const paths[10]={
  "data/char/mobytxx.big|moby_icons.xsh","data/char/kaoritxx.big|kaori_icons.xsh",
  "data/char/allegtxx.big|arielle_icons.xsh","data/char/mactxx.big|mac_icons.xsh",
  "data/char/zoetxx.big|zoe_icons.xsh","data/char/grifftxx.big|grommet_icons.xsh",
  "data/char/elisetxx.big|elise_icons.xsh","data/char/natetxx.big|rocco_icons.xsh",
  "data/char/psymotxx.big|psymon_icons.xsh","data/char/viggotxx.big|deiter_icons.xsh"};
 return character<10?paths[character]:NULL;
}

int ssx3_equipment_icon_path(char *out,size_t capacity,const char *base,const char *item)
{
 if(!out||!capacity||!base||!item)return EINVAL;
 const char *ext=strrchr(base,'.');
 if(!ext||ext<=base)return EINVAL;
 const char *suffix=item;
 while(*suffix&&(*suffix<'0'||*suffix>'9'))++suffix;
 size_t prefix=(size_t)(ext-base)-1, suffix_len=strlen(suffix), ext_len=strlen(ext);
 if(prefix>=capacity||suffix_len>=capacity-prefix||ext_len>=capacity-prefix-suffix_len-1)return ENAMETOOLONG;
 memcpy(out,base,prefix);out[prefix]='_';
 memcpy(out+prefix+1,suffix,suffix_len);memcpy(out+prefix+1+suffix_len,ext,ext_len+1);
 return 0;
}

void ssx3_equipment_icon_init(struct ssx3_equipment_icon *o)
{ memset(o,0,sizeof *o);o->index=-1;o->texture=-1; }

int ssx3_equipment_icon_request(struct ssx3_equipment_icon *o,struct ssx3_scene_asset_manager *m,
 struct ssx3_native_file_channel *channel,struct ssx3_renderer *r,unsigned group,
 const char *path,const int32_t *priority,int *error)
{
 if(!o||!m||!channel||!r||!path||!priority||!error||o->requested){if(error)*error=EINVAL;return 0;}
 o->manager=m;o->renderer=r;o->group=group;
 int ok=ssx3_scene_asset_request(m,channel,group,path,9,0,priority,&o->index,error);
 /* A failed start may already have selected and retained a real slot. */
 o->requested=o->index>=0;
 return ok;
}

int ssx3_equipment_icon_poll(struct ssx3_equipment_icon *o,int *done,int *error)
{
 if(!o||!done||!error||!o->requested||o->index<0||o->index>=256||o->group>=10){if(error)*error=EINVAL;return 0;}
 *done=0;*error=0;
 if(o->first_error){*error=o->first_error;return 0;}
 if(o->upload_attempted){*done=o->upload_ok;return o->upload_ok;}
 struct ssx3_scene_asset_entry *e=&o->manager->groups[o->group][o->index];
 if(e->state==2||e->state==3)return 1;
 if(e->state!=1||!e->bytes||e->allocation_size<24){*error=EIO;return 0;}
 const unsigned char *p=e->bytes;
 size_t offset=(size_t)p[20]|(size_t)p[21]<<8|(size_t)p[22]<<16|(size_t)p[23]<<24;
 if(offset>=e->allocation_size){*error=EINVAL;return 0;}
 o->upload_attempted=1;
 o->upload_ok=ssx3_renderer_texture_load_packed(o->renderer,-1,SSX3_TEXTURE_SOURCE_OWNED,
  p+offset,e->allocation_size-offset,&o->texture,&o->outcome);
 if(!o->upload_ok){*error=o->first_error=EIO;return 0;}
 /* Source releases the use after the upload has consumed the packed bytes. */
 o->release_attempted=1;
 enum ssx3_scene_release released=ssx3_scene_asset_release(o->manager,o->group,(unsigned)o->index);
 if(released==SSX3_SCENE_RELEASE_ERROR){*error=o->first_error=EIO;return 0;}
 *done=1;return 1;
}

int ssx3_equipment_icon_close(struct ssx3_equipment_icon *o,int *error)
{
 if(!o||!error){if(error)*error=EINVAL;return 0;}*error=0;
 if(o->requested&&!o->release_attempted){
  o->release_attempted=1;
  if(ssx3_scene_asset_release(o->manager,o->group,(unsigned)o->index)==SSX3_SCENE_RELEASE_ERROR)o->first_error=EIO;
 }
 if(o->texture>=0&&!ssx3_renderer_texture_remove(o->renderer,(unsigned)o->texture)){*error=EBUSY;return 0;}
 int failure=o->first_error;ssx3_equipment_icon_init(o);*error=failure;return failure==0;
}
