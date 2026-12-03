#ifndef SSX3_NATIVE_ANIMATION_ASSETS_H
#define SSX3_NATIVE_ANIMATION_ASSETS_H
#include "native_animation_bank.h"
#include <pthread.h>
#include <stdint.h>
#include <stdatomic.h>
/* Actual decoded banks are shared by Source and the loading worker. Admit
 * a whole consuming operation before direct bank/clip reads. Publication,
 * removal and destruction exclude those operations through the same gate;
 * no bank ID or old bank identity is pinned in a persistent game node. */
struct ssx3_animation_registry {
 struct ssx3_animation_bank *bank[255];
 pthread_mutex_t gate;
 unsigned gate_open;
 /* Actual source-owner lifetime borrows, admitted once at construction. */
 unsigned source_owners;
};
/* Zero-initialized storage; native errors are returned as errno values.
 * Nested actual operations on the same actor may enter recursively. */
int ssx3_animation_registry_open(struct ssx3_animation_registry *);
int ssx3_animation_registry_enter(const struct ssx3_animation_registry *);
int ssx3_animation_registry_leave(const struct ssx3_animation_registry *);
/* Outer owner has joined users and excludes new operation admission. */
int ssx3_animation_registry_close(struct ssx3_animation_registry *);
struct ssx3_animation_asset_entry {
 int32_t source_key;
 uint8_t bank_id;
 struct ssx3_animation_bank *bank;
 uint32_t *present_clips;
 size_t present_count;
 _Atomic size_t scope_users; /* Live Script scope loans, not per-sample checks. */
};
struct ssx3_animation_assets {
 struct ssx3_animation_registry *registry;
 struct ssx3_animation_asset_entry *entries;
 size_t count;
 unsigned constructed;
};
/* F3DD0/F3F40's actual native owners. The constructor's source capacity and
 * base ID come from the enclosing animation asset manager. */
int ssx3_animation_assets_open(struct ssx3_animation_assets *,struct ssx3_animation_registry *,
 size_t capacity,unsigned first_bank_id);
/* F87E0 may construct the empty table before the real process registry
 * exists. Bind once at its actual later publication, before any bank use. */
int ssx3_animation_assets_bind_registry(struct ssx3_animation_assets *,
 struct ssx3_animation_registry *,int *native_error);
struct ssx3_animation_asset_installation {
 uint8_t bank_id;
 unsigned committed;
 int native_error;
};
/* committed means the source-key binding resolved, including the original
 * duplicate-key path; it does not mean a new allocation/reference was made.
 * It stays committed if leaving the native gate subsequently fails. */
enum ssx3_animation_decode_result ssx3_animation_assets_install(struct ssx3_animation_assets *,
 int32_t source_key,const void *bytes,size_t length,struct ssx3_animation_asset_installation *);
struct ssx3_animation_asset_removal {
 unsigned completed,removed;
 int native_error;
};
int ssx3_animation_assets_remove(struct ssx3_animation_assets *,int32_t source_key,
 struct ssx3_animation_asset_removal *);
struct ssx3_animation_asset_shutdown { unsigned completed; int native_error; };
/* completed is retained even if leaving the native registry gate fails after
 * the entries have actually been retired. Partial failure keeps the remaining
 * real entries in the owner for its cleanup path. */
int ssx3_animation_assets_close(struct ssx3_animation_assets *,struct ssx3_animation_asset_shutdown *);
#endif
