#include "runtime/movie/mad_ffmpeg.h"
#include <libavcodec/avcodec.h>
#include <libavutil/pixfmt.h>
#include <stdlib.h>
#include <errno.h>
#include <limits.h>
#include <string.h>
struct ssx3_mad_decoder { AVCodecContext *codec; AVPacket *packet; AVFrame *frame,*extra; int primed, fault; int64_t sequence; };
int ssx3_mad_open(ssx3_mad_decoder **out){
 if(!out||*out)return AVERROR(EINVAL);
 const AVCodec *c=avcodec_find_decoder(AV_CODEC_ID_MAD);
 if(!c)return AVERROR_DECODER_NOT_FOUND;
 ssx3_mad_decoder *d=calloc(1,sizeof *d);if(!d)return AVERROR(ENOMEM);
 d->codec=avcodec_alloc_context3(c);d->packet=av_packet_alloc();d->frame=av_frame_alloc();d->extra=av_frame_alloc();
 if(!d->codec||!d->packet||!d->frame||!d->extra){ssx3_mad_destroy(d);return AVERROR(ENOMEM);}
 d->codec->thread_count=1;d->codec->err_recognition=AV_EF_EXPLODE|AV_EF_BITSTREAM|AV_EF_BUFFER;
 int error=avcodec_open2(d->codec,c,NULL);
 if(error<0){ssx3_mad_destroy(d);return error;}
 *out=d;return 0;
}
int ssx3_mad_reset(ssx3_mad_decoder *d){
 if(!d||!d->codec)return AVERROR(EINVAL);
 if(d->fault)return d->fault;
 const AVCodec *c=avcodec_find_decoder(AV_CODEC_ID_MAD);if(!c)return AVERROR_DECODER_NOT_FOUND;
 AVCodecContext *fresh=avcodec_alloc_context3(c);if(!fresh)return AVERROR(ENOMEM);
 fresh->thread_count=1;fresh->err_recognition=AV_EF_EXPLODE|AV_EF_BITSTREAM|AV_EF_BUFFER;
 int error=avcodec_open2(fresh,c,NULL);
 if(error<0){avcodec_free_context(&fresh);return error;}
 avcodec_free_context(&d->codec);d->codec=fresh;av_packet_unref(d->packet);av_frame_unref(d->frame);av_frame_unref(d->extra);d->primed=0;d->sequence=0;return 0;
}
void ssx3_mad_destroy(ssx3_mad_decoder *d){
 if(!d)return;
 av_frame_free(&d->extra);av_frame_free(&d->frame);av_packet_free(&d->packet);avcodec_free_context(&d->codec);free(d);
}
int ssx3_mad_decode(ssx3_mad_decoder *d,const uint8_t *data,size_t n,uint32_t width,uint32_t height,uint8_t *out,size_t capacity){
 if(!d||!data||!out)return AVERROR(EINVAL);
 if(d->fault)return d->fault;
 if(n<24||n>2*1024*1024||!width||!height||width>4096||height>4096||((width|height)&15))return AVERROR(EINVAL);
 int key=!memcmp(data,"MADk",4),pred=!memcmp(data,"MADm",4),b=!memcmp(data,"MADe",4);
 uint32_t packet_size=(uint32_t)data[4]|((uint32_t)data[5]<<8)|((uint32_t)data[6]<<16)|((uint32_t)data[7]<<24);
 size_t y=(size_t)width*height,total=y+y/2;
 uint32_t packet_width=(uint32_t)data[16]|((uint32_t)data[17]<<8);
 uint32_t packet_height=(uint32_t)data[18]|((uint32_t)data[19]<<8);
 if((!key&&!pred&&!b)||packet_size!=n||packet_width!=width||packet_height!=height||(!d->primed&&!key))return AVERROR_INVALIDDATA;
 if(capacity<total)return AVERROR(ENOSPC);
 if(d->sequence==INT64_MAX)return AVERROR(EOVERFLOW);
 int r=av_new_packet(d->packet,(int)n);if(r<0)return r;
 memcpy(d->packet->data,data,n);d->packet->pts=d->sequence;
 r=avcodec_send_packet(d->codec,d->packet);av_packet_unref(d->packet);
 if(r<0){d->fault=r;return r;}
 r=avcodec_receive_frame(d->codec,d->frame);
 if(r<0){d->fault=r;return r;}
 AVFrame *f=d->frame;
 if(f->pts!=d->sequence||f->decode_error_flags || f->format!=AV_PIX_FMT_YUV420P||f->width!=(int)width||f->height!=(int)height||
    !f->data[0]||!f->data[1]||!f->data[2]||
    f->linesize[0]<(int)width||f->linesize[1]<(int)(width/2)||f->linesize[2]<(int)(width/2)){
  av_frame_unref(f);d->fault=AVERROR_INVALIDDATA;return d->fault;
 }
 r=avcodec_receive_frame(d->codec,d->extra);
 if(r!=AVERROR(EAGAIN)){av_frame_unref(d->extra);av_frame_unref(f);d->fault=r<0?r:AVERROR_INVALIDDATA;return d->fault;}
 size_t off=0;
 for(int c=0;c<3;c++){
  uint32_t w=c?width/2:width,h=c?height/2:height;
  for(uint32_t j=0;j<h;j++){memcpy(out+off,f->data[c]+(size_t)j*f->linesize[c],w);off+=w;}
 }
 av_frame_unref(f);d->sequence++;if(key)d->primed=1;return 0;
}
