#ifndef SSX3_NATIVE_FE_CHARACTER_SELECT_H
#define SSX3_NATIVE_FE_CHARACTER_SELECT_H
#include <stdint.h>
struct ssx3_native_first_state;
struct ssx3_ui_context;
struct ssx3_ui_context_ops;
struct ssx3_fe_character_select;
int ssx3_fe_character_rotate_quaternion(float [4],const float [3],float);
/* 88440 and 88370: read the actual FE delegate assignments for prior players.
 * The allocation remains in *slot after any failure; concrete methods are
 * not published before full review. */
int ssx3_fe_character_select_construct(struct ssx3_fe_character_select **slot,
 struct ssx3_native_first_state *,uint8_t player,int *native_error);
struct ssx3_ui_context *ssx3_fe_character_select_context(struct ssx3_fe_character_select *);
/* Actual code-8 profile successor, with the selected controller as input. */
/* Actual code5 caller, with the real selected command/controller as inputs. */
int ssx3_fe_character_select_confirm(struct ssx3_fe_character_select *,uint32_t,int8_t,int *native_error);
int ssx3_fe_character_select_open_profile(struct ssx3_fe_character_select *,int8_t,int *native_error);
int ssx3_fe_character_select_close(struct ssx3_fe_character_select **slot,int *native_error);
int ssx3_fe_character_select_activate(struct ssx3_fe_character_select *,int *native_error);
const struct ssx3_ui_context_ops *ssx3_fe_character_select_operations(void);
/* Actual88B40 model pose/activation operation, shared with its UI callers. */
int ssx3_fe_character_select_update_pose(struct ssx3_fe_character_select *,int *native_error);
#endif
