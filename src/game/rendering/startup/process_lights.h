#ifndef SSX3_NATIVE_RENDERER_PROCESS_LIGHTS_H
#define SSX3_NATIVE_RENDERER_PROCESS_LIGHTS_H
#include "rendering/scene/dynamic_lights.h"

struct ssx3_renderer_owner;
struct ssx3_render_world;
struct ssx3_process_light_provider;

/* The Source actor owns publication and serializes every operation on it.
 * A constructed provider need not have received its separate pool setup. */
struct ssx3_renderer_process_lights {
 struct ssx3_render_world *world;
 struct ssx3_process_light_provider *published;
};
enum ssx3_process_lights_result {
 SSX3_PROCESS_LIGHTS_OK,
 SSX3_PROCESS_LIGHTS_INVALID,
 SSX3_PROCESS_LIGHTS_NO_MEMORY,
 SSX3_PROCESS_LIGHTS_NOT_INITIALIZED
};

/* Called at the real E1C05 point, after the renderer has been constructed
 * and published. Failure leaves an existing process publication untouched. */
enum ssx3_process_lights_result ssx3_renderer_process_lights_construct(
 struct ssx3_renderer_process_lights *,struct ssx3_render_world *,
 struct ssx3_renderer_owner *);
/* Separate provider virtual +8 (1B9580). The connected startup constructs
 * the empty provider; no reached caller or baseline is established here.
 * A later real caller supplies its own baseline. */
enum ssx3_process_lights_result ssx3_renderer_process_lights_initialize(
 struct ssx3_renderer_process_lights *,int32_t baseline);
/* 1BD160 reset. A constructed but empty provider has no observable cursor;
 * allocation and lookup remain unavailable until real pool initialization. */
enum ssx3_process_lights_result ssx3_renderer_process_lights_reset(
 struct ssx3_renderer_process_lights *);
/* Resolve the live process publication at Source operation admission. */
enum ssx3_process_lights_result ssx3_renderer_process_lights_reset_world(
 struct ssx3_render_world *);
/* Access to the actual backing requires the same Source actor admission. */
struct ssx3_dynamic_lights *ssx3_renderer_process_lights_backing(
 struct ssx3_renderer_process_lights *);
void ssx3_renderer_process_lights_destroy(struct ssx3_renderer_process_lights *);
#endif
