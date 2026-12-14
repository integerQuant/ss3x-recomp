#ifndef SSX3_NATIVE_PLAYER_LOAD_LIST_H
#define SSX3_NATIVE_PLAYER_LOAD_LIST_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_character_process;struct ssx3_bolt_catalog;struct ssx3_bolt_equipment;struct ssx3_bolt_detail;
/* 1EAE0 returns references into the live 4CE70 catalog. The owning character
 * process and selected equipment remain alive while the load list is in use. */
struct ssx3_player_load_list {
 const struct ssx3_character_process *characters;
 const struct ssx3_bolt_catalog *catalog;
 const struct ssx3_bolt_equipment *equipment;
 const struct ssx3_bolt_detail **items;
 size_t count;
 int32_t character,variant,profile;
};
int ssx3_player_load_list_open(struct ssx3_player_load_list *,const struct ssx3_character_process *,unsigned);
void ssx3_player_load_list_close(struct ssx3_player_load_list *);
#endif
