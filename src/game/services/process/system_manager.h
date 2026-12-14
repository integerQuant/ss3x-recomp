#ifndef SSX3_NATIVE_SYSTEM_MANAGER_H
#define SSX3_NATIVE_SYSTEM_MANAGER_H
#include <stdint.h>
struct ssx3_native_game_loop;
/* Semantic native user preferences. Their genuine owner supplies live values;
 * no host region, locale, audio configuration or timezone is inferred. */
enum ssx3_system_video_mode { SSX3_SYSTEM_VIDEO_STANDARD=0, SSX3_SYSTEM_VIDEO_MODE_1=1, SSX3_SYSTEM_VIDEO_MODE_2=2 };
enum ssx3_system_audio_mode { SSX3_SYSTEM_AUDIO_MONO=0, SSX3_SYSTEM_AUDIO_DEFAULT=1, SSX3_SYSTEM_AUDIO_SURROUND=2 };
struct ssx3_system_calendar { uint16_t year,month,day,hour,minute,second; };
struct ssx3_native_game_region_service {
 void *owner;
 int (*read)(void *,uint32_t *region,int *success);
};
struct ssx3_system_preferences {
 enum ssx3_system_video_mode video_mode;
 enum ssx3_system_audio_mode audio_mode;
 uint8_t audio_option;
 int32_t language;
 unsigned language_requires_region;
 const struct ssx3_native_game_region_service *region;
};
/* Real local-calendar service, supplied by the native process owner with its
 * selected timezone policy. An absent service is an unsupported dependency. */
struct ssx3_system_calendar_service {
 void *owner;
 int (*read_local)(void *,struct ssx3_system_calendar *);
};
struct ssx3_native_system_manager {
 struct ssx3_native_game_loop *loop;
 int32_t first, second_value;
 int32_t second, minute, hour, year, month, day;
 uint32_t last_update;
 int32_t video_mode, audio_mode, language;
 uint8_t audio_option;
 unsigned construction_stage;
};
/* On a later service error *out retains its partial allocation for cleanup.
 * Never publish the result as process +8C until the function succeeds. */
int ssx3_system_manager_open(struct ssx3_native_system_manager **out,
 struct ssx3_native_game_loop *loop,const struct ssx3_system_preferences *preferences,
 const struct ssx3_system_calendar_service *calendar);
void ssx3_system_manager_close(struct ssx3_native_system_manager **owner);
int ssx3_system_manager_refresh(struct ssx3_native_system_manager *owner);
int ssx3_system_manager_time(struct ssx3_native_system_manager *owner,
 int32_t *hour,int32_t *minute,int32_t *second);
int ssx3_system_manager_date(struct ssx3_native_system_manager *owner,
 int32_t *day,int32_t *month,int32_t *year);
#endif
