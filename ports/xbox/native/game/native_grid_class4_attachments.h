#ifndef SSX3_NATIVE_GRID_CLASS4_ATTACHMENTS_H
#define SSX3_NATIVE_GRID_CLASS4_ATTACHMENTS_H
#include <stdint.h>
#include "native_particle_curve.h"
struct ssx3_native_game_process_context;struct ssx3_grid_object;struct ssx3_grid_child2;
struct ssx3_grid_particle_child {
 struct ssx3_grid_particle_child *next;struct ssx3_native_game_process_context *process;
 unsigned source_kind;struct ssx3_grid_child2 *track;struct ssx3_grid_object *object;int32_t icon,part,angular_step;float color[4],size,angle;
 struct ssx3_particle_emitter_parameters parameters;struct ssx3_particle_emitter emitter;float transform[16];
};
struct ssx3_grid_class4_controller;struct ssx3_grid_spline_instance;struct ssx3_grid_uv_attachment;struct ssx3_grid_texture_attachment;
/* Source 1E4030 container: controller at +0, spline list at +1C. */
struct ssx3_grid_class4_attachments {
 struct ssx3_grid_class4_controller *controller;
 struct ssx3_grid_uv_attachment *uv; /* Source +4 */
 struct ssx3_grid_texture_attachment *texture; /* Source +8 */
 struct ssx3_grid_impulse_attachment *impulse; /* Source +0C */
 struct ssx3_grid_particle_child *particles; /* Source list at +14. */
 struct ssx3_grid_spline_instance *splines;
};
struct ssx3_render_world;struct ssx3_renderer;
int ssx3_grid_particle_attach(struct ssx3_grid_class4_attachments **,struct ssx3_native_game_process_context *,struct ssx3_render_world *,const float [16],const struct ssx3_particle_emitter_parameters *);
int ssx3_grid_particle_draw(struct ssx3_grid_class4_attachments *,const struct ssx3_render_world *,struct ssx3_renderer *);
int ssx3_grid_particle_frame(struct ssx3_grid_class4_attachments *);
void ssx3_grid_particle_command(struct ssx3_grid_class4_attachments *,int);
void ssx3_grid_particle_close(struct ssx3_grid_class4_attachments *);
int ssx3_grid_attachment_preframe(struct ssx3_grid_class4_attachments *);
int ssx3_grid_attachment_event(struct ssx3_grid_class4_attachments *,int32_t,float);
void ssx3_grid_attachment_close_extra(struct ssx3_grid_class4_attachments *);
#endif
