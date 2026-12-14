#ifndef SSX3_NATIVE_CONTROLLER_H
#define SSX3_NATIVE_CONTROLLER_H
#include "input/input_sample.h"
#include "platform/common/input_map.h"
#include "input/input_owner.h"
#include <stddef.h>
struct ssx3_native_controller;
/* Destinations 0–7 are the named digital enum, 8–15 the pressure enum and
 * 16–19 the axis enum. Action indices are resolved against the copied map at
 * admission; changes to that map require actual owner replacement. */
struct ssx3_native_control_binding {uint32_t action_id,destination,threshold_q16;int sign;};
struct ssx3_native_controller_result {ssx3_host_input_code host,rumble,absent_reason,cleanup;ssx3_host_input_map_code map;int native_error;unsigned sample_count;};
int ssx3_native_controller_open(struct ssx3_native_controller **,struct ssx3_native_input_owner *,const ssx3_host_input_selection *,const ssx3_host_input_map_config *,const struct ssx3_native_control_binding *,size_t,int allow_shared_actions,int clamp_range,uint32_t refresh_interval_ms,uint32_t actual_rumble_duration_ms,struct ssx3_native_controller_result *);
/* Called by the actual native device-roster owner, serialized with sampling. */
/* A source can be created unbound (selection/config/bindings all NULL).
 * Binding replacement is an actual roster/session ownership transfer after
 * sampling has quiesced and the previous host device has closed. */
int ssx3_native_controller_bind(struct ssx3_native_controller *,const ssx3_host_input_selection *,const ssx3_host_input_map_config *,const struct ssx3_native_control_binding *,size_t,int allow_shared_actions,int clamp_range,struct ssx3_native_controller_result *);
/* Original process default: resolve the live SDL controller for this logical
 * port at each sample and use its actual profile, without a guest report. */
int ssx3_native_controller_use_default(struct ssx3_native_controller *,unsigned);
struct ssx3_native_input_owner *ssx3_native_controller_input_owner(const struct ssx3_native_controller *);
/* 75D70: observes the genuinely opened native device handle. It does
 * not sample, open a device, or infer presence from replay/control values. */
int ssx3_native_controller_has_handle(const struct ssx3_native_controller *);
int ssx3_native_controller_set_present(struct ssx3_native_controller *,int);
/* Actual roster/session transfer only, after the sampler and rumble pump
 * quiesce; failed device cleanup retains the binding for retry. */
int ssx3_native_controller_unbind(struct ssx3_native_controller *,struct ssx3_native_controller_result *);
int ssx3_native_controller_set_motor_strength(struct ssx3_native_controller *,unsigned motor,float strength);
/* MAIN calls this after the host has actually stopped and drained motors. */
void ssx3_native_controller_focus_withdrawn(struct ssx3_native_controller *);
/* A successful disconnected/no-handle sample reports count 0 and leaves out
 * untouched. Nonzero host/mapper failures remain explicit and may accompany a
 * real 24-control sample when actual rumble failed after the poll. Rumble
 * status is reported separately because the source ignores SetState status. */
int ssx3_native_controller_sample_raw(struct ssx3_native_controller *,struct ssx3_native_controller_state *,struct ssx3_native_controller_result *);
int ssx3_native_controller_sample(struct ssx3_native_controller *,const struct ssx3_native_input_calibration [24],struct ssx3_native_input_controls *,struct ssx3_native_controller_result *);
/* MAIN calls this from its normal SDL pump; nonzero accepted rumble is
 * genuinely renewed before the backend duration expires. */
int ssx3_native_controller_pump_rumble(struct ssx3_native_controller *,struct ssx3_native_controller_result *);
int ssx3_native_controller_close(struct ssx3_native_controller **,struct ssx3_native_controller_result *);
#endif
