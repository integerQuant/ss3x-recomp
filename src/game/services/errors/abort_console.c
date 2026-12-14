#include "services/errors/abort_console.h"
#include "services/game/game_configuration.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
static const uint16_t message_0[]={0x54,0x68,0x65,0x72,0x65,0x2019,0x73,0x20,0x61,0x20,0x70,0x72,0x6f,0x62,0x6c,0x65,0x6d,0x20,0x77,0x69,0x74,0x68,0x20,0x74,0x68,0x65,0x20,0x64,0x69,0x73,0x63,0x20,0x79,0x6f,0x75,0x2019,0x72,0x65,0x20,0x75,0x73,0x69,0x6e,0x67,0x2e,0x0};
static const uint16_t message_1[]={0x49,0x74,0x20,0x6d,0x61,0x79,0x20,0x62,0x65,0x20,0x64,0x69,0x72,0x74,0x79,0x20,0x6f,0x72,0x20,0x64,0x61,0x6d,0x61,0x67,0x65,0x64,0x2e,0x0};
static const uint16_t message_2[]={0x4c,0x65,0x20,0x64,0x69,0x73,0x71,0x75,0x65,0x20,0x75,0x74,0x69,0x6c,0x69,0x73,0xe9,0x20,0x70,0x72,0xe9,0x73,0x65,0x6e,0x74,0x65,0x20,0x75,0x6e,0x65,0x20,0x61,0x6e,0x6f,0x6d,0x61,0x6c,0x69,0x65,0x2e,0x0};
static const uint16_t message_3[]={0x49,0x6c,0x20,0x65,0x73,0x74,0x20,0x70,0x65,0x75,0x74,0x2d,0xea,0x74,0x72,0x65,0x20,0x73,0x61,0x6c,0x65,0x20,0x6f,0x75,0x20,0x65,0x6e,0x64,0x6f,0x6d,0x6d,0x61,0x67,0xe9,0x2e,0x0};
static const uint16_t message_4[]={0x42,0x65,0x69,0x20,0x64,0x65,0x72,0x20,0x62,0x65,0x6e,0x75,0x74,0x7a,0x74,0x65,0x6e,0x20,0x43,0x44,0x20,0x69,0x73,0x74,0x20,0x65,0x69,0x6e,0x20,0x50,0x72,0x6f,0x62,0x6c,0x65,0x6d,0x20,0x61,0x75,0x66,0x67,0x65,0x74,0x72,0x65,0x74,0x65,0x6e,0x2e,0x0};
static const uint16_t message_5[]={0x4d,0xf6,0x67,0x6c,0x69,0x63,0x68,0x65,0x72,0x77,0x65,0x69,0x73,0x65,0x20,0x69,0x73,0x74,0x20,0x73,0x69,0x65,0x20,0x76,0x65,0x72,0x73,0x63,0x68,0x6d,0x75,0x74,0x7a,0x74,0x20,0x6f,0x64,0x65,0x72,0x20,0x62,0x65,0x73,0x63,0x68,0xe4,0x64,0x69,0x67,0x74,0x2e,0x0};
static const uint16_t message_6[]={0x48,0x61,0x79,0x20,0x75,0x6e,0x20,0x70,0x72,0x6f,0x62,0x6c,0x65,0x6d,0x61,0x20,0x63,0x6f,0x6e,0x20,0x65,0x6c,0x20,0x64,0x69,0x73,0x63,0x6f,0x20,0x71,0x75,0x65,0x20,0x65,0x73,0x74,0xe1,0x20,0x75,0x73,0x61,0x6e,0x64,0x6f,0x2e,0x0};
static const uint16_t message_7[]={0x50,0x75,0x65,0x64,0x65,0x20,0x65,0x73,0x74,0x61,0x72,0x20,0x73,0x75,0x63,0x69,0x6f,0x20,0x6f,0x20,0x64,0x61,0xf1,0x61,0x64,0x6f,0x2e,0x0};
static const float points[5][4][2]={
 {{50,140},{590,140},{60,150},{580,150}},
 {{50,140},{60,150},{50,340},{60,330}},
 {{590,140},{580,150},{590,340},{580,330}},
 {{50,340},{60,330},{590,340},{580,330}},
 {{60,150},{580,150},{60,330},{580,330}}
};
static const float colors[5][4]={{1,.4f,.4f,1},{1,.3f,.3f,1},{1,0,0,.4f},{1,0,0,.5f},{1,0,0,1}};
static const uint16_t *const messages[4][2]={
 {message_0,message_1},{message_2,message_3},{message_4,message_5},{message_6,message_7}
};
static size_t text_units(const uint16_t *text){size_t n=0;while(text[n])++n;return n+1;}
/* EA440: enqueue the original five quads, two language-specific text lines,
 * then execute the actual immediate clear/draw/present operation. */
static int render_screen(struct ssx3_abort_console *c)
{
 for(unsigned i=0;i<5;i++)if(!ssx3_immediate_quads_add_color_points(&c->quads,points[i],colors[i],1.0f))return 0;
 struct ssx3_game_configuration *configuration=NULL;
 if(!ssx3_game_services_configuration(c->services,&configuration,&c->error)){
  if(!c->error)c->error=EIO;return 0;
 }
 unsigned language=(configuration->current.flags>>22)&7u;if(language>3)language=0;
 const float white[4]={1,1,1,1};const struct ssx3_abort_text_style style={.scale_x=.5f,.scale_y=.5f};
 for(unsigned i=0;i<2;i++)if(!ssx3_abort_text_draw(&c->font,&style,&c->quads,c->texture.image,
  messages[language][i],text_units(messages[language][i]),320.0f,220.0f+20.0f*i,1.25f,white))return 0;
 return ssx3_immediate_quads_present(&c->quads);
}
static void file_failed(void *context)
{struct ssx3_abort_console *c=context;atomic_store_explicit(&c->notified,1,memory_order_release);}
static void report_failure(struct ssx3_abort_console *c,int error)
{
 c->error=error;int previous=0;
 atomic_compare_exchange_strong(&c->callbacks->error,&previous,error);
}
static uint32_t abort_callback(void *context,uint32_t argument,uint32_t lateness)
{
 (void)argument;(void)lateness;struct ssx3_abort_console *c=context;
 if(!atomic_load_explicit(&c->notified,memory_order_acquire)||c->error)return 0;
 enum ssx3_abort_font_result font=ssx3_native_abort_font_load_executable(&c->font,c->executable,c->executable_bytes);
 if(font!=SSX3_ABORT_FONT_OK){report_failure(c,font==SSX3_ABORT_FONT_NOMEM?ENOMEM:font==SSX3_ABORT_FONT_ARGUMENT?EINVAL:EBADMSG);return 0;}
 if(!ssx3_abort_texture_create(&c->texture,c->producer,&c->font)){report_failure(c,c->texture.service.native_error?c->texture.service.native_error:EIO);return 0;}
 if(!ssx3_renderer_frame_lock(c->renderer)){report_failure(c,EIO);return 0;}
 if(!render_screen(c)){report_failure(c,c->error?c->error:EIO);ssx3_renderer_frame_unlock(c->renderer);return 0;}
 /* Original EA880 retains the renderer mutex and enters the terminal loop. */
 for(;;)atomic_signal_fence(memory_order_seq_cst);
}
int ssx3_abort_console_open(struct ssx3_abort_console *c,struct ssx3_renderer *renderer,
 ssx3_startup_native_graphics_producer *producer,struct ssx3_process_callbacks *callbacks,
 struct ssx3_native_file_channel *files,struct ssx3_game_services_owner *services,
 const void *executable,size_t executable_bytes)
{
 if(!c||!renderer||!producer||!callbacks||!files||!services||!executable||!executable_bytes||
  !ssx3_process_callbacks_is_actor(callbacks))return EINVAL;
 if(c->callbacks||c->scheduler_installed||c->hook_installed)return EBUSY;
 /* The original is one process console. Registration replaces an existing
  * function slot, so refuse a second live owner rather than stealing it. */
 for(unsigned i=0;i<16;i++)if(callbacks->slots[i].callback==abort_callback)return EBUSY;
 memset(c,0,sizeof *c);c->renderer=renderer;c->producer=producer;c->callbacks=callbacks;c->files=files;
 c->services=services;c->executable=executable;c->executable_bytes=executable_bytes;atomic_init(&c->notified,0);
 if(!ssx3_immediate_quads_open_backing(&c->quads,renderer))return ENOMEM;
 if(!ssx3_process_callbacks_register(callbacks,abort_callback,c,UINT32_MAX,0))return ENOSPC;
 c->scheduler_installed=1;int installed=0;
 int e=ssx3_native_file_set_failure_notification(files,file_failed,c,7,&c->previous_hook,&c->previous_context,&c->previous_retries,&installed);
 c->hook_installed=installed;if(e)return e;return 0;
}
int ssx3_abort_console_close(struct ssx3_abort_console *c)
{
 if(!c||!c->callbacks||!ssx3_process_callbacks_is_actor(c->callbacks))return EINVAL;
 /* Dispatch is actor-serialized, but a callback may reenter teardown. Its
  * active slot retains the context even if its callback was removed. */
 for(unsigned i=0;i<16;i++)if(c->callbacks->slots[i].active&&
    c->callbacks->slots[i].context==c)return EBUSY;
 if(c->hook_installed){int restored=0;int e=ssx3_native_file_restore_failure_notification(c->files,file_failed,c,c->previous_hook,c->previous_context,c->previous_retries,&restored);if(restored)c->hook_installed=0;if(e)return e;}
 if(c->scheduler_installed){
  int found=0;
  for(unsigned i=0;i<16;i++)if(c->callbacks->slots[i].callback==abort_callback&&
     c->callbacks->slots[i].context==c){found=1;break;}
  if(!found)return EINVAL;
  ssx3_process_callbacks_remove(c->callbacks,abort_callback,c);c->scheduler_installed=0;
 }
 if(!ssx3_abort_texture_close(&c->texture,c->producer))return EIO;
 ssx3_native_abort_font_close(&c->font);ssx3_immediate_quads_close_backing(&c->quads);memset(c,0,sizeof *c);return 0;
}
