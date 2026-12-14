#ifndef SSX3_NATIVE_PLAYER_FOCUS_H
#define SSX3_NATIVE_PLAYER_FOCUS_H
#include <stddef.h>
#include <stdint.h>
#include "grid/objects/object_set_update.h"
struct ssx3_player_focus_box {
 unsigned char position[16];
 /* Native publication metadata, not an original FocusBox field. */
 unsigned position_published;
};
struct ssx3_player_focus_entry {
 struct ssx3_player_focus_box *box;
 unsigned char registered_position[16];
 unsigned registered_published;
};
/* The six actual FocusMan slots. The enclosing PlayerManager owns this list
 * across Player construction and retirement. The other FocusMan consumers
 * remain separate real owners and are not claimed by this type. */
struct ssx3_player_focus_list {
 struct ssx3_player_focus_entry entries[6];
 size_t count;
 int32_t current;
 uint8_t enabled;
 uint32_t state;
 unsigned snapshot_active;
 /* Native continuation of the real 1B7E0 call. */
 struct ssx3_grid_focus_operation frame;
};
void ssx3_player_focus_list_construct(struct ssx3_player_focus_list *);
struct ssx3_player_manager;struct ssx3_player_reset_services;
/* Complete 1B7E0, with actual Manager tick and process reach. A failure is
 * latched until the real Focus reset; completed is never set on error. */
int ssx3_player_focus_frame(struct ssx3_player_focus_list *,struct ssx3_player_manager *,const struct ssx3_player_reset_services *,int *completed);
int ssx3_player_focus_frame_abort(struct ssx3_player_focus_list *);
/* Call after the enclosing 1AF80 queue reset and before freeing the list. */
int ssx3_player_focus_list_retire(const struct ssx3_player_focus_list *);
/* 1AFD0 / 1B020 for an embedded position owned by a live Script module.
 * Registration borrows the box; removal never releases its allocation. */
int ssx3_player_focus_register(struct ssx3_player_focus_list *,struct ssx3_player_focus_box *);
int ssx3_player_focus_unregister(struct ssx3_player_focus_list *,struct ssx3_player_focus_box *);
/* 20CA0 allocates a real box and 1AFD0 registers it in the manager. */
int ssx3_player_focus_open(struct ssx3_player_focus_list *,struct ssx3_player_focus_box **);
/* 1F300 publishes the real Player +180 position to the live box. */
void ssx3_player_focus_update(struct ssx3_player_focus_box *,const float position[4]);
/* 20BDB/1B020 removes the box before Player storage is released. */
int ssx3_player_focus_close(struct ssx3_player_focus_list *,struct ssx3_player_focus_box **);
int ssx3_player_focus_frame_abort_continue(struct ssx3_player_focus_list *,struct ssx3_sound_cancel_outcome *);
#endif
