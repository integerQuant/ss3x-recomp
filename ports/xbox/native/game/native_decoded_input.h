#ifndef SSX3_NATIVE_DECODED_INPUT_H
#define SSX3_NATIVE_DECODED_INPUT_H
#include "native_input_consumer.h"
#include <stddef.h>
#include "native_input_timeline.h"
struct ssx3_native_decoded_input;
enum { SSX3_REPLAY_CONTROLS_BYTES=4+24*16 };
int ssx3_native_replay_controls_pack(const struct ssx3_native_game_controls *,unsigned char *);
int ssx3_native_replay_controls_unpack(const unsigned char *,struct ssx3_native_game_controls *);
struct ssx3_native_decoded_replay_image;
int ssx3_native_decoded_replay_validate(const struct ssx3_native_decoded_replay_image *);
struct ssx3_native_decoded_snapshot {
 uint64_t generation,sequence,begin_ns,end_ns;
 uint8_t known[4];
 struct ssx3_native_game_controls channels[4];
};
struct ssx3_native_decoded_loan {const struct ssx3_native_decoded_snapshot *snapshot;uint64_t generation,reader_token,token,sequence;unsigned kind;};
struct ssx3_native_decoded_replay_image {
 uint32_t version,has_committed,has_pending;
 uint64_t lead_ns;
 struct ssx3_native_input_calibration calibration[24];
 struct ssx3_native_game_controls decoder[4],staged[4];
 struct ssx3_native_decoded_snapshot committed,pending;
 struct ssx3_native_input_timeline_image timeline;
};
int ssx3_native_decoded_input_replay_encode(const struct ssx3_native_decoded_replay_image *,void **,size_t *);
int ssx3_native_decoded_input_replay_decode(const void *,size_t,struct ssx3_native_decoded_replay_image *);
int ssx3_native_decoded_input_replay_capture(struct ssx3_native_decoded_input *,uint64_t,struct ssx3_native_decoded_replay_image *);
int ssx3_native_decoded_input_replay_restore(struct ssx3_native_decoded_input **,const struct ssx3_native_decoded_replay_image *,uint64_t);
typedef int (*ssx3_native_decoded_register)(void *,struct ssx3_native_input_timeline **,struct ssx3_native_input_reader *);
int ssx3_native_decoded_input_open(struct ssx3_native_decoded_input **,const struct ssx3_native_input_calibration [24],ssx3_native_decoded_register,void *);
int ssx3_native_decoded_input_adopt(struct ssx3_native_decoded_input **,struct ssx3_native_input_timeline *,struct ssx3_native_input_reader *,const struct ssx3_native_input_calibration [24]);
int ssx3_native_decoded_input_seed_source(struct ssx3_native_decoded_input *,const struct ssx3_native_decoded_snapshot *);
int ssx3_native_decoded_input_rebase_source(struct ssx3_native_decoded_input *,const struct ssx3_native_decoded_snapshot *);
int ssx3_native_decoded_input_claim(struct ssx3_native_decoded_input *,uint64_t,struct ssx3_native_decoded_loan *);
int ssx3_native_decoded_input_release(struct ssx3_native_decoded_input *,struct ssx3_native_decoded_loan *);
int ssx3_native_decoded_input_commit(struct ssx3_native_decoded_input *,struct ssx3_native_decoded_loan *);
int ssx3_native_decoded_input_held(struct ssx3_native_decoded_input *,uint64_t,struct ssx3_native_decoded_loan *);
int ssx3_native_decoded_input_view(const struct ssx3_native_decoded_input *,const struct ssx3_native_decoded_loan *,const struct ssx3_native_decoded_snapshot **);
int ssx3_native_decoded_input_uses_timeline(const struct ssx3_native_decoded_input *,const struct ssx3_native_input_timeline *);
int ssx3_native_decoded_input_status(const struct ssx3_native_decoded_input *);
int ssx3_native_decoded_input_quiescent(const struct ssx3_native_decoded_input *,uint64_t);
int ssx3_native_decoded_input_close(struct ssx3_native_decoded_input **);
int ssx3_native_decoded_input_cancel(struct ssx3_native_decoded_input **);
#endif
