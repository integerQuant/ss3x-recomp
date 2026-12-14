#ifndef SSX3_NATIVE_WEATHER_PRODUCER_H
#define SSX3_NATIVE_WEATHER_PRODUCER_H
#include "scene/weather/weather.h"
#include "rendering/commands/command_banks.h"
struct ssx3_weather_command {
 struct ssx3_command base;
 struct ssx3_native_weather *weather;
 unsigned owned,executed,cancelled,executing;
};
extern const struct ssx3_command_ops ssx3_weather_command_ops;
int ssx3_renderer_weather_pools_open(struct ssx3_renderer *);
int ssx3_renderer_weather_pools_close(struct ssx3_renderer *);
int ssx3_renderer_weather_cancel(struct ssx3_renderer *);
void ssx3_native_produce_weather(struct ssx3_renderer *,struct ssx3_command_banks *);
#endif
