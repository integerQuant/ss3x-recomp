#ifndef SSX3_NATIVE_MOVIE_OWNER_H
#define SSX3_NATIVE_MOVIE_OWNER_H
#include "audio/movie/clock.h"
#include "audio/movie/audio.h"
#include "audio/movie/decoder.h"
#include "audio/movie/image.h"
#include "services/io/strm_owner.h"

/* SOURCE owns this controller; both the movie and sound actors, the renderer,
 * scheduler, and routed files must outlive all admitted operations. This is a
 * private component, not a frontend startup path. */
struct ssx3_native_movie {
 struct ssx3_native_game_scheduler *scheduler;
 struct ssx3_audio_stream_registry *sound;
 struct ssx3_renderer *renderer;
 struct ssx3_native_strm *video_stream,*audio_stream;
 struct ssx3_native_strm_file_entry *video_request,*audio_request;
 struct ssx3_native_strm_segment *first_packet;
 struct ssx3_native_movie_decoder decoder;
 struct ssx3_native_movie_image_owner image;
 struct ssx3_native_movie_audio *audio;
 struct ssx3_native_movie_clock clock;
 uint32_t offset_ms,saved_frame_counter;
 unsigned phase,closing,separate,audio_enabled,first_pinned,first_returned;
 unsigned frame_pending,video_ended,complete,paused,renderer_drained,defer_image_start,close_running,stream_pending_io;
 uint8_t counted_active; /* 1704D1 has published this image */
 int failure,cleanup_error;
};
/* 36C054, Source actor only; updated by the actual image owner. */
uint32_t ssx3_native_movie_active_count(void);
/* 170790 allocates and publishes the empty movie before the caller's audio
 * pause and request selection. The same owner remains closable if those fail. */
int ssx3_native_movie_allocate(struct ssx3_native_movie **,struct ssx3_native_game_scheduler *,
 struct ssx3_native_file_channel *,struct ssx3_renderer *);
int ssx3_native_movie_open(struct ssx3_native_movie *,struct ssx3_native_game_scheduler *,
 struct ssx3_audio_stream_registry *,struct ssx3_native_file_channel *,struct ssx3_renderer *,
 const char *,const char *,uint32_t,uint32_t);
/* Allocates the concrete owner and publishes it through out. A separate nonempty audio path uses the source's
 * two-stream layout; NULL/empty selects its shared routed stream. Sound may
 * be NULL or uninitialized, in which case the real no-audio branch is used.
 * Create joins the actual first video read on the Source actor. Native errors
 * retain partial resources in *out for close, including a genuine EAGAIN. */
int ssx3_native_movie_create(struct ssx3_native_movie **out,
 struct ssx3_native_game_scheduler *,struct ssx3_audio_stream_registry *,
 struct ssx3_native_file_channel *,struct ssx3_renderer *,const char *video_path,
 const char *audio_path,uint32_t offset_ms,uint32_t draw_sort);
int ssx3_native_movie_resume_open(struct ssx3_native_movie *);
int ssx3_native_movie_start_deferred(struct ssx3_native_movie *);
/* 1705F0: due time admits an actual next decode and joins a pending read
 * without changing its target. Completion requires real EOF and audio drain. */
int ssx3_native_movie_update(struct ssx3_native_movie *,int *complete);
/* 170650/170680: audio factor changes before the source clock rate. */
int ssx3_native_movie_pause(struct ssx3_native_movie *,int paused);
/* 1705A0: consume the decoded frame or redraw a real previous image. */
int ssx3_native_movie_draw(struct ssx3_native_movie *,
 struct ssx3_command_banks *,struct ssx3_native_view_matrix_stack *,int force_redraw);
/* SOURCE and sound callers must be joined first. Actual file work is joined;
 * a stranded loan or native error is reported with ownership retained. */
/* True means the allocation was consumed; native_error can still report a
 * terminal error from a retired child. False retains the live owner. */
int ssx3_native_movie_close(struct ssx3_native_movie **out,int *native_error);
int ssx3_native_movie_close_continue(struct ssx3_native_movie **,struct ssx3_native_strm_retirement *);
#endif
