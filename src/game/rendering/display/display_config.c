#include "rendering/display/display_config.h"
void ssx3_native_display_configure(struct ssx3_native_title_inputs *in,const struct ssx3_host_video_preferences *video,int automatic)
{
 uint32_t initial_width=1280,initial_height=960;
 if(automatic&&video->quality.antialiasing==SSX3_HOST_AA_OFF&&
    video->render_width<=2048&&video->render_height<=2048){
  initial_width=video->render_width;initial_height=video->render_height;
 }
 in->initial_display=(struct ssx3_host_graphics_configuration){initial_width,initial_height,VK_FORMAT_R8G8B8A8_UNORM,VK_FORMAT_D32_SFLOAT_S8_UINT,VK_SAMPLE_COUNT_1_BIT};
 in->graphics.version=SSX3_STARTUP_NATIVE_GRAPHICS_V1;in->graphics.wait_ms=50;
 in->graphics.native.version=SSX3_NATIVE_GPU_WINDOW_V1;in->graphics.native.close_mode=SSX3_GRAPHICS_STOP_DRAIN;
 in->graphics.native.service.version=1;
 in->graphics.native.service.queue=(ssx3_graphics_jobs_limits){1,8,2,4,SSX3_HOST_RENDER_MAX_BYTES,UINT64_C(8)*SSX3_HOST_RENDER_MAX_BYTES};
 in->graphics.native.service.factory=(struct ssx3_host_graphics_options){1,SSX3_GPU_GL_AUTO,1,2,SSX3_HOST_RENDER_GPU_BUDGET,SSX3_HOST_RENDER_READBACK_BUDGET,initial_width,initial_height};
 ssx3_frame_clock_prepared pace={1,SSX3_FRAME_CLOCK_MONOTONIC_ABSOLUTE_V1,SSX3_FRAME_CLOCK_RATE,video->frame_limit,1};
 in->graphics.native.window=(struct ssx3_native_window_options){.version=1,.flags=SSX3_NATIVE_WINDOW_FIT_LINEAR_OPAQUE,
  .event_capacity=32,.width=video->window_width,.height=video->window_height,.maximum_readback_bytes=SSX3_HOST_VIDEO_OUTPUT_MAX_BYTES,.pacing=pace,
  .source_width=initial_width,.source_height=initial_height,.maximum_source_bytes=SSX3_HOST_RENDER_MAX_BYTES,.maximum_staging_bytes=SSX3_HOST_VIDEO_OUTPUT_MAX_BYTES,
  .startup_fallback_width=640,.startup_fallback_height=480};
}
