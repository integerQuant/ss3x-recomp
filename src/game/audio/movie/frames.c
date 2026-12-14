#include "audio/movie/frames.h"
#include "platform/common/aligned.h"
#include <string.h>
#include <stdint.h>
enum ssx3_movie_frame_result ssx3_native_movie_frames_open(struct ssx3_native_movie_frames *out,
 uint32_t width,uint32_t height)
{
 if (!out || out->images[0].pixels || out->images[1].pixels || !width || !height)
  return SSX3_MOVIE_FRAME_ARGUMENT;
 if ((size_t)width>SIZE_MAX/4 || (size_t)width*4>SIZE_MAX-63) return SSX3_MOVIE_FRAME_RESOURCE;
 size_t row=((size_t)width*4+63)&~(size_t)63;
 if ((size_t)height>SIZE_MAX/row) return SSX3_MOVIE_FRAME_RESOURCE;
 size_t bytes=row*height;
 void *first=NULL,*second=NULL;
 if(ssx3_host_allocate_128(&first,bytes))return SSX3_MOVIE_FRAME_RESOURCE;
 if(ssx3_host_allocate_128(&second,bytes)){ssx3_host_release_128(first);return SSX3_MOVIE_FRAME_RESOURCE;}
 out->images[0]=(struct ssx3_native_movie_image){first,row,bytes,width,height};
 out->images[1]=(struct ssx3_native_movie_image){second,row,bytes,width,height};
 out->selected=0;return SSX3_MOVIE_FRAME_OK;
}
void ssx3_native_movie_frames_close(struct ssx3_native_movie_frames *frames)
{
 ssx3_host_release_128(frames->images[0].pixels);ssx3_host_release_128(frames->images[1].pixels);memset(frames,0,sizeof *frames);
}
enum ssx3_movie_frame_result ssx3_native_movie_frames_write(struct ssx3_native_movie_frames *frames,
 const struct ssx3_native_movie_input *input,const struct ssx3_native_movie_image **selected)
{
 if (!frames || !input || !selected || !frames->images[0].pixels || !frames->images[1].pixels)
  return SSX3_MOVIE_FRAME_ARGUMENT;
 frames->selected=(frames->selected+1u)%2u;
 struct ssx3_native_movie_image *dst=&frames->images[frames->selected];*selected=dst;
 if (input->width!=dst->width || input->height!=dst->height ||
     (input->width&1u) || (input->height&1u) ||
     (size_t)input->width>SIZE_MAX/input->height)
  return SSX3_MOVIE_FRAME_ARGUMENT;
 size_t width=input->width,luma=width*input->height,chroma=luma/4;
 if (!input->plane[0] || !input->plane[1] || !input->plane[2] ||
     input->plane_bytes[0]<luma || input->plane_bytes[1]<chroma || input->plane_bytes[2]<chroma)
  return SSX3_MOVIE_FRAME_ARGUMENT;
 /* MAD exposes planar YUV420. Convert directly to displayable RGBA using
  * the standard limited-range BT.601 matrix, with saturated integer output. */
 for (size_t y=0;y<input->height;y++) {
  const uint8_t *l=input->plane[0]+y*width;
  const uint8_t *u=input->plane[1]+(y/2)*(width/2);
  const uint8_t *v=input->plane[2]+(y/2)*(width/2);
  uint8_t *out=dst->pixels+y*dst->row_bytes;
  for (size_t x=0;x<width;x++) {
   int c=(int)l[x]-16,d=(int)u[x/2]-128,e=(int)v[x/2]-128;
   int rgb[3]={298*c+409*e,298*c-100*d-208*e,298*c+516*d};
   for(unsigned k=0;k<3;k++) {
    int n=rgb[k]+128;
    out[4*x+k]=(uint8_t)(n<=0?0:n>=65280?255:n/256);
   }
   out[4*x+3]=255;
  }
 }
 return SSX3_MOVIE_FRAME_OK;
}
