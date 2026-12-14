#ifndef SSX3_NATIVE_MODE_PENDING_NOTICE_H
#define SSX3_NATIVE_MODE_PENDING_NOTICE_H
struct ssx3_rider_award_services;struct ssx3_native_replay;
/* A2FF0 and A2490/A25C0: real snapshot flags, queued notices and Replay. */
int ssx3_mode_result_flush_pending_notices(struct ssx3_rider_award_services *,const struct ssx3_native_replay *);
int ssx3_mode_result_defer_notice(struct ssx3_rider_award_services *,const struct ssx3_native_replay *,unsigned event,int choice);
int ssx3_mode_result_mark_peak_notice(struct ssx3_rider_award_services *,const struct ssx3_native_replay *,unsigned peak);
#endif
