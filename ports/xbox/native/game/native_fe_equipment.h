#ifndef SSX3_NATIVE_FE_EQUIPMENT_H
#define SSX3_NATIVE_FE_EQUIPMENT_H
#include <stdint.h>
struct ssx3_fe_equipment;
struct ssx3_native_first_state;
struct ssx3_ui_context;
int ssx3_fe_equipment_construct(struct ssx3_fe_equipment **,struct ssx3_native_first_state *,uint8_t player,int buy_mode,int switch_enabled,int *);
struct ssx3_ui_context *ssx3_fe_equipment_ui(struct ssx3_fe_equipment *);
int ssx3_fe_equipment_close(struct ssx3_fe_equipment **,int *);
#endif
