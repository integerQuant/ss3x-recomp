#include "platform/common/video_resolve.h"
#include "platform/common/render_limits.h"
#include "platform/common/video_limits.h"
#include <errno.h>
#include <string.h>

static unsigned rounded(unsigned sum,unsigned bits)
{
 unsigned half=1u<<(bits-1),q=sum>>bits,rem=sum&((half<<1)-1);
 return q+(rem>half||(rem==half&&(q&1u)));
}
static unsigned sample(const unsigned char *pixel,size_t stride,unsigned scale)
{
 if(scale==1)return *pixel;
 return rounded(pixel[0]+pixel[4]+pixel[stride]+pixel[stride+4],2);
}
struct axis {uint32_t base,step,weight;};
static struct axis axis(uint32_t p,uint32_t size,uint32_t extent,unsigned linear)
{
 uint32_t center=(2*p+1)*size,d=2*extent;
 if(!linear||size==extent)return (struct axis){center/d,0,0};
 uint32_t q=center>extent?center-extent:0;
 if(q>=d*(size-1))return (struct axis){size-1,0,0};
 return (struct axis){q/d,1,((q%d)*256+extent)/d};
}
static int resolve(unsigned linear,const unsigned char *source,size_t source_bytes,uint32_t width,uint32_t height,unsigned scale,
 unsigned char *output,size_t output_bytes,uint32_t out_width,uint32_t out_height,const uint32_t viewport[4])
{
 if(!source||!output||!viewport||(scale!=1&&scale!=2)||!width||!height||!out_width||!out_height||
    width%scale||height%scale||!viewport[2]||!viewport[3])return EINVAL;
 if(width>SSX3_HOST_RENDER_MAX_AXIS||height>SSX3_HOST_RENDER_MAX_AXIS||
    out_width>SSX3_HOST_VIDEO_OUTPUT_MAX_AXIS||out_height>SSX3_HOST_VIDEO_OUTPUT_MAX_AXIS||
    (uint64_t)width*height*4u>SSX3_HOST_RENDER_MAX_BYTES||
    (uint64_t)out_width*out_height*4u>SSX3_HOST_VIDEO_OUTPUT_MAX_BYTES||
    source_bytes!=(uint64_t)width*height*4u||output_bytes!=(uint64_t)out_width*out_height*4u||
    viewport[0]>out_width||viewport[1]>out_height||viewport[2]>out_width-viewport[0]||viewport[3]>out_height-viewport[1])return ERANGE;
 if(source_bytes>UINTPTR_MAX-(uintptr_t)source||output_bytes>UINTPTR_MAX-(uintptr_t)output)return EOVERFLOW;
 if((uintptr_t)source<(uintptr_t)output+output_bytes&&(uintptr_t)output<(uintptr_t)source+source_bytes)return EINVAL;
 for(size_t i=0;i<output_bytes;i+=4){memset(output+i,0,3);output[i+3]=255;}
 uint32_t logical_width=width/scale,logical_height=height/scale;
 size_t stride=(size_t)width*4;
 for(uint32_t dy=0;dy<viewport[3];dy++){
  struct axis y=axis(dy,logical_height,viewport[3],linear);
  for(uint32_t dx=0;dx<viewport[2];dx++){
   struct axis x=axis(dx,logical_width,viewport[2],linear);
   const unsigned char *pixel=source+(y.base*stride+x.base*4)*scale;
   unsigned char *dst=output+((size_t)(viewport[1]+dy)*out_width+viewport[0]+dx)*4;
   if(!x.weight&&!y.weight){
    if(scale==1)memcpy(dst,pixel,3);
    else for(unsigned i=0;i<3;i++)dst[i]=(unsigned char)sample(pixel+i,stride,scale);
    continue;
   }
   size_t right=x.step*4*scale,below=y.step*stride*scale;
   for(unsigned i=0;i<3;i++){
    unsigned top=sample(pixel+i,stride,scale)*(256-x.weight)+sample(pixel+i+right,stride,scale)*x.weight;
    unsigned bottom=sample(pixel+i+below,stride,scale)*(256-x.weight)+sample(pixel+i+below+right,stride,scale)*x.weight;
    dst[i]=(unsigned char)rounded(top*(256-y.weight)+bottom*y.weight,16);
   }
  }
 }
 return 0;
}
int ssx3_host_video_resolve_rgba(const unsigned char *source,size_t source_bytes,uint32_t width,uint32_t height,unsigned scale,
 unsigned char *output,size_t output_bytes,uint32_t out_width,uint32_t out_height,const uint32_t viewport[4])
{
 return resolve(0,source,source_bytes,width,height,scale,output,output_bytes,out_width,out_height,viewport);
}
int ssx3_host_video_resolve_linear_rgba(const unsigned char *source,size_t source_bytes,uint32_t width,uint32_t height,unsigned scale,
 unsigned char *output,size_t output_bytes,uint32_t out_width,uint32_t out_height,const uint32_t viewport[4])
{
 return resolve(1,source,source_bytes,width,height,scale,output,output_bytes,out_width,out_height,viewport);
}
