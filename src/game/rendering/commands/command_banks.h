#ifndef SSX3_NATIVE_COMMAND_BANKS_H
#define SSX3_NATIVE_COMMAND_BANKS_H
#include <stddef.h>
#include "rendering/renderer/renderer.h"
/* Production native command banks retain actual backing through admission,
 * consumption, root preservation and discard. */
enum { SSX3_RENDER_COMMAND_CAPACITY = 10240 };
struct ssx3_command_record;
struct ssx3_mesh_root_owner;
struct ssx3_menu_scene_lifetime;
struct ssx3_renderer_grid_cache;
struct ssx3_renderer_grid_cache_entry;
struct ssx3_patch_command;
struct ssx3_mesh_retirement_batch;
struct ssx3_command_bank {
 struct ssx3_command_record *records;
 struct ssx3_command_record *root;
 size_t used;
 struct ssx3_mesh_root_owner *root_owner;
};
/* Process-owned sort context preserves the original shared insertion hint. */
struct ssx3_command_sort_context { struct ssx3_command_record *last_inserted; };
struct ssx3_command_banks { struct ssx3_mesh_retirement_batch *retirements; unsigned traversal_depth,root_operations; struct ssx3_command_bank bank[2]; struct ssx3_command_record *cursor,*active_root; struct ssx3_command_sort_context *sort_context; unsigned selected; };
/* Owner zero-initializes before opening and retires live uses before close. */
int ssx3_command_banks_init(struct ssx3_command_banks *,struct ssx3_command_sort_context *);
int ssx3_command_banks_destroy(struct ssx3_command_banks *);
/* Fatal teardown only: after actual GPU work and CPU traversal retire, drop
 * unexecuted roots and their retained mesh owners without executing them. */
int ssx3_command_banks_abandon(struct ssx3_command_banks *);
/* Generic submit captures present texture objects after the final state
 * snapshot. Reserve+attach producers establish their own backing leases after
 * finalizing state; a later texture mutation must precede generic submit. */
struct ssx3_command_record *ssx3_command_bank_submit(struct ssx3_renderer *,struct ssx3_command_banks *, struct ssx3_command *,
                             const struct ssx3_render_state *);
struct ssx3_command_record *ssx3_command_bank_reserve(struct ssx3_renderer *,struct ssx3_command_banks *, const struct ssx3_render_state *);
/* A blit target is an additional command lifetime, independent of sampled state. */
struct ssx3_game_texture;
struct ssx3_command_record *ssx3_command_bank_submit_target(struct ssx3_renderer *,struct ssx3_command_banks *,
 struct ssx3_command *,const struct ssx3_render_state *,int32_t,struct ssx3_game_texture **);
void ssx3_command_record_attach(struct ssx3_command_record *,struct ssx3_command *);
/* Retain the images present at admission while applying the Source numeric
 * selectors at execution, including changes made by state callbacks. */
int ssx3_command_record_attach_live_textures(struct ssx3_command_record *,struct ssx3_command *);
/* A queued mesh retains its actual native scene backing until that record's
 * owning bank is reused or destroyed. */
int ssx3_command_record_attach_owned(struct ssx3_command_record *,struct ssx3_command *,void (*)(struct ssx3_command *));
int ssx3_command_record_attach_owned_mesh(struct ssx3_command_record *,struct ssx3_command *,
                                    struct ssx3_menu_scene_lifetime *,void (*destroy)(struct ssx3_command *));
int ssx3_command_record_attach_mesh(struct ssx3_command_record *,struct ssx3_command *,
                                    struct ssx3_menu_scene_lifetime *);
int ssx3_command_record_attach_grid(struct ssx3_command_record *,struct ssx3_command *,
                                    struct ssx3_renderer_grid_cache *,struct ssx3_renderer_grid_cache_entry *);
int ssx3_command_record_attach_patch(struct ssx3_command_record *,struct ssx3_patch_command *,uint64_t *sequence);
int ssx3_command_record_append_patch(struct ssx3_command_record *,struct ssx3_patch_command *,
                                     const struct ssx3_patch_command *previous,uint64_t sequence);
/* Under the real recursive renderer actor lock, preserve the current root's
 * loans before allocation cursor reset, then retire only on actual root discard. */
int ssx3_command_bank_preserve_mesh_readers(struct ssx3_command_banks *,unsigned);
int ssx3_command_bank_preserve_root(struct ssx3_command_banks *,unsigned,struct ssx3_mesh_root_owner **);
void ssx3_command_bank_discard_preserved(struct ssx3_command_banks *,struct ssx3_mesh_root_owner *);
void ssx3_command_bank_release_preserved(struct ssx3_command_banks *,struct ssx3_mesh_root_owner *);
void ssx3_command_bank_discard_mesh_root(struct ssx3_command_banks *,unsigned);
void ssx3_command_record_set_mode(struct ssx3_command_record *,uint32_t);
struct ssx3_render_state *ssx3_command_record_state(struct ssx3_command_record *);
void ssx3_command_bank_sort(struct ssx3_renderer *,struct ssx3_command_banks *);
void ssx3_command_bank_execute_before(struct ssx3_command_banks *,
                                      struct ssx3_renderer *, int threshold);
/* Caller retires actual GPU uses and backing leases before reuse. Unexecuted
 * records may be discarded as in the original rollover. */
int ssx3_command_bank_reset(struct ssx3_command_banks *, unsigned bank);
void ssx3_command_bank_select(struct ssx3_command_banks *, unsigned bank);
void ssx3_command_bank_refresh_root(struct ssx3_command_banks *,unsigned frame_bank);
#endif
