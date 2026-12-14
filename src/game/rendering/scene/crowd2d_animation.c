#include "rendering/scene/crowd2d_animation.h"
#include "rendering/textures/texture_registry.h"
#include "rendering/textures/texture_table.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

/* Original 30183C/301840: one sequence, sixteen five-byte frame names.
 * 301910 is {sequence 0, mode 4, transition 3}; 369450 is initially zero.
 * With the actual 140210 initial sequence 0, 140250 stays in that sequence
 * and mode 4 wraps the frame after fifteen. */
int ssx3_crowd2d_animation_open(struct ssx3_crowd2d_animation *a,
 struct ssx3_renderer *renderer,struct ssx3_native_file_channel *files,int priority,int32_t tick)
{
 if(!a||!renderer||!files||a->initialized)return EINVAL;
 memset(a,0,sizeof *a);a->renderer=renderer;a->files=files;a->initialized=1;
 for(unsigned i=0;i<16;i++)a->texture[i]=-1;
 if(!ssx3_ui_xsh_file_load(&a->archive,files,"data/textures/crwd.xsh",priority))
  return a->archive.result.native_error?a->archive.result.native_error:EIO;
 struct ssx3_owned_texture_collection collection={0};
 enum ssx3_texture_collection_status status=ssx3_texture_collection_decode(&collection,a->archive.bytes,a->archive.size);
 if(status!=SSX3_TEXTURE_COLLECTION_OK)return status==SSX3_TEXTURE_COLLECTION_NOMEM?ENOMEM:EINVAL;
 int error=0;
 for(unsigned i=0;i<16;i++){
  char name[5];snprintf(name,sizeof name,"an%02u",i);
  const struct ssx3_named_texture_asset *asset=NULL;
  for(size_t j=0;j<collection.collection.count;j++)
   if(!strcmp(collection.collection.assets[j].name,name)){asset=&collection.collection.assets[j];break;}
  if(!asset){error=ENODATA;break;}
  struct ssx3_texture_load_outcome outcome={0};
  if(!ssx3_renderer_texture_load_packed(renderer,-1,SSX3_TEXTURE_SOURCE_OWNED,
       asset->packed_image,asset->packed_bytes,&a->texture[i],&outcome)){
   error=outcome.service.native_error?outcome.service.native_error:EIO;break;
  }
 }
 ssx3_texture_collection_close(&collection);
 if(error)return error;
 a->frame=0;a->previous_tick=tick;a->interval=3;a->opened=1;return 0;
}
int ssx3_crowd2d_animation_tick(struct ssx3_crowd2d_animation *a,int32_t tick)
{
 if(!a||!a->opened)return EINVAL;
 /* Source signed subtraction wraps at 32 bits, and advances at most once. */
 uint32_t bits=(uint32_t)tick-(uint32_t)a->previous_tick;int32_t elapsed;
 memcpy(&elapsed,&bits,sizeof elapsed);
 if(elapsed>=a->interval){a->previous_tick=tick;a->frame=(a->frame+1)%16;}
 return 0;
}
int ssx3_crowd2d_animation_texture(const struct ssx3_crowd2d_animation *a,int32_t *out)
{if(!a||!a->opened||!out)return EINVAL;*out=a->texture[a->frame];return 0;}
int ssx3_crowd2d_animation_close(struct ssx3_crowd2d_animation *a,int priority)
{
 if(!a)return EINVAL;if(!a->initialized)return 0;
 for(unsigned i=0;i<16;i++)if(a->texture[i]>=0){
  int error=0;if(!ssx3_renderer_texture_remove_on_source(a->renderer,(unsigned)a->texture[i],&error))return error?error:EIO;
  a->texture[i]=-1;
 }
 if(!ssx3_ui_file_close(&a->archive,a->files,priority))
  return a->archive.result.native_error?a->archive.result.native_error:EIO;
 memset(a,0,sizeof *a);return 0;
}
