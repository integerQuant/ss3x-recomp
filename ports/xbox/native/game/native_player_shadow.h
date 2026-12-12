#ifndef SSX3_NATIVE_PLAYER_SHADOW_H
#define SSX3_NATIVE_PLAYER_SHADOW_H
#include <stdint.h>
#include <stddef.h>
struct ssx3_renderer;
struct ssx3_start_shadow_key {
 uintptr_t player,scene;
 uint64_t cut,row,epoch,generation,serial;
 int mode,state;
 int32_t controller;
};
int ssx3_player_start_shadow_matches(const struct ssx3_start_shadow_key *,const struct ssx3_start_shadow_key *);
/* 1B2990/1B29E0/1B29B0: actual Player-owned shadow image. This owner
 * is not a substitute for the source's separate shadow render operation. */
struct ssx3_player_shadow { struct ssx3_renderer *renderer;int32_t selector;uint32_t width,height;int allocation_failure;int32_t bone_indices[6]; float draw_direction[3],draw_origin[3],draw_normal[3],draw_plane_w,draw_basis[16],draw_projection[16],draw_texture[16],draw_capture[16],draw_extent[4],draw_viewport[8];unsigned draw_prepared; };
/* Fresh zero-initialized native owner; refuses an already-owned image. */
int ssx3_player_shadow_construct(struct ssx3_player_shadow *,struct ssx3_renderer *);
int ssx3_player_shadow_allocate(struct ssx3_player_shadow *);
/* 1B2070: live model bone indices for the later native shadow producer. */
void ssx3_player_shadow_set_bones(struct ssx3_player_shadow *,const int32_t bones[6]);
int ssx3_player_shadow_close(struct ssx3_player_shadow *);
void ssx3_player_shadow_colors(int,float [4],float [4]);
int ssx3_player_shadow_prepare_pose(struct ssx3_player_shadow *,const float (*)[16],size_t,int32_t,int32_t,const float [3],float);
#endif
