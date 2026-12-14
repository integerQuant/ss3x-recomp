#include "services/errors/abort_texture.h"
#include "runtime/vulkan/images.h"
static int submit(struct ssx3_abort_texture *t,ssx3_startup_native_graphics_producer *p,struct ssx3_native_image_call *q)
{
 t->service=ssx3_startup_native_graphics_image_call(p,q);t->status=q->status;t->error=q->native_error;
 return t->service.code==SSX3_NATIVE_GRAPHICS_OK&&q->status==SSX3_VK_OK;
}
int ssx3_abort_texture_create(struct ssx3_abort_texture *t,ssx3_startup_native_graphics_producer *p,const struct ssx3_native_abort_font *f)
{
 if(!t||!p||!f||!f->atlas_rgba||!f->atlas_size||t->image)return 0;
 unsigned size=f->texture_size?f->texture_size:f->atlas_size;
 struct ssx3_vk_image_level level={.rgba=f->atlas_rgba,.width=size,.height=size,
  .bytes=(size_t)size*size*4,.row_stride=(size_t)size*4};
 struct ssx3_native_image_call q={.operation=SSX3_IMAGE_CREATE,.texture_slot=&t->image,
  .width=size,.height=size,.levels=1,
  .usage=VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT,.upload_levels=&level};
 return submit(t,p,&q);
}
int ssx3_abort_texture_close(struct ssx3_abort_texture *t,ssx3_startup_native_graphics_producer *p)
{
 if(!t||!p)return 0;if(!t->image)return 1;
 struct ssx3_native_image_call q={.operation=SSX3_IMAGE_RELEASE,.texture_slot=&t->image};
 return submit(t,p,&q);
}
