#ifndef SSX3_NATIVE_UI_ENGINE_H
#define SSX3_NATIVE_UI_ENGINE_H
#include "frontend/ui/screen.h"
#include "frontend/ui/context.h"
struct ssx3_ui_locale;
struct ssx3_ui_fonts;
struct ssx3_ui_text_globals;
/* Typed native equivalent of UIEngine's optional sound object. A NULL
 * pointer selects the original no-effect fallback 82DD0. */
struct ssx3_ui_sound {int (*play)(struct ssx3_ui_sound *,uint32_t,int *native_error);};
/* The actual UIEngine owns the shared decoded animation definitions and its
 * live screen list. Its serialized LUI backing remains a load-time owner. */
struct ssx3_ui_textures;
struct ssx3_native_ui_input;
struct ssx3_ui_engine {
 const _Atomic uint64_t *autosave_notice;
 struct ssx3_ui_animations animations;
 struct ssx3_ui_engine_delegate *delegate;
 struct ssx3_ui_locale *locale;
 struct ssx3_ui_fonts *fonts;
 struct ssx3_ui_text_globals *text_globals;
 struct ssx3_ui_textures *textures; /* Actual1A8010 owner, retained through teardown. */
 struct ssx3_ui_sound *sound;
 struct ssx3_native_ui_input *input; /* CD102: owned OV provider. */
 int native_error;
 const void *lui_bytes;size_t lui_size;
 struct ssx3_ui_context *first_context,*last_context;
 /* 1AA960 traverses this separately owned manager list first. */
 struct ssx3_ui_context *first_primary_context,*last_primary_context;
 /* A failed parent notification retains the real child through retry/cleanup. */
 struct ssx3_ui_context *pending_primary;
 struct ssx3_ui_context *first_retiring_context,*last_retiring_context;
 unsigned retirement_depth;
};
enum ssx3_ui_engine_status {SSX3_UI_ENGINE_OK,SSX3_UI_ENGINE_INVALID,
 SSX3_UI_ENGINE_NOMEM,SSX3_UI_ENGINE_UNSUPPORTED,SSX3_UI_ENGINE_NOT_FOUND};
/*1A8110: fresh owner construction; never reset a loaded engine. */
void ssx3_ui_engine_construct(struct ssx3_ui_engine *);
/* Call at 1AC5F0's real owner-publication point, before XSH loading. */
int ssx3_ui_engine_load_animations(struct ssx3_ui_engine *,const void *lui,size_t bytes);
/* 1A8080/1A9690/1A81E0/1AA560. Once registered, *out retains the real
 * partially constructed screen on failure so its owner can clean it up. */
enum ssx3_ui_engine_status ssx3_ui_engine_open_screen(struct ssx3_ui_engine *,
 struct ssx3_ui_screen **out,struct ssx3_ui_context *,uint32_t id,const float initial_vector[3]);
void ssx3_ui_context_close_screen(struct ssx3_ui_context *,struct ssx3_ui_screen *);
void ssx3_ui_context_close_screens(struct ssx3_ui_context *);
static inline int ssx3_ui_context_close_screens_callback(struct ssx3_ui_context *context,int *native_error)
{if(native_error)*native_error=0;ssx3_ui_context_close_screens(context);return 1;}
/* 1A8550 releases owned screens, then unlinks a registered context. The
 * concrete actor frees its context only after this returns. */
void ssx3_ui_context_unlink(struct ssx3_ui_context *);
/* 1AB192: unlink before the concrete allocation destructor. */
int ssx3_ui_context_retire(struct ssx3_ui_context *);
int ssx3_ui_engine_retire_pending(struct ssx3_ui_engine *);
void ssx3_ui_context_close(struct ssx3_ui_context *);
/* The actor must establish that all screens are gone before releasing the
 * definitions they reference; the outer source teardown join remains open. */
/* 1A78A0 frees LUI before the later screen/context lists. Native decoded
 * definitions remain owned until those consumers close. */
void ssx3_ui_engine_release_lui(struct ssx3_ui_engine *);
int ssx3_ui_engine_close_animations(struct ssx3_ui_engine *);
#endif
