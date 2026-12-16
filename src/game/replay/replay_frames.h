#ifndef SSX3_NATIVE_REPLAY_FRAMES_H
#define SSX3_NATIVE_REPLAY_FRAMES_H
#include <stddef.h>
#include <stdint.h>
/* ED1B0 owns actual serialized frame bytes and native list links. This is
 * neither an Xbox object layout nor an implementation of the state codec. */
struct ssx3_wscript_program;struct ssx3_grid_record12;
enum ssx3_replay_frame_encoding {SSX3_REPLAY_FRAME_UNSET,SSX3_REPLAY_FRAME_ORIGINAL,SSX3_REPLAY_FRAME_NATIVE_V1};
struct ssx3_replay_frame {
 unsigned char *payload,*write_cursor,*read_cursor;
 size_t capacity;
 uint32_t bytes;
 enum ssx3_replay_frame_encoding encoding;
 unsigned xbox_fade_records;
 const struct ssx3_wscript_program **program_refs;size_t program_count,program_capacity;
 struct ssx3_grid_record12 **collision_refs;size_t collision_count,collision_capacity;
 struct ssx3_replay_frame *reference_owner;unsigned reference_borrowers,borrowed_bytes;
 struct ssx3_replay_frame *next,*previous;
 struct ssx3_replay_timed_state *timed_source;
 enum {SSX3_FRAME_STANDARD,SSX3_FRAME_SPLIT,SSX3_FRAME_ASSEMBLED,SSX3_FRAME_RECOVERY} timing;
 uint32_t flags;
 int32_t offsets[4],tick,sequence;
};
struct ssx3_replay_frame_list {struct ssx3_replay_frame *first,*last;uint32_t count;};
struct ssx3_replay_frames {
 struct ssx3_replay_frame frame[16];
 struct ssx3_replay_frame_list recorded,available;
 int32_t frame_count;
 uint32_t frame_capacity,next_index;
};
void ssx3_replay_frame_initialize(struct ssx3_replay_frame *);
int ssx3_replay_frame_reset_metadata(struct ssx3_replay_frame *);
int ssx3_replay_frame_allocate(struct ssx3_replay_frame *,uint32_t);
int ssx3_replay_frame_bind(struct ssx3_replay_frame *,unsigned char *,uint32_t);
int ssx3_replay_frame_bind_native(struct ssx3_replay_frame *,struct ssx3_replay_frame *,unsigned char *,uint32_t);
int ssx3_replay_frame_close(struct ssx3_replay_frame *);
void ssx3_replay_frame_rewind_read(struct ssx3_replay_frame *);
int ssx3_replay_frame_rewind_write(struct ssx3_replay_frame *);
int ssx3_replay_frame_write(struct ssx3_replay_frame *,const void *,uint32_t);
int ssx3_replay_frame_program_id(struct ssx3_replay_frame *,const struct ssx3_wscript_program *,uint32_t *);
int ssx3_replay_frame_program_get(const struct ssx3_replay_frame *,uint32_t,const struct ssx3_wscript_program **);
int ssx3_replay_frame_collision_id(struct ssx3_replay_frame *,struct ssx3_grid_record12 *,uint32_t *);
int ssx3_replay_frame_collision_get(const struct ssx3_replay_frame *,uint32_t,struct ssx3_grid_record12 **);
int ssx3_replay_frame_remaining(const struct ssx3_replay_frame *,uint32_t *);
int ssx3_replay_frame_read(struct ssx3_replay_frame *,void *,uint32_t);
void ssx3_replay_frame_list_reset(struct ssx3_replay_frame_list *);
void ssx3_replay_frame_list_append(struct ssx3_replay_frame_list *,struct ssx3_replay_frame *);
void ssx3_replay_frame_list_remove(struct ssx3_replay_frame_list *,struct ssx3_replay_frame *);
/* Source admits a nonempty list before these two operations. */
struct ssx3_replay_frame *ssx3_replay_frame_list_pop(struct ssx3_replay_frame_list *);
struct ssx3_replay_frame *ssx3_replay_frame_list_find(const struct ssx3_replay_frame_list *,int32_t);
void ssx3_replay_frames_construct(struct ssx3_replay_frames *);
int ssx3_replay_frames_allocate(struct ssx3_replay_frames *);
int ssx3_replay_frames_rebuild_available(struct ssx3_replay_frames *);
int ssx3_replay_frames_can_close(const struct ssx3_replay_frames *);
int ssx3_replay_frames_can_close_after_loan(const struct ssx3_replay_frames *,const struct ssx3_replay_frame *);
int ssx3_replay_frames_close(struct ssx3_replay_frames *);
#endif
