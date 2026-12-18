#include "rendering/startup/process.h"
#include "rendering/startup/initialize.h"
#include "rendering/startup/process_cleanup.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/commands/deferred_owner.h"
#include <errno.h>
#include <stdlib.h>
/* E1BE4..E1C0A, after the genuine replay publication. No callback runs on
 * the construction actor while its registration owner is being installed. */
int ssx3_renderer_process_open(struct ssx3_renderer_process *p,struct ssx3_render_world *world,
 struct ssx3_graphics *graphics,ssx3_startup_native_graphics_producer *producer,
 struct ssx3_process_callbacks *callbacks,struct ssx3_native_file_channel *files,
 struct ssx3_game_services_owner *services,const void *executable,size_t executable_bytes,
 float (*view_backing)[16],size_t view_capacity,const uint8_t gamma[256],size_t geometry_slots)
{
 if(!p||p->world||!world||world->renderer||!graphics||!producer||!callbacks||!files||!services||
  !executable||!executable_bytes||!view_backing||!view_capacity||!gamma||!geometry_slots||
  !ssx3_process_callbacks_is_actor(callbacks)||graphics->producer!=producer)return EINVAL;
 p->world=world;p->callbacks=callbacks;
 if(!ssx3_renderer_owner_allocate(&p->renderer,world,graphics)){p->error=ENOMEM;return p->error;}
 if(!ssx3_renderer_initialize_resources(p->renderer,&p->view,view_backing,view_capacity,gamma)){
  p->error=graphics->failed&&graphics->first_failure.code==SSX3_NATIVE_GRAPHICS_HOST_CLOSED?ECANCELED:EIO;return p->error;
 }
 int error=ssx3_abort_console_open(&p->console,&p->renderer->renderer,producer,callbacks,files,services,executable,executable_bytes);
 p->console_started=p->console.callbacks!=NULL;
 if(error){p->error=error;return error;}
 enum ssx3_process_lights_result lights=ssx3_renderer_process_lights_construct(&p->lights,world,p->renderer);
 if(lights!=SSX3_PROCESS_LIGHTS_OK){p->error=lights==SSX3_PROCESS_LIGHTS_NO_MEMORY?ENOMEM:EINVAL;return p->error;}
 p->geometry=calloc(1,sizeof *p->geometry);if(!p->geometry){p->error=ENOMEM;return p->error;}
 if(!ssx3_renderer_grid_cache_publish_storage(p->geometry,world,geometry_slots)||
    !ssx3_renderer_grid_cache_bind(p->geometry,&p->renderer->renderer)){
  p->error=EIO;return p->error;
 }
 p->initialized=1;return 0;
}
static unsigned retained_graphics_owners(const struct ssx3_graphics *g)
{
 unsigned count=!!g->present_active+!!g->display_reset_active+!!g->draw_active+!!g->clear_active+g->shadow_count+!!g->packet_clear.aspects+!!g->packet_count+!!g->packet_active;
 count+=!!g->aa_active+!!g->aa_cached+!!g->saved_color+!!g->saved_depth+g->shadow_target_count;
 count+=!!g->pending_color+!!g->pending_depth+!!g->retired_color+!!g->retired_depth;
 count+=!!g->draw_color_hold+!!g->draw_depth_hold;
 count+=!!g->color_target+!!g->depth_target+!!g->pending_texture+!!g->retired_texture;
 for(unsigned i=0;i<3;i++)count+=!!g->draw_texture_hold[i];
 for(unsigned i=0;i<4;i++)count+=!!g->bound_texture[i];
 count+=g->tex_cache_count;
 return count;
}
int ssx3_renderer_process_quiesce_failure(struct ssx3_renderer_process *p)
{
 if(!p)return EINVAL;
 if(p->callbacks&&!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 if(!p->renderer||p->renderer->fatal_quiesced)return 0;
 struct ssx3_renderer_owner *owner=p->renderer;
 struct ssx3_graphics *g=owner->renderer.graphics;
 if(owner->commands.traversal_depth)return EBUSY;
 if(!g||!g->producer)return EINVAL;
 int pending_before=ssx3_startup_native_graphics_operation_pending(g->producer);
 unsigned before=retained_graphics_owners(g);
 if(!ssx3_graphics_retry_cleanup(g)){
  int pending_after=ssx3_startup_native_graphics_operation_pending(g->producer);
  unsigned after=retained_graphics_owners(g);
  if(pending_after>0||pending_before>0||after<before||g->cleanup_retryable)return EAGAIN;
  return EIO;
 }
 if(!ssx3_renderer_grid_unbind(&owner->renderer))return EIO;
 if(!ssx3_command_banks_abandon(&owner->commands))return EBUSY;
 owner->fatal_quiesced=1;return 0;
}
int ssx3_renderer_process_close(struct ssx3_renderer_process *p)
{
 if(!p)return EINVAL;
 if(p->callbacks&&!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 if(p->world&&p->world->grid_scene)return EBUSY;
 /* Traversal still owns the command pools; do not tear down its callback or
  * resources. An admitted GPU operation, however, must be joined below. */
 if(p->renderer&&p->renderer->commands.traversal_depth)return EBUSY;
 if(p->console_started){int error=ssx3_abort_console_close(&p->console);if(error)return error;p->console_started=0;}
 /* The same real cleanup was previously reached only after these active
  * flags cleared, even though it is the owner that retires them. Keep all
  * renderer, geometry and light backing until the join actually succeeds. */
 if(p->renderer){
  struct ssx3_graphics *g=p->renderer->renderer.graphics;
  int pending_before=ssx3_startup_native_graphics_operation_pending(g->producer);
  unsigned before=retained_graphics_owners(g);
  if(!ssx3_graphics_retry_cleanup(g)){
   int pending_after=ssx3_startup_native_graphics_operation_pending(g->producer);
   unsigned after=retained_graphics_owners(g);
   return pending_after>0||pending_before>0||after<before||g->cleanup_retryable?EBUSY:EIO;
  }
 }
 /* Real GPU work is joined and traversal has stopped. Retire the final CPU
  * command owner before its grid-backed reader loans can be freed. */
 if(p->renderer&&!ssx3_command_banks_destroy(&p->renderer->commands))return EBUSY;
 if(p->world)ssx3_native_weather_dispose(&p->world->weather);
 /* CC972 -> 1B2E70 retires the real deferred owner. Native GPU and CPU
  * command readers must first finish, while strip buffer groups and their
  * renderer remain alive for the queue's actual destructors. */
 if(p->renderer&&p->world&&!ssx3_deferred_close(&p->world->deferred))return EBUSY;
 if(p->geometry){if(!ssx3_renderer_grid_cache_close(p->geometry))return EBUSY;free(p->geometry);p->geometry=NULL;}
 /* A failed renderer retirement leaves frontend borrowers alive. Keep the
  * light provider/backing published until that retirement really completes. */
 if(!ssx3_renderer_process_cleanup(&p->renderer))return EBUSY;
 ssx3_renderer_process_lights_destroy(&p->lights);
 p->initialized=0;p->world=NULL;p->callbacks=NULL;p->error=0;return 0;
}
