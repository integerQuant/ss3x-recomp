#include "native_renderer_frame.h"
#include "native_graphics_owner.h"
#include "native_renderer_numeric.h"
#include "native_texture_table.h"
#include <stdatomic.h>
#include <errno.h>
#include <string.h>
#include <stdio.h>

/* 1C0DC0: the signed game counter changes with original 32-bit wrapping.
 * Native bank backing has no negative bank; refuse that invalid selection at
 * the ownership boundary rather than forming a guest-address facade. */
static int select_relative(struct ssx3_renderer *r,struct ssx3_command_banks *banks,int delta)
{
 uint32_t bits;memcpy(&bits,&r->frame_number,sizeof bits);bits+=(uint32_t)delta;
 memcpy(&r->frame_number,&bits,sizeof bits);
 int index=r->frame_number%2;
 if (index<0) {ssx3_renderer_native_fail(r);return 0;}
 ssx3_command_bank_select(banks,(unsigned)index);return 1;
}
static int prior_tail(struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if (!select_relative(r,banks,-1)) return 0;
 if (r->frame_tail_callback) r->frame_tail_callback(r->frame_tail_context);
 if (ssx3_renderer_has_error(r) || !ssx3_renderer_select_matrix(r,0)) return 0;
 ssx3_command_bank_execute_before(banks,r,33);
 if (ssx3_renderer_has_error(r)) return 0;
 return select_relative(r,banks,1);
}
static int early_current(struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if (!select_relative(r,banks,-1)) return 0;
 if (!ssx3_renderer_update_projection_constants(r)) return 0;
 /* Authenticated 1C517D WBINVD host equivalent; no invented completion. */
 atomic_thread_fence(memory_order_seq_cst);
 if (!ssx3_renderer_select_matrix(r,0)) return 0;
 ssx3_command_bank_execute_before(banks,r,8);
 if (ssx3_renderer_has_error(r)) return 0;
 return select_relative(r,banks,1);
}
/* 1D1A50/1D19F0 and the 225C30 color boundary. The integer shifts are
 * intentional game arithmetic; do not clamp or reassociate conversions. */
static int frame_clear_and_fog(struct ssx3_renderer *r)
{
 uint32_t green=ssx3_native_original_color_component(r->clear_color_rgb[1])&255u;
 uint32_t red=ssx3_native_original_color_component(r->clear_color_rgb[0]);
 uint32_t blue=ssx3_native_original_color_component(r->clear_color_rgb[2])&255u;
 uint32_t packed=((((red<<8)|green)<<8)|blue)&0x00ffffffu;
 packed|=r->globals->clear_alpha<<24;
 ssx3_native_graphics_clear clear={0};
 clear.aspects=SSX3_CLEAR_DEPTH|SSX3_CLEAR_STENCIL;
 if (r->clear_color_enabled) clear.aspects|=SSX3_CLEAR_COLOR;
 clear.rgba[0]=(uint8_t)(packed>>16);clear.rgba[1]=(uint8_t)(packed>>8);
 clear.rgba[2]=(uint8_t)packed;clear.rgba[3]=(uint8_t)(packed>>24);
 clear.depth=1.0f;clear.stencil=0;
 uint32_t width=ssx3_renderer_frame_width(r);
 uint32_t height=ssx3_renderer_frame_height(r);
 if (ssx3_renderer_has_error(r) || !ssx3_renderer_frame_device_viewport(r,width,height,0.0f,1.0f) ||
     !ssx3_renderer_frame_clear_targets(r,&clear)) return 0;
 uint32_t fog0=ssx3_native_original_color_component(r->globals->fog_color[0]);
 uint32_t fog1=ssx3_native_original_color_component(r->globals->fog_color[1]);
 uint32_t fog2=ssx3_native_original_color_component(r->globals->fog_color[2]);
 uint32_t fog3=ssx3_native_original_color_component(r->globals->fog_color[3]);
 uint32_t fog=((((fog0<<8)|fog1)<<8|fog2)<<8)|fog3;
 /* 225C30 swaps the low and third bytes before the device sees color. */
 uint8_t rgba[4]={(uint8_t)(fog>>16),(uint8_t)(fog>>8),(uint8_t)fog,(uint8_t)(fog>>24)};
 return ssx3_renderer_frame_fog_color(r,rgba);
}
static void frame_failure(struct ssx3_renderer *r,struct ssx3_command_banks *banks,const char *stage)
{
 struct ssx3_graphics *g=r->graphics;
 fprintf(stderr,"RENDERER_FRAME_FAILURE stage=%s native=%d frame=%d banks=%zu/%zu selected=%u graphics=%u first=%d native_cause=%d cleanup=%d vk_status=%d vk_result=%d vk_has_result=%u vk_operation=%s vk_detail=\"%s\" packets=%u/%u candidate=%u retired=%u\n",
  stage,r->native_error,r->frame_number,banks->bank[0].used,banks->bank[1].used,banks->selected,
  g->failed,g->first_failure.code,g->first_failure.native_error,g->first_failure.cleanup_error,
  g->first_image_failure.status,g->first_image_failure.result,g->first_image_failure.has_result,g->first_image_failure.operation,g->first_image_failure.detail,
  g->packet_count,g->packet_active,g->frame_candidate!=NULL,r->textures.retired!=NULL);
 ssx3_renderer_native_fail(r);
}
void ssx3_native_renderer_frame(struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 const char *stage="prepare";
 uint32_t height=ssx3_renderer_frame_height(r);
 float height_f=ssx3_native_original_u32_f32(height);
 uint32_t width=ssx3_renderer_frame_width(r);
 float width_f=ssx3_native_original_u32_f32(width);
 if (ssx3_renderer_has_error(r) || !ssx3_renderer_frame_viewport(r,width_f,height_f) ||
     !ssx3_renderer_frame_scene_prepare(r)) {frame_failure(r,banks,stage);return;}
 stage="lock";if (!ssx3_renderer_frame_lock(r)) {frame_failure(r,banks,stage);return;}
 stage="prior_tail";int ok=prior_tail(r,banks);
 if (ok) {
  if (r->skip_present_once) r->skip_present_once=0;
  else {
   stage="present";ok=ssx3_renderer_frame_present(r);
   if(!ok&&!r->native_error&&r->graphics->failed&&
      r->graphics->first_failure.code==SSX3_NATIVE_GRAPHICS_HOST_CLOSED)r->native_error=ECANCELED;
  }
 }
 /* Capture spans this back buffer's clear and the next prior-bank tail. The
  * prior present has already committed; its new candidate begins here. */
 if(ok&&!r->graphics->frame_candidate){stage="capture";ok=ssx3_graphics_frame_capture_begin(r->graphics);}
 if (ok) {stage="clear_fog";ok=frame_clear_and_fog(r);}
 if (ok) {
  stage="sort_rotate";ssx3_command_bank_sort(r,banks);
  ok=!ssx3_renderer_has_error(r) && ssx3_renderer_frame_rotate_reset_map(r,banks);
 }
 if (ok) {stage="early_current";ok=early_current(r,banks);}
 if (ok) {stage="flush";ok=ssx3_graphics_flush(r->graphics);}
 /* The real frame has consumed its packets. Release only detached images
  * whose last admitted command has actually completed or retired. */
 if (ok && r->textures.retired) {stage="texture_reap";ok=ssx3_renderer_texture_reap_retired(r);}
 if (ok) *r->current_draw_state=r->globals->default_state;
 if (!ssx3_renderer_frame_unlock(r)) {if(ok)stage="unlock";ok=0;}
 if (!ok) {frame_failure(r,banks,stage);return;}
 r->frame_sequence+=1u;r->previous_frame_sequence=r->frame_sequence;
 /* The native Vulkan draw service owns attachment loads/stores and GPU
  * dependencies. Original SDK forced-ROP-read/debug-register notifications
  * belong to NV2A presentation technology and are retired here under the
  * owner's2026-11-13 modernization scope. Actual command submission, present,
  * clear, depth/stencil state and resource synchronization above remain. */
}
