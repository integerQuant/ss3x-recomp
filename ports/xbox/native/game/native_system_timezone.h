#ifndef SSX3_NATIVE_SYSTEM_TIMEZONE_H
#define SSX3_NATIVE_SYSTEM_TIMEZONE_H
#include "native_system_manager.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_timezone_transition { uint8_t month,week,weekday,hour; };
struct ssx3_native_system_timezone {
 int32_t bias,standard_bias,daylight_bias;
 struct ssx3_native_timezone_transition standard,daylight;
 unsigned daylight_enabled,settings_available,host_local;
};
/* Decode one authentic 256-byte EEPROM image at the native input boundary. */
int ssx3_native_system_timezone_decode(struct ssx3_native_system_timezone *,const unsigned char *,size_t);
int ssx3_native_system_local_calendar(void *,struct ssx3_system_calendar *);
int ssx3_native_system_calendar_seed(const struct ssx3_native_system_timezone *,uint32_t *);
int ssx3_native_system_file_calendar(void *,uint64_t,struct ssx3_system_calendar *);
/* Original-encoded values from the actual configured launch policy; NULL means
 * the authenticated EEPROM user settings are used unchanged. */
struct ssx3_native_original_preferences_override {uint32_t video,audio,language;};
struct ssx3_native_system_preferences_owner {
 struct ssx3_system_preferences preferences;
 struct ssx3_native_system_timezone timezone;
};
/* Boot video mode is a genuine native platform fact; game region is acquired only on demand,
 * not encoded in the EEPROM image. */
int ssx3_native_system_preferences_decode(struct ssx3_native_system_preferences_owner *,
 const unsigned char *,size_t,uint32_t boot_video_mode,const struct ssx3_native_game_region_service *region,
 const struct ssx3_native_original_preferences_override *);
/* The file is the actual 256-byte input, selected by the outer process.
 * Native file errors are returned and no data is retained after decode. */
int ssx3_native_system_preferences_load(struct ssx3_native_system_preferences_owner *,
 const char *path,uint32_t boot_video_mode,const struct ssx3_native_game_region_service *region,
 const struct ssx3_native_original_preferences_override *);
/* Existing selected native production policy: video 0, audio 0, language 1,
 * logical connector 1. The caller supplies the real settings-file path. */
int ssx3_native_system_preferences_load_production(struct ssx3_native_system_preferences_owner *,const char *path);
#endif
