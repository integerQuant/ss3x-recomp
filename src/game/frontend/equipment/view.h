#ifndef SSX3_NATIVE_EQUIPMENT_VIEW_H
#define SSX3_NATIVE_EQUIPMENT_VIEW_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_bolt_equipment;
struct ssx3_ui_menu;
/* Actual category stack and sorted 85EB0 list. No UI node or actor is owned. */
struct ssx3_equipment_view {
 struct ssx3_bolt_equipment *equipment;
 size_t entries[0x20d],count;
 int32_t categories[20],depth,type_filter;
 int buy_mode;
};
int ssx3_equipment_view_open(struct ssx3_equipment_view *,struct ssx3_bolt_equipment *,int buy_mode,int32_t type_filter);
void ssx3_equipment_view_close(struct ssx3_equipment_view *);
int ssx3_equipment_view_refresh(struct ssx3_equipment_view *,int32_t category);
/* 87D50 notice 6 rebuilds the parent list; 87F80 query 7 then pops. */
int ssx3_equipment_view_prepare_back(struct ssx3_equipment_view *,int *nested);
/* 860D0 removes a bought row and adjusts actual menu byte selection/window. */
int ssx3_equipment_view_remove(struct ssx3_equipment_view *,size_t selected,struct ssx3_ui_menu *,int *removed);
/* 87F80 case 6 reads the real menu window and 86170 row deltas. */
int ssx3_equipment_view_query_select(const struct ssx3_equipment_view *,const struct ssx3_ui_menu *,
 const int32_t row_deltas[6],int32_t current_points,uint32_t *answer);
int ssx3_equipment_view_query(struct ssx3_equipment_view *,uint32_t code,uint32_t index,uint32_t *answer);
#endif
