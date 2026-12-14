#ifndef SSX3_NATIVE_UI_CONTEXT_REGISTRATION_H
#define SSX3_NATIVE_UI_CONTEXT_REGISTRATION_H
#include "frontend/ui/engine.h"
/*1AAAB0: the Source UI actor admits a fresh native context and transfers its
 * list ownership. Its activation remains the later1AAF80 phase2 operation.
 * Existing registered contexts retain their actual owners through retirement. */
enum ssx3_ui_engine_status ssx3_ui_engine_register_primary(
 struct ssx3_ui_engine *,struct ssx3_ui_context *);
/* 1AAA60: admit a modal context at the primary head, suspending its real
 * parent (or the current primary head if the modal has no parent). */
enum ssx3_ui_engine_status ssx3_ui_engine_register_modal(
 struct ssx3_ui_engine *,struct ssx3_ui_context *);
/* 1AAB30 marks the intervening modal chain for retirement before inserting
 * the new real primary context. */
enum ssx3_ui_engine_status ssx3_ui_engine_replace_primary(
 struct ssx3_ui_engine *,struct ssx3_ui_context *);
/* 1AB280: insert into the primary list, preserving its current active
 * owner and the two source transition arguments. */
enum ssx3_ui_engine_status ssx3_ui_engine_register_ordinary(
 struct ssx3_ui_engine *,struct ssx3_ui_context *,int active,int transition);
/*1AA9C0: mark the first count real primary-list contexts for retirement. */
enum ssx3_ui_engine_status ssx3_ui_engine_request_close_primary(struct ssx3_ui_engine *,int32_t count);
#endif
