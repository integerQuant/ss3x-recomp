#ifndef SSX3_NATIVE_OCCLUSION_H
#define SSX3_NATIVE_OCCLUSION_H
#include "rendering/renderer/internal.h"
#include "rendering/commands/command_banks.h"
struct ssx3_vk_runtime_draw_request;
float ssx3_native_occlusion_density(const struct ssx3_vk_runtime_draw_request *,unsigned);
float ssx3_native_occlusion_fraction(const struct ssx3_game_query_slot *,int32_t);
void ssx3_renderer_occlusion_slots_initialize(struct ssx3_renderer *);
int ssx3_renderer_occlusion_pools_open(struct ssx3_renderer *);
void ssx3_renderer_occlusion_pools_close(struct ssx3_renderer *);
/* The signed result is a game report index, not an Xbox address. The actual
 * renderer actor owns its 512 slots and the two banks of queued commands. */
int32_t ssx3_native_produce_occlusion(struct ssx3_renderer *,struct ssx3_command_banks *,
 const float rectangle[4],float window_depth);
#endif
