#ifndef SSX3_NATIVE_SCRIPT_PROGRAM_ASSET_H
#define SSX3_NATIVE_SCRIPT_PROGRAM_ASSET_H
#include "scripts/runtime/script_curve_value.h"
#include "scripts/runtime/script_event_value.h"
#include "scripts/runtime/script_pulse_value.h"
#include "services/io/owned_archive.h"
#include <stddef.h>
#include <stdint.h>
/* The encoded metadata views are retained asset data; each observer must
 * decode its own actual metadata before executing it. They are never guest
 * addresses or executable native object layouts. */
struct ssx3_script_program_local {
 uint16_t kind;
 const unsigned char *encoded_payload;
 size_t encoded_bytes;
 unsigned decoded;
 union {
  struct ssx3_native_script_curve_asset curve;
  struct ssx3_native_script_event_asset event;
  struct ssx3_native_script_pulse_asset pulse;
 } value;
};
/* Command5 metadata consumed by F6540/F6850 and Player22F70. Decode the
 * authored bytes once at program admission; live callers borrow typed fields. */
struct ssx3_script_rider_metadata {
 int8_t target,relative_frame;
 int16_t player_mask;
 uint8_t flags[4];
 float translation[3],rotation_degrees[3];
};
struct ssx3_script_program_command {
 uint32_t time;
 uint8_t observer_key,local_count;
 const unsigned char *encoded_metadata;
 size_t metadata_bytes;
 struct ssx3_script_program_local *locals;
 size_t locals_decoded;
 struct ssx3_script_rider_metadata rider;
};
struct ssx3_script_program_scope {
 struct ssx3_script_program_command *commands;
 size_t command_count,commands_decoded;
 uint32_t source_command_count;
};
/* The two signed-frame transition tuples at ISB+20 and ISB+28. */
struct ssx3_script_program_transition {
 int8_t type,color;
 int16_t fade_in,hold,fade_out;
};
struct ssx3_script_program_asset {
 struct ssx3_native_owned_archive *archive;
 struct ssx3_script_program_scope *scopes;
 size_t scope_count,scopes_decoded,task_uses;
 uint32_t header_word4,header_word8,resource_id,source_key;
 uint8_t relative_frame_mode;
 struct ssx3_script_program_transition start_transition,end_transition;
 const unsigned char *encoded_header_prefix,*encoded_header_suffix;
 size_t header_suffix_bytes;
};
/* F2510/F1C20/F1F00 loading boundary; the archive owns metadata views.
 * Failures preserve no published program and report the actual native error. */
int ssx3_script_program_asset_open(struct ssx3_script_program_asset *,struct ssx3_native_owned_archive *,const struct ssx3_native_archive_node *,uint32_t source_key,int *native_error);
/* F1F00 prepares each local at the actual activation point, in source order. */
int ssx3_script_program_local_prepare(struct ssx3_script_program_local *,int *native_error);
/* Source actor serializes task ownership transfers and program teardown. */
int ssx3_script_program_asset_task_retain(struct ssx3_script_program_asset *);
int ssx3_script_program_asset_task_release(struct ssx3_script_program_asset *);
int ssx3_script_program_asset_close(struct ssx3_script_program_asset *);
#endif
