#include "rendering/startup/graphics_owner.h"
#include "platform/common/frame_profile.h"
#include "rendering/startup/graphics_wait.h"
#include "rendering/display/graphics_display.h"
#include "rendering/buffers/targets.h"
#include "platform/common/video_quality.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

enum lighting_mode {
    LIGHTING_MODE_REFERENCE=0,
    LIGHTING_MODE_EXACT=1,
    LIGHTING_MODE_BEAM_DEPTH_ALPHA_OFF=2,
    LIGHTING_MODE_BEAM_DEPTH=3,
    LIGHTING_MODE_BEAM_RATE_ALPHA_OFF=4,
    LIGHTING_MODE_BEAM_RATE=5
};
enum lighting_fallback_reason {
    LIGHTING_FB_MODE_REF=0,
    LIGHTING_FB_UNSUPPORTED_SHADER=1,
    LIGHTING_FB_DISABLED_STAGE=2,
    LIGHTING_FB_UNKNOWN_GEOMETRY=3,
    LIGHTING_FB_PREPASS_OR_WARP=4,
    LIGHTING_FB_TARGET_OR_MSAA=5,
    LIGHTING_FB_RASTER_STATE=6,
    LIGHTING_FB_ALPHA_TEST=7,
    LIGHTING_FB_DEPTH_OR_STENCIL=8,
    LIGHTING_FB_VISIBILITY_QUERY=9,
    LIGHTING_FB_UNSUPPORTED_VIEW=10,
    LIGHTING_FB_VRS_UNSUPPORTED=11,
    LIGHTING_FB_NOT_SSAA=12
};
static const char *lighting_mode_name(unsigned mode)
{
    switch(mode){
    case LIGHTING_MODE_EXACT:return "exact";
    case LIGHTING_MODE_BEAM_DEPTH_ALPHA_OFF:return "beam_depth_alpha_off";
    case LIGHTING_MODE_BEAM_DEPTH:return "beam_depth";
    case LIGHTING_MODE_BEAM_RATE_ALPHA_OFF:return "beam_rate_alpha_off";
    case LIGHTING_MODE_BEAM_RATE:return "beam_rate";
    default:return "reference";
    }
}
static void resolve_lighting_mode(struct ssx3_graphics *g)
{
    if(g->lighting_mode_ready)return;
    int saved=errno;
    const char *env=getenv("SSX3_LIGHTING_MODE");
    if(env&&!strcmp(env,"exact"))g->lighting_mode=LIGHTING_MODE_EXACT;
    else if(env&&!strcmp(env,"beam_depth_alpha_off"))g->lighting_mode=LIGHTING_MODE_BEAM_DEPTH_ALPHA_OFF;
    else if(env&&!strcmp(env,"beam_depth"))g->lighting_mode=LIGHTING_MODE_BEAM_DEPTH;
    else if(env&&!strcmp(env,"beam_rate_alpha_off"))g->lighting_mode=LIGHTING_MODE_BEAM_RATE_ALPHA_OFF;
    else if(env&&!strcmp(env,"beam_rate"))g->lighting_mode=LIGHTING_MODE_BEAM_RATE;
    else g->lighting_mode=LIGHTING_MODE_REFERENCE;
    errno=saved;
    g->lighting_mode_ready=1;
}
static void maybe_select_beam_rate(struct ssx3_graphics *g,struct ssx3_vk_runtime_draw_request *s,int allow_rate)
{
    if(!allow_rate)return;
    if(!(g->vrs_single_sample_mask&(1u<<SSX3_VK_SHADING_RATE_2X2))){
        ++g->lighting_fallback_counts[LIGHTING_FB_VRS_UNSUPPORTED];
        return;
    }
    struct ssx3_host_video_quality quality;
    ssx3_startup_native_graphics_texture_quality(g->producer,&quality);
    if(quality.antialiasing!=SSX3_HOST_AA_SSAA_2X||g->target_samples!=1u){
        ++g->lighting_fallback_counts[LIGHTING_FB_NOT_SSAA];
        return;
    }
    s->shading_rate=SSX3_VK_SHADING_RATE_2X2;
    ++g->lighting_rate_2x2_count;
}
static void select_fragment_variant(struct ssx3_graphics *g,struct ssx3_vk_runtime_draw_request *s)
{
    unsigned beam_ineligible=g->patch_beam_ineligible_reason;
    g->patch_beam_ineligible_reason=0;
    s->fragment_variant=SSX3_VK_FRAG_VARIANT_REFERENCE;
    s->shading_rate=SSX3_VK_SHADING_RATE_1X1;
    resolve_lighting_mode(g);
    if(g->lighting_mode==LIGHTING_MODE_REFERENCE){
        ++g->lighting_variant_counts[SSX3_VK_FRAG_VARIANT_REFERENCE];
        ++g->lighting_fallback_counts[LIGHTING_FB_MODE_REF];
        return;
    }
    if(s->vertex_layout!=SSX3_VK_VERTEX_PATCH){
        ++g->lighting_variant_counts[SSX3_VK_FRAG_VARIANT_REFERENCE];
        ++g->lighting_fallback_counts[LIGHTING_FB_UNSUPPORTED_SHADER];
        return;
    }
    if(s->patch_disabled_textures){
        ++g->lighting_variant_counts[SSX3_VK_FRAG_VARIANT_REFERENCE];
        ++g->lighting_fallback_counts[LIGHTING_FB_DISABLED_STAGE];
        return;
    }
    int surface_or_special=s->fragment_kind==SSX3_VK_FRAGMENT_PATCH_SURFACE||
        s->fragment_kind==SSX3_VK_FRAGMENT_PATCH_SPECIAL;
    int no_alpha=!s->alpha_discard&&!s->alpha_test;
    int no_depth=(!s->depth_enable||s->depth_func==VK_COMPARE_OP_ALWAYS)&&
        !s->depth_write&&!s->stencil_enable&&!s->measure_visibility&&!s->scenery_id;
    int recorded_fallback=0;
    if(s->fragment_kind==SSX3_VK_FRAGMENT_PATCH_SPECIAL&&
       g->lighting_mode>=LIGHTING_MODE_BEAM_DEPTH_ALPHA_OFF){
        int full_vp=s->viewport.x==0.0f&&s->viewport.y==0.0f&&
            s->viewport.width==(float)s->width&&s->viewport.height==(float)s->height&&
            s->viewport.minDepth==0.0f&&s->viewport.maxDepth==1.0f;
        if(beam_ineligible==1u){
            ++g->lighting_fallback_counts[LIGHTING_FB_PREPASS_OR_WARP];
            recorded_fallback=1;
        }else if(beam_ineligible==2u||!g->depth_target||g->target_samples!=1u||g->frame_candidate){
            ++g->lighting_fallback_counts[LIGHTING_FB_TARGET_OR_MSAA];
            recorded_fallback=1;
        }else if(!s->beam_classified){
            ++g->lighting_fallback_counts[LIGHTING_FB_UNKNOWN_GEOMETRY];
            recorded_fallback=1;
        }else if(s->profile_view>=2u){
            ++g->lighting_fallback_counts[LIGHTING_FB_UNSUPPORTED_VIEW];
            recorded_fallback=1;
        }else if(s->measure_visibility||s->scenery_id){
            ++g->lighting_fallback_counts[LIGHTING_FB_VISIBILITY_QUERY];
            recorded_fallback=1;
        }else if(!(s->depth_enable&&!s->depth_write&&s->depth_func==VK_COMPARE_OP_LESS_OR_EQUAL&&!s->stencil_enable)){
            ++g->lighting_fallback_counts[LIGHTING_FB_DEPTH_OR_STENCIL];
            recorded_fallback=1;
        }else if(!(s->cull_mode==VK_CULL_MODE_NONE&&s->blend_enable&&
                   s->blend_equation==VK_BLEND_OP_ADD&&
                   s->blend_src==VK_BLEND_FACTOR_SRC_ALPHA&&
                   s->blend_dst==VK_BLEND_FACTOR_ONE&&
                   (s->color_mask==7u||s->color_mask==15u)&&full_vp)){
            ++g->lighting_fallback_counts[LIGHTING_FB_RASTER_STATE];
            recorded_fallback=1;
        }else if(s->alpha_discard){
            ++g->lighting_fallback_counts[LIGHTING_FB_ALPHA_TEST];
            recorded_fallback=1;
        }else if(!s->alpha_test){
            s->fragment_variant=SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_NO_ALPHA;
            maybe_select_beam_rate(g,s,g->lighting_mode>=LIGHTING_MODE_BEAM_RATE_ALPHA_OFF);
            ++g->lighting_variant_counts[s->fragment_variant];
            return;
        }else if(g->lighting_mode>=LIGHTING_MODE_BEAM_DEPTH){
            s->fragment_variant=SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_ALPHA;
            maybe_select_beam_rate(g,s,g->lighting_mode>=LIGHTING_MODE_BEAM_RATE);
            ++g->lighting_variant_counts[s->fragment_variant];
            return;
        }else{
            ++g->lighting_fallback_counts[LIGHTING_FB_ALPHA_TEST];
            recorded_fallback=1;
        }
    }
    if(surface_or_special&&no_alpha&&no_depth)
        s->fragment_variant=SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA_NO_DEPTH;
    else if(surface_or_special&&no_depth)
        s->fragment_variant=SSX3_VK_FRAG_VARIANT_EXACT_NO_DEPTH;
    else if(no_alpha)
        s->fragment_variant=SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA;
    else if(!recorded_fallback){
        if(s->alpha_discard||s->alpha_test)++g->lighting_fallback_counts[LIGHTING_FB_ALPHA_TEST];
        else if(s->measure_visibility||s->scenery_id)++g->lighting_fallback_counts[LIGHTING_FB_VISIBILITY_QUERY];
        else ++g->lighting_fallback_counts[LIGHTING_FB_DEPTH_OR_STENCIL];
    }
    ++g->lighting_variant_counts[s->fragment_variant];
}
static void emit_lighting_variants(const struct ssx3_graphics *g,int use_profile_log)
{
    const char *fmt="NATIVE_LIGHTING_VARIANTS mode=%s ref=%llu exact_no_alpha=%llu exact_no_depth=%llu exact_no_alpha_no_depth=%llu beam_no_alpha=%llu beam_alpha=%llu rate_2x2=%llu fb_mode_ref=%llu fb_unsupported=%llu fb_disabled=%llu fb_unknown_geom=%llu fb_prepass_warp=%llu fb_target_msaa=%llu fb_raster=%llu fb_alpha=%llu fb_depth_stencil=%llu fb_visibility=%llu fb_view=%llu fb_vrs_unsupported=%llu fb_not_ssaa=%llu\n";
    if(use_profile_log){
        ssx3_frame_profile_log(fmt,lighting_mode_name(g->lighting_mode),
         (unsigned long long)g->lighting_variant_counts[0],(unsigned long long)g->lighting_variant_counts[1],
         (unsigned long long)g->lighting_variant_counts[2],(unsigned long long)g->lighting_variant_counts[3],
         (unsigned long long)g->lighting_variant_counts[4],(unsigned long long)g->lighting_variant_counts[5],
         (unsigned long long)g->lighting_rate_2x2_count,
         (unsigned long long)g->lighting_fallback_counts[0],(unsigned long long)g->lighting_fallback_counts[1],
         (unsigned long long)g->lighting_fallback_counts[2],(unsigned long long)g->lighting_fallback_counts[3],
         (unsigned long long)g->lighting_fallback_counts[4],(unsigned long long)g->lighting_fallback_counts[5],
         (unsigned long long)g->lighting_fallback_counts[6],(unsigned long long)g->lighting_fallback_counts[7],
         (unsigned long long)g->lighting_fallback_counts[8],(unsigned long long)g->lighting_fallback_counts[9],
         (unsigned long long)g->lighting_fallback_counts[10],(unsigned long long)g->lighting_fallback_counts[11],
         (unsigned long long)g->lighting_fallback_counts[12]);
    }else{
        fprintf(stderr,fmt,lighting_mode_name(g->lighting_mode),
         (unsigned long long)g->lighting_variant_counts[0],(unsigned long long)g->lighting_variant_counts[1],
         (unsigned long long)g->lighting_variant_counts[2],(unsigned long long)g->lighting_variant_counts[3],
         (unsigned long long)g->lighting_variant_counts[4],(unsigned long long)g->lighting_variant_counts[5],
         (unsigned long long)g->lighting_rate_2x2_count,
         (unsigned long long)g->lighting_fallback_counts[0],(unsigned long long)g->lighting_fallback_counts[1],
         (unsigned long long)g->lighting_fallback_counts[2],(unsigned long long)g->lighting_fallback_counts[3],
         (unsigned long long)g->lighting_fallback_counts[4],(unsigned long long)g->lighting_fallback_counts[5],
         (unsigned long long)g->lighting_fallback_counts[6],(unsigned long long)g->lighting_fallback_counts[7],
         (unsigned long long)g->lighting_fallback_counts[8],(unsigned long long)g->lighting_fallback_counts[9],
         (unsigned long long)g->lighting_fallback_counts[10],(unsigned long long)g->lighting_fallback_counts[11],
         (unsigned long long)g->lighting_fallback_counts[12]);
    }
}

enum profile_flush_reason { PROFILE_FLUSH_OTHER, PROFILE_FLUSH_CAPACITY, PROFILE_FLUSH_TARGET, PROFILE_FLUSH_EVICTION, PROFILE_FLUSH_IMAGE, PROFILE_FLUSH_EARLY, PROFILE_FLUSH_PREFIX };
static int graphics_flush_reason(struct ssx3_graphics *,enum profile_flush_reason);
static int finish_prefix(struct ssx3_graphics *);
static void discard_packets(struct ssx3_graphics *);
static int image_call(struct ssx3_graphics *, struct ssx3_native_image_call *);
static ssx3_native_graphics_outcome frame_flush_outcome(struct ssx3_graphics *,unsigned);
static int retain_surface(struct ssx3_graphics *, struct ssx3_native_surface **);

/* Invoked at the real fog dirty-state update after its input owners have
 * been read, preserving the source enable/mode and PC24 coefficient rules. */
void ssx3_graphics_update_fog(struct ssx3_graphics *g,const struct ssx3_native_fog_input *input)
{
    ssx3_native_fog_coefficients(&g->fog_state,input);
}

void ssx3_renderer_set_depth_mode(struct ssx3_renderer *r, uint32_t mode)
{
    r->graphics->raster.depth_mode=mode;
}
void ssx3_renderer_set_stencil_requested(struct ssx3_renderer *r, uint32_t enabled)
{
    r->graphics->raster.stencil_requested=enabled;
}
int ssx3_renderer_set_color_write(struct ssx3_renderer *r, VkColorComponentFlags mask)
{
    r->graphics->raster.color_write=mask;
    return 1;
}
int ssx3_graphics_set_viewport(struct ssx3_graphics *g, const int32_t bounds[4],
                                float min_depth, float max_depth)
{
    memcpy(g->viewport,bounds,sizeof g->viewport);
    g->min_depth=min_depth;g->max_depth=max_depth;
    return 1;
}
int ssx3_renderer_frame_device_viewport(struct ssx3_renderer *r, uint32_t width,
                                         uint32_t height, float min_depth, float max_depth)
{
    /* Preserve the 32-bit input representation. Native draw admission owns
     * bounds against the actual selected target before any GPU submission. */
    int32_t rect[4]={0,0,0,0};
    memcpy(&rect[2],&width,sizeof width);memcpy(&rect[3],&height,sizeof height);
    return ssx3_graphics_set_viewport(r->graphics,rect,min_depth,max_depth);
}
int ssx3_renderer_frame_fog_color(struct ssx3_renderer *r, const uint8_t rgba[4])
{
    memcpy(r->graphics->fog_rgba,rgba,4);
    return 1;
}
static int submit_clear(struct ssx3_graphics *g,const ssx3_native_graphics_clear *clear,unsigned overlap)
{
    struct ssx3_native_image_call call={.operation=SSX3_IMAGE_CLEAR_BEGIN,
        .color_surface=g->color_target,.depth_surface=g->depth_target,
        .clear_work=&g->clear_work,.clear_overlap=overlap,.close_completed_clear=1};
    call.clear.aspects=clear->aspects;memcpy(call.clear.rgba,clear->rgba,4);
    call.clear.depth=clear->depth;call.clear.stencil=clear->stencil;
    int ok=image_call(g,&call);g->clear_active=call.clear_active;
    if(ok&&overlap&&g->clear_active&&ssx3_frame_profile_enabled())++g->profile_async_clears;
    return ok&&(overlap||!g->clear_active);
}
int ssx3_renderer_frame_start_clear(struct ssx3_renderer *r,const ssx3_native_graphics_clear *clear)
{
    struct ssx3_graphics *g=r->graphics;
    if(g->failed||g->clear_active||!ssx3_graphics_flush(g))return 0;
    unsigned overlap=!g->frame_candidate&&!g->aa_active&&!g->cleanup_active&&
        g->color_target==r->default_color_target&&g->depth_target&&g->depth_target==r->default_depth_target;
    return submit_clear(g,clear,overlap);
}
int ssx3_renderer_frame_clear_targets(struct ssx3_renderer *r,
                                       const ssx3_native_graphics_clear *clear)
{
    struct ssx3_graphics *g=r->graphics;
    if (g->failed || g->clear_active || !ssx3_graphics_flush(g)) return 0;
    return submit_clear(g,clear,0);
}
int ssx3_renderer_clear(struct ssx3_renderer *r,const uint8_t rgba[4],float depth,uint8_t stencil)
{
    ssx3_native_graphics_clear clear={.aspects=SSX3_CLEAR_COLOR|SSX3_CLEAR_DEPTH|SSX3_CLEAR_STENCIL,
                                      .depth=depth,.stencil=stencil};
    memcpy(clear.rgba,rgba,4);
    struct ssx3_graphics *g=r->graphics;
    if(g->target_batch_clear&&g->color_target&&!g->depth_target&&!g->frame_candidate&&
       !g->failed&&!g->clear_active&&!g->aa_active&&!g->draw_active&&!g->packet_flushing&&!g->cleanup_active){
        if((g->packet_count||g->packet_clear.aspects)&&!ssx3_graphics_flush(g))return 0;
        if(!ssx3_startup_native_graphics_bind_frame(g->producer,g,frame_flush_outcome))return 0;
        g->frame_bound=1;g->packet_clear=clear;g->packet_clear.aspects=SSX3_CLEAR_COLOR;
        return 1;
    }
    return ssx3_renderer_frame_clear_targets(r,&clear);
}

static int frame_present_run(struct ssx3_renderer *r,ssx3_native_graphics_receipt *profile_receipt)
{
    struct ssx3_graphics *g=r->graphics;
    if(g->failed||g->present_active||g->display_reset_active||g->draw_active||g->clear_active||g->aa_active)return 0;
    if(!ssx3_graphics_flush(g))return 0;
    if(ssx3_startup_native_graphics_bind_targets(g->producer,r,ssx3_renderer_live_targets))return 0;
    g->live_targets_context=r;
    if(ssx3_startup_native_graphics_operation_pending(g->producer)!=0)return 0;
    ssx3_native_graphics_receipt receipt={0};
    ssx3_native_graphics_outcome result=ssx3_graphics_join_operation(g->producer,
        ssx3_startup_native_graphics_present(g->producer,0,&receipt),&receipt);
    g->present_active=ssx3_startup_native_graphics_operation_pending(g->producer)>0;
    if (result.code == SSX3_NATIVE_GRAPHICS_OK && receipt.complete && !g->present_active) {if(profile_receipt)*profile_receipt=receipt;return 1;}
    if (!result.code) result.code=SSX3_NATIVE_GRAPHICS_STATE;
    if (!g->failed) { g->first_failure=result; g->failed=1; }
    return 0;
}

int ssx3_renderer_frame_present(struct ssx3_renderer *r)
{
 if(!ssx3_frame_profile_enabled())return frame_present_run(r,NULL);
 struct ssx3_frame_profile_stamp start=ssx3_frame_profile_now();ssx3_native_graphics_receipt receipt={0};
 int ok=frame_present_run(r,&receipt);struct ssx3_frame_profile_stamp end=ssx3_frame_profile_now();
 ssx3_frame_profile_log("NATIVE_SOURCE_FRAME renderer=%llu core=%llu owner=%llu publication=%llu cycle=%u frame_number=%d start_ns=%llu monotonic_ns=%llu wall_ns=%llu cpu_ns=%llu clock_valid=%u result=%d complete=%u acknowledged=%u\n",
  (unsigned long long)(uintptr_t)r,(unsigned long long)receipt.core_generation,(unsigned long long)receipt.present.owner_generation,(unsigned long long)receipt.present.publication_id,r->frame_sequence,r->frame_number,
  (unsigned long long)start.wall_ns,(unsigned long long)end.wall_ns,(unsigned long long)ssx3_frame_profile_delta(start.wall_ns,end.wall_ns),(unsigned long long)ssx3_frame_profile_delta(start.cpu_ns,end.cpu_ns),ssx3_frame_profile_valid(start,end),ok,receipt.complete,receipt.present_acknowledged);
 return ok;
}

static int image_call(struct ssx3_graphics *g, struct ssx3_native_image_call *call)
{
    ssx3_native_graphics_outcome outcome=ssx3_startup_native_graphics_image_call(g->producer,call);
    if (outcome.code==SSX3_NATIVE_GRAPHICS_OK && call->status==SSX3_VK_OK) return 1;
    int image_pending=outcome.code==SSX3_NATIVE_GRAPHICS_OK&&
        (call->status==SSX3_VK_TIMEOUT||call->status==SSX3_VK_NOT_READY);
    int transport_pending=(outcome.code==SSX3_NATIVE_GRAPHICS_BUSY||
        outcome.code==SSX3_NATIVE_GRAPHICS_TIMEOUT)&&
        ssx3_startup_native_graphics_operation_pending(g->producer)>0;
    if(g->cleanup_active&&(image_pending||transport_pending)){
        g->cleanup_retryable=1;return 0;
    }
    if (!g->failed) { g->failed=1;g->first_failure=outcome;g->first_image_failure=call->native_error; }
    return 0;
}
int ssx3_graphics_antialias(struct ssx3_graphics *g,unsigned mode,unsigned index,const uint32_t viewport[4])
{
 if(!g||!viewport||(mode!=1&&mode!=2)||index>=2||g->failed||g->aa_active||g->draw_active||g->clear_active||!g->color_target)return 0;
 if(!ssx3_graphics_flush(g))return 0;
 struct ssx3_native_image_call q={.operation=SSX3_IMAGE_AA_BEGIN,.color_surface=g->color_target,.aa_mode=mode,.aa_index=index};memcpy(q.aa_viewport,viewport,sizeof q.aa_viewport);
 for(;;){
  ssx3_native_graphics_outcome outcome=ssx3_startup_native_graphics_image_call(g->producer,&q);
  if(outcome.code==SSX3_NATIVE_GRAPHICS_OK){g->aa_active=q.aa_active;g->aa_cached=q.aa_cached;}
  else g->aa_active=1;
  if(outcome.code==SSX3_NATIVE_GRAPHICS_OK&&q.status==SSX3_VK_TIMEOUT&&g->aa_active){q.operation=SSX3_IMAGE_AA_FINISH;continue;}
  if(outcome.code==SSX3_NATIVE_GRAPHICS_OK&&q.status==SSX3_VK_OK&&!g->aa_active)return 1;
  if(!g->failed){g->failed=1;g->first_failure=outcome;g->first_image_failure=q.native_error;if(!outcome.code&&!q.status)g->first_failure.code=SSX3_NATIVE_GRAPHICS_STATE;}
  return 0;
 }
}
int ssx3_graphics_antialias_dispose(struct ssx3_graphics *g)
{
 if(!g)return 0;
 if(g->aa_active||g->aa_cached){
  struct ssx3_native_image_call q={.operation=SSX3_IMAGE_AA_CLOSE,.aa_active=g->aa_active,.aa_cached=g->aa_cached};
  int ok=image_call(g,&q);g->aa_active=q.aa_active;g->aa_cached=q.aa_cached;
  if(!ok||g->aa_active||g->aa_cached)return 0;
 }
 return 1;
}
int ssx3_graphics_copy_color(struct ssx3_graphics *g,struct ssx3_native_surface *source,struct ssx3_native_surface *destination)
{
 if(!g||!source||!destination||g->failed||g->readback_surface||!ssx3_graphics_flush(g))return 0;
 g->readback_surface=source;
 if(!retain_surface(g,&g->readback_surface))return 0;
 g->copy_destination=destination;
 if(!retain_surface(g,&g->copy_destination)){if(!g->copy_destination)ssx3_surface_release(g,&g->readback_surface);return 0;}
 struct ssx3_native_image_call q={.operation=SSX3_IMAGE_COPY_COLOR,.color_surface=g->readback_surface,
  .depth_surface=g->copy_destination,.readback_transfer=&g->readback_transfer};
 int ok=image_call(g,&q);
 if(g->readback_transfer.original_self){q.operation=SSX3_IMAGE_READBACK_CLOSE;if(!image_call(g,&q))return 0;}
 if(!ssx3_surface_release(g,&g->copy_destination))return 0;
 if(!ssx3_surface_release(g,&g->readback_surface))return 0;
 return ok;
}
int ssx3_graphics_readback_color(struct ssx3_graphics *g,struct ssx3_native_surface *source,void *pixels,size_t bytes)
{
 if(!g||!source||!pixels||g->failed||g->readback_surface||!ssx3_graphics_flush(g))return 0;
 g->readback_surface=source;
 if(!retain_surface(g,&g->readback_surface))return 0;
 struct ssx3_native_image_call q={.operation=SSX3_IMAGE_READBACK,.color_surface=g->readback_surface,
  .readback_transfer=&g->readback_transfer,.readback_pixels=pixels,.readback_bytes=bytes};
 int ok=image_call(g,&q);
 if(g->readback_transfer.original_self){
  q.operation=SSX3_IMAGE_READBACK_CLOSE;
  if(!image_call(g,&q))return 0;
 }
 if(!ssx3_surface_release(g,&g->readback_surface))return 0;
 return ok;
}
int ssx3_graphics_frame_capture_begin(struct ssx3_graphics *g)
{
 if(!g||g->failed||g->frame_candidate)return 0;
 if(!ssx3_startup_native_graphics_display_active(g->producer))return 1;
 if(!ssx3_graphics_flush(g))return 0;
 struct ssx3_native_image_call q={.operation=SSX3_IMAGE_FRAME_BEGIN,.frame_slot=&g->frame_candidate};
 return image_call(g,&q);
}
/* 1C6977..1C6ECE: native program resources replace SDK shader handles.
 * Each authored shader module is genuinely created on MAIN, consumed by the
 * real draw pipeline cache, and released with its graphics context. */
int ssx3_renderer_initialize_pipeline_resources(struct ssx3_renderer *r)
{
 if(!r||!r->graphics||r->native_error)return 0;
 struct ssx3_native_image_call call={.operation=SSX3_IMAGE_PROGRAMS_PREPARE};
 if(image_call(r->graphics,&call)){
  r->graphics->vrs_single_sample_mask=call.single_sample_shading_rate_mask;
  return 1;
 }
 ssx3_renderer_native_fail(r);return 0;
}

int ssx3_texture_level_surface(struct ssx3_graphics *g, struct ssx3_native_texture *texture,
                                unsigned level, struct ssx3_native_surface **surface)
{
    struct ssx3_native_image_call call={.operation=SSX3_IMAGE_LEVEL,.texture_slot=&texture,
                                         .surface_slot=surface,.level=level};
    return image_call(g,&call);
}
int ssx3_surface_release(struct ssx3_graphics *g, struct ssx3_native_surface **surface)
{
    struct ssx3_native_image_call call={.operation=SSX3_IMAGE_SURFACE_RELEASE,.surface_slot=surface};
    return image_call(g,&call); /* On failure the owner slot remains populated. */
}
static int release_texture(struct ssx3_graphics *g, struct ssx3_native_texture **slot)
{
    if (!*slot) return 1;
    struct ssx3_native_image_call q={.operation=SSX3_IMAGE_RELEASE,.texture_slot=slot};
    return image_call(g,&q);
}
static unsigned tex_cache_hash(const struct ssx3_native_texture *t)
{
    uint64_t key=((uint64_t)(uintptr_t)t)>>4;
    return (unsigned)((key*UINT64_C(11400714819323198485))&(SSX3_GRAPHICS_TEX_CACHE_SIZE-1u));
}
static int tex_cache_find_index(const struct ssx3_graphics *g,const struct ssx3_native_texture *t)
{
    const unsigned mask=SSX3_GRAPHICS_TEX_CACHE_SIZE-1u;
    unsigned idx=tex_cache_hash(t);
    for (unsigned step=0;step<SSX3_GRAPHICS_TEX_CACHE_SIZE;step++) {
        struct ssx3_native_texture *cur=g->tex_cache[idx].texture;
        if (!cur) return -1;
        if (cur==t) return (int)idx;
        idx=(idx+1u)&mask;
    }
    return -1;
}
static void tex_cache_remove_slot(struct ssx3_graphics *g,unsigned idx)
{
    const unsigned mask=SSX3_GRAPHICS_TEX_CACHE_SIZE-1u;
    g->tex_cache[idx]=(struct ssx3_graphics_tex_cache_entry){0};
    if (g->tex_cache_count) g->tex_cache_count--;
    unsigned cur=(idx+1u)&mask;
    while (g->tex_cache[cur].texture) {
        unsigned home=tex_cache_hash(g->tex_cache[cur].texture);
        if (((cur-home)&mask)>=((cur-idx)&mask)) {
            g->tex_cache[idx]=g->tex_cache[cur];
            g->tex_cache[cur]=(struct ssx3_graphics_tex_cache_entry){0};
            idx=cur;
        }
        cur=(cur+1u)&mask;
    }
}
int ssx3_graphics_forget_target_texture(struct ssx3_graphics *g,struct ssx3_native_texture *texture)
{
 if(!g||!texture)return 0;
 int idx=tex_cache_find_index(g,texture);if(idx<0){for(unsigned i=0;i<4;i++)if(g->bound_texture[i]==texture)return EBUSY;return 0;}
 for(unsigned i=0;i<4;i++)if(g->bound_texture[i]==texture){g->bound_texture[i]=NULL;if(g->tex_cache[idx].bind_refs)--g->tex_cache[idx].bind_refs;}
 if(g->tex_cache[idx].bind_refs)return EBUSY;
 struct ssx3_native_image_call q={.operation=SSX3_IMAGE_RELEASE,.texture_slot=&g->tex_cache[idx].texture};
 ssx3_native_graphics_outcome o=ssx3_startup_native_graphics_image_call(g->producer,&q);
 if(!g->tex_cache[idx].texture)tex_cache_remove_slot(g,(unsigned)idx);
 if(o.code)return o.native_error?o.native_error:o.code==SSX3_NATIVE_GRAPHICS_BUSY?EBUSY:EIO;
 if(q.status==SSX3_VK_OK)return 0;if(q.status==SSX3_VK_BUSY||q.status==SSX3_VK_TIMEOUT||q.status==SSX3_VK_NOT_READY)return EBUSY;
 return q.status==SSX3_VK_MEMORY?ENOMEM:EIO;
}
static void tex_cache_insert(struct ssx3_graphics *g,struct ssx3_native_texture *t,uint32_t bind_refs)
{
    const unsigned mask=SSX3_GRAPHICS_TEX_CACHE_SIZE-1u;
    unsigned idx=tex_cache_hash(t);
    while (g->tex_cache[idx].texture) idx=(idx+1u)&mask;
    g->tex_cache[idx]=(struct ssx3_graphics_tex_cache_entry){.texture=t,.bind_refs=bind_refs,.last_used=++g->tex_cache_clock};
    g->tex_cache_count++;
    if(ssx3_frame_profile_enabled()&&g->tex_cache_count>g->profile_cache_max)g->profile_cache_max=g->tex_cache_count;
}
static int tex_cache_evict_lru(struct ssx3_graphics *g)
{
    int victim=-1;
    uint64_t oldest=UINT64_MAX;
    for (unsigned i=0;i<SSX3_GRAPHICS_TEX_CACHE_SIZE;i++) {
        if (g->tex_cache[i].texture && !g->tex_cache[i].bind_refs &&
            (victim<0 || g->tex_cache[i].last_used<oldest)) {
            victim=(int)i;oldest=g->tex_cache[i].last_used;
        }
    }
    if (victim<0) return 0;
    if (!release_texture(g,&g->tex_cache[victim].texture)) return 0;
    tex_cache_remove_slot(g,(unsigned)victim);
    if(ssx3_frame_profile_enabled())g->profile_cache_evictions=ssx3_frame_profile_sum(g->profile_cache_evictions,1);
    return 1;
}
static struct ssx3_shadow_target take_shadow_target(struct ssx3_graphics *g,unsigned i)
{
 struct ssx3_shadow_target target=g->shadow_targets[i];
 g->shadow_targets[i]=g->shadow_targets[--g->shadow_target_count];
 g->shadow_targets[g->shadow_target_count]=(struct ssx3_shadow_target){0};
 return target;
}
static int release_shadow_targets(struct ssx3_graphics *g,struct ssx3_native_texture *texture)
{
 for(unsigned i=0;i<g->shadow_target_count;){
  struct ssx3_shadow_target *target=&g->shadow_targets[i];
  if(texture&&target->texture!=texture){++i;continue;}
  int ok=ssx3_surface_release(g,&target->surface);
  if(!target->surface)take_shadow_target(g,i);
  if(!ok)return 0;
 }
 return 1;
}
int ssx3_graphics_evict_cached_texture(struct ssx3_graphics *g,struct ssx3_native_texture *texture)
{
    if (!g || !texture) return 1;
    for(unsigned i=0;i<g->shadow_count;i++)
        if(g->queued_targets[i].texture==texture&&!graphics_flush_reason(g,PROFILE_FLUSH_EVICTION))return 0;
    if(!release_shadow_targets(g,texture))return 0;
    int idx=tex_cache_find_index(g,texture);
    if (idx<0 || g->tex_cache[idx].bind_refs) return 1;
    if (g->packet_count && !graphics_flush_reason(g,PROFILE_FLUSH_EVICTION)) return 0;
    idx=tex_cache_find_index(g,texture);
    if (idx<0 || g->tex_cache[idx].bind_refs) return 1;
    if (!release_texture(g,&g->tex_cache[idx].texture)) return 0;
    tex_cache_remove_slot(g,(unsigned)idx);
    if(ssx3_frame_profile_enabled())g->profile_cache_evictions=ssx3_frame_profile_sum(g->profile_cache_evictions,1);
    return 1;
}
int ssx3_graphics_clear_texture_bindings(struct ssx3_graphics *g)
{
    if (!g) return 0;
    if (!ssx3_graphics_flush(g)||!release_shadow_targets(g,NULL)) return 0;
    for (unsigned stage=0;stage<4;stage++) {
        if (g->bound_texture[stage]) {
            int idx=tex_cache_find_index(g,g->bound_texture[stage]);
            if (idx>=0 && g->tex_cache[idx].bind_refs) g->tex_cache[idx].bind_refs--;
            g->bound_texture[stage]=NULL;
        }
    }
    for (unsigned i=0;i<SSX3_GRAPHICS_TEX_CACHE_SIZE;i++) {
        if (g->tex_cache[i].texture) {
            if (!release_texture(g,&g->tex_cache[i].texture)) return 0;
            g->tex_cache[i].bind_refs=0;g->tex_cache[i].last_used=0;
            if (g->tex_cache_count) g->tex_cache_count--;
        }
    }
    return 1;
}
int ssx3_graphics_bind_texture(struct ssx3_graphics *g, unsigned stage,
                                struct ssx3_native_texture *texture)
{
    if (g->failed || stage>=4 || g->pending_texture || g->retired_texture) return 0;
    if (g->bound_texture[stage]==texture) return 1;
    if (texture) {
        int idx=tex_cache_find_index(g,texture);
        if(ssx3_frame_profile_enabled()){if(idx>=0)g->profile_cache_hits=ssx3_frame_profile_sum(g->profile_cache_hits,1);else g->profile_cache_misses=ssx3_frame_profile_sum(g->profile_cache_misses,1);}
        if (idx>=0) {
            g->tex_cache[idx].bind_refs++;
            g->tex_cache[idx].last_used=++g->tex_cache_clock;
        } else {
            if (g->tex_cache_count>=(SSX3_GRAPHICS_TEX_CACHE_SIZE*3u)/4u) {
                if (g->packet_count && !graphics_flush_reason(g,PROFILE_FLUSH_EVICTION)) return 0;
                if (!tex_cache_evict_lru(g)) return 0;
            }
            g->pending_texture=texture;
            struct ssx3_native_image_call retain={.operation=SSX3_IMAGE_RETAIN,.texture_slot=&g->pending_texture,.status=SSX3_VK_NOT_READY};
            if (!image_call(g,&retain)) {if(retain.status!=SSX3_VK_OK)g->pending_texture=NULL;return 0;}
            tex_cache_insert(g,g->pending_texture,1u);
            g->pending_texture=NULL;
        }
    }
    struct ssx3_native_texture *old=g->bound_texture[stage];
    g->bound_texture[stage]=texture;
    if (old) {
        int old_idx=tex_cache_find_index(g,old);
        if (old_idx>=0 && g->tex_cache[old_idx].bind_refs) g->tex_cache[old_idx].bind_refs--;
    }
    return 1;
}

static int retain_surface(struct ssx3_graphics *g,struct ssx3_native_surface **surface)
{
    struct ssx3_native_image_call q={.operation=SSX3_IMAGE_SURFACE_RETAIN,.surface_slot=surface,.status=SSX3_VK_NOT_READY};
    int ok=image_call(g,&q);
    if (!ok && q.status!=SSX3_VK_OK) *surface=NULL;
    return ok;
}
int ssx3_graphics_clear_finish(struct ssx3_graphics *g)
{
    if (!g->clear_active) return 1;
    struct ssx3_native_image_call q={.operation=SSX3_IMAGE_CLEAR_FINISH,.clear_work=&g->clear_work,
        .clear_active=1,.close_completed_clear=1};
    int ok=image_call(g,&q);g->clear_active=q.clear_active;
    return ok&&!g->clear_active;
}
int ssx3_graphics_clear_dispose(struct ssx3_graphics *g)
{
    if (g->clear_active) {
        struct ssx3_native_image_call q={.operation=SSX3_IMAGE_CLEAR_CLOSE,.clear_work=&g->clear_work,
                                        .clear_active=g->clear_active};
        int ok=image_call(g,&q);
        g->clear_active=q.clear_active;
        if (!ok) return 0;
    }
    return !g->clear_active;
}

static int shadow_pass_ready(const struct ssx3_graphics *g)
{
 if(!g->shadow_target||g->packet_clear.aspects!=SSX3_CLEAR_COLOR||!g->packet_count||
    g->packet_color!=g->color_target||g->packet_depth||g->frame_candidate||(g->packet_active&&!g->prefix_count)||
    g->shadow_count>=SSX3_VK_SHADOW_PASS_LIMIT||g->packet_count>SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT-g->shadow_draws)return 0;
 for(unsigned i=0;i<g->shadow_count;i++)if(g->shadows[i].surface==g->color_target)return 0;
 for(unsigned i=0;i<g->packet_count;i++){
  const struct ssx3_vk_runtime_draw_request *q=ssx3_native_frame_packet_request(g->packets[i]);
  if(q->vertex_layout!=SSX3_VK_VERTEX_MESH_SECONDARY||q->fragment_kind!=SSX3_VK_FRAGMENT_MESH_SECONDARY||
     q->measure_visibility||g->packet_draw_textures[i][0]||g->packet_draw_textures[i][1]||g->packet_draw_textures[i][2])return 0;
 }
 return 1;
}
static void queue_shadow_pass(struct ssx3_graphics *g)
{
 g->queued_targets[g->shadow_count]=(struct ssx3_shadow_target){
  g->target_texture,g->color_target,g->target_width,g->target_height,g->target_samples};
 struct ssx3_native_shadow_pass *pass=&g->shadows[g->shadow_count++];
 pass->surface=g->color_target;
 memcpy(pass->rgba,g->packet_clear.rgba,4);
 for(unsigned i=0;i<g->packet_count;i++)
  g->shadow_requests[g->shadow_draws++]=ssx3_native_frame_packet_request(g->packets[i]);
 pass->end=g->shadow_draws;
 discard_packets(g);
}
static int bind_shadow_target(struct ssx3_graphics *g,unsigned index)
{
 if(g->packet_count&&!graphics_flush_reason(g,PROFILE_FLUSH_PREFIX))return 0;
 struct ssx3_shadow_target target=take_shadow_target(g,index);
 g->saved_color=g->color_target;g->saved_depth=g->depth_target;
 g->saved_width=g->target_width;g->saved_height=g->target_height;g->saved_samples=g->target_samples;
 g->target_texture=target.texture;g->color_target=target.surface;g->depth_target=NULL;
 g->target_width=target.width;g->target_height=target.height;g->target_samples=target.samples;
 g->target_batch_clear=g->shadow_target=1;
 if(ssx3_frame_profile_enabled())++g->profile_target_hits;
 return 1;
}
static int change_targets(struct ssx3_renderer *r,struct ssx3_native_surface *color,
 struct ssx3_native_surface *depth,struct ssx3_native_texture *texture)
{
 struct ssx3_graphics *g=r->graphics;
 if(g->failed||g->clear_active||g->pending_color||g->pending_depth||g->retired_color||g->retired_depth)return 0;
 if(!texture&&color&&color==g->color_target&&depth==g->depth_target&&g->target_width&&g->target_height){
  if(ssx3_frame_profile_enabled())++g->profile_repeated_targets;
  if((!g->packet_active||g->prefix_count)&&!g->aa_active&&!g->packet_clear.aspects&&!g->frame_candidate&&!g->cleanup_active)return 1;
  return graphics_flush_reason(g,PROFILE_FLUSH_TARGET);
 }
 int park=!texture&&color&&color==r->default_color_target&&depth==r->default_depth_target&&shadow_pass_ready(g);
 if(park&&g->saved_color==color&&g->saved_depth==depth){
  queue_shadow_pass(g);
  g->color_target=g->saved_color;g->depth_target=g->saved_depth;
  g->saved_color=g->saved_depth=NULL;g->target_texture=NULL;
  g->target_width=g->saved_width;g->target_height=g->saved_height;g->target_samples=g->saved_samples;
  g->target_batch_clear=g->shadow_target=0;
  return 1;
 }
 if(texture&&!g->saved_color&&g->color_target&&g->color_target==r->default_color_target&&
    g->depth_target&&g->depth_target==r->default_depth_target&&!g->frame_candidate&&!g->aa_active&&
    !g->draw_active&&!g->packet_clear.aspects&&!g->cleanup_active&&!g->packet_flushing&&
    (!g->packet_active||g->prefix_count)&&(!g->packet_count||(!g->shadow_count&&!g->prefix_count))){
  for(unsigned i=0;i<g->shadow_target_count;i++)
   if(g->shadow_targets[i].texture==texture)return bind_shadow_target(g,i);
 }
 if(g->prefix_count&&!finish_prefix(g))return 0;
 if(!park&&(!texture||g->packet_count||g->packet_active||g->packet_clear.aspects)&&
    !graphics_flush_reason(g,PROFILE_FLUSH_TARGET))return 0;
 if(g->saved_color&&!ssx3_surface_release(g,&g->saved_color))return 0;
 if(g->saved_depth&&!ssx3_surface_release(g,&g->saved_depth))return 0;
 struct ssx3_native_target_change change={.color=color,.depth=depth,.texture=texture,
  .previous_color=park?NULL:g->color_target,.previous_depth=g->depth_target};
 struct ssx3_native_image_call request={.operation=SSX3_IMAGE_TARGETS,.targets=&change};
 int ok=image_call(g,&request);
 if(!change.switched){
  g->pending_color=change.next_color;g->pending_depth=change.next_depth;
  if(g->pending_color)ssx3_surface_release(g,&g->pending_color);
  if(g->pending_depth)ssx3_surface_release(g,&g->pending_depth);
  return 0;
 }
 if(park)queue_shadow_pass(g);
 g->retired_color=change.previous_color;g->retired_depth=change.previous_depth;
 g->color_target=change.next_color;g->depth_target=change.next_depth;g->target_texture=texture;
 g->target_batch_clear=change.batch_clear;g->shadow_target=change.shadow_target;
 g->target_width=change.width;g->target_height=change.height;g->target_samples=change.samples;
 if(g->color_target==r->default_color_target){
  g->default_width=change.width;g->default_height=change.height;
  g->default_scale=change.width==1280&&change.height==960?2u:1u;
 }
 return ok;
}
int ssx3_renderer_set_targets(struct ssx3_renderer *r,struct ssx3_native_surface *color,
 struct ssx3_native_surface *depth)
{return change_targets(r,color,depth,NULL);}
int ssx3_renderer_bind_texture_target(struct ssx3_renderer *r,struct ssx3_native_texture *texture)
{return texture&&change_targets(r,NULL,NULL,texture);}

/* Each draw keeps independent leases until the real Vulkan draw is closed.
 * Vertex input is copied by the backend during the synchronous begin call. */
static int release_draw_holds(struct ssx3_graphics *g)
{
    int ok=1;
    if (g->draw_color_hold && !ssx3_surface_release(g,&g->draw_color_hold)) ok=0;
    if (g->draw_depth_hold && !ssx3_surface_release(g,&g->draw_depth_hold)) ok=0;
    for (unsigned i=0;i<3;i++) {
        if (g->draw_texture_hold[i]) {
            struct ssx3_native_image_call q={.operation=SSX3_IMAGE_RELEASE,
                                             .texture_slot=&g->draw_texture_hold[i]};
            if (!image_call(g,&q)) ok=0;
        }
    }
    return ok;
}
static void snapshot_draw(struct ssx3_graphics *g,const struct ssx3_vk_runtime_draw_request *request,
                          const struct ssx3_graphics_material_inputs *inputs,struct ssx3_native_texture *const sampled[3],
                          struct ssx3_vk_runtime_draw_request *out)
{
    struct ssx3_vk_runtime_draw_request snapshot=*request;
    snapshot.texture_anisotropy=snapshot.texture_mip_bias=0.0f;
    if(snapshot.texture_quality_eligible)switch(snapshot.vertex_layout){
    case SSX3_VK_VERTEX_SPHERE:case SSX3_VK_VERTEX_GRID_STANDARD:case SSX3_VK_VERTEX_GRID_REFLECTED:
    case SSX3_VK_VERTEX_GRID_PROJECTED:case SSX3_VK_VERTEX_MESH:case SSX3_VK_VERTEX_MESH_STRIP:
    case SSX3_VK_VERTEX_INDEXED_STRIP:case SSX3_VK_VERTEX_MESH_SECONDARY:case SSX3_VK_VERTEX_PATCH:{
        struct ssx3_host_video_quality quality;
        ssx3_startup_native_graphics_texture_quality(g->producer,&quality);
        snapshot.texture_anisotropy=(float)quality.anisotropy;
        snapshot.texture_mip_bias=(float)quality.mip_bias_quarters*0.25f;
        break;}
    default:break;
    }
    if(snapshot.vertex_layout==SSX3_VK_VERTEX_PATCH) {
        /* Preserve logical slots: an active detail input stays at binding2
         * when the base is absent. Retain only the real sampled owners. */
        snapshot.patch_disabled_textures=0;
        for(unsigned i=0;i<inputs->count;i++)
            if(!sampled[i])snapshot.patch_disabled_textures|=1u<<i;
    }
    snapshot.depth_enable=g->raster.depth_mode!=0 && g->depth_target!=NULL;
    snapshot.depth_write=g->raster.depth_write;
    snapshot.depth_func=g->raster.depth_compare;
    snapshot.color_mask=g->raster.color_write;
    /* Both source and native use positive-height viewport/window Y. Source
     * selects the culled winding independently of its front-face setting. */
    snapshot.front_face=VK_FRONT_FACE_COUNTER_CLOCKWISE;
    switch (g->raster.cull) {
    case SSX3_CULL_NONE: snapshot.cull_mode=VK_CULL_MODE_NONE; break;
    case SSX3_CULL_CLOCKWISE: snapshot.cull_mode=VK_CULL_MODE_BACK_BIT; break;
    case SSX3_CULL_COUNTERCLOCKWISE: snapshot.cull_mode=VK_CULL_MODE_FRONT_BIT; break;
    }
    snapshot.blend_enable=g->raster.blend_enabled;
    snapshot.blend_src=g->raster.blend_source;
    snapshot.blend_dst=g->raster.blend_destination;
    snapshot.blend_equation=g->raster.blend_operation;
    if (inputs->count) {
        snapshot.address_u=g->raster.address_u[inputs->stage[0]];
        unsigned stage=inputs->stage[0];
        snapshot.address_v=g->raster.address_v[stage];
        snapshot.min_filter=g->raster.min_filter[stage];
        snapshot.mag_filter=g->raster.mag_filter[stage];
        snapshot.mip_filter=g->raster.mip_filter[stage];
        snapshot.min_lod=g->raster.min_lod[stage];
        snapshot.max_lod=g->raster.max_lod[stage];
        snapshot.lod_bias=g->raster.lod_bias[stage];
    }
    if (inputs->count>1) {
        snapshot.lightmap_sampler.address_u=g->raster.address_u[inputs->stage[1]];
        unsigned stage=inputs->stage[1];
        snapshot.lightmap_sampler.address_v=g->raster.address_v[stage];
        snapshot.lightmap_sampler.min_filter=g->raster.min_filter[stage];
        snapshot.lightmap_sampler.mag_filter=g->raster.mag_filter[stage];
        snapshot.lightmap_sampler.mip_filter=g->raster.mip_filter[stage];
        snapshot.lightmap_sampler.min_lod=g->raster.min_lod[stage];
        snapshot.lightmap_sampler.max_lod=g->raster.max_lod[stage];
        snapshot.lightmap_sampler.lod_bias=g->raster.lod_bias[stage];
    }
    if (inputs->count>2) {
        snapshot.reflection_sampler.address_u=g->raster.address_u[inputs->stage[2]];
        unsigned stage=inputs->stage[2];
        snapshot.reflection_sampler.address_v=g->raster.address_v[stage];
        snapshot.reflection_sampler.min_filter=g->raster.min_filter[stage];
        snapshot.reflection_sampler.mag_filter=g->raster.mag_filter[stage];
        snapshot.reflection_sampler.mip_filter=g->raster.mip_filter[stage];
        snapshot.reflection_sampler.min_lod=g->raster.min_lod[stage];
        snapshot.reflection_sampler.max_lod=g->raster.max_lod[stage];
        snapshot.reflection_sampler.lod_bias=g->raster.lod_bias[stage];
    }
    snapshot.stencil_enable=g->raster.stencil_requested && g->depth_target!=NULL;
    snapshot.stencil=g->raster.stencil;
    snapshot.alpha_test=g->raster.alpha_test;
    snapshot.alpha_compare=g->raster.alpha_compare;
    snapshot.alpha_reference=g->raster.alpha_reference;
    memcpy(snapshot.blend_constant_rgba,g->raster.blend_constant_rgba,4);
    select_fragment_variant(g,&snapshot);
    *out=snapshot;
}
static void discard_packets(struct ssx3_graphics *g)
{
 for(unsigned i=0;i<g->packet_count;i++){ssx3_native_frame_packet_destroy(&g->packets[i]);g->packet_visibility_slots[i]=NULL;g->packet_visibility_results[i]=(struct ssx3_native_batch_visibility){0};}
 if(!g->shadow_count&&!g->prefix_count)ssx3_native_frame_packet_arena_reset(&g->packet_arena);
 g->packet_submitted=g->packet_count=0;g->packet_clear.aspects=0;g->packet_color=NULL;g->packet_depth=NULL;
}
static void remove_submitted_packets(struct ssx3_graphics *g)
{
 unsigned n=g->packet_submitted,left=g->packet_count-n;
 for(unsigned i=0;i<n;i++)ssx3_native_frame_packet_destroy(&g->packets[i]);
 memmove(g->packets,g->packets+n,left*sizeof g->packets[0]);
 memmove(g->packet_draw_textures,g->packet_draw_textures+n,left*sizeof g->packet_draw_textures[0]);
 memmove(g->packet_visibility_slots,g->packet_visibility_slots+n,left*sizeof g->packet_visibility_slots[0]);
 g->packet_count=left;g->packet_submitted=0;
}
static int publish_queries(struct ssx3_graphics *g,struct ssx3_game_query_slot *const *slots,unsigned count,int ok)
{
 for(unsigned i=0;i<count;i++)if(slots[i]){
  if(g->packet_visibility_results[i].available){
   slots[i]->samples=(uint32_t)g->packet_visibility_results[i].samples;
   slots[i]->available=1;
  }else if(ok){g->failed=1;g->first_failure.code=SSX3_NATIVE_GRAPHICS_STATE;ok=0;}
 }
 return ok;
}
static int finish_prefix(struct ssx3_graphics *g)
{
 unsigned count=g->prefix_count;
 uint64_t start=g->prefix_start_ns?ssx3_frame_profile_now().wall_ns:0;
 struct ssx3_native_image_call close={.operation=SSX3_IMAGE_BATCH_CLOSE,.batch_active=1,
  .batch_requests=g->packet_requests,.batch_count=count,.batch_visibility=g->packet_visibility_results};
 int ok=image_call(g,&close);
 g->packet_active=close.batch_active;
 if(g->packet_active)return 0;
 if(start){
  g->profile_prefix_work_ns+=ssx3_frame_profile_delta(g->prefix_start_ns,start);
  g->profile_prefix_close_ns+=ssx3_frame_profile_delta(start,ssx3_frame_profile_now().wall_ns);
  g->prefix_start_ns=0;
 }
 if(ok&&!g->failed&&!g->cleanup_active){
  ok=publish_queries(g,g->prefix_queries,count,1);
  if(ssx3_frame_profile_enabled())g->profile_prefix_following+=g->packet_count+g->shadow_draws;
 }
 g->prefix_count=0;
 if(!g->packet_count&&!g->shadow_count)ssx3_native_frame_packet_arena_reset(&g->packet_arena);
 return ok;
}
static int flush_shadows(struct ssx3_graphics *g)
{
 if(g->failed||g->cleanup_active){
  if(g->packet_active){
   struct ssx3_native_image_call close={.operation=SSX3_IMAGE_BATCH_CLOSE,.batch_active=1,
    .batch_requests=g->packet_requests,.batch_count=g->packet_count,.batch_visibility=g->packet_visibility_results};
   int ok=image_call(g,&close);g->packet_active=close.batch_active;
   if(!ok||g->packet_active)return 0;
  }
  for(unsigned i=0;i<g->shadow_count;i++)
   if(g->shadows[i].surface&&!ssx3_surface_release(g,&g->shadows[i].surface))return 0;
 }else{
  struct ssx3_native_image_call q={.operation=SSX3_IMAGE_BATCH_DRAW,.shadows=g->shadows,
   .shadow_count=g->shadow_count,.batch_requests=g->shadow_requests,.batch_count=g->shadow_draws};
  int ok=image_call(g,&q);g->packet_active=q.batch_active;
  if(!ok)return 0;
  if(q.batch_active||q.shadow_released!=g->shadow_count){
   g->failed=1;g->first_failure.code=SSX3_NATIVE_GRAPHICS_STATE;return 0;
  }
  if(ssx3_frame_profile_enabled()){
   ++g->profile_shadow_batches;g->profile_shadow_passes+=g->shadow_count;
   ++g->profile_flush_batches;++g->profile_flush_reason[PROFILE_FLUSH_TARGET];
   g->profile_flush_packets+=g->shadow_draws;g->profile_batch_clears+=g->shadow_count;
  }
 }
 g->shadow_count=g->shadow_draws=0;
 if(!g->packet_count)ssx3_native_frame_packet_arena_reset(&g->packet_arena);
 return 1;
}
static int graphics_flush_reason(struct ssx3_graphics *g,enum profile_flush_reason reason)
{
 if(!g)return 0;
 if(g->packet_flushing)return 1;
 if(!g->packet_count&&!g->packet_active&&!g->packet_clear.aspects&&!g->shadow_count)return 1;
 if(g->aa_active&&!g->cleanup_active)return 0;
 g->packet_flushing=1;
 if(g->prefix_count&&!finish_prefix(g)){g->packet_flushing=0;return 0;}
 unsigned join=g->shadow_count&&g->packet_count&&g->packet_depth&&!g->packet_active&&!g->failed&&
  !g->cleanup_active&&!g->packet_clear.aspects&&!g->frame_candidate&&
  g->shadow_draws<=SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT-g->packet_count;
 if(g->shadow_count&&!join&&!flush_shadows(g)){g->packet_flushing=0;return 0;}
 unsigned skip=0;
 if(g->packet_active&&g->packet_submitted&&g->packet_count>g->packet_submitted&&
    !g->failed&&!g->cleanup_active&&!g->frame_candidate&&!g->packet_clear.aspects&&reason!=PROFILE_FLUSH_EARLY){
  skip=g->packet_submitted;
  for(unsigned i=skip;i<g->packet_count;i++)if(g->packet_visibility_slots[i]){skip=0;break;}
 }
 if((g->packet_active&&!skip)||g->failed||g->cleanup_active){
  int ok=1;
  if(g->packet_active){
   unsigned submitted=g->packet_submitted?g->packet_submitted:g->packet_count;
   struct ssx3_native_image_call close={.operation=SSX3_IMAGE_BATCH_CLOSE,.batch_active=1,
    .batch_requests=g->packet_requests,.batch_count=submitted,.batch_visibility=g->packet_visibility_results};
   if(!image_call(g,&close)){g->packet_active=close.batch_active;g->packet_flushing=0;return 0;}
   g->packet_active=close.batch_active;if(g->packet_active){g->packet_flushing=0;return 0;}
   if(!g->failed&&!g->cleanup_active)ok=publish_queries(g,g->packet_visibility_slots,submitted,1);
  }
  if(!ok||g->failed||g->cleanup_active||!g->packet_submitted||g->packet_submitted==g->packet_count){
   discard_packets(g);
   g->packet_flushing=0;return ok;
  }
  remove_submitted_packets(g);
 }
 int ok=1;
 if(!g->packet_count&&g->packet_clear.aspects){
  ssx3_native_graphics_clear clear=g->packet_clear;g->packet_clear.aspects=0;
  ok=submit_clear(g,&clear,0);
 }else if(g->packet_count){
  unsigned prefix=reason==PROFILE_FLUSH_PREFIX;
  unsigned early=reason==PROFILE_FLUSH_EARLY||prefix,count=g->packet_count-skip;
  if(early)reason=prefix?PROFILE_FLUSH_TARGET:PROFILE_FLUSH_OTHER;
  if(ssx3_frame_profile_enabled()){g->profile_flush_batches=ssx3_frame_profile_sum(g->profile_flush_batches,1);g->profile_flush_packets=ssx3_frame_profile_sum(g->profile_flush_packets,count);g->profile_flush_reason[reason]=ssx3_frame_profile_sum(g->profile_flush_reason[reason],1);}
  for(unsigned i=skip;i<g->packet_count;i++)g->packet_requests[i]=ssx3_native_frame_packet_request(g->packets[i]);
  memset(g->packet_visibility_results,0,g->packet_count*sizeof g->packet_visibility_results[0]);
  struct ssx3_native_image_call previous={.operation=SSX3_IMAGE_BATCH_CLOSE,.batch_active=1,
   .batch_requests=g->packet_requests,.batch_count=skip,.batch_visibility=g->packet_visibility_results};
  struct ssx3_native_image_call q={.operation=SSX3_IMAGE_BATCH_DRAW,.color_surface=g->packet_color,.depth_surface=g->packet_depth,
   .draw_texture=g->packet_draw_textures[skip][0],.draw_lightmap=g->packet_draw_textures[skip][1],.draw_reflection=g->packet_draw_textures[skip][2],
   .batch_requests=g->packet_requests+skip,.batch_textures=(struct ssx3_native_texture *const (*)[3])(g->packet_draw_textures+skip),
   .batch_count=count,.batch_visibility=g->packet_visibility_results+skip,.batch_overlap=early&&!g->frame_candidate,
   .previous=skip?&previous:NULL,.batch_active=skip!=0,.batch_pending=skip!=0};
  if(join){
   q.shadows=g->shadows;q.shadow_count=g->shadow_count;
   q.shadow_requests=g->shadow_requests;q.shadow_draws=g->shadow_draws;
   q.keep_shadow_targets=g->shadow_count<=SSX3_VK_SHADOW_PASS_LIMIT-g->shadow_target_count;
   for(unsigned i=0;i<g->shadow_count&&q.keep_shadow_targets;i++){
    if(!g->queued_targets[i].texture)q.keep_shadow_targets=0;
    for(unsigned j=0;j<g->shadow_target_count;j++)
     if(g->shadow_targets[j].texture==g->queued_targets[i].texture)q.keep_shadow_targets=0;
   }
  }
  if(g->packet_clear.aspects){
   q.clear.aspects=g->packet_clear.aspects;memcpy(q.clear.rgba,g->packet_clear.rgba,4);
   g->packet_clear.aspects=0;
  }
  ok=image_call(g,&q);g->packet_active=q.batch_active;
  if(join&&ok&&q.keep_shadow_targets){
   for(unsigned i=0;i<g->shadow_count;i++){
    g->shadow_targets[g->shadow_target_count++]=g->queued_targets[i];
    g->shadows[i].surface=NULL;
   }
  }
  if(join&&(q.shadow_released==g->shadow_count||(ok&&q.keep_shadow_targets))){
   if(ok&&ssx3_frame_profile_enabled()){
    ++g->profile_joined_shadows;++g->profile_shadow_batches;g->profile_shadow_passes+=g->shadow_count;
    g->profile_flush_packets+=g->shadow_draws;g->profile_batch_clears+=g->shadow_count;
   }
   g->shadow_count=g->shadow_draws=0;
  }else if(join&&ok){g->failed=1;g->first_failure.code=SSX3_NATIVE_GRAPHICS_STATE;ok=0;}
  if(ok&&q.recorded_tail&&ssx3_frame_profile_enabled()){
   ++g->profile_recorded_tails;g->profile_tail_fence_pending+=q.tail_fence_pending;
  }
  if(ok&&q.clear.aspects&&ssx3_frame_profile_enabled())g->profile_batch_clears=ssx3_frame_profile_sum(g->profile_batch_clears,1);
  unsigned queries=0;
  if(!q.batch_pending)ok=publish_queries(g,g->packet_visibility_slots,g->packet_count,ok);
  if(ssx3_frame_profile_enabled())for(unsigned i=skip;i<g->packet_count;i++)queries+=g->packet_visibility_slots[i]!=NULL;
  if(ok&&queries&&queries<count&&ssx3_frame_profile_enabled())
   g->profile_mixed_batches=ssx3_frame_profile_sum(g->profile_mixed_batches,1);
  if(ok&&q.batch_pending&&q.batch_overlap&&g->packet_active){
   if(prefix){
    g->prefix_count=g->packet_count;
    memcpy(g->prefix_queries,g->packet_visibility_slots,g->prefix_count*sizeof g->prefix_queries[0]);
    if(ssx3_frame_profile_enabled()){
     ++g->profile_prefixes;g->profile_prefix_packets+=g->prefix_count;
     g->prefix_start_ns=ssx3_frame_profile_now().wall_ns;
    }
    discard_packets(g);
   }else{
    g->packet_submitted=g->packet_count;
    if(ssx3_frame_profile_enabled())g->profile_overlapped_batches=ssx3_frame_profile_sum(g->profile_overlapped_batches,1);
   }
  }else if(ok&&!g->packet_active&&!q.batch_pending)discard_packets(g);
  else if(ok){g->failed=1;g->first_failure.code=SSX3_NATIVE_GRAPHICS_STATE;ok=0;}
 }
 g->packet_flushing=0;return ok;
}
int ssx3_graphics_submit_early(struct ssx3_graphics *g)
{return graphics_flush_reason(g,PROFILE_FLUSH_EARLY);}
int ssx3_graphics_flush(struct ssx3_graphics *g)
{return graphics_flush_reason(g,PROFILE_FLUSH_OTHER);}
void ssx3_graphics_profile_snapshot(struct ssx3_graphics *g,const struct ssx3_renderer *r,uint32_t cycle)
{
 if(!g||!ssx3_frame_profile_enabled())return;
 ssx3_startup_native_graphics_profile_snapshot(g->producer,r,cycle);
 struct ssx3_frame_profile_stamp now=ssx3_frame_profile_now();
 ssx3_frame_profile_log("NATIVE_GRAPHICS_COUNTS graphics=%llu renderer=%llu cycle=%u monotonic_ns=%llu batches=%llu packets=%llu other=%llu capacity=%llu target=%llu eviction=%llu image=%llu cache_hits=%llu cache_misses=%llu cache_evictions=%llu cache_count=%u cache_max=%u mixed=%llu overlapped=%llu batch_clears=%llu mesh_draws=%u shadow_draws=%u grid_draws=%u patch_draws=%u mesh_vertices=%llu mesh_skipped=%llu projected_draws=%u billboard_draws=%u animated_draws=%u animated_points=%u shadow_batches=%llu shadow_passes=%llu repeated_targets=%llu geometry_bytes=%llu reused_bytes=%llu patch_bytes=%llu patch_reused=%llu tail_packets=%llu async_clears=%llu joined_shadows=%llu recorded_tails=%llu tail_fence_pending=%llu glyph_joins=%llu shadow_target_hits=%llu prefixes=%llu prefix_packets=%llu prefix_following=%llu prefix_work_ns=%llu prefix_close_ns=%llu grid_rejected=%u grid_occluded=%u grid_selected=%u grid_outside=%u grid_repeated=%u grid_misses=%u patch_prepasses=%u patch_shadows=%u patch_vertices=%llu patch_skipped=%llu\n",
  (unsigned long long)(uintptr_t)g,(unsigned long long)(uintptr_t)r,cycle,(unsigned long long)now.wall_ns,(unsigned long long)g->profile_flush_batches,(unsigned long long)g->profile_flush_packets,
  (unsigned long long)g->profile_flush_reason[0],(unsigned long long)g->profile_flush_reason[1],(unsigned long long)g->profile_flush_reason[2],(unsigned long long)g->profile_flush_reason[3],(unsigned long long)g->profile_flush_reason[4],
  (unsigned long long)g->profile_cache_hits,(unsigned long long)g->profile_cache_misses,(unsigned long long)g->profile_cache_evictions,g->tex_cache_count,g->profile_cache_max,(unsigned long long)g->profile_mixed_batches,(unsigned long long)g->profile_overlapped_batches,(unsigned long long)g->profile_batch_clears,
  g->frame_geometry.mesh,g->frame_geometry.shadow,g->frame_geometry.grid,g->frame_geometry.patch,
  (unsigned long long)g->frame_geometry.vertices,(unsigned long long)g->frame_geometry.skipped,
  g->frame_geometry.projected,g->frame_geometry.billboards,g->frame_geometry.animated,g->frame_geometry.points,
  (unsigned long long)g->profile_shadow_batches,(unsigned long long)g->profile_shadow_passes,(unsigned long long)g->profile_repeated_targets,
  (unsigned long long)g->packet_arena.geometry_bytes,(unsigned long long)g->packet_arena.reused_bytes,
  (unsigned long long)g->packet_arena.patch_bytes,(unsigned long long)g->packet_arena.patch_reused,
  (unsigned long long)g->profile_tail_packets,(unsigned long long)g->profile_async_clears,
  (unsigned long long)g->profile_joined_shadows,(unsigned long long)g->profile_recorded_tails,(unsigned long long)g->profile_tail_fence_pending,(unsigned long long)g->profile_glyph_joins,
  (unsigned long long)g->profile_target_hits,(unsigned long long)g->profile_prefixes,
  (unsigned long long)g->profile_prefix_packets,(unsigned long long)g->profile_prefix_following,
  (unsigned long long)g->profile_prefix_work_ns,(unsigned long long)g->profile_prefix_close_ns,
  g->frame_geometry.grid_rejected,g->frame_geometry.grid_occluded,g->frame_geometry.grid_selected,
  g->frame_geometry.grid_outside,g->frame_geometry.grid_repeated,g->frame_geometry.grid_misses,
  g->frame_geometry.patch_prepasses,g->frame_geometry.patch_shadows,
  (unsigned long long)g->frame_geometry.patch_vertices,(unsigned long long)g->frame_geometry.patch_skipped);
 memset(&g->frame_geometry,0,sizeof g->frame_geometry);
 emit_lighting_variants(g,1);
}
/* The producer needs the actual failing flush outcome, including an exact
 * host-close refusal, rather than a boolean that erases its origin. */
static ssx3_native_graphics_outcome frame_flush_outcome(struct ssx3_graphics *g,unsigned cleanup)
{
 ssx3_native_graphics_outcome out={0};
 if(!g){out.code=SSX3_NATIVE_GRAPHICS_ARGUMENT;return out;}
 /* A prior terminal producer error must not turn into a later close result.
  * Explicit cleanup still enters flush and retires its real pending owner. */
 /* Cleanup-capable operations also occur during ordinary rendering. Only an
  * actual failed owner may abandon queued packets on their cleanup path. */
 unsigned own_cleanup=cleanup&&g->failed&&!g->cleanup_active;
 if(own_cleanup){g->cleanup_active=1;g->cleanup_retryable=0;}
 int ok=0;if(!g->failed||g->cleanup_active)ok=graphics_flush_reason(g,PROFILE_FLUSH_IMAGE);
 if(own_cleanup)g->cleanup_active=0;
 if(ok)return out;
 if(g->cleanup_retryable){out.code=SSX3_NATIVE_GRAPHICS_BUSY;return out;}
 if(g->failed){
  out=g->first_failure;
  if(!out.code)out.code=SSX3_NATIVE_GRAPHICS_NATIVE;
  /* This operation has not passed admission. Keep the earlier cause but do
   * not lend an earlier operation's ownership or effect receipts to it. */
  out.release_consumed=0;out.queue.consumed=0;
  out.window.service.queue.consumed=0;out.window.service.factory.release_consumed=0;
  out.window.input.sample_count=0;
  out.window_cause.inner.clock.consumed=0;
  out.window_cause.inner.job.queue.consumed=0;
  out.window_cause.inner.job.factory.release_consumed=0;
  out.native_result.effects=0;out.native_result.flags=0;
  out.native_result.service_generation=out.native_result.resource_generation=0;
  memset(out.native_result.values,0,sizeof out.native_result.values);
  if(g->first_image_failure.status){out.native_image_error=g->first_image_failure;out.has_native_image_error=1;}
  return out;
 }
 out.code=SSX3_NATIVE_GRAPHICS_STATE;
 return out;
}
static int reject_draw(struct ssx3_graphics *g,int error)
{
 if(!ssx3_graphics_flush(g))return 0;
 if(error){
  g->failed=1;g->first_failure.code=error==ENOMEM?SSX3_NATIVE_GRAPHICS_RESOURCES:SSX3_NATIVE_GRAPHICS_ARGUMENT;
  g->first_failure.native_error=error;
 }
 return 0;
}
static int queue_draw(struct ssx3_graphics *g,const struct ssx3_vk_runtime_draw_request *request,
                             const struct ssx3_graphics_material_inputs *inputs,struct ssx3_game_query_slot *visibility)
{
 if(!g||g->failed||g->packet_flushing)return 0;
 if(g->packet_active&&!g->prefix_count&&(!g->packet_submitted||g->frame_candidate||g->shadow_count)&&!ssx3_graphics_flush(g))return 0;
 if(g->aa_active||g->draw_active||!g->color_target||!request||!inputs||inputs->count>3||request->measure_visibility!=(visibility!=NULL)||request->source_readback||(visibility&&inputs->count)){
  return reject_draw(g,0);
 }
 struct ssx3_native_texture *sampled[3]={NULL,NULL,NULL};
 if(g->frame_candidate&&g->packet_count&&ssx3_native_frame_packet_request(g->packets[0])->measure_visibility!=request->measure_visibility)
  if(!ssx3_graphics_flush(g))return 0;
 for(unsigned i=0;i<inputs->count;i++){if(inputs->stage[i]>=4)return reject_draw(g,0);sampled[i]=g->bound_texture[inputs->stage[i]];}
 if(g->packet_count&&(g->packet_color!=g->color_target||g->packet_depth!=g->depth_target||g->packet_count==SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT))
  if(!graphics_flush_reason(g,g->packet_count==SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT?PROFILE_FLUSH_CAPACITY:PROFILE_FLUSH_TARGET))return 0;
 if(!ssx3_startup_native_graphics_bind_frame(g->producer,g,frame_flush_outcome))return 0;
 g->frame_bound=1;
 struct ssx3_vk_runtime_draw_request snapshot;snapshot_draw(g,request,inputs,sampled,&snapshot);
 snapshot.defer_submit=1; /* This caller admits an owned deferred batch draw. */
 if(snapshot.vertex_layout==SSX3_VK_VERTEX_GLYPH&&!g->frame_candidate&&g->packet_count>g->packet_submitted){
  unsigned last=g->packet_count-1;
  if(!memcmp(g->packet_draw_textures[last],sampled,sizeof sampled)&&
     ssx3_native_frame_packet_append_glyph(&g->packet_arena,g->packets[last],&snapshot)){
   if(ssx3_frame_profile_enabled())++g->profile_glyph_joins;
   return 1;
  }
 }
 struct ssx3_native_frame_packet *packet=NULL;int error=ssx3_native_frame_packet_create_arena(&g->packet_arena,&packet,&snapshot);
 if(error)return reject_draw(g,error);
 if(!g->packet_count){g->packet_color=g->color_target;g->packet_depth=g->depth_target;}
 memcpy(g->packet_draw_textures[g->packet_count],sampled,sizeof sampled);
 g->packet_visibility_slots[g->packet_count]=visibility;
 g->packets[g->packet_count++]=packet;
 if(ssx3_frame_profile_enabled()){
  if(g->packet_submitted)++g->profile_tail_packets;
  switch(snapshot.vertex_layout){
   case SSX3_VK_VERTEX_GRID_STANDARD:case SSX3_VK_VERTEX_GRID_REFLECTED:++g->frame_geometry.grid;break;
   case SSX3_VK_VERTEX_GRID_PROJECTED:++g->frame_geometry.grid;++g->frame_geometry.projected;break;
   case SSX3_VK_VERTEX_BILLBOARD:++g->frame_geometry.billboards;break;
   case SSX3_VK_VERTEX_ANIMATED_POINTS:++g->frame_geometry.animated;g->frame_geometry.points+=snapshot.vertex_count;break;
   case SSX3_VK_VERTEX_PATCH:++g->frame_geometry.patch;break;
   case SSX3_VK_VERTEX_MESH:++g->frame_geometry.mesh;g->frame_geometry.vertices+=snapshot.vertex_count;break;
   case SSX3_VK_VERTEX_MESH_SECONDARY:++g->frame_geometry.shadow;g->frame_geometry.vertices+=snapshot.vertex_count;break;
   default:break;
  }
 }
 return 1;
}
int ssx3_graphics_queue_draw(struct ssx3_graphics *g,const struct ssx3_vk_runtime_draw_request *request,
 const struct ssx3_graphics_material_inputs *inputs)
{return queue_draw(g,request,inputs,NULL);}
int ssx3_graphics_resolve_query(struct ssx3_graphics *g,const struct ssx3_game_query_slot *slot)
{
 if(!g||!slot||g->packet_flushing)return 0;
 for(unsigned i=0;i<g->prefix_count;i++)if(g->prefix_queries[i]==slot)return finish_prefix(g);
 for(unsigned i=0;i<g->packet_count;i++)if(g->packet_visibility_slots[i]==slot)return ssx3_graphics_flush(g);
 return 1;
}
int ssx3_graphics_queue_occlusion(struct ssx3_graphics *g,const struct ssx3_vk_runtime_draw_request *request,struct ssx3_game_query_slot *slot)
{
 if(!ssx3_graphics_resolve_query(g,slot))return 0;
 const struct ssx3_graphics_material_inputs inputs={0};
 slot->available=0;int ok=queue_draw(g,request,&inputs,slot);if(ok)slot->available=0;return ok;
}
int ssx3_graphics_draw_begin_material(struct ssx3_graphics *g,
                             const struct ssx3_vk_runtime_draw_request *request,
                             const struct ssx3_graphics_material_inputs *inputs)
{
    if (g->failed || g->draw_active || g->draw_color_hold || g->draw_depth_hold ||
        g->draw_texture_hold[0] || g->draw_texture_hold[1] || g->draw_texture_hold[2] ||
        !g->color_target || !request || !inputs || inputs->count>3) return 0;
    g->visibility_available=0;
    for (unsigned i=0;i<inputs->count;i++)
        if (inputs->stage[i]>=4) return 0;
    g->draw_color_hold=g->color_target;
    if (!retain_surface(g,&g->draw_color_hold)) {release_draw_holds(g);return 0;}
    g->draw_depth_hold=g->depth_target;
    if (g->draw_depth_hold && !retain_surface(g,&g->draw_depth_hold)) {
        release_draw_holds(g);return 0;
    }
    for (unsigned i=0;i<inputs->count;i++) {
        g->draw_texture_hold[i]=g->bound_texture[inputs->stage[i]];
        if (g->draw_texture_hold[i]) {
            struct ssx3_native_image_call retain={.operation=SSX3_IMAGE_RETAIN,
                                                  .texture_slot=&g->draw_texture_hold[i],.status=SSX3_VK_NOT_READY};
            if (!image_call(g,&retain)) {
                if(retain.status!=SSX3_VK_OK)g->draw_texture_hold[i]=NULL;
                release_draw_holds(g);
                return 0;
            }
        }
    }
    struct ssx3_vk_runtime_draw_request snapshot;
    snapshot_draw(g,request,inputs,g->draw_texture_hold,&snapshot);
    struct ssx3_native_image_call q={.operation=SSX3_IMAGE_DRAW_BEGIN,
        .color_surface=g->draw_color_hold,.depth_surface=g->draw_depth_hold,
        .draw_texture=g->draw_texture_hold[0],.draw_lightmap=g->draw_texture_hold[1],
        .draw_reflection=g->draw_texture_hold[2],.draw_request=&snapshot};
    int ok=image_call(g,&q);g->draw_active=q.draw_active;
    if(ok&&q.visibility_available){g->visibility_samples=q.visibility_samples;g->visibility_available=1;}
    if (!g->draw_active) {if (!release_draw_holds(g)) ok=0;}
    return ok;
}
int ssx3_graphics_draw_begin(struct ssx3_graphics *g,
                             const struct ssx3_vk_runtime_draw_request *request,
                             unsigned texture_stage)
{
    const struct ssx3_graphics_material_inputs inputs={.count=1,.stage={texture_stage}};
    return ssx3_graphics_draw_begin_material(g,request,&inputs);
}
int ssx3_graphics_draw_resume(struct ssx3_graphics *g)
{
    if (!g->draw_active) return 0;
    struct ssx3_native_image_call q={.operation=SSX3_IMAGE_DRAW_RESUME,.draw_active=g->draw_active};
    int ok=image_call(g,&q);g->draw_active=q.draw_active;
    if(ok&&q.visibility_available){g->visibility_samples=q.visibility_samples;g->visibility_available=1;}
    return ok;
}
int ssx3_graphics_draw_close(struct ssx3_graphics *g)
{
    if (g->draw_active) {
        struct ssx3_native_image_call q={.operation=SSX3_IMAGE_DRAW_CLOSE,.draw_active=g->draw_active};
        int ok=image_call(g,&q);g->draw_active=q.draw_active;
        if (!ok || g->draw_active) return 0;
    }
    return release_draw_holds(g);
}

/* Retry retained leases only after their pending GPU work has closed. Every
 * failed release leaves its owner slot intact for another destructor pass. */
static int retry_cleanup_pass(struct ssx3_graphics *g)
{
    if(g->present_active) {
        ssx3_native_graphics_receipt receipt={0};
        ssx3_native_graphics_outcome outcome=ssx3_graphics_join_operation(g->producer,
            ssx3_startup_native_graphics_resume(g->producer,&receipt),&receipt);
        g->present_active=ssx3_startup_native_graphics_operation_pending(g->producer)>0;
        if(outcome.code||g->present_active){
            int pending=g->present_active&&(outcome.code==SSX3_NATIVE_GRAPHICS_BUSY||
                outcome.code==SSX3_NATIVE_GRAPHICS_TIMEOUT);
            if(outcome.code&&!pending&&!g->failed){g->failed=1;g->first_failure=outcome;}
            return 0;
        }
        /* This joins the genuine already-submitted presentation before any
         * target release. It never replays present or reports a game frame. */
    }
    if (g->display_reset_active && !ssx3_graphics_settle_display_reset(g)) return 0;
    if (!ssx3_graphics_antialias_dispose(g)) return 0;
    if (g->draw_active && !ssx3_graphics_draw_close(g)) return 0;
    if (g->clear_active && !ssx3_graphics_clear_dispose(g)) return 0;
    if(g->readback_transfer.original_self){
        struct ssx3_native_image_call q={.operation=SSX3_IMAGE_READBACK_CLOSE,.color_surface=g->readback_surface,
            .readback_transfer=&g->readback_transfer};
        if(!image_call(g,&q))return 0;
    }
    if(g->copy_destination&&!ssx3_surface_release(g,&g->copy_destination))return 0;
    if(g->readback_surface&&!ssx3_surface_release(g,&g->readback_surface))return 0;
    if(g->frame_candidate){struct ssx3_native_image_call q={.operation=SSX3_IMAGE_FRAME_ABORT,.frame_slot=&g->frame_candidate};if(!image_call(g,&q))return 0;}
    int ok=release_shadow_targets(g,NULL);
    struct ssx3_native_surface **slots[]={&g->live_front_check,&g->pending_color,&g->pending_depth,&g->saved_color,&g->saved_depth,
        &g->retired_color,&g->retired_depth,&g->draw_color_hold,&g->draw_depth_hold,
        &g->color_target,&g->depth_target};
    for (unsigned i=0;i<sizeof slots/sizeof slots[0];i++)
        if (*slots[i] && !ssx3_surface_release(g,slots[i])) ok=0;
    struct ssx3_native_texture **textures[]={&g->pending_texture,&g->retired_texture,
        &g->draw_texture_hold[0],&g->draw_texture_hold[1],&g->draw_texture_hold[2]};
    for (unsigned i=0;i<sizeof textures/sizeof textures[0];i++)
        if (*textures[i] && !release_texture(g,textures[i])) ok=0;
    for (unsigned i=0;i<4;i++) g->bound_texture[i]=NULL;
    for (unsigned i=0;i<SSX3_GRAPHICS_TEX_CACHE_SIZE;i++) {
        if (g->tex_cache[i].texture) {
            if (!release_texture(g,&g->tex_cache[i].texture)) ok=0;
            else { g->tex_cache[i].bind_refs=0;g->tex_cache[i].last_used=0;if(g->tex_cache_count)g->tex_cache_count--; }
        }
    }
    return ok;
}


int ssx3_graphics_retry_cleanup(struct ssx3_graphics *g)
{
 if(!g||g->cleanup_active)return 0;
 g->cleanup_active=1;g->cleanup_retryable=0;
 int ok=ssx3_graphics_flush(g);if(ok)ok=retry_cleanup_pass(g);
 if(ok&&g->live_targets_context){
  int e=ssx3_startup_native_graphics_unbind_targets(g->producer,g->live_targets_context);
  if(e){ok=0;if(e==EBUSY||e==EAGAIN)g->cleanup_retryable=1;}
  else g->live_targets_context=NULL;
 }
 if(ok&&g->frame_bound){
  if(g->shadow_count||g->packet_clear.aspects||g->packet_count||g->packet_active||g->packet_flushing)ok=0;
  else {ok=ssx3_startup_native_graphics_unbind_frame(g->producer,g);if(ok)g->frame_bound=0;}
 }
 if(ok&&!g->shadow_count&&!g->packet_clear.aspects&&!g->packet_count&&!g->packet_active&&!g->packet_flushing){
  if(!g->lighting_stats_emitted&&g->lighting_mode_ready&&
     (ssx3_frame_profile_enabled()||g->lighting_mode!=LIGHTING_MODE_REFERENCE)){
   g->lighting_stats_emitted=1;
   emit_lighting_variants(g,ssx3_frame_profile_enabled());
  }
  ssx3_native_frame_packet_arena_close(&g->packet_arena);
 }
 g->cleanup_active=0;return ok;
}
