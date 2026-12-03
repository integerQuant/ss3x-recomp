#ifndef SSX3_NATIVE_UI_SCREEN_ASSET_H
#define SSX3_NATIVE_UI_SCREEN_ASSET_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_ui_screen_asset {
 unsigned char *owned_expanded;
 const unsigned char *nodes,*actions;
 size_t node_bytes,action_bytes;
};
enum ssx3_ui_screen_asset_status { SSX3_UI_SCREEN_ASSET_OK,SSX3_UI_SCREEN_ASSET_MISSING,
 SSX3_UI_SCREEN_ASSET_INVALID,SSX3_UI_SCREEN_ASSET_NOMEM };
/* 1A8080/1A9690: lookup in the actual LUI screen directory, whose offsets
 * are relative to the directory itself, then expand the selected RefPack
 * record if needed. The LUI owner remains live for borrowed raw records. */
enum ssx3_ui_screen_asset_status ssx3_ui_screen_asset_open(struct ssx3_ui_screen_asset *,
 const void *lui,size_t bytes,uint32_t screen_id);
void ssx3_ui_screen_asset_close(struct ssx3_ui_screen_asset *);
#endif
