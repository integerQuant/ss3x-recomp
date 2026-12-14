#include "rendering/renderer_process_lights.h"
#include "rendering/renderer_owner.h"
#include <stdlib.h>

struct ssx3_process_light_provider {
 struct ssx3_dynamic_lights *backing;
};

enum ssx3_process_lights_result ssx3_renderer_process_lights_construct(
 struct ssx3_renderer_process_lights *process,struct ssx3_render_world *world,
 struct ssx3_renderer_owner *renderer)
{
 if(!process||!world||!renderer||process->published||process->world||world->light_provider||
    renderer->world!=world||world->renderer!=&renderer->renderer)
  return SSX3_PROCESS_LIGHTS_INVALID;
 struct ssx3_process_light_provider *provider=malloc(sizeof *provider);
 if(!provider)return SSX3_PROCESS_LIGHTS_NO_MEMORY;
 /* The source constructor initializes its backing pointer and peak, but not
  * the pool baseline/cursor. Do not read those values until 1B9580 supplies
  * a real baseline. The native empty owner owns no light storage. */
 provider->backing=NULL;
 process->world=world;
 world->light_provider=provider;process->published=provider;
 return SSX3_PROCESS_LIGHTS_OK;
}

enum ssx3_process_lights_result ssx3_renderer_process_lights_initialize(
 struct ssx3_renderer_process_lights *process,int32_t baseline)
{
 if(!process||!process->published||process->published->backing||baseline<0||
    baseline>INT32_MAX-256)return SSX3_PROCESS_LIGHTS_INVALID;
 struct ssx3_process_light_provider *provider=process->published;
 struct ssx3_dynamic_lights *backing=calloc(1,sizeof *backing);
 if(!backing)return SSX3_PROCESS_LIGHTS_NO_MEMORY;
 if(!ssx3_dynamic_lights_open(backing,baseline)) {
  free(backing);
  return SSX3_PROCESS_LIGHTS_NO_MEMORY;
 }
 provider->backing=backing;
 return SSX3_PROCESS_LIGHTS_OK;
}

enum ssx3_process_lights_result ssx3_renderer_process_lights_reset(
 struct ssx3_renderer_process_lights *process)
{
 if(!process||!process->published)return SSX3_PROCESS_LIGHTS_INVALID;
 if(process->published->backing)ssx3_dynamic_lights_reset_cursor(process->published->backing);
 return SSX3_PROCESS_LIGHTS_OK;
}

enum ssx3_process_lights_result ssx3_renderer_process_lights_reset_world(
 struct ssx3_render_world *world)
{
 if(!world||!world->light_provider)
  return SSX3_PROCESS_LIGHTS_INVALID;
 if(world->light_provider->backing)ssx3_dynamic_lights_reset_cursor(world->light_provider->backing);
 return SSX3_PROCESS_LIGHTS_OK;
}

struct ssx3_dynamic_lights *ssx3_renderer_process_lights_backing(
 struct ssx3_renderer_process_lights *process)
{
 return process&&process->published ? process->published->backing : NULL;
}

void ssx3_renderer_process_lights_destroy(struct ssx3_renderer_process_lights *process)
{
 if(!process||!process->published)return;
 struct ssx3_process_light_provider *provider=process->published;
 if(provider->backing) {
  ssx3_dynamic_lights_close(provider->backing);
  free(provider->backing);
 }
 if(process->world&&process->world->light_provider==provider)
  process->world->light_provider=NULL;
 free(provider);
 process->published=NULL;process->world=NULL;
}
