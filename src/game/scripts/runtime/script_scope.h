#ifndef SSX3_NATIVE_SCRIPT_SCOPE_H
#define SSX3_NATIVE_SCRIPT_SCOPE_H
#include "scripts/runtime/script_arena.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_sound_cancel_outcome;
struct ssx3_native_script_local;
struct ssx3_native_script_scope;
struct ssx3_script_program_command;
struct ssx3_native_script_event_item;
struct ssx3_native_script_pulse_item;
/* F1D50 and the value virtual getters return live native values. The
 * discriminant comes from the admitted local definition. */
struct ssx3_native_script_value_view {
 unsigned kind;
 union { float scalar; uint32_t count; } current;
 union { const void *curve_extra; struct ssx3_native_script_event_item *events;
         const struct ssx3_native_script_pulse_item *pulses; } extra;
};
/* F72C0 uses local zero; the attached handler's admission establishes that
 * this live scope has such a value for the entire operation. */
void ssx3_native_script_scope_first_value(const struct ssx3_native_script_scope *,struct ssx3_native_script_value_view *);
/* F71B0 reads the three live current/extra pairs followed by six current
 * values. A single operation admission bounds the complete native read.
 * Returns native errno, or zero after writing all requested views. */
int ssx3_native_script_scope_read_values(const struct ssx3_native_script_scope *,
 struct ssx3_native_script_value_view *,size_t count);
struct ssx3_native_script_handler;
struct ssx3_native_script_task;
struct ssx3_native_script_observer_registry;
/* Native owner of one F1F00 local list. This initial admitted branch covers
 * curve, event and pulse locals with no command observer; other kinds/observers refuse rather
 * than silently discarding their real effects. */
struct ssx3_native_script_scope {
 struct ssx3_native_script_arena *arena;
 const struct ssx3_script_program_command *command;
 const struct ssx3_native_script_task *task;
 int32_t script_id; /* Actual owning task identity, established at admission. */
 struct ssx3_native_script_lease locals_storage;
 struct ssx3_native_script_local *locals;
 size_t count,constructed;
 uint32_t changed;
 struct ssx3_native_script_handler *observer;
 struct ssx3_native_script_observer_registry *observer_registry;
 unsigned char animated,active,pending_notification;
 /* A callback borrows this scope only during the synchronous call. Partial
  * native failure requires actual close/unwind before another game update;
  * replaying that tick would repeat effects already performed. */
 int native_error,close_operation_error,close_cleanup_error;unsigned closing;
 unsigned char dispatching;
};
/* `records` contains the admitted serialized local records, each with a
 * 16-bit kind, a 16-bit payload length and that exact payload. */
int ssx3_native_script_scope_open_curves(struct ssx3_native_script_scope *,
 struct ssx3_native_script_arena *,const void *records,size_t bytes,uint8_t count,
 int has_real_observer,int *native_error);
/* F1F00 over admitted native command/local owners. Observer dispatch must
 * establish its own actual handler before admitting the observer branch. */
int ssx3_native_script_scope_open_program(struct ssx3_native_script_scope *,struct ssx3_native_script_arena *,struct ssx3_script_program_command *,int has_real_observer,int *native_error);
int32_t ssx3_native_script_scope_next_boundary(const struct ssx3_native_script_scope *);
int ssx3_native_script_scope_update_values(struct ssx3_native_script_scope *,float time,float elapsed,unsigned char *animated,uint32_t *changed,int *native_error);
/* F1CA0 dispatches the actual initial change mask before clearing it. */
int ssx3_native_script_scope_flush(struct ssx3_native_script_scope *,unsigned char *animated,int *native_error);
/* Internal F2810/F2350 close, only for a retiring task. */
int ssx3_native_script_scope_close_retiring_continue(struct ssx3_native_script_scope *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_script_scope_close_curves_continue(struct ssx3_native_script_scope *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_script_scope_close_retiring(struct ssx3_native_script_scope *,int *native_error);
int ssx3_native_script_scope_close_curves(struct ssx3_native_script_scope *,int *native_error);
int ssx3_native_script_scope_reset(struct ssx3_native_script_scope *,unsigned char *,int *);
#endif
