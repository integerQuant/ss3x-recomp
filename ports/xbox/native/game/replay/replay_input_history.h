#ifndef SSX3_NATIVE_REPLAY_INPUT_HISTORY_H
#define SSX3_NATIVE_REPLAY_INPUT_HISTORY_H
#include <stdint.h>
/* EFF20's 4096 compressed input records are game data: two meaningful
 * 32-bit words per entry. They contain no executable references. The Human
 * borrows a real channel owned by Replay; it never owns the Replay process. */
struct ssx3_replay_input_record {uint32_t first,second;};
struct ssx3_replay_input_channel {
 struct ssx3_replay_input_record *records;
 int32_t count,cursor,remaining;
};
struct ssx3_replay_input_history {struct ssx3_replay_input_channel *channels[2];};
/* EFFC0/EFF60 use low12 of first as the actual repetition count. Incoming
 * Human packets have those bits clear. A full channel requests Replay's real
 * capacity stop; it neither appends nor reports an allocation failure. */
struct ssx3_native_replay;
int ssx3_replay_input_record(struct ssx3_replay_input_channel *,struct ssx3_native_replay *,
 const struct ssx3_replay_input_record *);
/* EFDA0 always clears the output, including the genuine exhausted decline. */
int ssx3_replay_input_read(struct ssx3_replay_input_channel *,struct ssx3_replay_input_record *,int *read);
/* EFE10 fails a seek past the end without changing either cursor. */
int ssx3_replay_input_seek(struct ssx3_replay_input_channel *,uint32_t frame,int *found);
/* EFD40's original retained run is cumulative-frame+1, NOT the elapsed
 * prefix. The caller must supply a frame within recorded data. */
int ssx3_replay_input_truncate(struct ssx3_replay_input_channel *,uint32_t frame);
/* At Replay's real constructor, before any Human may acquire a channel. */
void ssx3_replay_input_history_construct(struct ssx3_replay_input_history *);
/* EE390: no free slot is a genuine successful decline (*out==NULL).
 * Actual allocation failure is reported independently as native errno. */
int ssx3_replay_input_history_acquire(struct ssx3_replay_input_history *,struct ssx3_replay_input_channel **out);
/* EFD30 resets cursors only, preserving the allocated record bytes. */
void ssx3_replay_input_channel_reset(struct ssx3_replay_input_channel *);
/* EEBF0: a NULL or foreign channel is a real no-op. A matched channel is
 * consumed and cleared only after its actual record backing is released. */
void ssx3_replay_input_history_release(struct ssx3_replay_input_history *,struct ssx3_replay_input_channel **);
/* The real Human users must retire before their enclosing Replay owner. */
int ssx3_replay_input_history_close(struct ssx3_replay_input_history *);
#endif
