#ifndef SSX3_NATIVE_WEATHER_PRODUCER_H
#define SSX3_NATIVE_WEATHER_PRODUCER_H
#include "native_weather.h"
#include "native_command_banks.h"
struct ssx3_weather_command {struct ssx3_command base;};
extern const struct ssx3_command_ops ssx3_weather_command_ops;
int ssx3_renderer_weather_pools_open(struct ssx3_renderer *);
void ssx3_renderer_weather_pools_close(struct ssx3_renderer *);
void ssx3_native_produce_weather(struct ssx3_renderer *,struct ssx3_command_banks *);
#endif
