#ifndef SSX3_NATIVE_AUDIO_FRONTEND_BANK_H
#define SSX3_NATIVE_AUDIO_FRONTEND_BANK_H
#include "native_audio_banks_config.h"
#include "native_ui_file.h"
#include "native_audio_pt07.h"
#include "native_audio_gain_channel.h"
/* Range selection in 193940 is signed and applies to each descriptor, not
 * to the bank entry as a whole. Other descriptor fields are still required
 * before an event may start a voice. */
struct ssx3_audio_envelope_point { int32_t duration,value; };
struct ssx3_audio_instrument_range {
 int8_t key_min,key_max,velocity_min,velocity_max;
 int8_t root_note,pan,pan_random,volume,volume_random,send_level,priority;
 uint16_t capability_request;
 int16_t pitch_cents,pitch_random,group_pitch_random;
 struct { const unsigned char *data; size_t size; } notifications[4];
 unsigned notification_count;
 int8_t envelope_start,envelope_count,initial_level,pitch_bend_range;
 uint8_t unsupported_modulation;
 /* 19140D..19147F: authored periodic gain/pitch tables borrow bank bytes. */
 struct ssx3_audio_gain_table gain_modulation,pitch_modulation;
 uint8_t gain_period,pitch_period;
 int8_t gain_random_phase,pitch_random_phase;
 int16_t pitch_modulation_depth;
 /* 1914D5..19159B: six signed per-channel pan offsets from tags 47..4C. */
 int16_t channel_pan_offset[6];
 struct ssx3_audio_envelope_point *envelope;
 struct ssx3_audio_sample_description sample;
};
struct ssx3_audio_instrument_ranges {
 struct ssx3_audio_instrument_range *layers;
 size_t count;
};
/* One real FDBC0 slot-zero owner. File and buffer survive any later native
 * decoder/voice failure; no sound operation is claimed by reading a bank. */
struct ssx3_audio_frontend_bank {
 struct ssx3_ui_file source;
 char *path;
 /* Decoded once at load admission; entries borrow the owned bank bytes. */
 const unsigned char **sample_headers;
 struct ssx3_audio_sample_description *samples;
 struct ssx3_audio_instrument_ranges *instrument_ranges;
 size_t sample_count,active_voices;
 unsigned samples_prepared;
 size_t next_config_entry;
};
enum ssx3_audio_bank_result {SSX3_AUDIO_BANK_OK,SSX3_AUDIO_BANK_INVALID,
 SSX3_AUDIO_BANK_NOMEM,SSX3_AUDIO_BANK_FILE,SSX3_AUDIO_BANK_UNSUPPORTED};
enum ssx3_audio_bank_result ssx3_audio_frontend_bank_load(
 struct ssx3_audio_frontend_bank *,const struct ssx3_audio_banks_config *,
 struct ssx3_native_file_channel *,int priority);
int ssx3_audio_frontend_bank_close(struct ssx3_audio_frontend_bank *,struct ssx3_native_file_channel *);
int ssx3_audio_instrument_ranges_decode(struct ssx3_audio_instrument_ranges *,
 const unsigned char *bank,size_t bytes,const unsigned char *header);
#endif
