#ifndef SSX3_NATIVE_GAME_MODE_SELECTION_H
#define SSX3_NATIVE_GAME_MODE_SELECTION_H
#include <stddef.h>
#include <stdint.h>
/* Actual kind-0 live process state; the owner is constructed once at process
 * initialization, not re-zeroed when its lazy service object is recreated. */
struct ssx3_game_services_data;
struct ssx3_character_process;
struct ssx3_game_mode_title_data {uint8_t category_enabled[3][67];char session_name[3][60],category_name[7][60];int32_t event_category[14];char event_name[14][80];int32_t limit[3][7];};
struct ssx3_game_mode_selection {
 const struct ssx3_game_mode_title_data *title;
 int32_t order[6],inverse_order[6];
 int32_t total,base,delta,variant,course;
 int8_t category,session,event;
 /* Original copied cells with no consumer in this reconstructed component.
  * Preserve them through real snapshot/save transfers, never as pointers. */
 uint32_t reserved_word;uint8_t reserved_byte;
};
int ssx3_game_mode_title_decode(struct ssx3_game_mode_title_data *,const void *,size_t);
void ssx3_game_mode_selection_initialize(struct ssx3_game_mode_selection *,const struct ssx3_game_mode_title_data *);
/* Original kind0 virtual4/4FBF0 and virtual0/4FBD0. The same typed
 * state is modified by the mode/session APIs and consumed by these transfers. */
void ssx3_game_mode_selection_capture(struct ssx3_game_mode_selection *,const struct ssx3_character_process *);
void ssx3_game_mode_selection_restore(const struct ssx3_game_mode_selection *,struct ssx3_character_process *);
/* 50570 and 4FEC0. Domain admission is at the actual caller transfer. */
/* 503C0: selections, its writable flag, and active-index mapping are the
 * live kind-1 and character process owners; no copied flags are retained. */
int ssx3_game_mode_selection_category(struct ssx3_game_mode_selection *,int32_t category,
 struct ssx3_game_services_data *,struct ssx3_character_process *,const unsigned char *writable,int *accepted);
/* 4FC10 directly establishes base and both authored ordering arrays. */
void ssx3_game_mode_selection_set_base(struct ssx3_game_mode_selection *,int32_t);
/* 4FE80 stores the requested variant before returning its range result. */
int ssx3_game_mode_selection_set_variant(struct ssx3_game_mode_selection *,int32_t);
int ssx3_game_mode_selection_session(struct ssx3_game_mode_selection *,int32_t value);
int ssx3_game_mode_selection_event(struct ssx3_game_mode_selection *,int32_t event,int *category_matches);
#endif
