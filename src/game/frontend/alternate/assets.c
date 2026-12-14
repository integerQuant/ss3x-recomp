#include "frontend/alternate/assets.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/first_state_context.h"
#include "rendering/renderer/renderer.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
/* Source176430 returns NULL for absent optional dot/backs; an actual native
 * error retains its real file/texture owners for retryable cleanup. */
static int load_xsh(struct ssx3_alt_frontend_assets *o,const char *path,int optional,int all,int32_t *selector)
{
 struct ssx3_native_first_state_process *p=o->process;
 if(!ssx3_ui_xsh_file_load(&o->file,p->files,path,*p->file_priority)){
  if(optional&&o->file.result.status==SSX3_NATIVE_FILE_NOT_FOUND&&!o->file.result.native_error)return 0;
  return o->file.result.native_error?o->file.result.native_error:EIO;
 }
 struct ssx3_owned_texture_collection collection={0};
 enum ssx3_texture_collection_status status=ssx3_texture_collection_decode(&collection,o->file.bytes,o->file.size);
 if(status!=SSX3_TEXTURE_COLLECTION_OK||(!all&&!collection.collection.count)){
  ssx3_texture_collection_close(&collection);return status==SSX3_TEXTURE_COLLECTION_NOMEM?ENOMEM:EINVAL;
 }
 int okay;
 if(all)okay=ssx3_ui_texture_pages_load(&o->backgrounds,p->renderer,&collection.collection);
 else {const struct ssx3_named_texture_asset *asset=&collection.collection.assets[0];
  okay=ssx3_renderer_texture_load_packed(p->renderer,-1,SSX3_TEXTURE_SOURCE_OWNED,asset->packed_image,asset->packed_bytes,selector,&o->outcome);}
 ssx3_texture_collection_close(&collection);
 if(!okay){
  const struct ssx3_texture_load_outcome *failure=all?&o->backgrounds.texture_error:&o->outcome;
  int error=failure->service.native_error;
  fprintf(stderr,"alternate frontend image load failed: path=%s decode=%d native=%d\n",path,failure->decode,error);
  return error?error:EIO;
 }
 if(!ssx3_ui_file_close(&o->file,p->files,*p->file_priority))return o->file.result.native_error?o->file.result.native_error:EIO;
 return 0;
}
int ssx3_alt_frontend_assets_load(struct ssx3_alt_frontend_assets *o,struct ssx3_native_first_state_process *p)
{
 if(!o||o->started||!p||!p->renderer||!p->files||!p->file_priority)return EINVAL;
 memset(o,0,sizeof *o);o->process=p;o->dot=o->menu=-1;o->started=1;
 o->fonts.count=1;o->fonts.entries[0].path="data/fonts/debugfnt.ffn";
 o->fonts.entries[0].name=ssx3_ui_name_id("DebugFont");int error=0;
 if(!ssx3_ui_fonts_load(&o->fonts,p->renderer,p->files,p->file_priority,&error)){o->first_error=error?error:EIO;return o->first_error;}
 if(!o->fonts.entries[0].font){o->first_error=ENOMEM;return o->first_error;}
 o->fonts.entries[0].font->style.base_scale_x=o->fonts.entries[0].font->style.scale_x=1.6f;
 o->fonts.entries[0].font->style.base_scale_y=o->fonts.entries[0].font->style.scale_y=1.6f;o->phase=1;
 error=load_xsh(o,"data/textures/dot.xsh",1,0,&o->dot);if(error)goto fail;o->phase=2;
 error=load_xsh(o,"data/fonts/menu.xsh",0,0,&o->menu);if(error)goto fail;o->phase=3;return 0;
fail:o->first_error=error;return error;
}
/* 70450 calls 70310 catalog construction before 6EA00's backgrounds. */
int ssx3_alt_frontend_assets_backgrounds(struct ssx3_alt_frontend_assets *o)
{
 if(!o||!o->started||o->phase!=3)return EINVAL;
 int error=load_xsh(o,"data/textures/backs.xsh",1,1,NULL);
 if(error){o->first_error=error;return error;}o->phase=4;return 0;
}
int ssx3_alt_frontend_assets_close(struct ssx3_alt_frontend_assets *o)
{
 if(!o||!o->started||!o->process)return EINVAL;struct ssx3_native_first_state_process *p=o->process;
 if(o->close_phase==0){if(!ssx3_ui_file_close(&o->file,p->files,*p->file_priority))return o->file.result.native_error?o->file.result.native_error:EIO;o->close_phase=1;}
 if(o->close_phase==1){if(!ssx3_ui_textures_close(&o->backgrounds,p->renderer,p->files,*p->file_priority))return p->renderer->native_error?p->renderer->native_error:EIO;o->close_phase=2;}
 if(o->close_phase==2){if(o->menu>=0&&!ssx3_renderer_texture_remove(p->renderer,(unsigned)o->menu))return p->renderer->native_error?p->renderer->native_error:EIO;o->menu=-1;o->close_phase=3;}
 if(o->close_phase==3){if(o->dot>=0&&!ssx3_renderer_texture_remove(p->renderer,(unsigned)o->dot))return p->renderer->native_error?p->renderer->native_error:EIO;o->dot=-1;o->close_phase=4;}
 if(o->close_phase==4){int error=0;if(!ssx3_ui_fonts_close(&o->fonts,p->renderer,p->files,&error))return error?error:EIO;o->close_phase=5;}
 int error=o->first_error;memset(o,0,sizeof *o);return error;
}
