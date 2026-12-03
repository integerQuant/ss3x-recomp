#ifndef SSX3_NATIVE_EQUIPMENT_ROWS_H
#define SSX3_NATIVE_EQUIPMENT_ROWS_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_bolt_equipment;
struct ssx3_ui_object;
struct ssx3_ui_textures;
struct ssx3_ui_text_globals;
/* 86170/86390: row and checkbox borrow real screen/texture owners. */
int ssx3_equipment_row_update(struct ssx3_bolt_equipment *,size_t record,int buy_mode,
 int32_t credit,struct ssx3_ui_object *row,struct ssx3_ui_object *checkbox,
 const struct ssx3_ui_textures *,const struct ssx3_ui_text_globals *,int32_t *point_delta,int *error);
#endif
