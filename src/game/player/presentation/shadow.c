#include "player/presentation/shadow.h"
#include "rendering/textures/texture_table.h"
#include <errno.h>
int ssx3_player_shadow_construct(struct ssx3_player_shadow *o,struct ssx3_renderer *renderer)
{
 /* Native backing is admitted once; source 1B2990 establishes image size. */
 if(!o||!renderer)return EINVAL;
 if(o->renderer)return EBUSY;
 o->renderer=renderer;o->selector=-1;o->width=o->height=128;o->allocation_failure=0;o->draw_prepared=0;return 0;
}
void ssx3_player_shadow_set_bones(struct ssx3_player_shadow *o,const int32_t bones[6])
{for(unsigned i=0;i<6;i++)o->bone_indices[i]=bones[i];}
int ssx3_player_shadow_allocate(struct ssx3_player_shadow *o)
{
 if(!o||!o->renderer)return EINVAL;
 if(o->allocation_failure)return o->allocation_failure;
 if(o->selector>=0)return 0;
 struct ssx3_texture_load_outcome result={0};int32_t selector=-1;
 int ok=ssx3_renderer_texture_create_rgba(o->renderer,-1,o->width,o->height,1,
  SSX3_GAME_TEXTURE_RGBA8,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,NULL,&selector,&result);
 /* The texture table publishes its actual slot before the native create may
  * fail, so partial allocation remains owned for the real close path. */
 if(selector>=0)o->selector=selector;
 if(!ok)o->allocation_failure=result.service.native_error?result.service.native_error:
  result.native_status==SSX3_VK_MEMORY?ENOMEM:EIO;
 return o->allocation_failure;
}
void ssx3_player_shadow_colors(int mode,float board[4],float rider[4])
{
 board[0]=rider[0]=1.0f;
 for(unsigned i=1;i<4;i++){
  rider[i]=0.3f;
  board[i]=mode?rider[i]:0.0f;
 }
}
int ssx3_player_shadow_close(struct ssx3_player_shadow *o)
{
 if(!o)return EINVAL;
 if(!o->renderer)return 0;
 if(o->selector>=0){
  if(!ssx3_renderer_texture_remove(o->renderer,(unsigned)o->selector))return o->renderer->native_error?EIO:EBUSY;
  o->selector=-1;
 }
 o->renderer=NULL;o->allocation_failure=0;return 0;
}
