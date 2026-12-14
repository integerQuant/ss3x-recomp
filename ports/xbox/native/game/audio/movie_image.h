#ifndef SSX3_NATIVE_MOVIE_IMAGE_H
#define SSX3_NATIVE_MOVIE_IMAGE_H
#include "audio/movie_frames.h"
#include "rendering/texture_table.h"
#include <stdint.h>
struct ssx3_native_movie_decoder;
struct ssx3_native_strm_retirement;
struct ssx3_command_banks;
struct ssx3_native_view_matrix_stack;
/* Source-owned decoded RGBA banks and native Vulkan texture. */
struct ssx3_native_movie_image_owner {
 struct ssx3_renderer *renderer;
 struct ssx3_native_movie_frames frames;
 const struct ssx3_native_movie_image *selected;
 struct ssx3_texture_load_outcome creation;
 int32_t selector;
 uint32_t width,height;
 float origin[2],scale[2],depth;
 uint32_t draw_sort;
 struct ssx3_native_movie_decoder *presenting_decoder;
 int consumer_error,operation_error;
 unsigned opened, published, dirty,presentation_stage,close_stage,close_running,closing;int close_error;
};
/* Zero-init then set selector=-1. Partial failure can retain a selector;
 * close only after queued renderer commands using it have actually retired,
 * and before the renderer or the two CPU banks are retired. */
int ssx3_native_movie_image_open(struct ssx3_native_movie_image_owner *,struct ssx3_renderer *,uint32_t,uint32_t,uint32_t draw_sort);
/* Source actor only. Copies the real decoded frame into the next CPU bank,
 * publishes it and issues the source's full sequentially consistent fence. */
int ssx3_native_movie_image_publish(struct ssx3_native_movie_image_owner *,const struct ssx3_native_movie_input *);
/* Source draw-consumer boundary only: take the current bank at consumption,
 * copy RGBA pixels to native staging and upload to the same selector. */
int ssx3_native_movie_image_snapshot(struct ssx3_native_movie_image_owner *);
/* The real draw consumer transfers the live source before binding. */
int ssx3_native_movie_image_consume(struct ssx3_native_movie_image_owner *);
/* Actual171360/171750 draw: queue the current image without decoding or
 * advancing a frame. Native renderer banks own the command/vertex copies.
 */
int ssx3_native_movie_image_redraw(struct ssx3_native_movie_image_owner *,
 struct ssx3_command_banks *,struct ssx3_native_view_matrix_stack *);
/* Actual171700: copy, fence,173140 decoded-frame release, then draw. The
 * decoder has already returned the encoded packet at210D70 ->173180.
 * Native failures retain completed phases so continuation never switches
 * banks, releases a decoded frame or submits a draw twice. frame_consumed reports the
 * real decoder-frame retirement even if a subsequent draw fails. The decoder
 * outlives this operation and any retained presenting_decoder reference. */
int ssx3_native_movie_image_present(struct ssx3_native_movie_image_owner *,
 struct ssx3_native_movie_decoder *,struct ssx3_command_banks *,
 struct ssx3_native_view_matrix_stack *,int *frame_consumed);
/* Explicit Source stop: the real stream caller must finish or retire any
 * pending packet first. Discarding an unused decoded frame adds no draw. */
int ssx3_native_movie_image_cancel_presentation(struct ssx3_native_movie_image_owner *);
int ssx3_native_movie_image_close_continue(struct ssx3_native_movie_image_owner *,struct ssx3_native_strm_retirement *);
int ssx3_native_movie_image_close(struct ssx3_native_movie_image_owner *);
#endif
