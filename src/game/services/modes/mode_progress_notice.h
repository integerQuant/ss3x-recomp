#ifndef SSX3_NATIVE_MODE_PROGRESS_NOTICE_H
#define SSX3_NATIVE_MODE_PROGRESS_NOTICE_H
struct ssx3_rider_award_services;struct ssx3_game_services_data;struct ssx3_native_replay;
struct ssx3_character_settings;
/* Return the first eligible invitation stage or -1 for none. */
int ssx3_mode_next_rival_invitation(const struct ssx3_character_settings *mapped,
 struct ssx3_character_settings *scores,const struct ssx3_character_settings *inbox,unsigned discipline);
/* A20C0 using the real selected-character profile, snapshot flags and RNG. */
int ssx3_mode_result_progress_notices(struct ssx3_rider_award_services *,const struct ssx3_game_services_data *,const struct ssx3_native_replay *);
int ssx3_mode_result_peak_notice(struct ssx3_rider_award_services *,const struct ssx3_game_services_data *,const struct ssx3_native_replay *,unsigned peak);
#endif
