#ifndef SSX3_NATIVE_PLAYER_PLACEMENT_QUERY_H
#define SSX3_NATIVE_PLAYER_PLACEMENT_QUERY_H
struct ssx3_player_world_owner;
struct ssx3_player_placement_shape;
struct ssx3_world_contact;
struct ssx3_world_placement_hint;
/* 1F0320: native error separately from the actual float result. Negative miss
 * leaves out untouched; actual World and resources remain caller-owned. */
int ssx3_player_world_placement(struct ssx3_player_world_owner *,
  const struct ssx3_player_placement_shape *,struct ssx3_world_contact *out,float *result);
int ssx3_player_world_placement_hint(struct ssx3_player_world_owner *,
 const struct ssx3_player_placement_shape *,struct ssx3_world_contact *out,float *result,struct ssx3_world_placement_hint *);
#endif
