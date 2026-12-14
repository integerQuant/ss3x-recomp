#include "frontend/loading/images.h"
#include "frontend/startup/owner.h"
#include "services/io/file_channel.h"
#include "rendering/renderer/renderer.h"
#include <errno.h>
#include <string.h>
static int request(struct ssx3_native_file_channel *channel,struct ssx3_native_file_request *q,int *error)
{
 *error=0;if(!ssx3_native_file_submit(channel,q)){*error=q->result.native_error?q->result.native_error:EIO;return 0;}
 int wait_error=0,waited=ssx3_native_file_wait(channel,q,&wait_error);
 int retired=ssx3_native_file_retire(channel,q);
 if(!waited||!retired||q->result.status!=SSX3_NATIVE_FILE_OK||q->result.native_error){*error=q->result.native_error?q->result.native_error:wait_error?wait_error:EIO;return 0;}
 return 1;
}
void ssx3_native_loading_images_init(struct ssx3_native_loading_images *o)
{if(o){memset(o,0,sizeof *o);o->selector[0]=o->selector[1]=-1;o->initialized=1;}}
int ssx3_native_loading_images_begin(struct ssx3_native_loading_images *o,struct ssx3_native_first_state_process *p,
 enum ssx3_native_loading_picture_archive archive,int *error)
{
 if(!error)return 0;*error=0;
 if(!o||!o->initialized||o->attempted||!p||!p->files||!p->renderer||!p->file_priority||
    (archive!=SSX3_LOADING_CHARACTER_PICTURES&&archive!=SSX3_LOADING_COURSE_PICTURES)){*error=EINVAL;return 0;}
 o->process=p;o->attempted=1;const char *path=archive==SSX3_LOADING_CHARACTER_PICTURES?"data/ui/charpic.big":"data/ui/courspic.big";
 uint32_t size=0;struct ssx3_native_file_result info={0};
 if(ssx3_native_file_path_info(p->files,NULL,path,&size,&info)){
  struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,.input.mount={path,path}};
  int ok=request(p->files,&q,error);if(q.result.provider)o->provider=q.result.provider;
  if(!ok)goto failed;
 }else if(info.status!=SSX3_NATIVE_FILE_NOT_FOUND||info.native_error){*error=info.native_error?info.native_error:EIO;goto failed;}
 return 1;
failed:o->load_error=*error?*error:EIO;return 0;
}
/* D85D0 performs its live selection lookup only after the archive mount. */
int ssx3_native_loading_images_finish(struct ssx3_native_loading_images *o,const char *const *names,unsigned count,int *error)
{
 if(!error)return 0;*error=0;
 if(!o||!o->attempted||!o->process||o->load_error||o->loaded||!names||count>2){*error=EINVAL;return 0;}
 for(unsigned i=0;i<count;i++)if(!names[i]||names[i][0]!='|'||!names[i][1]){*error=EINVAL;return 0;}
 struct ssx3_native_first_state_process *p=o->process;
 for(unsigned i=0;i<count;i++){
  if(!ssx3_ui_xsh_file_load(&o->file,p->files,names[i],*p->file_priority)){*error=o->file.result.native_error?o->file.result.native_error:EIO;goto failed;}
  struct ssx3_owned_texture_collection collection={0};enum ssx3_texture_collection_status status=ssx3_texture_collection_decode(&collection,o->file.bytes,o->file.size);
  if(status!=SSX3_TEXTURE_COLLECTION_OK||!collection.collection.count){ssx3_texture_collection_close(&collection);*error=status==SSX3_TEXTURE_COLLECTION_NOMEM?ENOMEM:EINVAL;goto failed;}
  const struct ssx3_named_texture_asset *asset=&collection.collection.assets[0];
  int ok=ssx3_renderer_texture_load_packed(p->renderer,-1,SSX3_TEXTURE_SOURCE_OWNED,asset->packed_image,asset->packed_bytes,&o->selector[i],&o->outcome);
  ssx3_texture_collection_close(&collection);if(!ok){*error=o->outcome.service.native_error?o->outcome.service.native_error:EIO;goto failed;}
  ++o->loaded;if(!ssx3_ui_file_close(&o->file,p->files,*p->file_priority)){*error=o->file.result.native_error?o->file.result.native_error:EIO;goto failed;}
 }
 /* Original2052F0 removes the temporary provider after the selected reads. */
 if(o->provider){struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={o->provider}};
  int ok=request(p->files,&q,error);if(!q.input.unmount.provider)o->provider=NULL;
  if(!ok){if(!o->provider&&!o->cleanup_error)o->cleanup_error=*error?*error:EIO;goto failed;}}
 return 1;
failed:
 if(o->file.cleanup_error&&!o->cleanup_error)o->cleanup_error=o->file.cleanup_error;
 o->load_error=*error?*error:EIO;return 0;
}
int ssx3_native_loading_images_close(struct ssx3_native_loading_images *o,int *error)
{
 if(!error)return 0;*error=0;if(!o||!o->initialized){*error=EINVAL;return 0;}
 if(!o->process){ssx3_native_loading_images_init(o);return 1;}
 struct ssx3_native_first_state_process *p=o->process;
 if(o->file.cleanup_error&&!o->cleanup_error)o->cleanup_error=o->file.cleanup_error;
 for(;;){struct ssx3_native_file *prior_file=o->file.file;
  if(ssx3_ui_file_close(&o->file,p->files,*p->file_priority))break;
  if(o->file.cleanup_error&&!o->cleanup_error)o->cleanup_error=o->file.cleanup_error;
  if(!prior_file||o->file.file){*error=o->file.result.native_error?o->file.result.native_error:EIO;return 0;}
 }
 if(o->provider){struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={o->provider}};
  int okay=request(p->files,&q,error);if(!q.input.unmount.provider)o->provider=NULL;
  if(!okay){if(o->provider)return 0;if(!o->cleanup_error)o->cleanup_error=*error?*error:EIO;}
 }
 for(unsigned i=0;i<2;i++)if(o->selector[i]>=0){if(!ssx3_renderer_texture_remove(p->renderer,(unsigned)o->selector[i])){*error=p->renderer->native_error?p->renderer->native_error:EBUSY;return 0;}o->selector[i]=-1;}
 int first=o->cleanup_error;ssx3_native_loading_images_init(o);*error=first;return !first;
}
