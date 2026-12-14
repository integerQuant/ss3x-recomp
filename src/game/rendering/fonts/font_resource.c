#include "platform/common/art.h"
#include <errno.h>
#include "rendering/fonts/font_resource.h"
#include <stdlib.h>
#include <string.h>

void ssx3_native_font_resource_initialize(struct ssx3_native_font_resource *font)
{
 memset(font,0,sizeof *font);font->texture_id=-1;font->constructed=1;
 ssx3_native_font_style_init(&font->style,&font->data,-1);
}
int ssx3_native_font_resource_load(struct ssx3_renderer *r,struct ssx3_native_font_resource *font,
 const char *name,const void *packed,size_t bytes,struct ssx3_font_resource_outcome *outcome)
{
 if(outcome)*outcome=(struct ssx3_font_resource_outcome){.font=SSX3_FONT_ARGUMENT};
 if(!r||!font||!font->constructed||font->texture_id>=0)return 0;
 enum ssx3_font_load_result loaded=ssx3_native_font_load(&font->data,packed,bytes);
 if(outcome)outcome->font=loaded;if(loaded!=SSX3_FONT_LOADED)return 0;
 unsigned size=font->data.atlas_size;unsigned char *rgba=NULL;
 int art=ssx3_host_font_png(name,packed,bytes,&rgba,&size);
 if(art&&art!=ENOENT){if(outcome)outcome->font=SSX3_FONT_FORMAT;return 0;}
 if(!art){
  free(font->data.atlas_rgba);font->data.atlas_rgba=rgba;
  font->data.atlas_bytes=(size_t)size*size*4;
 }
 struct ssx3_vk_image_level atlas={.rgba=font->data.atlas_rgba,
  .width=size,.height=size,
  .bytes=font->data.atlas_bytes,.row_stride=(size_t)size*4};
 struct ssx3_texture_load_outcome texture={0};
 int ok=ssx3_renderer_texture_create_rgba(r,-1,atlas.width,atlas.height,1,art?SSX3_GAME_TEXTURE_RGBA4444:SSX3_GAME_TEXTURE_RGBA8,VK_IMAGE_USAGE_SAMPLED_BIT,
  &atlas,&font->texture_id,&texture);
 if(font->texture_id>=0)font->style.texture_selector=(int16_t)font->texture_id;
 if(outcome)outcome->texture=texture;
 /* Original1B0E00 releases its temporary converted atlas after texture create.
  * Native upload has already copied accepted bytes into real owned staging,
  * including when its submitted fence later times out. */
 free(font->data.atlas_rgba);font->data.atlas_rgba=NULL;font->data.atlas_bytes=0;
 return ok;
}
int ssx3_native_font_resource_close(struct ssx3_renderer *r,struct ssx3_native_font_resource *font)
{
 if(!font||!font->constructed)return 0;
 /* Original1B0DC0 releases font lookup storage before the real texture. */
 ssx3_native_font_close(&font->data);
 if(font->texture_id>=0){
  int error=0;if(!ssx3_renderer_texture_remove_on_source(r,(unsigned)font->texture_id,&error))return 0;
  font->texture_id=-1;font->style.texture_selector=-1;
 }
 return 1;
}
