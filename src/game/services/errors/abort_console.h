#ifndef SSX3_NATIVE_ABORT_CONSOLE_H
#define SSX3_NATIVE_ABORT_CONSOLE_H
#include "services/errors/abort_text.h"
#include "services/errors/abort_texture.h"
#include "services/io/file_channel.h"
#include "services/process/process_callbacks.h"
#include "services/game/game_services.h"
#include <stdatomic.h>
struct ssx3_abort_console {
 struct ssx3_renderer *renderer;
 ssx3_startup_native_graphics_producer *producer;
 struct ssx3_process_callbacks *callbacks;
 struct ssx3_native_file_channel *files;
 struct ssx3_game_services_owner *services;
 const void *executable;size_t executable_bytes;
 struct ssx3_immediate_quads quads;
 struct ssx3_native_abort_font font;
 struct ssx3_abort_texture texture;
 ssx3_native_file_failure_notification previous_hook;void *previous_context;
 unsigned previous_retries;
 atomic_int notified;
 int scheduler_installed,hook_installed,error;
};
/* All borrowed owners and the executable span outlive registration. This is
 * the source actor operation after renderer initialization (EA8D0). */
int ssx3_abort_console_open(struct ssx3_abort_console *,struct ssx3_renderer *,ssx3_startup_native_graphics_producer *,struct ssx3_process_callbacks *,struct ssx3_native_file_channel *,struct ssx3_game_services_owner *,const void *,size_t);
int ssx3_abort_console_close(struct ssx3_abort_console *);
#endif
