#ifndef SSX3_NATIVE_UI_PREFERENCES_H
#define SSX3_NATIVE_UI_PREFERENCES_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_ui_preferences {uint8_t *values;size_t count;};
/* The fresh owner is zero-initialized. 7EB40/7E3C0: one process owner,
 * reset at first-state start and freed
 * at first-state stop after its live UI consumers have retired. */
int ssx3_ui_preferences_open(struct ssx3_ui_preferences *,int *native_error);
void ssx3_ui_preferences_close(struct ssx3_ui_preferences *);
/* Admit each actual context ID once; thereafter its actor directly reads
 * and writes the returned owned byte, which remains live until close. */
int ssx3_ui_preferences_bind(struct ssx3_ui_preferences *,int8_t index,uint8_t **slot);
#endif
