#ifndef SSX3_NATIVE_INPUT_DELIVERY_H
#define SSX3_NATIVE_INPUT_DELIVERY_H
#include <stdint.h>
struct ssx3_native_control_snapshot;struct ssx3_native_game_controls;
struct ssx3_native_input_deferred;struct ssx3_native_ui_controller;
struct ssx3_native_input_backlog {
 struct ssx3_native_input_deferred *first,*last;
};
int ssx3_native_input_backlog_push(struct ssx3_native_input_backlog *,const struct ssx3_native_ui_controller *);
int ssx3_native_input_backlog_view(const struct ssx3_native_input_backlog *,struct ssx3_native_ui_controller *);
void ssx3_native_input_backlog_read(struct ssx3_native_input_backlog *,const struct ssx3_native_game_controls *);
void ssx3_native_input_backlog_move(struct ssx3_native_input_backlog *,struct ssx3_native_input_backlog *);
int ssx3_native_input_backlog_cancel(struct ssx3_native_input_backlog *,uint64_t *);
struct ssx3_native_input_delivery {
 struct ssx3_native_input_backlog backlog;
 struct ssx3_native_control_snapshot *seen[4],*active;
 uint64_t generation,next_token,token;unsigned port,retiring;
};
struct ssx3_native_input_delivery_loan {struct ssx3_native_control_snapshot *snapshot;uint64_t generation,token;unsigned port,held;};
int ssx3_native_input_delivery_init(struct ssx3_native_input_delivery *);
int ssx3_native_input_delivery_begin(struct ssx3_native_input_delivery *,struct ssx3_native_control_snapshot *,unsigned,struct ssx3_native_game_controls *,struct ssx3_native_input_delivery_loan *);
int ssx3_native_input_delivery_finish(struct ssx3_native_input_delivery *,struct ssx3_native_input_delivery_loan *,unsigned);
int ssx3_native_input_delivery_retire(struct ssx3_native_input_delivery *);
#endif
