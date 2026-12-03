#include "native_grid_class4_attachments.h"
#include "native_grid_uv_attachment.h"
#include "native_grid_texture_attachment.h"
#include "native_grid_impulse_attachment.h"
int ssx3_grid_class4_controller_event(struct ssx3_grid_class4_controller *,int32_t,float);
/* 1E4060: controller +04 has already run at the enclosing actor call. */
int ssx3_grid_attachment_preframe(struct ssx3_grid_class4_attachments *a)
{if(!a)return 0;int e=0;if(a->uv)e=ssx3_grid_uv_attachment_frame(a->uv);if(!e&&a->texture)e=ssx3_grid_texture_attachment_frame(a->texture);if(!e&&a->impulse){int keep=0;e=ssx3_grid_impulse_attachment_frame(a->impulse,&keep);if(!e&&!keep)ssx3_grid_impulse_attachment_close(&a->impulse);}return e;}
/* 1E3A70: +0, +4, +8, then +0C and admitted +14 no-op events. */
int ssx3_grid_attachment_event(struct ssx3_grid_class4_attachments *a,int32_t event,float value)
{if(!a)return 0;int e=0;if(a->controller)e=ssx3_grid_class4_controller_event(a->controller,event,value);if(!e&&a->uv)ssx3_grid_uv_attachment_event(a->uv,event,value);if(!e&&a->texture)e=ssx3_grid_texture_attachment_event(a->texture,event,value);if(!e&&a->impulse)ssx3_grid_impulse_attachment_event(a->impulse,event);return e;}
void ssx3_grid_attachment_close_extra(struct ssx3_grid_class4_attachments *a)
{if(!a)return;ssx3_grid_uv_attachment_close(&a->uv);ssx3_grid_texture_attachment_close(&a->texture);ssx3_grid_impulse_attachment_close(&a->impulse);}
