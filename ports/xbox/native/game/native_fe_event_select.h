#ifndef SSX3_NATIVE_FE_EVENT_SELECT_H
#define SSX3_NATIVE_FE_EVENT_SELECT_H
#include <stdint.h>
struct ssx3_fe_event_select;
struct ssx3_native_first_state;
struct ssx3_ui_context;
struct ssx3_map_textures;
int ssx3_fe_event_select_construct(struct ssx3_fe_event_select **,struct ssx3_native_first_state *,struct ssx3_map_textures *,int8_t player,int *native_error);
struct ssx3_ui_context *ssx3_fe_event_select_context(struct ssx3_fe_event_select *);
int ssx3_fe_event_select_close(struct ssx3_fe_event_select **,int *native_error);
#endif
