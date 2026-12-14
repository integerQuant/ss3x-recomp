#ifndef SSX3_NATIVE_UI_TEXTURES_H
#define SSX3_NATIVE_UI_TEXTURES_H
#include <stddef.h>
#include <stdint.h>
#include "rendering/textures/texture_registry.h"
#include "frontend/ui/file.h"
#include "frontend/ui/engine.h"
/* Owned 1A7A70 texture pages and decoded LUI texture entries. The four
 * coordinate values are copied bit-for-bit; their consumers own the actual
 * rendering interpretation. */
struct ssx3_ui_texture_element {
 int32_t texture_selector;
 float scale[2], coordinate[4];
 uint32_t identifier;
};
enum ssx3_ui_load_failure {SSX3_UI_LOAD_NONE,SSX3_UI_LOAD_OTHER,SSX3_UI_LOAD_TEXTURE,SSX3_UI_LOAD_XSH_CLOSE};
struct ssx3_ui_guide {
 uint32_t screen,object;
 int8_t offset[4][2];
};
struct ssx3_ui_textures {
 struct ssx3_ui_guide guides[64];
 size_t guide_count;
 struct ssx3_ui_engine *engine; /* Bound once at actual asset admission. */
 int32_t *selectors;
 size_t selector_count, loaded_count;
 struct ssx3_ui_texture_element *elements;
 size_t element_count, cleanup_cursor;
 struct ssx3_texture_load_outcome texture_error;
 enum ssx3_ui_load_failure load_failure;
 struct ssx3_ui_file lui, temporary_xsh;
 const void *layout_section;
 size_t layout_bytes;
};
int32_t ssx3_ui_pause_atlas(const struct ssx3_ui_textures *);
/* XSH backing and decoded directory stay alive through this synchronous call.
 * A failed upload can leave a real partial selector in the owner. */
/* 1A8010 loads the LUI first, publishes its layout section, then loads
 * XSH pages and decodes the LUI element section. */
int ssx3_ui_assets_load(struct ssx3_ui_textures *,struct ssx3_ui_engine *,struct ssx3_renderer *,
 struct ssx3_native_file_channel *,const char *base_name,const int32_t *live_priority);
int ssx3_ui_textures_load_xsh(struct ssx3_ui_textures *,struct ssx3_renderer *,
 struct ssx3_native_file_channel *,const char *base_name,int priority);
int ssx3_ui_texture_pages_load(struct ssx3_ui_textures *,struct ssx3_renderer *,
 const struct ssx3_texture_asset_collection *);
/* Called after releasing the temporary XSH, with the admitted LUI element
 * table and its actual byte extent. The LUI owner retains that backing. */
int ssx3_ui_texture_elements_load(struct ssx3_ui_textures *,const void *,size_t);
/* 1A78A0 frees the LUI before other UI subowners are destroyed. */
int ssx3_ui_assets_release_lui(struct ssx3_ui_textures *,struct ssx3_ui_engine *,struct ssx3_native_file_channel *,int priority);
/* 1A7650 removes the pages in directory order, then frees both arrays.
 * Real texture-removal failures retain the cursor for retry. */
int ssx3_ui_textures_close(struct ssx3_ui_textures *,struct ssx3_renderer *,
 struct ssx3_native_file_channel *,int priority);
#endif
