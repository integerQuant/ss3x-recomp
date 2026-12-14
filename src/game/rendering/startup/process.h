#ifndef SSX3_NATIVE_RENDERER_PROCESS_H
#define SSX3_NATIVE_RENDERER_PROCESS_H
#include "rendering/renderer/owner.h"
#include "rendering/startup/process_lights.h"
#include "rendering/renderer/grid_cache.h"
#include "scene/spatial/view_matrix_stack.h"
#include "services/errors/abort_console.h"
struct ssx3_game_services_owner;
/* Source actor owns this aggregate. Supplied world, graphics, file service,
 * scheduler, game-services owner, view backing, and title file bytes are real
 * process owners and remain live until the callback has been removed. */
struct ssx3_renderer_process {
 struct ssx3_renderer_owner *renderer;
 struct ssx3_renderer_process_lights lights;
 struct ssx3_renderer_grid_cache *geometry;
 struct ssx3_native_view_matrix_stack view;
 struct ssx3_abort_console console;
 struct ssx3_render_world *world;
 struct ssx3_process_callbacks *callbacks;
 int console_started,initialized,error;
};
int ssx3_renderer_process_open(struct ssx3_renderer_process *,struct ssx3_render_world *,
 struct ssx3_graphics *,ssx3_startup_native_graphics_producer *,struct ssx3_process_callbacks *,
 struct ssx3_native_file_channel *,struct ssx3_game_services_owner *,const void *,size_t,
 float (*)[16],size_t,const uint8_t [256],size_t);
/* Caller has joined the real Source actor, scheduler dispatch and all queued
 * command-bank users. Failure retains the corresponding native owners. */
/* Fatal shutdown after the execution worker joins. No game work is run. */
int ssx3_renderer_process_quiesce_failure(struct ssx3_renderer_process *);
int ssx3_renderer_process_close(struct ssx3_renderer_process *);
#endif
