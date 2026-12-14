#ifndef SSX3_NATIVE_PLAYER_MODEL_ATTACH_H
#define SSX3_NATIVE_PLAYER_MODEL_ATTACH_H
#include <stddef.h>
struct ssx3_character_process;struct ssx3_menu_mesh_scene;
/* 1EE30: the completed file and genuine Player scene stay owned until the
 * current operation succeeds. The cursor retains committed mesh insertions
 * across a native failure. */
struct ssx3_player_model_attach { size_t detail,part; };
int ssx3_player_model_attach_update(struct ssx3_player_model_attach *,
 const struct ssx3_character_process *,unsigned player,struct ssx3_menu_mesh_scene *,
 const unsigned char *file,size_t file_bytes,int *complete);
#endif
