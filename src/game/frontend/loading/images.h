#ifndef SSX3_NATIVE_LOADING_IMAGES_H
#define SSX3_NATIVE_LOADING_IMAGES_H
#include "frontend/ui/file.h"
#include "rendering/textures/texture_registry.h"
struct ssx3_native_first_state_process;
/* D8210/D85D0 temporary BIGF mount and the two real renderer selectors.
 * Source chooses the authored member names from its real game/replay owners. */
struct ssx3_native_loading_images {
 struct ssx3_native_first_state_process *process;
 struct ssx3_native_file_provider *provider;
 struct ssx3_ui_file file;
 struct ssx3_texture_load_outcome outcome;
 int32_t selector[2];
 unsigned initialized,attempted,loaded;
 int load_error,cleanup_error;
};
enum ssx3_native_loading_picture_archive { SSX3_LOADING_CHARACTER_PICTURES, SSX3_LOADING_COURSE_PICTURES };
void ssx3_native_loading_images_init(struct ssx3_native_loading_images *);
/* Names are original BIGF member paths including '|'. An absent archive is
 * an original mount decline; actual member lookup still runs. */
int ssx3_native_loading_images_begin(struct ssx3_native_loading_images *,struct ssx3_native_first_state_process *,enum ssx3_native_loading_picture_archive,int *);
int ssx3_native_loading_images_finish(struct ssx3_native_loading_images *,const char *const *,unsigned,int *);
/* Called after the actual renderer drain and UI consumers retire. */
int ssx3_native_loading_images_close(struct ssx3_native_loading_images *,int *);
#endif
