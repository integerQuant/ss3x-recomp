#ifndef SSX3_NATIVE_STARTUP_ARCHIVES_H
#define SSX3_NATIVE_STARTUP_ARCHIVES_H
#include "services/io/file_channel.h"
/* Actual E2170 providers, retained through their distinct E2054/E20C6
 * teardown phases and all archive readers. All calls belong to Source. */
struct ssx3_native_startup_archives {
 struct ssx3_native_file_channel *channel;
 struct ssx3_native_file_provider *audio[4],*script,*model,*characters[11],*reward;
 struct ssx3_native_file_result failure;
 int native_error,close_error;
};
int ssx3_native_startup_archives_open(struct ssx3_native_startup_archives *,struct ssx3_native_file_channel *);
int ssx3_native_startup_archives_close_data(struct ssx3_native_startup_archives *);
int ssx3_native_startup_archives_close_audio(struct ssx3_native_startup_archives *);
#endif
