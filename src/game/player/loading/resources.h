#ifndef SSX3_NATIVE_PLAYER_RESOURCES_H
#define SSX3_NATIVE_PLAYER_RESOURCES_H
#include "audio/process/sound_cancel_outcome.h"
struct ssx3_player;
struct ssx3_render_world;
struct ssx3_scene_spatial_owner;
struct ssx3_player_focus_list;
/* 24320's owned resource construction, before real script registration and
 * the enclosing Physics/Human constructors. Fresh zeroed Human/AI allocation
 * is the authenticated139C0/13C60 allocator policy. This does not publish a
 * constructed, loaded or ready Player. Failure retains the actual owners. */
int ssx3_player_resources_construct(struct ssx3_player *,struct ssx3_render_world *,
 struct ssx3_scene_spatial_owner *);
/*24320 after20980 and F6490, before F4890. The full class constructor uses
 * this phase so Script construction is not moved past resource allocation. */
int ssx3_player_resources_construct_after_script(struct ssx3_player *,struct ssx3_render_world *,struct ssx3_scene_spatial_owner *);
/* The enclosing Source owner first joins Player update/draw, sound subject
 * retirement and script removal. This is20B10's subsequent resource order.
 * resources_started==0 is the consumed receipt, including a late error. */
int ssx3_player_resources_close(struct ssx3_player *,struct ssx3_player_focus_list *);
int ssx3_player_resources_close_continue(struct ssx3_player *,struct ssx3_player_focus_list *,struct ssx3_sound_cancel_outcome *);
#endif
