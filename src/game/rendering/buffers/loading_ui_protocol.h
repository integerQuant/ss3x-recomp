/* READ-ONLY PROPOSAL: Main/S1 freeze required before tracked implementation. */
#ifndef SSX3_LOADING_UI_PROTOCOL_H
#define SSX3_LOADING_UI_PROTOCOL_H
#include <stddef.h>
#include <stdint.h>
#include "platform/common/graphics_jobs.h"
#define SSX3_LOADING_UI_LITERAL_V1 1u
#define SSX3_LOADING_UI_VERTICES 4u
#define SSX3_LOADING_UI_DEFINED_VERTEX_BYTES 32u
#define SSX3_LOADING_UI_NATIVE_STRIDE 48u
#define SSX3_LOADING_UI_UNIFORM_WORDS 44u
#define SSX3_LOADING_UI_REQUEST_SLOTS 8u
#define SSX3_GRAPHICS_SERVICE_SOURCE_OPCODE_FRAME 7u
typedef struct ssx3_loading_material_loan ssx3_loading_material_loan;
typedef struct ssx3_loading_material_native_hold ssx3_loading_material_native_hold;
struct ssx3_loading_material_view {
 uint64_t history_generation,object_generation,resource_generation;
 uint32_t source_texture_id,ordinal,width,height,row_stride;
 const unsigned char *rgba;size_t rgba_bytes;
};
enum ssx3_loading_material_code {SSX3_LOADING_MATERIAL_OK=0,
 SSX3_LOADING_MATERIAL_ARGUMENT,SSX3_LOADING_MATERIAL_THREAD,
 SSX3_LOADING_MATERIAL_STATE,SSX3_LOADING_MATERIAL_BUSY,
 SSX3_LOADING_MATERIAL_STALE,SSX3_LOADING_MATERIAL_PROFILE,
 SSX3_LOADING_MATERIAL_NOMEM,SSX3_LOADING_MATERIAL_NATIVE};
struct ssx3_loading_material_outcome {
 enum ssx3_loading_material_code code;uint32_t consumed,source_code,source_stage;
 int native_error; /* actual errno only; code/stage retain actual G4/C3 cause */
};
/* G4 provider. MAIN mutations; validate is PURE and grants no new hold.
 * Stable original hold**; loan release/source writer/revoke deny native holds. */
struct ssx3_loading_material_outcome ssx3_loading_material_native_retain(
 ssx3_loading_material_loan *,ssx3_loading_material_native_hold **);
int ssx3_loading_material_native_validate(const ssx3_loading_material_native_hold *,
 struct ssx3_loading_material_view *);
struct ssx3_loading_material_outcome ssx3_loading_material_native_release(
 ssx3_loading_material_native_hold **);
enum ssx3_loading_source_opcode {
 SSX3_LOADING_DRAW_PREVIOUS=1,SSX3_LOADING_DRAW_CURRENT,
 SSX3_LOADING_VIEWPORT_BEGIN,SSX3_LOADING_VIEWPORT_TAIL,
 SSX3_LOADING_CLEAR_TAIL,SSX3_LOADING_COLOR_FACTOR,
 SSX3_LOADING_POST_STATE_A,SSX3_LOADING_POST_STATE_B,
 SSX3_LOADING_PRESENT_PREVIOUS,SSX3_LOADING_PRESENT_MODE_BEGIN,
 SSX3_LOADING_PRESENT_MODE_END
};
/* Exact native receipts, not source header/cursor/physical/scanout fields.
 * Epoch0 means no committed content, never initialized-zero evidence. */
struct ssx3_loading_content {
 uint64_t resource_generation,color_generation[2],depth_generation;
 uint64_t content_epoch,color_epoch[2],depth_epoch;
 uint64_t clear_generation,draw_generation;
 uint32_t color_initialized[2],depth_initialized,uncertain;
};
struct ssx3_loading_source_call {
 uint64_t invocation,sequence,configuration,context_epoch,owner_epoch;
 uint32_t target,caller,block,returned,entry_esp,argument_words,arguments[6];
 uint32_t bank,descriptor;uint64_t descriptor_generation;
};
struct ssx3_loading_ui_draw {
 uint32_t material_index,source_texture_id,source_start_vertex;
 uint32_t source_state[5]; /* Actual20B source state, including source texture IDs. */
 unsigned char vertex[4][32]; /* Four separately authorized defined spans only. */
 /* std140176B: ATTR8..F 128B, c2/c3 32B, surfaceW/H/Zmax/reserved16B.
  * First40 words preserve source F32 bits; last4 are independently
  * filled/validated native resourceW/H,qualifiedZmax16777215,reserved0. Native storage supplies its own zero stride
  * padding; zero padding is not an original source read/content claim. */
 uint32_t uniform_words[44];
 uint32_t address_u,address_v; /* Exact source1 repeat /3 clamp-edge. */
};
enum ssx3_loading_present_content_policy {
 SSX3_LOADING_NOT_PRESENT=0,SSX3_LOADING_DEFINED_CONTENT=1,
 SSX3_LOADING_FIRST_UNDEFINED_CONTENT=2
};
typedef struct ssx3_source_opcode_frame_request {
 uint32_t version,profile;enum ssx3_loading_source_opcode opcode;
 uint64_t frame_epoch;uint32_t color_index;
 enum ssx3_loading_present_content_policy present_content_policy;
 uint64_t source_bank_history_generation; /* Original G1 typed history, not AL1. */
 struct ssx3_loading_source_call source;
 struct ssx3_loading_content expected;
 union {
  struct ssx3_loading_ui_draw draw;
  uint32_t viewport[6]; /* x,y,width,height,min/max F32 bits. */
  struct {uint32_t flags,argb,depth_bits,stencil;} clear;
  uint32_t state_value; /* Exact225C30/226F10/226EF0 CPU state projection. */
 } data;
} SourceOpcodeFrameRequest;
enum ssx3_loading_effect {
 SSX3_LOADING_CPU_STORED=1u,SSX3_LOADING_RECORDED=2u,
 SSX3_LOADING_SUBMITTED=4u,SSX3_LOADING_FENCE_COMPLETED=8u,
 SSX3_LOADING_CONTENT_COMMITTED=16u,SSX3_LOADING_SOURCE_TRANSFER_COMPLETED=32u,
 SSX3_LOADING_PRESENT_ACCEPTED=64u,SSX3_LOADING_PRESENT_RETIRED=128u,
 SSX3_LOADING_WINDOW_ACK=256u,SSX3_LOADING_NATIVE_DISPOSED=512u,
 SSX3_LOADING_JOB_RETIRED=1024u
};
struct ssx3_loading_native_receipt {
 uint64_t child_generation,frame_epoch,token,source_sequence;
 uint64_t service_generation,factory_generation;
 enum ssx3_loading_source_opcode opcode;uint32_t color_index,effects,complete;
 struct ssx3_loading_content before,after;
 uint64_t native_attempt,native_submission;
 uint64_t readback_publication,readback_content_epoch,readback_color_epoch,readback_depth_epoch;
 uint64_t queue_generation,producer_generation,job_generation;uint32_t queue_slot;
 uint64_t present_publication,pacing_frame;
 enum ssx3_loading_present_content_policy present_content_policy;
 uint32_t pixel_defined,pixel_oracle_checked,source_transport_completed;
 /* FIRST_UNDEFINED: allpixel/oracle fields0; actual transport/present bits
  * may be1. No view exposes pixels. Epochs/clear/draw counters remain0.
  * Real present/fence/ACK still required; no source initialization claimed. */
 uint32_t source_bank,source_texture_id,primitive,vertex_count;
 uint32_t actual_color_format,actual_depth_format,logical_depth_bits;
 uint32_t sub_pixel_precision_bits,sub_texel_precision_bits;
 int32_t native_result,cleanup_result;uint32_t has_native_result,has_cleanup_result;
};
/* PRESENT_PREVIOUS receipt identifies content BEFORE tail clear/current UI.
 * CURRENT draw completion is not current UI shown; no such visibility field.
 * A CPU-only operation/empty source list has no recorded/submitted/fence bits.
 * Empty lists produce no DRAW opcode at all. */
/* Exactly one bounded original registration in current service. No generic
 * backend callback/decoder, raw queue pointer, native handle or copied numeric
 * ID is resource authority. ORIGINAL registration stays at its fixed address
 * through unregister, and child owns all immutable request/material spans.
 * resolve/publish/retire run MAIN outside strict hooks and service locks;
 * no source thread holds the child lock while blocking on result/ACK.
 * native_current proves retained native owner/binding only; NEVER SOURCE TLS/PC.
 * SOURCE already authenticated the actual call before release-sealing its
 * immutable request slot. MAIN resolve consumes that exact sealed token; it
 * must not invoke the SOURCE binding current() callback.
 */
struct ssx3_host_graphics_outcome;
enum ssx3_loading_registry_code {SSX3_LOADING_REGISTRY_OK=0,
 SSX3_LOADING_REGISTRY_ARGUMENT,SSX3_LOADING_REGISTRY_STALE,
 SSX3_LOADING_REGISTRY_BUSY,SSX3_LOADING_REGISTRY_SOURCE,
 SSX3_LOADING_REGISTRY_LIMIT};
struct ssx3_loading_registration {
 const void *owner,*original_slot;uint64_t generation;
 uint64_t core_generation,service_generation,factory_generation,resource_generation;
 uint32_t request_slots; /* exactly8; backing preallocated by child */
 int (*native_current)(void *,const struct ssx3_loading_registration *);
 enum ssx3_loading_registry_code (*resolve)(void *,
  const struct ssx3_loading_registration *,uint64_t token,
  const ssx3_graphics_job_request *,const SourceOpcodeFrameRequest **,
  struct ssx3_loading_material_view materials[2]);
 void (*publish)(void *,const struct ssx3_loading_registration *,uint64_t token,
  const ssx3_graphics_job_ticket *,const struct ssx3_loading_native_receipt *,
  const struct ssx3_host_graphics_outcome *);
 enum ssx3_loading_registry_code (*retire)(void *,
  const struct ssx3_loading_registration *,uint64_t token);
 void *opaque;
};
#endif
