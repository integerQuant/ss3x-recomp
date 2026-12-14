#ifndef SSX3_NATIVE_EFFECT_ASSETS_H
#define SSX3_NATIVE_EFFECT_ASSETS_H
#include "rendering/renderer/internal.h"
#include "rendering/textures/texture_table.h"
#include "services/io/file_channel.h"
/* The shared file channel outlives this synchronous operation. On failure, selectors
 * already created remain in their owner slots for real retryable cleanup. */
enum ssx3_effect_assets_status { SSX3_EFFECT_ASSETS_OK, SSX3_EFFECT_ASSETS_FILE,
 SSX3_EFFECT_ASSETS_ALLOCATION, SSX3_EFFECT_ASSETS_SYNC, SSX3_EFFECT_ASSETS_FORMAT, SSX3_EFFECT_ASSETS_TEXTURE };
struct ssx3_effect_assets_outcome {
 enum ssx3_effect_assets_status status;
 struct ssx3_native_file_result file;
 struct ssx3_texture_load_outcome texture;
 size_t transferred;
 unsigned asset_index;
};
int ssx3_native_effect_assets_load(struct ssx3_renderer *,struct ssx3_native_file_channel *,int priority,int particle_only,
                                   struct ssx3_effect_assets_outcome *);
int ssx3_native_effect_assets_unload(struct ssx3_renderer *);
/* Retire a real file handle retained after a native load/close failure. */
int ssx3_native_effect_assets_close_file(struct ssx3_native_file_channel *,int priority,
                                      struct ssx3_effect_assets_outcome *);
/* Original indexed setter, with its range admitted once by the owning caller. */
void ssx3_native_effect_asset_set(struct ssx3_effect_assets *,unsigned,int32_t);
void ssx3_native_environment_asset_set(struct ssx3_effect_assets *,unsigned,int32_t);
#endif
