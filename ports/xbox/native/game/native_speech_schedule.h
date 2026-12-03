#ifndef SSX3_NATIVE_SPEECH_SCHEDULE_H
#define SSX3_NATIVE_SPEECH_SCHEDULE_H
#include "native_speech_random.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_process_callbacks;struct ssx3_speech_events;struct ssx3_speech_event_record;struct ssx3_speech_banks;struct ssx3_speech_bank;
/* The actual game event has a packed identifier and up to 19 integer
 * parameters. Only supplied parameters are admitted to later consumers. */
struct ssx3_speech_request {uint32_t event_id;int32_t parameters[19];size_t parameter_count;};
struct ssx3_speech_play_request {int32_t bank_slot;uint32_t offset,length,event_id;int32_t owner_token;uint16_t bank_variant;uint8_t category,record;};
struct ssx3_speech_dispatch {
 struct {uint32_t event_id;unsigned first,count;} selected[8];
 struct ssx3_speech_play_request requests[48];
 int32_t group;unsigned selected_count,request_count,current,current_request,building;
 int32_t group_count;
 struct ssx3_speech_bank *held_bank;unsigned selection_taken;
};
struct ssx3_speech_pending_event {
 const struct ssx3_speech_event_record *record;
 struct ssx3_speech_request request;
 uint32_t tick;uint16_t sequence;int16_t next;
 uint8_t category,active;uint16_t chained;
};
struct ssx3_speech_schedule {
 struct ssx3_process_callbacks *callbacks;struct ssx3_speech_events *events;
 struct ssx3_speech_random random;
 struct ssx3_speech_pending_event pending[16];
 int32_t count[8],last[8],first[8];
 uint32_t previous_event[8],group_mode[8],time_offset;
 int32_t previous_count[8];
 uint32_t last_tick,bank_selector;uint16_t sequence;unsigned busy,reading,started,newer_guaranteed;
 int32_t bytes_per_second;
 struct ssx3_speech_dispatch dispatch;
};
/* 1A0160/1A0320/19F530 scheduling state, using the actual process tick
 * owner and the real 106B60 game-RNG draw. Caller owns serialization. */
int ssx3_speech_schedule_start(struct ssx3_speech_schedule *,struct ssx3_process_callbacks *,struct ssx3_speech_events *,struct ssx3_game_random *);
int ssx3_speech_schedule_set_bank_selector(struct ssx3_speech_schedule *,struct ssx3_speech_banks *,uint32_t);
/* 19F590 queues a real event or returns the source decline through queued. */
int ssx3_speech_schedule_enqueue(struct ssx3_speech_schedule *,const struct ssx3_speech_request *,int *queued);
/* 19FB90/19FC60 selection, including predecessor and group-mode filters. */
int ssx3_speech_schedule_select(struct ssx3_speech_schedule *,unsigned group,int *slot);
/* 19FE30 applies the real preceding-event retirement for the chosen slot. */
int ssx3_speech_schedule_prepare(struct ssx3_speech_schedule *,unsigned slot);
int ssx3_speech_schedule_repeat_allowed(const struct ssx3_speech_schedule *,unsigned slot);
int ssx3_speech_schedule_note_started(struct ssx3_speech_schedule *,unsigned group,uint32_t event_id);
int ssx3_speech_schedule_finish(struct ssx3_speech_schedule *,unsigned slot);
/* 1A0C80 consumes the real speech RNG to order all decoded choices. */
int ssx3_speech_schedule_choice_order(struct ssx3_speech_schedule *,unsigned slot,uint8_t *,size_t capacity);
int ssx3_speech_schedule_choice_passes(struct ssx3_speech_schedule *,unsigned slot,size_t choice,int *passes);
int ssx3_speech_schedule_choice_conditions(const struct ssx3_speech_schedule *,unsigned slot,size_t choice,int *passes);
int ssx3_speech_schedule_choice_mode(const struct ssx3_speech_schedule *,unsigned slot,size_t choice,int32_t mode,uint8_t enabled,uint8_t disabled,int *passes);
int ssx3_speech_schedule_argument_mask(const struct ssx3_speech_schedule *,unsigned slot,uint32_t *mask);
int ssx3_speech_schedule_choice_matches_mask(const struct ssx3_speech_schedule *,unsigned slot,size_t choice,uint32_t mask,int *matches);
/* 1A0F10 resolves one choice group against the real live bank table. */
int ssx3_speech_schedule_group_bank(const struct ssx3_speech_schedule *,const struct ssx3_speech_banks *,unsigned slot,size_t choice,size_t group,int16_t *bank,int16_t *selector);
/* Retire a synchronous operation loan after its native callback failed and
 * the owning actor has excluded new readers for teardown. */
int ssx3_speech_schedule_release_failed_borrow(struct ssx3_speech_schedule *);
int ssx3_speech_schedule_stop(struct ssx3_speech_schedule *);
#endif
