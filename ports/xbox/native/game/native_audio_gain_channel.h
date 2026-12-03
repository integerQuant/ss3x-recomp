#ifndef SSX3_NATIVE_AUDIO_GAIN_CHANNEL_H
#define SSX3_NATIVE_AUDIO_GAIN_CHANNEL_H
#include <stddef.h>
#include <stdint.h>
/* Native spans are borrowed from the real live voice/asset owner. `first`
 * names the signed source index represented by entries[0]. */
struct ssx3_audio_gain_table {
 const int8_t *entries;
 int32_t first;
 size_t count;
};
struct ssx3_audio_gain_channel {
 uint8_t table_index;
 struct ssx3_audio_gain_table velocity_table, level_table;
};
/* 192FD0. The channel and table owners must remain live for this operation;
 * a NULL entries pointer means the original optional table is absent. A
 * failed table admission retains the original already-stored amplitude. */
int ssx3_audio_gain_channel_recalculate(const struct ssx3_audio_gain_channel *,int16_t volume,
 int16_t envelope,int8_t layer_volume,int8_t master_volume,float *actual_amplitude);
struct ssx3_audio_software_component;
/* 192860 software branch. The caller holds the shared audio actor lock and
 * owns the component and its established pan data throughout this call. */
int ssx3_audio_gain_channel_apply_software(float amplitude,
 struct ssx3_audio_software_component *,int8_t velocity,unsigned pan_channels);
#endif
