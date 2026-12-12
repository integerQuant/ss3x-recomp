#ifndef SSX3_NATIVE_GAMEPLAY_OVERLAY_H
#define SSX3_NATIVE_GAMEPLAY_OVERLAY_H
#include <stdint.h>
#include <stddef.h>
struct ssx3_renderer;
struct ssx3_command_banks;
struct ssx3_gameplay_overlay;
struct ssx3_player_effect_history;
struct ssx3_gameplay_overlay **ssx3_player_overlay_slot(struct ssx3_player_effect_history *);
void ssx3_gameplay_overlay_release(struct ssx3_gameplay_overlay **);
int ssx3_gameplay_overlay_capture(struct ssx3_gameplay_overlay **,struct ssx3_renderer *,
 struct ssx3_command_banks *,size_t,uint32_t,uint64_t);
int ssx3_gameplay_overlay_ready(const struct ssx3_gameplay_overlay *,struct ssx3_renderer *,uint64_t);
int ssx3_gameplay_overlay_submit(const struct ssx3_gameplay_overlay *,struct ssx3_renderer *,struct ssx3_command_banks *);
int ssx3_overlay_vertex_index(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,unsigned,uint32_t *);
#endif
