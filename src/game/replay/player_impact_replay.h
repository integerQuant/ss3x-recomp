#ifndef SSX3_NATIVE_PLAYER_IMPACT_REPLAY_H
#define SSX3_NATIVE_PLAYER_IMPACT_REPLAY_H
#include <stddef.h>
#include "physics/contacts/impact.h"
struct ssx3_player_manager;struct ssx3_replay_timing_step;struct ssx3_replay_frame;
struct ssx3_player_impact_replay_transaction;
struct ssx3_player_impact_record {
 uint64_t order;uint32_t notification,object,definition,index;
 struct ssx3_world_contact contact;struct ssx3_player_impact impact;
};
struct ssx3_player_impact_queue {
 uint32_t selection,queued,tail;
 struct ssx3_player_impact_record entries[64];
};
struct ssx3_player_impact_backup;
int ssx3_player_impact_backup_park(struct ssx3_player_manager *,struct ssx3_player_impact_backup **);
int ssx3_player_impact_backup_resume(struct ssx3_player_impact_backup *);
int ssx3_player_impact_backup_retire(struct ssx3_player_impact_backup *);
int ssx3_player_impact_backup_restore(struct ssx3_player_impact_backup *);
int ssx3_player_impact_backup_close(struct ssx3_player_impact_backup **);
int ssx3_player_impact_replay_pack(const struct ssx3_player_impact_queue *,unsigned,uint64_t,const struct ssx3_replay_timing_step *,void **,size_t *);
int ssx3_player_impact_replay_dictionary(const void *,size_t,const struct ssx3_replay_timing_step *,const struct ssx3_replay_frame *);
int ssx3_player_impact_replay_capture(struct ssx3_player_manager *,const struct ssx3_replay_timing_step *,struct ssx3_replay_frame *,void **,size_t *);
int ssx3_player_impact_replay_validate(const void *,size_t,const struct ssx3_replay_timing_step *);
int ssx3_player_impact_replay_prepare(struct ssx3_player_manager *,const struct ssx3_replay_timing_step *,const struct ssx3_replay_frame *,const void *,size_t,struct ssx3_player_impact_replay_transaction **);
int ssx3_player_impact_replay_commit(struct ssx3_player_impact_replay_transaction *);
int ssx3_player_impact_replay_finish(struct ssx3_player_impact_replay_transaction *);
int ssx3_player_impact_replay_close(struct ssx3_player_impact_replay_transaction **);
#endif
