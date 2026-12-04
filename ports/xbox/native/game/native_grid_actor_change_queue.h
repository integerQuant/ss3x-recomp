#ifndef SSX3_NATIVE_GRID_ACTOR_CHANGE_QUEUE_H
#define SSX3_NATIVE_GRID_ACTOR_CHANGE_QUEUE_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_grid_object;struct ssx3_player_focus_list;
/* 1AED0/1AF20/1AF80: actual changed-object owner, with native loans
 * ensuring the queued object and its model survive until removal/reset. */
struct ssx3_grid_actor_change_queue {
 struct ssx3_grid_object **objects;
 size_t capacity;
 struct ssx3_player_focus_list *focus; /* same 13780/1AFD0 owner */
 int update_failure;
};
/* Bind the existing FocusMan owner; its real 1AFD0/1B020 operations own the
 * slots, query tick, phase and Source +D8 object count. */
int ssx3_grid_actor_change_bind_focus(struct ssx3_grid_actor_change_queue *,struct ssx3_player_focus_list *);
int ssx3_grid_actor_change_enqueue(struct ssx3_grid_actor_change_queue *,struct ssx3_grid_object *);
int ssx3_grid_actor_change_remove_object(struct ssx3_grid_actor_change_queue *,struct ssx3_grid_object *);
void ssx3_grid_actor_change_remove_category(struct ssx3_grid_actor_change_queue *,uint32_t);
void ssx3_grid_actor_change_reset(struct ssx3_grid_actor_change_queue *);
void ssx3_grid_actor_change_close(struct ssx3_grid_actor_change_queue *);
#endif
