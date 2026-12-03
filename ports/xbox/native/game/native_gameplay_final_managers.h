#ifndef SSX3_NATIVE_GAMEPLAY_FINAL_MANAGERS_H
#define SSX3_NATIVE_GAMEPLAY_FINAL_MANAGERS_H
#include <stdint.h>
#include "native_game_effect_buckets.h"
/* The records are process-lifetime data, not the manager allocations. 135620
 * and 1C7D90 write only the first eight words; the final four retain their
 * previous process contents. Values are kept at their original 32-bit widths. */
struct ssx3_final_effect_record {
 uint32_t field_00,field_04;
 float field_08;
 uint32_t field_0c,field_10,field_14,field_18,field_1c;
 uint32_t unwritten_20_2c[4];
};
struct ssx3_final_stats;
struct ssx3_final_effect_process {
 struct ssx3_final_effect_record ai_records[2080];
 struct ssx3_final_effect_record path_records[8];
 struct ssx3_final_effect_record tube_records[262];
 int32_t tube_color[3];float tube_last[3];
 uint32_t path_source_0,path_source_1,path_color_0,path_color_1;
 uint32_t detail_storage[512],*detail_current;
 /* Source leaves 343348 dangling after destruction; it is only dereferenceable
  * while its bucket-4 wrapper is alive, and the next constructor replaces it. */
 struct ssx3_final_stats *stats_published;
 unsigned path_initialized,tube_initialized;
};
extern int32_t ssx3_final_ai_debug_draw,ssx3_final_ai_debug_count,ssx3_final_ai_particle_draw,ssx3_final_visual_test_draw;
struct ssx3_final_ai_wrapper;
struct ssx3_final_visual_wrapper;
struct ssx3_final_stats_wrapper;
struct ssx3_gameplay_post_menu;
void ssx3_final_effect_process_init(struct ssx3_final_effect_process *);
int ssx3_final_ai_open(struct ssx3_gameplay_post_menu *);
int ssx3_final_visual_open(struct ssx3_gameplay_post_menu *);
int ssx3_final_stats_open(struct ssx3_gameplay_post_menu *);
int ssx3_final_ai_close(struct ssx3_gameplay_post_menu *);
int ssx3_final_visual_close(struct ssx3_gameplay_post_menu *);
int ssx3_final_stats_close(struct ssx3_gameplay_post_menu *);
/* Fixture/read-only ownership inspection, with no synthetic callbacks. */
int ssx3_final_managers_owned(const struct ssx3_gameplay_post_menu *);
struct ssx3_renderer_grid_patch;
int ssx3_final_visual_append_detail(struct ssx3_gameplay_post_menu *,const struct ssx3_renderer_grid_patch *);
#endif
