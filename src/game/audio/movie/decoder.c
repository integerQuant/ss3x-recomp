#include "audio/movie/decoder.h"
#include "services/io/strm_owner.h"
#include "runtime/movie/mad_ffmpeg.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
enum { MOVIE_ADVANCE_READ=1,MOVIE_ADVANCE_SELECT,MOVIE_ADVANCE_DISCARD,
 MOVIE_ADVANCE_DECODE,MOVIE_ADVANCE_END };
enum { MOVIE_SELECT_INITIAL,MOVIE_SELECT_KEY,MOVIE_SELECT_DISPOSABLE,
 MOVIE_SELECT_CURRENT };
static int32_t signed_bits(uint32_t bits)
{int32_t value;memcpy(&value,&bits,sizeof value);return value;}
static uint32_t read_le32(const uint8_t *bytes)
{return (uint32_t)bytes[0]|(uint32_t)bytes[1]<<8|(uint32_t)bytes[2]<<16|(uint32_t)bytes[3]<<24;}
int ssx3_native_movie_decoder_open(struct ssx3_native_movie_decoder *d,uint32_t width,uint32_t height)
{
 if(!d||d->codec||d->planes||!width||!height||width>4096||height>4096||((width|height)&15))return EINVAL;
 if((size_t)width>SIZE_MAX/height)return EOVERFLOW;
 size_t pixels=(size_t)width*height;if(pixels>SIZE_MAX-pixels/2)return EOVERFLOW;
 d->planes=malloc(pixels+pixels/2);if(!d->planes)return ENOMEM;
 d->bytes=pixels+pixels/2;d->width=width;d->height=height;
 int codec_error=ssx3_mad_open(&d->codec);
 if(codec_error<0){free(d->planes);memset(d,0,sizeof *d);d->codec_error=codec_error;return EIO;}
 d->first_frame=1;d->frame_counter=0;
 return 0;
}
static int retire_segment(struct ssx3_native_movie_decoder *d)
{
 struct ssx3_native_strm_segment *segment=d->pending;if(!segment)return 0;
 int error;
 if(!d->pinned){bool committed=false;error=ssx3_native_strm_segment_pin_attempt(segment,&committed);
  if(committed)d->pinned=1;if(error)return error;}
 if(!d->returned){
  struct ssx3_native_strm_retirement returned={0};error=ssx3_native_strm_segment_return_continue(segment,&returned);
  if(returned.completed&&returned.operation_error)error=returned.operation_error;
  int e=pthread_mutex_lock(&segment->owner->lock);
  if(e){d->retirement_error=error?error:e;return d->retirement_error;}
  d->returned=segment->returned;e=pthread_mutex_unlock(&segment->owner->lock);
  if(error||e){if(!d->retirement_error)d->retirement_error=error?error:e;return error?error:e;}
 }
 bool committed=false;error=ssx3_native_strm_segment_unpin_attempt(segment,&committed);
 if(committed){d->pending=NULL;d->pinned=d->returned=d->decoded=0;}
 if(error&&!d->retirement_error)d->retirement_error=error;
 return error?error:d->retirement_error;
}
static int mad_packet(const struct ssx3_native_strm_segment *segment)
{
 return segment->extent>=4&&(!memcmp(segment->bytes,"MADm",4)||
  !memcmp(segment->bytes,"MADe",4)||!memcmp(segment->bytes,"MADk",4));
}
int ssx3_native_movie_decoder_resume(struct ssx3_native_movie_decoder *d)
{
 if(!d||!d->codec||!d->pending)return EINVAL;
 if(d->advance.phase&&d->advance.phase!=MOVIE_ADVANCE_DECODE)return EBUSY;
 /* A retained non-video record can come from a take whose unlock failed.
  * A terminal retirement failure admits cleanup, never another decode. */
 if(d->retirement_error||(!d->decoded&&!mad_packet(d->pending)))return retire_segment(d);
 if(!d->decoded){
  if(!d->pinned){
   bool committed=false;int error=ssx3_native_strm_segment_pin_attempt(d->pending,&committed);
   if(committed)d->pinned=1;if(error)return error;
  }
  const uint8_t *packet=d->pending->bytes;
  int reference=packet[3]!='e';
  if(d->first_frame&&d->pending->extent>=24){
   /* 210AE8 FILD retains the signed integer until its first multiply.
    * Authenticated2ED038=0x37800080;27D054=1000.0f. No F32 integer
    * store or host division is inserted between these original stages. */
   uint32_t scale_bits=0x37800080u;float scale;memcpy(&scale,&scale_bits,sizeof scale);
   double duration=ssx3_native_pc24_mul_extended((double)signed_bits(read_le32(packet+12)),scale);
   d->frame_rate=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_reverse_memory(duration,1000.0f));
   d->first_frame=0;
  }
  int decoded=ssx3_mad_decode(d->codec,packet,d->pending->extent,d->width,d->height,d->planes,d->bytes);
  d->decoded=1;
  if(decoded<0){d->codec_error=decoded;d->fault=decoded;}
  else {d->ready=1;if(reference)d->has_reference=1;}
 }
 /* 210E38 calls the decoder;210E43 returns its encoded packet regardless
  * of the decoder result. The decoded image has an independent lifetime. */
 int error=retire_segment(d);
 return d->fault?EIO:error;
}
int ssx3_native_movie_decoder_submit(struct ssx3_native_movie_decoder *d,struct ssx3_native_strm_segment *segment)
{
 if(!d||!d->codec||!segment||!mad_packet(segment))return EINVAL;
 if(d->pending||d->ready||d->advance.phase)return EBUSY;
 if(d->fault)return EIO;if(d->retirement_error)return d->retirement_error;
 d->pending=segment;return ssx3_native_movie_decoder_resume(d);
}
int ssx3_native_movie_decoder_retire_packet_continue(struct ssx3_native_movie_decoder *d,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!d||!d->pending)return EINVAL;
 if(!d->packet_retire_active){d->packet_retire_active=1;d->packet_retire_operation_error=d->retirement_error?d->retirement_error:(d->fault?EIO:0);}
 struct ssx3_native_strm_segment *segment=d->pending;int error=0;
 if(!d->pinned){bool committed=false;error=ssx3_native_strm_segment_pin_attempt(segment,&committed);
  if(committed){d->pinned=1;if(error&&!d->packet_retire_error)d->packet_retire_error=error;}if(error)goto pending;}
 if(!d->returned){struct ssx3_native_strm_retirement child={0};error=ssx3_native_strm_segment_return_continue(segment,&child);
  if(child.operation_error&&!d->packet_retire_operation_error)d->packet_retire_operation_error=child.operation_error;
  if(child.cleanup_error&&!d->packet_retire_error)d->packet_retire_error=child.cleanup_error;
  if(child.completed)d->returned=1;else goto pending;
 }
 {bool committed=false;error=ssx3_native_strm_segment_unpin_attempt(segment,&committed);
  if(committed){d->pending=NULL;d->pinned=d->returned=d->decoded=0;out->completed=1;
   if(error&&!d->packet_retire_error)d->packet_retire_error=error;}}
pending:
 out->operation_error=d->packet_retire_operation_error;out->cleanup_error=d->packet_retire_error;
 if(out->completed){d->packet_retire_active=0;d->packet_retire_operation_error=d->packet_retire_error=0;return out->cleanup_error;}
 return error?error:EBUSY;
}
int ssx3_native_movie_decoder_retire_packet(struct ssx3_native_movie_decoder *d)
{if(!d||!d->pending)return EINVAL;return retire_segment(d);}
int ssx3_native_movie_decoder_release_failed_packet(struct ssx3_native_movie_decoder *d,int *completed)
{
 if(completed)*completed=0;
 if(!d||!completed||!d->pending||!d->pinned||!d->returned||!d->retirement_error)return EINVAL;
 bool committed=false;int error=ssx3_native_strm_segment_unpin_attempt(d->pending,&committed);
 if(committed){d->pending=NULL;d->pinned=d->returned=d->decoded=0;*completed=1;}
 return error;
}
/* 173A70/173150 return one actual video wrapper, or NULL only after the
 * original stream really finished. Non-video records do not advance the
 * decoder counter. Native EAGAIN yields this read without fabricating NULL. */
static int take_video_packet(struct ssx3_native_movie_decoder *d,struct ssx3_native_strm *stream,unsigned route)
{
 for(;;){
  if(d->pending){
   if(d->pending->owner!=stream||d->decoded)return EINVAL;
   if(mad_packet(d->pending))return 0;
   int error=retire_segment(d);if(error)return error;
  }
  struct ssx3_native_strm_segment *segment=NULL;
  int error=ssx3_native_strm_take(stream,route,&segment);
  if(error){if(segment)d->pending=segment;return error;}
  if(!segment){bool finished=false;error=ssx3_native_strm_finished(stream,route,&finished);
   return error?error:(finished?ENODATA:EAGAIN);}
  d->pending=segment;
 }
}
int ssx3_native_movie_decoder_advance(struct ssx3_native_movie_decoder *d,
 struct ssx3_native_strm *stream,unsigned route,int32_t target,int *frame_ready)
{
 if(frame_ready)*frame_ready=0;
 if(!d||!d->codec||!stream||!frame_ready||route>=stream->output_count)return EINVAL;
 if(d->fault)return EIO;if(d->retirement_error)return d->retirement_error;
 if(d->advance.phase){
  if(d->advance.stream!=stream||d->advance.route!=route)return EBUSY;
 }else{
  if(d->ready||d->pending)return EBUSY;
  d->advance.stream=stream;d->advance.route=route;d->advance.target=target;
  d->advance.phase=MOVIE_ADVANCE_READ;d->advance.selection=MOVIE_SELECT_INITIAL;
  d->advance.skip_remaining=0;
 }
 for(;;)switch(d->advance.phase){
 case MOVIE_ADVANCE_READ:{
  int error=take_video_packet(d,stream,route);
  if(error&&error!=ENODATA)return error;
  /* 210D70 increments even for the final NULL read, once that read really
   * completes. A pending native read has not completed this instruction. */
  ++d->frame_counter;
  if(d->advance.selection==MOVIE_SELECT_INITIAL){
   int32_t distance=signed_bits((uint32_t)d->advance.target-d->frame_counter);
   if(!d->first_frame&&distance>2){
    /* 210D9A falls into210DA0: discard this first packet even if it is
     * already a keyframe, then search following packets for MADk. A NULL
     * initial read also enters here: the next real read increments again
     * before210DC0 can retire the retained prediction image. */
    d->advance.selection=MOVIE_SELECT_KEY;d->advance.phase=MOVIE_ADVANCE_DISCARD;break;
   }
   if(error==ENODATA){d->advance.phase=MOVIE_ADVANCE_END;break;}
   if(d->first_frame)d->advance.selection=MOVIE_SELECT_CURRENT;
   else if(distance>0){d->advance.selection=MOVIE_SELECT_DISPOSABLE;d->advance.skip_remaining=(uint32_t)distance;}
   else d->advance.selection=MOVIE_SELECT_CURRENT;
  }else{
   if(error==ENODATA){d->advance.phase=MOVIE_ADVANCE_END;break;}
   if(d->advance.selection==MOVIE_SELECT_DISPOSABLE)--d->advance.skip_remaining;
  }
  d->advance.phase=MOVIE_ADVANCE_SELECT;break;
 }
 case MOVIE_ADVANCE_SELECT:
  if((d->advance.selection==MOVIE_SELECT_KEY&&d->pending->bytes[3]!='k')||
     (d->advance.selection==MOVIE_SELECT_DISPOSABLE&&d->advance.skip_remaining&&d->pending->bytes[3]=='e'))
   d->advance.phase=MOVIE_ADVANCE_DISCARD;
  else d->advance.phase=MOVIE_ADVANCE_DECODE;
  break;
 case MOVIE_ADVANCE_DISCARD:{
  int error=retire_segment(d);if(error)return error;
  d->advance.phase=MOVIE_ADVANCE_READ;break;
 }
 case MOVIE_ADVANCE_DECODE:{
  int error=ssx3_native_movie_decoder_resume(d);if(error)return error;
  if(!d->ready||d->pending)return EIO;
  memset(&d->advance,0,sizeof d->advance);*frame_ready=1;return 0;
 }
 case MOVIE_ADVANCE_END:
  /* 210E50 releases the retained prediction image, leaving the game frame
   * counter, initial-header flag and rate intact. Codec reference storage is
   * native; replacing that codec preserves no stale previous-stream pixels. */
  if(d->has_reference){
   int error=ssx3_mad_reset(d->codec);
   if(error<0){d->codec_error=error;return EIO;}
   d->has_reference=0;
  }
  memset(&d->advance,0,sizeof d->advance);return 0;
 default:return EINVAL;
 }
}
int ssx3_native_movie_decoder_cancel_advance(struct ssx3_native_movie_decoder *d)
{
 if(!d||!d->codec)return EINVAL;if(d->pending)return EBUSY;
 memset(&d->advance,0,sizeof d->advance);return 0;
}
int ssx3_native_movie_decoder_pull(struct ssx3_native_movie_decoder *d,struct ssx3_native_strm *stream,unsigned route)
{
 if(!d)return EINVAL;
 int ready=0;int error=ssx3_native_movie_decoder_advance(d,stream,route,signed_bits(d->frame_counter+1u),&ready);
 return error?error:ready?0:ENODATA;
}
int ssx3_native_movie_decoder_frame(struct ssx3_native_movie_decoder *d,struct ssx3_native_movie_input *frame)
{
 if(!d||!frame||!d->ready)return EINVAL;
 if(d->pending)return EBUSY;
 if(d->fault)return EIO;if(d->retirement_error)return d->retirement_error;
 size_t luma=(size_t)d->width*d->height,chroma=luma/4;
 *frame=(struct ssx3_native_movie_input){.plane={d->planes,d->planes+luma,d->planes+luma+chroma},
  .plane_bytes={luma,chroma,chroma},.width=d->width,.height=d->height};return 0;
}
int ssx3_native_movie_decoder_release_frame(struct ssx3_native_movie_decoder *d)
{if(!d||!d->ready)return EINVAL;d->ready=0;return 0;}
int ssx3_native_movie_decoder_close(struct ssx3_native_movie_decoder *d)
{
 if(!d)return EINVAL;
 if(d->pending||d->ready||d->advance.phase)return EBUSY;
 ssx3_mad_destroy(d->codec);free(d->planes);memset(d,0,sizeof *d);return 0;
}
